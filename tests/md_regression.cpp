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
 *  switch to Iir1 + e384filters. The comparison rules of each scenario encode the accepted differences:
 *  - Exact: bit-exact (filter off, bypassed channel groups, liquid junction subtraction).
 *  - Tol2: at most 2 LSB (1st order Butterworth with fc << fs: the new design uses the bilinear pre-warping).
 *  - Info: only reported (the response changed on purpose, e.g. the anti-alias filter of the downsampling is
 *    now a 4th order Butterworth); the number of samples per message must still be identical.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>

#include "test_common.h"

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

enum class Rule { Exact, Tol2, Info };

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
    {"lp1_i",              true,  true,  0.01,    1,    false, true,  Rule::Exact, Rule::Tol2},
    {"hp1_v",              true,  false, 0.01,    1,    true,  false, Rule::Tol2,  Rule::Exact},
    {"lp1_both",           true,  true,  0.002,   1,    true,  true,  Rule::Tol2,  Rule::Tol2},
    {"lp1_i_fs20",         true,  true,  0.05,    1,    false, true,  Rule::Exact, Rule::Info},
    {"lp1_none",           true,  true,  0.01,    1,    false, false, Rule::Exact, Rule::Exact},
    {"ds3",                false, true,  0.01,    3,    false, true,  Rule::Exact, Rule::Info},
    {"ds10",               false, true,  0.01,    10,   true,  false, Rule::Info,  Rule::Exact},
    {"ds4_user_lp",        true,  true,  0.005,   4,    false, true,  Rule::Exact, Rule::Tol2},
    {"ds2_user_hp_forced", true,  false, 0.01,    2,    true,  false, Rule::Tol2,  Rule::Exact},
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
    return r == Rule::Exact ? "exact" : (r == Rule::Tol2 ? "<=2 LSB" : "info");
}

static void compare(const DeviceEntry &dev, const Scenario &s, HarnessBase &h, const Output &cur, const Output &ref) {
    const std::string tag = std::string(dev.name)+"/"+s.name;
    if (!check(cur.lens == ref.lens, tag+": samples per message differ from golden")) {
        return;
    }
    const uint32_t chs = h.vNum()+h.iNum();
    int maxDiff[2] = {0, 0}; /*! [voltage, current] */
    for (size_t m = 0; m < cur.data.size(); m++) {
        for (size_t i = 0; i < cur.data[m].size(); i++) {
            const int g = ((i % chs) < h.vNum()) ? 0 : 1;
            maxDiff[g] = std::max(maxDiff[g], std::abs((int)cur.data[m][i]-(int)ref.data[m][i]));
        }
    }
    const Rule rules[2] = {s.vRule, s.iRule};
    const char * groupNames[2] = {"voltage", "current"};
    for (int g = 0; g < 2; g++) {
        std::printf("  %-28s %-8s max |new-golden| = %5d LSB (%s)\n", tag.c_str(), groupNames[g], maxDiff[g], ruleName(rules[g]));
        if (rules[g] == Rule::Exact) {
            check(maxDiff[g] == 0, tag+": "+groupNames[g]+" channels are not bit-exact");
        }
        else if (rules[g] == Rule::Tol2) {
            check(maxDiff[g] <= 2, tag+": "+groupNames[g]+" channels differ by more than 2 LSB");
        }
    }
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
    }
    return e384test::summary("md_regression");
}
