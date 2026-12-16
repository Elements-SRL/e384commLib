/*! \file bench_filters.cpp
 *  \brief Throughput of the raw data filter: legacy MessageDispatcher implementation (copied here) vs
 *  e384filters::MultiChannelIir (AVX2 and scalar kernels).
 *
 *  The legacy copy is the loop of the old processAcquisitionData (filter active, no downsampling) with the old
 *  applyRawDataFilter (direct form, circular buffers, one virtual-free call per sample). It is templated on IIR_ORD,
 *  as the old macro allowed: order 1 is the legacy configuration; order 4 is the same structure with IIR_ORD = 4
 *  and FILTER_CLIP_NEEDED, that is what the legacy code would have cost for a 4th order filter.
 *
 *  Usage: bench_filters [seconds per measure, default 0.3]
 *  Throughput is in Ms/s: millions of channel samples per second. Build in Release.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

#include "e384filters/e384filters.h"

#define SHORT_MAX 32767.0
#define SHORT_MIN -32768.0

/*! \brief Copy of the legacy filter of MessageDispatcher. */
template <int IIR_ORD>
class LegacyFilter {
public:
    LegacyFilter(uint16_t voltageChannelsNum, uint16_t currentChannelsNum, const std::vector <double> &num, const std::vector <double> &den) :
        voltageChannelsNum(voltageChannelsNum),
        currentChannelsNum(currentChannelsNum),
        ccLiquidJunctionVectorApplied(voltageChannelsNum, 0) {
        const int channelsNum = voltageChannelsNum+currentChannelsNum;
        iirX = new double * [channelsNum];
        iirY = new double * [channelsNum];
        for (int channelIdx = 0; channelIdx < channelsNum; channelIdx++) {
            iirX[channelIdx] = new double[IIR_ORD+1]();
            iirY[channelIdx] = new double[IIR_ORD+1]();
        }
        for (int idx = 0; idx <= IIR_ORD; idx++) {
            iirVNum[idx] = iirINum[idx] = num[idx];
            iirVDen[idx] = iirIDen[idx] = den[idx];
        }
    }

    ~LegacyFilter() {
        for (int channelIdx = 0; channelIdx < voltageChannelsNum+currentChannelsNum; channelIdx++) {
            delete [] iirX[channelIdx];
            delete [] iirY[channelIdx];
        }
        delete [] iirX;
        delete [] iirY;
    }

    uint32_t process(const uint16_t * in, uint32_t timeSamplesNum, int16_t * data) {
        uint32_t sampleIdx = 0;
        uint32_t outSampleIdx = 0;
        int16_t rawFloat;
        for (uint32_t idx = 0; idx < timeSamplesNum; idx++) {
            for (uint16_t voltageChannelIdx = 0; voltageChannelIdx < voltageChannelsNum; voltageChannelIdx++) {
                rawFloat = ((int16_t)in[sampleIdx++])-ccLiquidJunctionVectorApplied[voltageChannelIdx];
                data[outSampleIdx++] = output(this->applyRawDataFilter(voltageChannelIdx, (double)rawFloat, iirVNum, iirVDen));
            }
            for (uint16_t currentChannelIdx = 0; currentChannelIdx < currentChannelsNum; currentChannelIdx++) {
                rawFloat = (int16_t)in[sampleIdx++];
                data[outSampleIdx++] = output(this->applyRawDataFilter(currentChannelIdx+voltageChannelsNum, (double)rawFloat, iirINum, iirIDen));
            }
            if (iirOff < 1) {
                iirOff = IIR_ORD;

            } else {
                iirOff--;
            }
        }
        return outSampleIdx;
    }

private:
    static int16_t output(double xFlt) {
        if (IIR_ORD > 1) { /*! FILTER_CLIP_NEEDED */
            return (int16_t)round(xFlt > SHORT_MAX ? SHORT_MAX : (xFlt < SHORT_MIN ? SHORT_MIN : xFlt));
        }
        return (int16_t)round(xFlt);
    }

    double applyRawDataFilter(uint16_t channelIdx, double x, double * iirNum, double * iirDen) {
        int tapIdx;
        int coeffIdx = 0;
        iirX[channelIdx][iirOff] = x;
        double y = x*iirNum[coeffIdx++];
        for (tapIdx = iirOff+1; tapIdx <= IIR_ORD; tapIdx++) {
            y += iirX[channelIdx][tapIdx]*iirNum[coeffIdx]-iirY[channelIdx][tapIdx]*iirDen[coeffIdx];
            coeffIdx++;
        }
        for (tapIdx = 0; tapIdx < iirOff; tapIdx++) {
            y += iirX[channelIdx][tapIdx]*iirNum[coeffIdx]-iirY[channelIdx][tapIdx]*iirDen[coeffIdx];
            coeffIdx++;
        }
        iirY[channelIdx][iirOff] = y;
        return y;
    }

    uint16_t voltageChannelsNum;
    uint16_t currentChannelsNum;
    std::vector <int16_t> ccLiquidJunctionVectorApplied;
    double iirVNum[IIR_ORD+1];
    double iirVDen[IIR_ORD+1];
    double iirINum[IIR_ORD+1];
    double iirIDen[IIR_ORD+1];
    double ** iirX = nullptr;
    double ** iirY = nullptr;
    uint16_t iirOff = 0;
};

/*! \brief Direct form polynomials of a cascade (for the legacy structure). */
static void cascadeToPolynomials(const std::vector <e384filters::Biquad> &sections, std::vector <double> &num, std::vector <double> &den) {
    num = {1.0};
    den = {1.0};
    auto multiply = [](const std::vector <double> &p, const double q[3], int qLen) {
        std::vector <double> r(p.size()+qLen-1, 0.0);
        for (size_t i = 0; i < p.size(); i++) {
            for (int j = 0; j < qLen; j++) {
                r[i+j] += p[i]*q[j];
            }
        }
        return r;
    };
    for (const auto &s : sections) {
        const bool firstOrder = s.b2 == 0.0 && s.a2 == 0.0;
        const double b[3] = {s.b0, s.b1, s.b2};
        const double a[3] = {1.0, s.a1, s.a2};
        num = multiply(num, b, firstOrder ? 2 : 3);
        den = multiply(den, a, firstOrder ? 2 : 3);
    }
}

/*! \brief Best throughput (Ms/s) of fn over repeated runs of about seconds in total. */
static double measure(const std::function <void()> &fn, double samplesPerRun, double seconds) {
    using clock = std::chrono::steady_clock;
    fn(); /*! warm up */
    double best = 0.0;
    const auto end = clock::now()+std::chrono::duration <double> (seconds);
    do {
        const auto t0 = clock::now();
        fn();
        const double dt = std::chrono::duration <double> (clock::now()-t0).count();
        best = std::max(best, samplesPerRun/dt*1.0e-6);
    } while (clock::now() < end);
    return best;
}

int main(int argc, char ** argv) {
    const double seconds = argc > 1 ? std::atof(argv[1]) : 0.3;
    std::printf("e384filters benchmark: kernel %s (AVX2 supported: %s)\n", e384filters::MultiChannelIir::getKernelName(),
                e384filters::MultiChannelIir::isAvx2Supported() ? "yes" : "no");
    std::printf("Butterworth low pass fc = fs/100, all channels filtered, messages of 256 time samples, Ms/s = 1e6 channel samples per second\n\n");
    std::printf("%8s %6s %12s %12s %12s %10s %10s\n", "channels", "order", "legacy", "new AVX2", "new scalar", "AVX2/leg", "scal/leg");

    const int channelCounts[] = {1, 4, 8, 24, 384};
    const int orders[] = {1, 4};
    const uint32_t messageFrames = 256;

    for (int order : orders) {
        e384filters::FilterDesign design;
        design.response = e384filters::FilterResponse::LowPass;
        design.order = order;
        design.sampleRateHz = 100.0e3;
        design.cutoffHz = 1.0e3;
        std::vector <e384filters::Biquad> sections;
        if (!e384filters::designSos(design, sections)) {
            std::printf("design failed\n");
            return 1;
        }
        std::vector <double> num, den;
        cascadeToPolynomials(sections, num, den);

        for (int channelsNum : channelCounts) {
            /*! Same split as the devices: half voltage, half current (1 channel: current only) */
            const uint16_t vNum = (uint16_t)(channelsNum/2);
            const uint16_t iNum = (uint16_t)(channelsNum-vNum);
            const uint32_t messages = std::max <uint32_t> (1, (uint32_t)(1u << 21)/(messageFrames*(uint32_t)channelsNum));
            const size_t samples = (size_t)messages*messageFrames*(size_t)channelsNum;
            std::vector <uint16_t> in(samples);
            uint32_t r = 12345;
            for (auto &x : in) {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                x = (uint16_t)(int16_t)((int32_t)(r % 20001)-10000);
            }
            std::vector <int16_t> out(samples);
            const size_t messageSamples = (size_t)messageFrames*(size_t)channelsNum;

            double legacy = 0.0;
            if (order == 1) {
                LegacyFilter <1> f(vNum, iNum, num, den);
                legacy = measure([&] {
                    for (uint32_t m = 0; m < messages; m++) {
                        f.process(in.data()+m*messageSamples, messageFrames, out.data()+m*messageSamples);
                    }
                }, (double)samples, seconds);
            }
            else {
                LegacyFilter <4> f(vNum, iNum, num, den);
                legacy = measure([&] {
                    for (uint32_t m = 0; m < messages; m++) {
                        f.process(in.data()+m*messageSamples, messageFrames, out.data()+m*messageSamples);
                    }
                }, (double)samples, seconds);
            }

            std::vector <e384filters::ChannelGroup> groups;
            if (vNum > 0) {
                groups.push_back({0, vNum, sections});
            }
            groups.push_back({vNum, iNum, sections});
            std::vector <int16_t> offsets(channelsNum, 0);
            double fast[2] = {0.0, 0.0};
            for (int scalar = 0; scalar < 2; scalar++) {
                e384filters::MultiChannelIir::forceScalar(scalar == 1);
                e384filters::MultiChannelIir f;
                f.configure((uint32_t)channelsNum, groups);
                fast[scalar] = measure([&] {
                    for (uint32_t m = 0; m < messages; m++) {
                        f.process(reinterpret_cast <const int16_t *> (in.data()+m*messageSamples), out.data()+m*messageSamples,
                                  messageFrames, offsets.data(), 1);
                    }
                }, (double)samples, seconds);
            }
            e384filters::MultiChannelIir::forceScalar(false);

            std::printf("%8d %6d %12.1f %12.1f %12.1f %9.1fx %9.1fx\n", channelsNum, order, legacy, fast[0], fast[1],
                        fast[0]/legacy, fast[1]/legacy);
        }
    }
    return 0;
}
