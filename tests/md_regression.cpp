/*! \file md_regression.cpp
 *  \brief Regression test of the MessageDispatcher acquisition data path (liquid junction subtraction,
 *  raw data filter, downsampling), driven through the public filter API and processAcquisitionData()
 *  with deterministic input on some fake devices (no hardware, no threads).
 *
 *  Usage:
 *    md_regression capture <golden dir>   writes the reference outputs
 *    md_regression check <golden dir>     compares against the reference outputs (CTest)
 *
 *  The golden files in tests/golden were captured with the legacy 1st order IIR implementation, before the
 *  switch to Iir1 + e384filters: do not capture them again. The comparison rules of each scenario encode the
 *  accepted differences:
 *  - Exact: bit-exact (filter off, bypassed channel groups, liquid junction subtraction).
 *  - PreWarp: at most 4 LSB. 1st order Butterworth with fc << fs: the new design uses the bilinear transform with
 *    pre-warping, the legacy one did not. Computed both in double on these inputs (large DC transients from zero
 *    state) the two designs differ by up to 3 LSB at fc = fs/100 (1 LSB at fs/500); float processing and rounding
 *    (ties to even instead of away from zero) add at most 1 LSB.
 *    Samples where the legacy output overflowed int16 and wrapped around, while the new one saturates (saturation
 *    is now always active), are counted and reported separately.
 *  - Info: only reported (the response changed on purpose, e.g. the anti-alias filter of the downsampling is
 *    now a 4th order Butterworth); the number of samples per message must still be identical.
 *
 *  The check mode also verifies, without golden files, the downsampling against Iir1 (values and alignment of the
 *  decimated samples), the filter order API and the attenuation of the anti-alias filter.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>

#include "test_common.h"

#include <Iir.h>

#include "emcr384patchclampfake.h"
#include "emcr4x10mhzfake.h"
#include "emcr2x10mhzfake.h"
#include "emcr10mhzfake.h"

using e384test::check;

/*! \brief Interface of the test harness, independent of the device class. */
class HarnessBase {
public:
    virtual ~HarnessBase() = default;
    virtual uint16_t vNum() = 0;
    virtual uint16_t iNum() = 0;
    virtual uint16_t totNum() = 0;
    virtual double fs() = 0;
    virtual double ts() = 0;
    virtual void setGroupFlags(bool voltageFlag, bool currentFlag) = 0;
    virtual void setLiquidJunction(const std::vector <int16_t> &lj) = 0;
    virtual ErrorCodes_t setFilter(double cutoffHz, bool lowPass, bool active) = 0;
    virtual ErrorCodes_t setFilterOrder(double cutoffHz, bool lowPass, uint16_t order, bool active) = 0;
    virtual ErrorCodes_t getMaxOrder(uint16_t &order) = 0;
    virtual ErrorCodes_t setDownsampling(uint32_t ratio) = 0;
    virtual uint32_t process(const std::vector <uint16_t> &in, int16_t * out) = 0;
};

/*! \brief Exposes the protected members needed by the test. Only the members that exist both in the legacy
 *  and in the new implementation are used, so that the same harness captures and checks the golden files. */
template <class Device>
class Harness : public Device, public HarnessBase {
public:
    Harness() : Device("REGRESSION_TEST") {
        /*! What setSamplingRate() does on a connected device: keep sampling rate and integration step consistent */
        this->samplingRate = this->realSamplingRatesArray[this->defaultSamplingRateIdx];
        this->integrationStep = this->integrationStepArray[this->defaultSamplingRateIdx];
        this->initializeRawDataFilterVariables();
        this->ccLiquidJunctionVectorApplied.resize(this->currentChannelsNum, 0);
    }
    ~Harness() override {
        this->deInitializeRawDataFilterVariables();
    }
    uint16_t vNum() override { return this->voltageChannelsNum; }
    uint16_t iNum() override { return this->currentChannelsNum; }
    uint16_t totNum() override { return this->totalChannelsNum; }
    double fs() override { return this->samplingRate.getNoPrefixValue(); }
    double ts() override { return this->integrationStep.getNoPrefixValue(); }
    void setGroupFlags(bool voltageFlag, bool currentFlag) override {
        this->rawDataFilterVoltageFlag = voltageFlag;
        this->rawDataFilterCurrentFlag = currentFlag;
    }
    void setLiquidJunction(const std::vector <int16_t> &lj) override {
        std::unique_lock <std::mutex> lock(this->ljMutex);
        for (size_t i = 0; i < lj.size() && i < this->ccLiquidJunctionVectorApplied.size(); i++) {
            this->ccLiquidJunctionVectorApplied[i] = lj[i];
        }
    }
    ErrorCodes_t setFilter(double cutoffHz, bool lowPass, bool active) override {
        Measurement_t fc = {cutoffHz, UnitPfxNone, "Hz"};
        return this->setRawDataFilter(fc, lowPass, active);
    }
    ErrorCodes_t setFilterOrder(double cutoffHz, bool lowPass, uint16_t order, bool active) override {
        Measurement_t fc = {cutoffHz, UnitPfxNone, "Hz"};
        return this->setRawDataFilter(fc, lowPass, order, active);
    }
    ErrorCodes_t getMaxOrder(uint16_t &order) override {
        return this->getMaxRawDataFilterOrderFeature(order);
    }
    ErrorCodes_t setDownsampling(uint32_t ratio) override {
        return this->setDownsamplingRatio(ratio);
    }
    uint32_t process(const std::vector <uint16_t> &in, int16_t * out) override {
        std::unique_lock <std::mutex> lock(this->ljMutex);
        return this->processAcquisitionData(in.data(), (uint32_t)in.size(), out);
    }
};

struct DeviceEntry {
    const char * name;
    std::function <std::unique_ptr <HarnessBase> ()> make;
    uint32_t frames; /*!< Total time samples per scenario */
};

enum class Rule { Exact, PreWarp, Info };

struct Scenario {
    const char * name;
    bool active;        /*!< Raw data filter active flag */
    bool lowPass;
    double fcOverFs;    /*!< Cut off frequency as a fraction of the sampling rate */
    uint32_t ratio;     /*!< Downsampling ratio */
    bool vFlag;         /*!< rawDataFilterVoltageFlag */
    bool iFlag;         /*!< rawDataFilterCurrentFlag */
    Rule vRule;         /*!< Comparison rule for the voltage channels */
    Rule iRule;         /*!< Comparison rule for the current channels */
};

/*! Input amplitudes: a channel group that may be filtered stays within +-16000, so that the legacy implementation
 *  (no saturation) never overflows; a group that is never filtered spans the full int16 range to exercise the
 *  wrap-around of the liquid junction subtraction. */
static const Scenario scenarios[] = {
    /* name                active lowPass fc/fs   ratio vFlag  iFlag  vRule        iRule */
    {"off",                false, true,  0.01,    1,    false, true,  Rule::Exact, Rule::Exact},
    {"off_vflag",          false, true,  0.01,    1,    true,  false, Rule::Exact, Rule::Exact},
    {"lp1_i",              true,  true,  0.01,    1,    false, true,  Rule::Exact, Rule::PreWarp},
    {"hp1_v",              true,  false, 0.01,    1,    true,  false, Rule::PreWarp,  Rule::Exact},
    {"lp1_both",           true,  true,  0.002,   1,    true,  true,  Rule::PreWarp,  Rule::PreWarp},
    {"lp1_i_fs20",         true,  true,  0.05,    1,    false, true,  Rule::Exact, Rule::Info},
    {"lp1_none",           true,  true,  0.01,    1,    false, false, Rule::Exact, Rule::Exact},
    {"ds3",                false, true,  0.01,    3,    false, true,  Rule::Exact, Rule::Info},
    {"ds10",               false, true,  0.01,    10,   true,  false, Rule::Info,  Rule::Exact},
    {"ds4_user_lp",        true,  true,  0.005,   4,    false, true,  Rule::Exact, Rule::PreWarp},
    {"ds2_user_hp_forced", true,  false, 0.01,    2,    true,  false, Rule::PreWarp,  Rule::Exact},
};

static bool groupMayBeFiltered(const Scenario &s, bool voltage) {
    return voltage ? s.vFlag : s.iFlag;
}

/*! \brief Deterministic input: triangle waves with per channel period/amplitude/offset plus uniform noise.
 *  Integer arithmetic only, so that the golden files do not depend on the math library. */
static std::vector <int16_t> makeInput(HarnessBase &h, const Scenario &s, uint32_t frames, uint32_t seed) {
    const uint32_t chs = h.vNum()+h.iNum();
    std::vector <int16_t> in((size_t)frames*h.totNum(), 0);
    e384test::Rng rng(seed);
    for (uint32_t ch = 0; ch < chs; ch++) {
        const bool voltage = ch < h.vNum();
        const bool full = !groupMayBeFiltered(s, voltage);
        const int32_t period = 16+(int32_t)((ch*37) % 200);
        const int32_t amp = full ? 30000 : 9000+(int32_t)((ch*113) % 4000);
        const int32_t offset = full ? 0 : (int32_t)((ch*977) % 4001)-2000;
        const int32_t noise = full ? 2767 : 2000;
        for (uint32_t t = 0; t < frames; t++) {
            int32_t ph = (int32_t)((t+ch*7) % (uint32_t)period);
            int32_t tri = (ph < period/2) ? (ph*4*amp/period-amp) : (3*amp-ph*4*amp/period);
            int32_t v = tri+offset+rng.range(-noise, noise);
            v = std::max(-32768, std::min(32767, v));
            in[(size_t)t*chs+ch] = (int16_t)v;
        }
    }
    return in;
}

static std::vector <int16_t> makeLiquidJunction(HarnessBase &h) {
    std::vector <int16_t> lj(h.iNum());
    for (size_t i = 0; i < lj.size(); i++) {
        /*! Some large offsets, so that the subtraction wraps around with full scale inputs */
        lj[i] = (int16_t)((i % 3 == 0) ? -20000 : ((int32_t)(i*311) % 6001)-3000);
    }
    return lj;
}

struct Output {
    std::vector <uint32_t> lens;
    std::vector <std::vector <int16_t>> data;
};

static Output runScenario(const DeviceEntry &dev, const Scenario &s, bool &ok) {
    Output out;
    auto h = dev.make();
    h->setGroupFlags(s.vFlag, s.iFlag);
    h->setLiquidJunction(makeLiquidJunction(*h));
    ok = true;
    if (h->setDownsampling(s.ratio) != Success) {
        ok = false;
    }
    if (h->setFilter(s.fcOverFs*h->fs(), s.lowPass, s.active) != Success) {
        ok = false;
    }

    const uint32_t chs = h->vNum()+h->iNum();
    std::vector <int16_t> in = makeInput(*h, s, dev.frames, 0xC0FFEEu+chs);
    e384test::Rng split(0xBEEFu+chs);
    uint32_t t = 0;
    while (t < dev.frames) {
        uint32_t n = std::min <uint32_t> (dev.frames-t, (uint32_t)split.range(1, 37));
        std::vector <uint16_t> msg(n*h->totNum());
        std::memcpy(msg.data(), in.data()+(size_t)t*h->totNum(), msg.size()*sizeof(uint16_t));
        std::vector <int16_t> buf(msg.size()+8, 0x5555);
        uint32_t len = h->process(msg, buf.data());
        buf.resize(len);
        out.lens.push_back(len);
        out.data.push_back(buf);
        t += n;
    }
    return out;
}

static std::string goldenPath(const std::string &dir, const DeviceEntry &dev, const Scenario &s) {
    return dir+"/"+dev.name+"_"+s.name+".bin";
}

static bool writeGolden(const std::string &path, const Output &o) {
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        return false;
    }
    const char magic[8] = {'E', '3', '8', '4', 'G', 'L', 'D', '1'};
    f.write(magic, 8);
    uint32_t n = (uint32_t)o.lens.size();
    f.write(reinterpret_cast <const char *> (&n), 4);
    for (size_t m = 0; m < o.lens.size(); m++) {
        f.write(reinterpret_cast <const char *> (&o.lens[m]), 4);
        f.write(reinterpret_cast <const char *> (o.data[m].data()), o.data[m].size()*sizeof(int16_t));
    }
    return (bool)f;
}

static bool readGolden(const std::string &path, Output &o) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        return false;
    }
    char magic[8];
    f.read(magic, 8);
    if (!f || std::memcmp(magic, "E384GLD1", 8) != 0) {
        return false;
    }
    uint32_t n = 0;
    f.read(reinterpret_cast <char *> (&n), 4);
    o.lens.resize(n);
    o.data.resize(n);
    for (uint32_t m = 0; m < n; m++) {
        f.read(reinterpret_cast <char *> (&o.lens[m]), 4);
        o.data[m].resize(o.lens[m]);
        f.read(reinterpret_cast <char *> (o.data[m].data()), o.lens[m]*sizeof(int16_t));
    }
    return (bool)f;
}

static const char * ruleName(Rule r) {
    return r == Rule::Exact ? "exact" : (r == Rule::PreWarp ? "<=4 LSB" : "info");
}

static void compare(const DeviceEntry &dev, const Scenario &s, HarnessBase &h, const Output &cur, const Output &ref) {
    const std::string tag = std::string(dev.name)+"/"+s.name;
    if (!check(cur.lens == ref.lens, tag+": samples per message differ from golden")) {
        return;
    }
    const uint32_t chs = h.vNum()+h.iNum();
    const Rule rules[2] = {s.vRule, s.iRule};
    int maxDiff[2] = {0, 0}; /*! [voltage, current] */
    int wrapped[2] = {0, 0}; /*! samples where the legacy output wrapped around and the new one saturates */
    for (size_t m = 0; m < cur.data.size(); m++) {
        for (size_t i = 0; i < cur.data[m].size(); i++) {
            const int g = ((i % chs) < h.vNum()) ? 0 : 1;
            const int y = cur.data[m][i];
            const int diff = std::abs(y-(int)ref.data[m][i]);
            if (rules[g] == Rule::PreWarp && (y == 32767 || y == -32768) && diff > 32768) {
                wrapped[g]++;
                continue;
            }
            maxDiff[g] = std::max(maxDiff[g], diff);
        }
    }
    const char * groupNames[2] = {"voltage", "current"};
    for (int g = 0; g < 2; g++) {
        std::printf("  %-28s %-8s max |new-golden| = %5d LSB (%s)", tag.c_str(), groupNames[g], maxDiff[g], ruleName(rules[g]));
        if (wrapped[g] > 0) {
            std::printf(", %d samples saturated where the legacy code wrapped around", wrapped[g]);
        }
        std::printf("\n");
        if (rules[g] == Rule::Exact) {
            check(maxDiff[g] == 0, tag+": "+groupNames[g]+" channels are not bit-exact");
        }
        else if (rules[g] == Rule::PreWarp) {
            check(maxDiff[g] <= 4, tag+": "+groupNames[g]+" channels differ by more than 4 LSB");
        }
    }
}

/*! \brief Iir1 reference (double) of a Butterworth filter. */
class Reference {
public:
    Reference(bool lowPass, int order, double fs, double fc) : lp(lowPass) {
        if (lp) {
            lowPassFilter.setup(order, fs, fc);
        }
        else {
            highPassFilter.setup(order, fs, fc);
        }
    }
    int16_t filter(int16_t x) {
        double y = lp ? lowPassFilter.filter((double)x) : highPassFilter.filter((double)x);
        y = std::nearbyint(y);
        return (int16_t)std::max(-32768.0, std::min(32767.0, y));
    }

private:
    bool lp;
    Iir::Butterworth::LowPass <8> lowPassFilter;
    Iir::Butterworth::HighPass <8> highPassFilter;
};

struct ReferenceCase {
    const char * name;
    bool active;            /*!< User filter active */
    bool userLowPass;       /*!< User filter response */
    uint16_t userOrder;
    double userFcOverFs;
    uint32_t ratio;         /*!< Downsampling ratio */
    bool vFlag;
    bool iFlag;
    bool refLowPass;        /*!< Expected filter */
    int refOrder;
    double refFcOverFs;
};

/*! \brief Run the new implementation on a scenario and compare it with Iir1, including the alignment of the decimated
 *  samples: with phase 0, the output samples are the input time samples ratio-1, 2*ratio-1, ... */
static void checkAgainstIir1(const DeviceEntry &dev, const ReferenceCase &rc) {
    const std::string tag = std::string(dev.name)+"/"+rc.name;
    auto h = dev.make();
    const uint32_t vNum = h->vNum();
    const uint32_t chs = vNum+h->iNum();
    const uint32_t tot = h->totNum();
    std::vector <int16_t> lj(h->iNum());
    for (size_t i = 0; i < lj.size(); i++) {
        lj[i] = (int16_t)(((int32_t)(i*311) % 6001)-3000);
    }
    h->setGroupFlags(rc.vFlag, rc.iFlag);
    h->setLiquidJunction(lj);
    bool ok = h->setDownsampling(rc.ratio) == Success;
    ok = ok && h->setFilterOrder(rc.userFcOverFs*h->fs(), rc.userLowPass, rc.userOrder, rc.active) == Success;
    check(ok, tag+": filter setters failed");

    const uint32_t frames = chs > 100 ? 600 : 6000;
    Scenario inputKind = {"", true, true, 0.0, 1, true, true, Rule::Info, Rule::Info}; /*! moderate amplitudes on all channels */
    const std::vector <int16_t> in = makeInput(*h, inputKind, frames, 0x5EEDu+chs);

    /*! Expected output: Iir1 on every input time sample, decimated */
    const double fsDesign = 1.0/h->ts();
    std::vector <Reference> refs;
    refs.reserve(chs);
    for (uint32_t c = 0; c < chs; c++) {
        refs.emplace_back(rc.refLowPass, rc.refOrder, fsDesign, rc.refFcOverFs*fsDesign);
    }
    std::vector <int16_t> expected;
    for (uint32_t t = 0; t < frames; t++) {
        const bool emit = ((t+1) % rc.ratio) == 0;
        for (uint32_t c = 0; c < chs; c++) {
            const bool voltage = c < vNum;
            const int16_t x = voltage ? (int16_t)(in[(size_t)t*chs+c]-lj[c]) : in[(size_t)t*chs+c];
            const bool filtered = voltage ? rc.vFlag : rc.iFlag;
            const int16_t y = filtered ? refs[c].filter(x) : x;
            if (emit) {
                expected.push_back(y);
            }
        }
    }

    /*! New implementation, random length messages */
    std::vector <int16_t> got;
    e384test::Rng split(0xABCu+chs+rc.ratio);
    uint32_t t = 0;
    while (t < frames) {
        const uint32_t n = std::min <uint32_t> (frames-t, (uint32_t)split.range(1, 37));
        std::vector <uint16_t> msg((size_t)n*tot);
        std::memcpy(msg.data(), in.data()+(size_t)t*tot, msg.size()*sizeof(uint16_t));
        std::vector <int16_t> buf(msg.size()+8);
        const uint32_t len = h->process(msg, buf.data());
        got.insert(got.end(), buf.begin(), buf.begin()+len);
        t += n;
    }

    if (!check(got.size() == expected.size(), tag+": "+std::to_string(got.size())+" samples instead of "+std::to_string(expected.size()))) {
        return;
    }
    int maxDiff[2] = {0, 0};
    for (size_t i = 0; i < got.size(); i++) {
        const int g = ((i % chs) < vNum) ? 0 : 1;
        maxDiff[g] = std::max(maxDiff[g], std::abs((int)got[i]-(int)expected[i]));
    }
    std::printf("  %-28s max |new-Iir1|: voltage %d LSB%s, current %d LSB%s\n", tag.c_str(),
                maxDiff[0], rc.vFlag ? "" : " (bypass)", maxDiff[1], rc.iFlag ? "" : " (bypass)");
    check(maxDiff[0] <= (rc.vFlag ? 2 : 0), tag+": voltage channels differ from Iir1");
    check(maxDiff[1] <= (rc.iFlag ? 2 : 0), tag+": current channels differ from Iir1");
}

static const ReferenceCase referenceCases[] = {
    /* name              active lp     ord fc/fs   ratio vFlag  iFlag  refLp  refOrd refFc/fs */
    {"iir1_ds3_aa",      false, true,  1,  0.01,   3,    true,  true,  true,  4,     0.25/3},
    {"iir1_ds10_aa",     true,  true,  2,  0.1,    10,   false, true,  true,  4,     0.25/10},
    {"iir1_ds4_user",    true,  true,  3,  0.005,  4,    true,  false, true,  3,     0.005},
    {"iir1_ds2_hp_lp",   true,  false, 2,  0.01,   2,    true,  true,  true,  2,     0.01},
    {"iir1_hp4",         true,  false, 4,  0.02,   1,    false, true,  false, 4,     0.02},
    {"iir1_lp8",         true,  true,  8,  0.05,   1,    true,  true,  true,  8,     0.05},
};

/*! \brief Order API: range checks and maximum order. */
static void checkOrderApi(const DeviceEntry &dev) {
    const std::string tag = std::string(dev.name)+"/order_api";
    auto h = dev.make();
    uint16_t maxOrder = 0;
    check(h->getMaxOrder(maxOrder) == Success && maxOrder == 8, tag+": max order is not 8");
    const double fc = 0.01*h->fs();
    check(h->setFilterOrder(fc, true, 0, true) == ErrorValueOutOfRange, tag+": order 0 accepted");
    check(h->setFilterOrder(fc, true, 9, true) == ErrorValueOutOfRange, tag+": order 9 accepted");
    check(h->setFilterOrder(0.5*h->fs(), true, 2, true) == ErrorValueOutOfRange, tag+": fc = fs/2 accepted");
    check(h->setFilterOrder(0.0, true, 2, true) == ErrorValueOutOfRange, tag+": fc = 0 accepted");
    check(h->setFilterOrder(fc, true, 8, true) == Success, tag+": order 8 rejected");
    check(h->setFilter(fc, true, true) == Success, tag+": legacy setRawDataFilter rejected");
}

/*! \brief Attenuation of the anti-alias filter, end to end: a sine slightly below the Nyquist frequency of the
 *  decimated data on the voltage channels, a sine in the pass band on the current channels. */
static void checkAntiAlias(const DeviceEntry &dev, uint32_t ratio) {
    const std::string tag = std::string(dev.name)+"/anti_alias_ratio"+std::to_string(ratio);
    auto h = dev.make();
    const uint32_t vNum = h->vNum();
    const uint32_t chs = vNum+h->iNum();
    h->setGroupFlags(true, true);
    check(h->setDownsampling(ratio) == Success, tag+": setDownsamplingRatio failed");
    const uint32_t frames = 8000*ratio;
    std::vector <uint16_t> msg((size_t)frames*h->totNum(), 0);
    for (uint32_t t = 0; t < frames; t++) {
        for (uint32_t c = 0; c < chs; c++) {
            const double f = (c < vNum) ? 0.98*0.5/ratio : 0.01/ratio; /*! fraction of the sampling rate */
            msg[(size_t)t*chs+c] = (uint16_t)(int16_t)std::lround(10000.0*std::sin(2.0*M_PI*f*t+0.3*c));
        }
    }
    std::vector <int16_t> out(msg.size());
    const uint32_t len = h->process(msg, out.data());
    const uint32_t outFrames = len/chs;
    double stopAmp = 0.0, passAmp = 0.0;
    for (uint32_t j = outFrames/2; j < outFrames; j++) {
        for (uint32_t c = 0; c < chs; c++) {
            const double a = std::abs((double)out[(size_t)j*chs+c]);
            if (c < vNum) {
                stopAmp = std::max(stopAmp, a);
            }
            else {
                passAmp = std::max(passAmp, a);
            }
        }
    }
    const double att = 20.0*std::log10(passAmp/std::max(stopAmp, 0.5));
    std::printf("  %-28s attenuation at 0.98*fs/2/ratio: %.1f dB\n", tag.c_str(), att);
    check(att >= 20.0, tag+": anti-alias attenuation below 20 dB");
}

int main(int argc, char ** argv) {
    if (argc < 3 || (std::strcmp(argv[1], "capture") != 0 && std::strcmp(argv[1], "check") != 0)) {
        std::printf("usage: md_regression capture|check <golden dir>\n");
        return 2;
    }
    const bool capture = std::strcmp(argv[1], "capture") == 0;
    const std::string dir = argv[2];

    const DeviceEntry devices[] = {
        {"384pc",  [] { return std::unique_ptr <HarnessBase> (new Harness <Emcr384FakePatchClamp> ()); }, 40},
        {"4x10m",  [] { return std::unique_ptr <HarnessBase> (new Harness <Emcr4x10MHzFake> ()); }, 1000},
        {"2x10m",  [] { return std::unique_ptr <HarnessBase> (new Harness <Emcr2x10MHzFake> ()); }, 1000},
        {"10m",    [] { return std::unique_ptr <HarnessBase> (new Harness <Emcr10MHzFake> ()); }, 1000},
    };

    for (const auto &dev : devices) {
        auto info = dev.make();
        std::printf("%s: %u voltage + %u current channels (%u total), fs = %g Hz, fs*Ts = %g\n", dev.name,
                    info->vNum(), info->iNum(), info->totNum(), info->fs(), info->fs()*info->ts());
        for (const auto &s : scenarios) {
            bool ok;
            Output cur = runScenario(dev, s, ok);
            check(ok, std::string(dev.name)+"/"+s.name+": filter setters failed");
            const std::string path = goldenPath(dir, dev, s);
            if (capture) {
                check(writeGolden(path, cur), "cannot write "+path);
            }
            else {
                Output ref;
                if (check(readGolden(path, ref), "cannot read "+path)) {
                    compare(dev, s, *info, cur, ref);
                }
            }
        }
        if (!capture) {
            for (const auto &rc : referenceCases) {
                checkAgainstIir1(dev, rc);
            }
            checkOrderApi(dev);
            if (info->vNum() > 0 && info->iNum() > 0 && info->totNum() < 100) {
                checkAntiAlias(dev, 4);
            }
        }
    }
    return e384test::summary("md_regression");
}
