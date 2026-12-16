/*! \file e384filters_tests.cpp
 *  \brief Tests of the shared filters module e384filters, against the Iir1 reference implementation (double).
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

#include <Iir.h>

#include "e384filters/e384filters.h"
#include "test_common.h"

using namespace e384filters;
using e384test::check;

namespace {

const double kFs = 20000.0;
const double kFcDivs[] = {1000.0, 100.0, 10.0, 4.0};

std::string designName(FilterResponse r, int order, double fc) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s order %d fc=fs/%g", r == FilterResponse::LowPass ? "LP" : "HP", order, kFs/fc);
    return buf;
}

/*! \brief Iir1 reference filter with the same specification. */
class Reference {
public:
    Reference(FilterResponse r, int order, double fs, double fc) : response(r) {
        if (r == FilterResponse::LowPass) {
            lp.setup(order, fs, fc);
        }
        else {
            hp.setup(order, fs, fc);
        }
    }
    double filter(double x) {
        return response == FilterResponse::LowPass ? lp.filter(x) : hp.filter(x);
    }

private:
    FilterResponse response;
    Iir::Butterworth::LowPass <kMaxOrder> lp;
    Iir::Butterworth::HighPass <kMaxOrder> hp;
};

int16_t roundSat(double y) {
    y = std::nearbyint(y);
    return (int16_t)std::max(-32768.0, std::min(32767.0, y));
}

std::vector <Biquad> design(FilterResponse r, int order, double fs, double fc) {
    FilterDesign d;
    d.response = r;
    d.order = order;
    d.sampleRateHz = fs;
    d.cutoffHz = fc;
    std::vector <Biquad> s;
    std::string err;
    check(designSos(d, s, &err), "designSos failed: "+designName(r, order, fc)+": "+err);
    return s;
}

/*! \brief Cascade of the designed sections in double (transposed direct form II). */
std::vector <double> cascadeDouble(const std::vector <Biquad> &s, const std::vector <double> &x) {
    std::vector <double> z1(s.size(), 0.0), z2(s.size(), 0.0), y(x.size());
    for (size_t t = 0; t < x.size(); t++) {
        double v = x[t];
        for (size_t k = 0; k < s.size(); k++) {
            const double o = s[k].b0*v+z1[k];
            z1[k] = s[k].b1*v-s[k].a1*o+z2[k];
            z2[k] = s[k].b2*v-s[k].a2*o;
            v = o;
        }
        y[t] = v;
    }
    return y;
}

/*! \brief |H(e^jw)| of a cascade at frequency f. */
double magnitude(const std::vector <Biquad> &s, double f, double fs) {
    const std::complex <double> z1 = std::polar(1.0, -2.0*M_PI*f/fs);
    const std::complex <double> z2 = z1*z1;
    std::complex <double> h(1.0, 0.0);
    for (const auto &q : s) {
        h *= (q.b0+q.b1*z1+q.b2*z2)/(1.0+q.a1*z1+q.a2*z2);
    }
    return std::abs(h);
}

/*! 1. designSos vs Iir1 filter(): impulse and step responses */
void testDesignVsIir1() {
    std::printf("[1] designSos vs Iir1 (impulse and step responses)\n");
    double worstDouble = 0.0;
    double worstFloat = 0.0;
    std::string worstFloatName;
    for (FilterResponse r : {FilterResponse::LowPass, FilterResponse::HighPass}) {
        for (int order = 1; order <= kMaxOrder; order++) {
            for (double div : kFcDivs) {
                const double fc = kFs/div;
                const auto s = design(r, order, kFs, fc);
                check((int)s.size() == sectionsNum(order), "wrong number of sections: "+designName(r, order, fc));
                for (int kind = 0; kind < 2; kind++) {
                    const size_t n = 8000;
                    std::vector <double> x(n, kind == 0 ? 0.0 : 1.0);
                    x[0] = 1.0;
                    Reference ref(r, order, kFs, fc);
                    std::vector <double> yRef(n);
                    double peak = 0.0;
                    for (size_t t = 0; t < n; t++) {
                        yRef[t] = ref.filter(x[t]);
                        peak = std::max(peak, std::abs(yRef[t]));
                    }
                    const auto yD = cascadeDouble(s, x);

                    MultiChannelIir f;
                    f.configure(1, {{0, 1, s}});
                    std::vector <float> xf(n), yF(n);
                    std::transform(x.begin(), x.end(), xf.begin(), [](double v) { return (float)v; });
                    f.process(xf.data(), yF.data(), n);

                    double errD = 0.0, errF = 0.0;
                    for (size_t t = 0; t < n; t++) {
                        errD = std::max(errD, std::abs(yD[t]-yRef[t]));
                        errF = std::max(errF, std::abs((double)yF[t]-yRef[t]));
                    }
                    errD /= peak;
                    errF /= peak;
                    worstDouble = std::max(worstDouble, errD);
                    if (errF > worstFloat) {
                        worstFloat = errF;
                        worstFloatName = designName(r, order, fc)+(kind == 0 ? " impulse" : " step");
                    }
                    check(errD <= 1e-9, designName(r, order, fc)+": double cascade differs from Iir1");
                    check(errF <= 1e-4, designName(r, order, fc)+(kind == 0 ? " impulse" : " step")+": float kernel relative error "+std::to_string(errF));
                }
            }
        }
    }
    std::printf("    max relative error: double cascade %.3g, float kernel %.3g (%s)\n", worstDouble, worstFloat, worstFloatName.c_str());
}

/*! Invalid specifications are rejected without exceptions */
void testInvalidDesigns() {
    std::printf("[1b] invalid specifications\n");
    std::vector <Biquad> s;
    FilterDesign d;
    d.sampleRateHz = kFs;
    d.cutoffHz = 100.0;
    d.order = 0;
    check(!designSos(d, s) && s.empty(), "order 0 accepted");
    d.order = kMaxOrder+1;
    check(!designSos(d, s), "order 9 accepted");
    d.order = 2;
    d.cutoffHz = kFs/2;
    check(!designSos(d, s), "fc = fs/2 accepted");
    d.cutoffHz = 0.0;
    check(!designSos(d, s), "fc = 0 accepted");
    d.cutoffHz = -1.0;
    check(!designSos(d, s), "fc < 0 accepted");
    d.cutoffHz = NAN;
    check(!designSos(d, s), "fc = NaN accepted");
    d.cutoffHz = 100.0;
    d.sampleRateHz = 0.0;
    check(!designSos(d, s), "fs = 0 accepted");
    d.sampleRateHz = kFs;
    check(designSos(d, s) && isValidDesign(d), "valid specification rejected");
}

/*! Input: random full scale samples, full scale square waves (saturation after the filter) and slow ramps. */
std::vector <int16_t> makeInput(uint32_t channels, size_t frames, uint32_t seed) {
    e384test::Rng rng(seed);
    std::vector <int16_t> in(channels*frames);
    for (uint32_t c = 0; c < channels; c++) {
        const int kind = c % 4;
        const uint32_t period = 20+(c*13) % 300;
        for (size_t t = 0; t < frames; t++) {
            int32_t v;
            if (kind == 0) {
                v = rng.range(-32768, 32767);
            }
            else if (kind == 1) {
                v = ((t/period) % 2) ? 32767 : -32768;
            }
            else if (kind == 2) {
                v = (int32_t)((t*97+c*1000) % 60000)-30000+rng.range(-500, 500);
            }
            else {
                /*! large DC plus noise: the worst case for the gain accuracy of low cut off frequencies */
                v = 20000+rng.range(-6000, 6000);
            }
            in[t*channels+c] = (int16_t)std::max(-32768, std::min(32767, v));
        }
    }
    return in;
}

struct KernelCase {
    FilterResponse response;
    int order;
    double fcDiv;
};

const KernelCase kKernelCases[] = {
    {FilterResponse::LowPass, 1, 100.0},
    {FilterResponse::HighPass, 1, 100.0},
    {FilterResponse::LowPass, 2, 10.0},
    {FilterResponse::LowPass, 4, 20.0},
    {FilterResponse::HighPass, 4, 4.0},
    {FilterResponse::LowPass, 5, 100.0},
    {FilterResponse::LowPass, 8, 10.0},
    {FilterResponse::HighPass, 8, 100.0},
    {FilterResponse::LowPass, 2, 1000.0},   /*! low cut off frequencies: poles close to z = 1 */
    {FilterResponse::HighPass, 3, 1000.0},
    {FilterResponse::LowPass, 8, 1000.0},
    {FilterResponse::LowPass, 4, 4000.0},   /*! anti-alias filter of the downsampling with ratio 1000 */
};

const uint32_t kChannelCounts[] = {1, 2, 3, 4, 7, 8, 9, 24, 384};

/*! 2. int16 kernel vs Iir1 double + rounding + saturation */
int testKernelVsIir1(const char * kernelLabel) {
    std::printf("[2] int16 kernel (%s) vs Iir1 double, rounding and saturation\n", kernelLabel);
    int worst = 0;
    for (uint32_t chs : kChannelCounts) {
        const size_t frames = chs >= 100 ? 1500 : 8000;
        const auto in = makeInput(chs, frames, 1000+chs);
        int worstChs = 0;
        for (const auto &kc : kKernelCases) {
            const double fc = kFs/kc.fcDiv;
            const auto s = design(kc.response, kc.order, kFs, fc);
            MultiChannelIir f;
            check(f.configure(chs, {{0, chs, s}}), "configure failed");
            std::vector <int16_t> out(in.size());
            check(f.process(in.data(), out.data(), frames) == frames, "wrong number of frames");
            std::vector <Reference> refs;
            refs.reserve(chs);
            for (uint32_t c = 0; c < chs; c++) {
                refs.emplace_back(kc.response, kc.order, kFs, fc);
            }
            int maxErr = 0;
            for (size_t t = 0; t < frames; t++) {
                for (uint32_t c = 0; c < chs; c++) {
                    const int16_t r = roundSat(refs[c].filter((double)in[t*chs+c]));
                    maxErr = std::max(maxErr, std::abs((int)out[t*chs+c]-(int)r));
                }
            }
            check(maxErr <= 2, std::to_string(chs)+" channels, "+designName(kc.response, kc.order, fc)+": "+std::to_string(maxErr)+" LSB from Iir1");
            worstChs = std::max(worstChs, maxErr);
        }
        std::printf("    %3u channels: max |kernel - Iir1| = %d LSB\n", chs, worstChs);
        worst = std::max(worst, worstChs);
    }
    return worst;
}

/*! 3. State continuity: one call vs random length messages, with offsets and decimation */
void testContinuity(const char * kernelLabel) {
    std::printf("[3] state continuity across messages (%s)\n", kernelLabel);
    for (uint32_t chs : kChannelCounts) {
        const size_t frames = chs >= 100 ? 500 : 2000;
        const auto in = makeInput(chs, frames, 77+chs);
        std::vector <int16_t> offsets(chs);
        for (uint32_t c = 0; c < chs; c++) {
            offsets[c] = (int16_t)((c % 2) ? -20000 : (int32_t)(c*37 % 3000));
        }
        const auto s = design(FilterResponse::LowPass, 3, kFs, kFs/50);
        for (uint32_t decimation : {1u, 3u, 7u}) {
            MultiChannelIir whole, split;
            whole.configure(chs, {{0, chs, s}});
            split.configure(chs, {{0, chs, s}});
            std::vector <int16_t> outWhole(in.size()), outSplit(in.size());
            const size_t nWhole = whole.process(in.data(), outWhole.data(), frames, offsets.data(), decimation);
            e384test::Rng rng(5+chs+decimation);
            size_t t = 0, nSplit = 0;
            while (t < frames) {
                const size_t n = std::min <size_t> (frames-t, (size_t)rng.range(1, 41));
                nSplit += split.process(in.data()+t*chs, outSplit.data()+nSplit*chs, n, offsets.data(), decimation);
                t += n;
            }
            const std::string tag = std::to_string(chs)+" channels, decimation "+std::to_string(decimation);
            check(nWhole == nSplit && nWhole == frames/decimation, tag+": wrong number of frames");
            check(std::equal(outWhole.begin(), outWhole.begin()+nWhole*chs, outSplit.begin()), tag+": split output differs");
            check(whole.getDecimationPhase() == split.getDecimationPhase(), tag+": decimation phase differs");
        }
    }
}

/*! 4. AVX2 vs scalar kernel */
void testAvx2VsScalar() {
    std::printf("[4] AVX2 vs scalar kernel\n");
    if (!MultiChannelIir::isAvx2Supported()) {
        std::printf("    AVX2+FMA not supported by this CPU/build: skipped\n");
        return;
    }
    int worst = 0;
    double worstFloat = 0.0;
    for (uint32_t chs : kChannelCounts) {
        const size_t frames = chs >= 100 ? 600 : 3000;
        const auto in = makeInput(chs, frames, 4242+chs);
        std::vector <float> inF(in.size());
        std::transform(in.begin(), in.end(), inF.begin(), [](int16_t v) { return (float)v; });
        for (const auto &kc : kKernelCases) {
            const auto s = design(kc.response, kc.order, kFs, kFs/kc.fcDiv);
            std::vector <int16_t> outA(in.size()), outS(in.size());
            std::vector <float> outAF(in.size()), outSF(in.size());
            {
                MultiChannelIir::forceScalar(false);
                MultiChannelIir f, g;
                f.configure(chs, {{0, chs, s}});
                g.configure(chs, {{0, chs, s}});
                f.process(in.data(), outA.data(), frames, nullptr, 2);
                g.process(inF.data(), outAF.data(), frames, 2);
            }
            {
                MultiChannelIir::forceScalar(true);
                check(std::string(MultiChannelIir::getKernelName()) == "scalar", "forceScalar ignored");
                MultiChannelIir f, g;
                f.configure(chs, {{0, chs, s}});
                g.configure(chs, {{0, chs, s}});
                f.process(in.data(), outS.data(), frames, nullptr, 2);
                g.process(inF.data(), outSF.data(), frames, 2);
                MultiChannelIir::forceScalar(false);
            }
            int maxErr = 0;
            double maxErrF = 0.0;
            for (size_t i = 0; i < (frames/2)*chs; i++) {
                maxErr = std::max(maxErr, std::abs((int)outA[i]-(int)outS[i]));
                maxErrF = std::max(maxErrF, (double)std::abs(outAF[i]-outSF[i]));
            }
            check(maxErr <= 1, std::to_string(chs)+" channels, "+designName(kc.response, kc.order, kFs/kc.fcDiv)+": AVX2 vs scalar "+std::to_string(maxErr)+" LSB");
            worst = std::max(worst, maxErr);
            worstFloat = std::max(worstFloat, maxErrF);
        }
    }
    std::printf("    max |avx2 - scalar|: int16 %d LSB, float %.3g\n", worst, worstFloat);
}

/*! 5. Bypassed groups are bit-exact (minus the offset); mixed blocks; all bypass */
void testBypass(const char * kernelLabel) {
    std::printf("[5] bypassed channels (%s)\n", kernelLabel);
    const auto sA = design(FilterResponse::LowPass, 4, kFs, kFs/20);
    const auto sB = design(FilterResponse::HighPass, 1, kFs, kFs/100);
    for (uint32_t chs : {2u, 5u, 8u, 13u, 24u, 384u}) {
        const size_t frames = 700;
        const auto in = makeInput(chs, frames, 99+chs);
        std::vector <int16_t> offsets(chs);
        for (uint32_t c = 0; c < chs; c++) {
            offsets[c] = (int16_t)((c % 3 == 0) ? -20000 : (int32_t)(c*311 % 6001)-3000);
        }
        /*! groups: [0, a) filtered A, [a, b) bypass (empty sections), [b, c) filtered B, [c, chs) not in a group */
        const uint32_t a = chs/4, b = chs/2, c = (3*chs)/4;
        std::vector <ChannelGroup> groups = {{0, a, sA}, {a, b-a, {}}, {b, c-b, sB}};
        for (uint32_t decimation : {1u, 4u}) {
            MultiChannelIir f;
            check(f.configure(chs, groups), "configure failed");
            std::vector <int16_t> out(in.size());
            const size_t n = f.process(in.data(), out.data(), frames, offsets.data(), decimation);
            bool exact = true;
            for (size_t j = 0; j < n; j++) {
                const size_t t = (j+1)*decimation-1; /*! input frame of output frame j */
                for (uint32_t ch = 0; ch < chs; ch++) {
                    if ((ch >= a && ch < b) || ch >= c) {
                        const int16_t expected = (int16_t)(in[t*chs+ch]-offsets[ch]);
                        exact = exact && out[j*chs+ch] == expected;
                    }
                }
            }
            check(exact, std::to_string(chs)+" channels, decimation "+std::to_string(decimation)+": bypassed channels not bit-exact");

            /*! the filtered channels match a filter configured with that group only */
            if (a > 0) {
                MultiChannelIir g;
                g.configure(a, {{0, a, sA}});
                std::vector <int16_t> inA(a*frames), outA(a*frames);
                for (size_t t = 0; t < frames; t++) {
                    for (uint32_t ch = 0; ch < a; ch++) {
                        inA[t*a+ch] = (int16_t)(in[t*chs+ch]-offsets[ch]);
                    }
                }
                const size_t nA = g.process(inA.data(), outA.data(), frames, nullptr, decimation);
                int maxErr = (nA == n) ? 0 : 99;
                for (size_t j = 0; j < std::min(n, nA); j++) {
                    for (uint32_t ch = 0; ch < a; ch++) {
                        maxErr = std::max(maxErr, std::abs((int)out[j*chs+ch]-(int)outA[j*a+ch]));
                    }
                }
                check(maxErr <= 1, std::to_string(chs)+" channels: filtered group differs from a separate filter");
            }
        }
    }
    /*! everything bypassed */
    const uint32_t chs = 10;
    const size_t frames = 100;
    const auto in = makeInput(chs, frames, 3);
    std::vector <int16_t> offsets(chs, 1234), out(in.size());
    MultiChannelIir f;
    f.configure(chs, {});
    check(f.isBypass(), "isBypass false without groups");
    const size_t n = f.process(in.data(), out.data(), frames, offsets.data(), 1);
    bool exact = n == frames;
    for (size_t i = 0; i < n*chs; i++) {
        exact = exact && out[i] == (int16_t)(in[i]-offsets[i % chs]);
    }
    check(exact, "all bypass: output not bit-exact");
}

/*! Decimation semantics (as the legacy downsampling offset of MessageDispatcher), in place processing, configure errors */
void testSemantics() {
    std::printf("[6] decimation semantics, in place processing, invalid configurations\n");
    const auto s = design(FilterResponse::LowPass, 2, kFs, kFs/10);
    {
        MultiChannelIir f;
        f.configure(2, {});
        std::vector <int16_t> in = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7}, out(in.size());
        size_t n = f.process(in.data(), out.data(), 7, nullptr, 3);
        check(n == 2 && out[0] == 3 && out[2] == 6, "first emitted frame must be the decimation-th one");
        check(f.getDecimationPhase() == 1, "decimation phase not kept");
        n = f.process(in.data(), out.data(), 2, nullptr, 1);
        check(n == 2 && f.getDecimationPhase() == 1, "decimation 1 must not change the phase");
        n = f.process(in.data(), out.data(), 2, nullptr, 3);
        check(n == 1 && out[0] == 2, "phase kept across calls");
        check(f.configure(2, {{0, 2, s}}) && f.getDecimationPhase() == 0, "phase after configure");
    }
    for (uint32_t chs : kChannelCounts) {
        const size_t frames = 300;
        const auto in = makeInput(chs, frames, 11+chs);
        for (uint32_t decimation : {1u, 3u}) {
            MultiChannelIir f, g;
            f.configure(chs, {{0, chs, s}});
            g.configure(chs, {{0, chs, s}});
            std::vector <int16_t> out(in.size()), inplace = in;
            const size_t n = f.process(in.data(), out.data(), frames, nullptr, decimation);
            const size_t m = g.process(inplace.data(), inplace.data(), frames, nullptr, decimation);
            check(n == m && std::equal(out.begin(), out.begin()+n*chs, inplace.begin()), std::to_string(chs)+" channels: in place output differs");
        }
    }
    /*! custom cascades: two first order sections (one runs as first order TDF-II, the other through the SVF),
     *  groups with different orders in the same block */
    {
        const auto lp1 = design(FilterResponse::LowPass, 1, kFs, kFs/50);
        const auto hp1 = design(FilterResponse::HighPass, 1, kFs, kFs/500);
        const auto lp4 = design(FilterResponse::LowPass, 4, kFs, kFs/30);
        std::vector <Biquad> custom = {lp1[0], hp1[0]};
        for (uint32_t chs : {1u, 3u, 11u}) {
            const size_t frames = 4000;
            const auto in = makeInput(chs, frames, 21+chs);
            const uint32_t half = chs/2;
            MultiChannelIir f;
            check(f.configure(chs, {{0, chs-half, custom}, {chs-half, half, lp4}}), "custom configuration rejected");
            std::vector <int16_t> out(in.size());
            f.process(in.data(), out.data(), frames);
            int maxErr = 0;
            for (uint32_t c = 0; c < chs; c++) {
                const auto &sec = c < chs-half ? custom : lp4;
                std::vector <double> x(frames);
                for (size_t t = 0; t < frames; t++) {
                    x[t] = in[t*chs+c];
                }
                const auto y = cascadeDouble(sec, x);
                for (size_t t = 0; t < frames; t++) {
                    maxErr = std::max(maxErr, std::abs((int)out[t*chs+c]-(int)roundSat(y[t])));
                }
            }
            check(maxErr <= 2, std::to_string(chs)+" channels: custom cascades differ from the double cascade by "+std::to_string(maxErr)+" LSB");
        }
    }
    MultiChannelIir f;
    check(!f.configure(2, {{0, 2, {Biquad{1.0, 0.0, 0.0, -2.0, 1.0}}}}), "unstable section accepted");
    check(!f.configure(2, {{0, 2, {Biquad{1.0, 0.0, 0.0, -1.5, 0.0}}}}), "unstable first order section accepted");
    check(f.configure(4, {{0, 4, s}}), "valid configuration rejected");
    check(!f.configure(4, {{0, 3, s}, {2, 2, s}}), "overlapping groups accepted");
    check(!f.configure(4, {{2, 3, s}}), "group out of range accepted");
    check(!f.configure(4, {{0, 4, std::vector <Biquad> (kMaxSections+1)}}), "too many sections accepted");
    check(f.getChannelsNum() == 4 && !f.isBypass(), "failed configure changed the configuration");
}

/*! 7. Anti-alias filter of the downsampling: 4th order Butterworth at fs/4/ratio */
void testAntiAlias() {
    std::printf("[7] anti-alias attenuation at the decimated Nyquist frequency\n");
    for (uint32_t ratio : {2u, 3u, 4u, 10u, 100u, 1000u}) {
        const double fc = kFs*0.25/ratio;
        const auto s4 = design(FilterResponse::LowPass, 4, kFs, fc);
        const auto s1 = design(FilterResponse::LowPass, 1, kFs, fc);
        const double att4 = -20.0*std::log10(magnitude(s4, kFs*0.5/ratio, kFs)/magnitude(s4, 0.0, kFs));
        const double att1 = -20.0*std::log10(magnitude(s1, kFs*0.5/ratio, kFs)/magnitude(s1, 0.0, kFs));
        std::printf("    ratio %4u: 4th order %.1f dB (1st order would give %.1f dB)\n", ratio, att4, att1);
        check(att4 >= 20.0, "anti-alias attenuation below 20 dB at ratio "+std::to_string(ratio));
    }
}

} // namespace

int main() {
    std::printf("AVX2+FMA supported: %s, kernel: %s\n", MultiChannelIir::isAvx2Supported() ? "yes" : "no", MultiChannelIir::getKernelName());
    testDesignVsIir1();
    testInvalidDesigns();
    testKernelVsIir1(MultiChannelIir::getKernelName());
    testContinuity(MultiChannelIir::getKernelName());
    testBypass(MultiChannelIir::getKernelName());
    MultiChannelIir::forceScalar(true);
    testKernelVsIir1("scalar");
    testContinuity("scalar");
    testBypass("scalar");
    MultiChannelIir::forceScalar(false);
    testAvx2VsScalar();
    testSemantics();
    testAntiAlias();
    return e384test::summary("e384filters_tests");
}
