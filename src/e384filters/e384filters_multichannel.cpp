/*! \file e384filters_multichannel.cpp
 *  \brief MultiChannelIir: configuration (biquad -> SVF conversion), run time kernel selection, scalar kernels
 *  (baseline x64). See e384filters_internal.h for the numerical structure and the data layout.
 */

#include "e384filters/e384filters.h"
#include "e384filters_internal.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <new>

#if defined(_MSC_VER)
#include <intrin.h>
#endif
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#include <emmintrin.h>
#define E384FILTERS_X86
#endif

namespace e384filters {

namespace detail {

static_assert(kMaxSections == 4, "dispatchSections must cover all the section counts");

/*! \brief Round to the nearest integer (ties to even, as the AVX2 kernel) and saturate to int16. */
inline int16_t roundSaturate(float y) {
    y = y > 32767.0f ? 32767.0f : (y < -32768.0f ? -32768.0f : y);
#ifdef E384FILTERS_X86
    return (int16_t)_mm_cvtss_si32(_mm_set_ss(y));
#else
    return (int16_t)std::nearbyint(y);
#endif
}

/*! \brief Liquid junction style offset: int16 wrap-around subtraction, as (int16_t)(x-offset). */
inline int16_t subtractWrap(int16_t x, int16_t offset) {
    return (int16_t)(uint16_t)((uint16_t)x-(uint16_t)offset);
}

/*! \brief All the sections of a block, lane by lane (the lane loops can be auto-vectorized with SSE2). */
template <int K2, bool FO>
inline void sectionsLanes(float * xb, const float * cs, float * z1, float * z2, size_t stride) {
    for (int k = 0; k < K2; k++) {
        const float * c = cs+(size_t)k*kSvfCoeffs*kLanes;
        float * p1 = z1+k*stride;
        float * p2 = z2+k*stride;
        for (uint32_t l = 0; l < kLanes; l++) {
            const float x = xb[l];
            const float ic1 = p1[l];
            const float ic2 = p2[l];
            const float v3 = x-ic2;
            const float v1 = c[l]*ic1+c[kLanes+l]*v3;
            const float v2 = ic2+c[kLanes+l]*ic1+c[2*kLanes+l]*v3;
            p1[l] = 2.0f*v1-ic1;
            p2[l] = 2.0f*v2-ic2;
            xb[l] = c[3*kLanes+l]*x+c[4*kLanes+l]*v1+c[5*kLanes+l]*v2;
        }
    }
    if constexpr (FO) {
        const float * c = cs+(size_t)K2*kSvfCoeffs*kLanes;
        float * p1 = z1+K2*stride;
        for (uint32_t l = 0; l < kLanes; l++) {
            const float x = xb[l];
            const float y = c[l]*x+p1[l];
            p1[l] = c[kLanes+l]*x-c[2*kLanes+l]*y;
            xb[l] = y;
        }
    }
}

/*! \brief Single channel: coefficients and state in local variables. */
template <int K2, bool FO, class In, class Out, class Load, class Store>
size_t processSingle(const KernelView &v, const In * in, Out * out, size_t frames, uint32_t decimation, uint32_t &phase, Load load, Store store) {
    const float * cs = v.coeffs+(size_t)v.blockSet[0]*setSize(K2, FO);
    constexpr int N = K2 > 0 ? K2 : 1;
    float A1[N], A2[N], A3[N], m0[N], m1[N], m2[N], ic1[N], ic2[N];
    for (int k = 0; k < K2; k++) {
        const float * c = cs+(size_t)k*kSvfCoeffs*kLanes;
        A1[k] = c[0];
        A2[k] = c[kLanes];
        A3[k] = c[2*kLanes];
        m0[k] = c[3*kLanes];
        m1[k] = c[4*kLanes];
        m2[k] = c[5*kLanes];
        ic1[k] = v.z1[(size_t)k*v.paddedChannels];
        ic2[k] = v.z2[(size_t)k*v.paddedChannels];
    }
    const float * cf = cs+(size_t)K2*kSvfCoeffs*kLanes;
    const float fb0 = FO ? cf[0] : 0.0f;
    const float fb1 = FO ? cf[kLanes] : 0.0f;
    const float fa1 = FO ? cf[2*kLanes] : 0.0f;
    float fs = FO ? v.z1[(size_t)K2*v.paddedChannels] : 0.0f;

    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        float x = load(in[t]);
        for (int k = 0; k < K2; k++) {
            const float v3 = x-ic2[k];
            const float v1 = A1[k]*ic1[k]+A2[k]*v3;
            const float v2 = ic2[k]+A2[k]*ic1[k]+A3[k]*v3;
            ic1[k] = 2.0f*v1-ic1[k];
            ic2[k] = 2.0f*v2-ic2[k];
            x = m0[k]*x+m1[k]*v1+m2[k]*v2;
        }
        if constexpr (FO) {
            const float y = fb0*x+fs;
            fs = fb1*x-fa1*y;
            x = y;
        }
        if (emitFrame(phase, decimation)) {
            out[outFrames++] = store(x);
        }
    }
    for (int k = 0; k < K2; k++) {
        v.z1[(size_t)k*v.paddedChannels] = ic1[k];
        v.z2[(size_t)k*v.paddedChannels] = ic2[k];
    }
    if constexpr (FO) {
        v.z1[(size_t)K2*v.paddedChannels] = fs;
    }
    return outFrames;
}

/*! \brief Generic scalar kernel, blocks of kLanes channels. */
template <int K2, bool FO>
size_t blocksInt16Scalar(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    const size_t stride = v.paddedChannels;
    const size_t set = setSize(K2, FO);
    size_t outFrames = 0;
    float xb[kLanes];
    for (size_t t = 0; t < frames; t++) {
        const bool emit = emitFrame(phase, decimation);
        const int16_t * xi = in+t*chs;
        int16_t * yo = out+outFrames*chs;
        for (uint32_t b = 0; b < v.blocks; b++) {
            const uint32_t c0 = b*kLanes;
            const uint32_t lanes = std::min(kLanes, chs-c0);
            const int32_t setIdx = v.blockSet[b];
            if (setIdx < 0) {
                if (emit) {
                    for (uint32_t l = 0; l < lanes; l++) {
                        yo[c0+l] = subtractWrap(xi[c0+l], offsets[c0+l]);
                    }
                }
                continue;
            }
            for (uint32_t l = 0; l < kLanes; l++) {
                xb[l] = (l < lanes) ? (float)subtractWrap(xi[c0+l], offsets[c0+l]) : 0.0f;
            }
            sectionsLanes <K2, FO> (xb, v.coeffs+(size_t)setIdx*set, v.z1+c0, v.z2+c0, stride);
            if (emit) {
                for (uint32_t l = 0; l < lanes; l++) {
                    yo[c0+l] = roundSaturate(xb[l]);
                }
            }
        }
        if (emit) {
            outFrames++;
        }
    }
    return outFrames;
}

template <int K2, bool FO>
size_t blocksFloatScalar(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    const size_t stride = v.paddedChannels;
    const size_t set = setSize(K2, FO);
    size_t outFrames = 0;
    float xb[kLanes];
    for (size_t t = 0; t < frames; t++) {
        const bool emit = emitFrame(phase, decimation);
        const float * xi = in+t*chs;
        float * yo = out+outFrames*chs;
        for (uint32_t b = 0; b < v.blocks; b++) {
            const uint32_t c0 = b*kLanes;
            const uint32_t lanes = std::min(kLanes, chs-c0);
            const int32_t setIdx = v.blockSet[b];
            if (setIdx < 0) {
                if (emit && yo != xi) {
                    std::memmove(yo+c0, xi+c0, lanes*sizeof(float));
                }
                continue;
            }
            for (uint32_t l = 0; l < kLanes; l++) {
                xb[l] = (l < lanes) ? xi[c0+l] : 0.0f;
            }
            sectionsLanes <K2, FO> (xb, v.coeffs+(size_t)setIdx*set, v.z1+c0, v.z2+c0, stride);
            if (emit) {
                for (uint32_t l = 0; l < lanes; l++) {
                    yo[c0+l] = xb[l];
                }
            }
        }
        if (emit) {
            outFrames++;
        }
    }
    return outFrames;
}

size_t processInt16Scalar(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    return dispatchSections(v, [&](auto k2, auto fo) {
        return blocksInt16Scalar <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, offsets, decimation, phase);
    });
}

size_t processFloatScalar(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    return dispatchSections(v, [&](auto k2, auto fo) {
        return blocksFloatScalar <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, decimation, phase);
    });
}

/*! \brief No filtered channel: copy (minus the offsets) with decimation. */
size_t copyInt16(uint32_t chs, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        if (!emitFrame(phase, decimation)) {
            continue;
        }
        const int16_t * xi = in+t*chs;
        int16_t * yo = out+outFrames*chs;
        if (offsets != nullptr) {
            for (uint32_t c = 0; c < chs; c++) {
                yo[c] = subtractWrap(xi[c], offsets[c]);
            }
        }
        else if (yo != xi) {
            std::memmove(yo, xi, chs*sizeof(int16_t));
        }
        outFrames++;
    }
    return outFrames;
}

size_t copyFloat(uint32_t chs, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        if (!emitFrame(phase, decimation)) {
            continue;
        }
        const float * xi = in+t*chs;
        float * yo = out+outFrames*chs;
        if (yo != xi) {
            std::memmove(yo, xi, chs*sizeof(float));
        }
        outFrames++;
    }
    return outFrames;
}

/*! \brief CPU and OS support for AVX2 and FMA (YMM registers saved by the OS). */
bool detectAvx2() {
#if defined(E384FILTERS_HAS_AVX2) && defined(_MSC_VER)
    int r[4];
    __cpuid(r, 0);
    if (r[0] < 7) {
        return false;
    }
    __cpuid(r, 1);
    const bool fma = (r[2] & (1 << 12)) != 0;
    const bool osxsave = (r[2] & (1 << 27)) != 0;
    const bool avx = (r[2] & (1 << 28)) != 0;
    if (!fma || !osxsave || !avx) {
        return false;
    }
    const unsigned long long xcr0 = _xgetbv(0);
    if ((xcr0 & 0x6) != 0x6) { /*! XMM and YMM state enabled by the OS */
        return false;
    }
    __cpuidex(r, 7, 0);
    return (r[1] & (1 << 5)) != 0;
#elif defined(E384FILTERS_HAS_AVX2) && (defined(__GNUC__) || defined(__clang__))
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#else
    return false;
#endif
}

std::atomic <bool> scalarForced(false);

bool useAvx2() {
    static const bool supported = detectAvx2();
    return supported && !scalarForced.load(std::memory_order_relaxed);
}

/*! \brief Minimal 32 byte aligned float buffer. */
class AlignedFloats {
public:
    AlignedFloats() = default;
    ~AlignedFloats() {
        release();
    }
    AlignedFloats(const AlignedFloats &) = delete;
    AlignedFloats & operator = (const AlignedFloats &) = delete;
    void assign(size_t n, float value) {
        if (n != count) {
            release();
            if (n > 0) {
                ptr = static_cast <float *> (::operator new(n*sizeof(float), std::align_val_t(kAlignment)));
            }
            count = n;
        }
        std::fill(ptr, ptr+count, value);
    }
    void fill(float value) {
        std::fill(ptr, ptr+count, value);
    }
    float * data() {
        return ptr;
    }

private:
    void release() {
        if (ptr != nullptr) {
            ::operator delete(ptr, std::align_val_t(kAlignment));
            ptr = nullptr;
        }
        count = 0;
    }
    float * ptr = nullptr;
    size_t count = 0;
};

/*! \brief SVF parameters of a second order section (see e384filters_internal.h). */
struct SvfSection {
    double A1 = 0.25;   /*! identity: g = 1, k = 2 */
    double A2 = 0.25;
    double A3 = 0.25;
    double m0 = 1.0;
    double m1 = 0.0;
    double m2 = 0.0;
};

/*! \brief Convert a biquad to the trapezoidal SVF with the same transfer function (computed in double).
 *  Denominator of the SVF, normalized: [(1+gk+g^2)+2(g^2-1)z^-1+(1-gk+g^2)z^-2]/(1+gk+g^2), hence
 *  g^2 = (1+a1+a2)/(1-a1+a2) and gk = 2(1-a2)/(1-a1+a2). The numerator is the mix of the high pass (1-z^-1)^2,
 *  band pass g(1-z^-2) and low pass g^2(1+z^-1)^2 outputs of the SVF.
 *  \return false if the section is not stable (poles on or outside the unit circle).
 */
bool toSvf(const Biquad &q, SvfSection &s) {
    const double p = 1.0+q.a1+q.a2;
    const double m = 1.0-q.a1+q.a2;
    if (!(p > 0.0 && m > 0.0 && q.a2 < 1.0)) {
        return false;
    }
    const double g = std::sqrt(p/m);
    const double k = 2.0*(1.0-q.a2)/(m*g);
    const double d0 = 1.0+g*k+g*g;
    const double cL = d0*(q.b0+q.b1+q.b2)/(4.0*g*g);
    const double cB = d0*(q.b0-q.b2)/(2.0*g);
    const double cH = d0*(q.b0-q.b1+q.b2)/4.0;
    s.A1 = 1.0/d0;
    s.A2 = g*s.A1;
    s.A3 = g*s.A2;
    s.m0 = cH;
    s.m1 = cB-k*cH;
    s.m2 = cL-cH;
    return std::isfinite(s.A1) && std::isfinite(s.A2) && std::isfinite(s.A3) && std::isfinite(s.m0) && std::isfinite(s.m1) && std::isfinite(s.m2);
}

/*! \brief Sections of a group, ready for the kernels. */
struct GroupSections {
    std::vector <SvfSection> svf;
    bool hasFirstOrder = false;
    Biquad firstOrder; /*! identity by default */
};

bool prepareGroup(const std::vector <Biquad> &sections, GroupSections &g) {
    for (const auto &q : sections) {
        if (!std::isfinite(q.b0) || !std::isfinite(q.b1) || !std::isfinite(q.b2) || !std::isfinite(q.a1) || !std::isfinite(q.a2)) {
            return false;
        }
        if (!g.hasFirstOrder && q.b2 == 0.0 && q.a2 == 0.0) {
            if (!(std::abs(q.a1) < 1.0)) {
                return false;
            }
            g.hasFirstOrder = true;
            g.firstOrder = q;
        }
        else {
            SvfSection s;
            if (!toSvf(q, s)) {
                return false;
            }
            g.svf.push_back(s);
        }
    }
    return true;
}

/*! \brief Write the coefficients of one lane of a coefficient set (identity sections where the group has none). */
void writeLane(float * set, uint32_t svfSections, bool hasFirstOrder, uint32_t lane, const GroupSections * g) {
    for (uint32_t k = 0; k < svfSections; k++) {
        const SvfSection s = (g != nullptr && k < g->svf.size()) ? g->svf[k] : SvfSection();
        float * c = set+(size_t)k*kSvfCoeffs*kLanes+lane;
        c[0] = (float)s.A1;
        c[kLanes] = (float)s.A2;
        c[2*kLanes] = (float)s.A3;
        c[3*kLanes] = (float)s.m0;
        c[4*kLanes] = (float)s.m1;
        c[5*kLanes] = (float)s.m2;
    }
    if (hasFirstOrder) {
        const Biquad q = (g != nullptr && g->hasFirstOrder) ? g->firstOrder : Biquad();
        float * c = set+(size_t)svfSections*kSvfCoeffs*kLanes+lane;
        c[0] = (float)q.b0;
        c[kLanes] = (float)q.b1;
        c[2*kLanes] = (float)q.a1;
    }
}

} // namespace detail

using namespace detail;

struct MultiChannelIir::Impl {
    uint32_t channels = 0;
    uint32_t paddedChannels = 0;
    uint32_t blocks = 0;
    uint32_t svfSections = 0;
    bool hasFirstOrder = false;
    bool anyFiltered = false;
    AlignedFloats coeffs;
    std::vector <int32_t> blockSet;
    AlignedFloats z1;
    AlignedFloats z2;
    std::vector <int16_t> zeroOffsets;
    uint32_t phase = 0;

    KernelView view() {
        KernelView v;
        v.channels = channels;
        v.paddedChannels = paddedChannels;
        v.blocks = blocks;
        v.svfSections = svfSections;
        v.hasFirstOrder = hasFirstOrder;
        v.coeffs = coeffs.data();
        v.blockSet = blockSet.data();
        v.z1 = z1.data();
        v.z2 = z2.data();
        v.zeroOffsets = zeroOffsets.data();
        return v;
    }
};

MultiChannelIir::MultiChannelIir() : impl(new Impl) {
}

MultiChannelIir::~MultiChannelIir() = default;

MultiChannelIir::MultiChannelIir(MultiChannelIir &&) noexcept = default;

MultiChannelIir & MultiChannelIir::operator = (MultiChannelIir &&) noexcept = default;

bool MultiChannelIir::configure(uint32_t channelsNum, const std::vector <ChannelGroup> &groups) {
    try {
        /*! Validation: ranges, overlaps, sections */
        std::vector <int32_t> owner(channelsNum, -1);
        std::vector <GroupSections> prepared(groups.size());
        std::vector <bool> filtered(groups.size(), false);
        uint32_t svfSections = 0;
        bool hasFirstOrder = false;
        bool anyFiltered = false;
        for (size_t g = 0; g < groups.size(); g++) {
            const ChannelGroup &group = groups[g];
            if ((uint64_t)group.firstChannel+group.channelsNum > channelsNum) {
                return false;
            }
            if (group.sections.size() > (size_t)kMaxSections) {
                return false;
            }
            if (!prepareGroup(group.sections, prepared[g])) {
                return false;
            }
            for (uint32_t c = group.firstChannel; c < group.firstChannel+group.channelsNum; c++) {
                if (owner[c] >= 0) {
                    return false;
                }
                owner[c] = (int32_t)g;
            }
            if (!group.sections.empty() && group.channelsNum > 0) {
                filtered[g] = true;
                anyFiltered = true;
                svfSections = std::max(svfSections, (uint32_t)prepared[g].svf.size());
                hasFirstOrder = hasFirstOrder || prepared[g].hasFirstOrder;
            }
        }

        auto next = std::make_unique <Impl> ();
        next->channels = channelsNum;
        next->paddedChannels = (channelsNum+kLanes-1)/kLanes*kLanes;
        next->blocks = next->paddedChannels/kLanes;
        next->svfSections = svfSections;
        next->hasFirstOrder = hasFirstOrder;
        next->anyFiltered = anyFiltered;
        next->phase = impl->phase;
        next->zeroOffsets.assign(next->paddedChannels, 0);

        /*! Coefficient sets: one per filtered group, plus one per block that spans more groups */
        const size_t floatsPerSet = setSize(svfSections, hasFirstOrder);
        std::vector <float> sets;
        auto newSet = [&]() -> size_t {
            sets.resize(sets.size()+floatsPerSet, 0.0f);
            return sets.size()/floatsPerSet-1;
        };
        std::vector <int32_t> groupSet(groups.size(), -1);
        for (size_t g = 0; g < groups.size(); g++) {
            if (filtered[g]) {
                const size_t setIdx = newSet();
                for (uint32_t l = 0; l < kLanes; l++) {
                    writeLane(sets.data()+setIdx*floatsPerSet, svfSections, hasFirstOrder, l, &prepared[g]);
                }
                groupSet[g] = (int32_t)setIdx;
            }
        }
        auto filteredGroupOf = [&](uint32_t c) -> int32_t {
            const int32_t g = owner[c];
            return (g >= 0 && filtered[g]) ? g : -1;
        };
        next->blockSet.assign(next->blocks, -1);
        for (uint32_t b = 0; b < next->blocks; b++) {
            const uint32_t c0 = b*kLanes;
            const uint32_t lanes = std::min(kLanes, channelsNum-c0);
            const int32_t g0 = filteredGroupOf(c0);
            bool uniform = true;
            for (uint32_t l = 1; l < lanes; l++) {
                if (filteredGroupOf(c0+l) != g0) {
                    uniform = false;
                }
            }
            if (uniform) {
                next->blockSet[b] = g0 >= 0 ? groupSet[g0] : -1;
            }
            else {
                const size_t setIdx = newSet();
                for (uint32_t l = 0; l < kLanes; l++) {
                    const int32_t g = (l < lanes) ? filteredGroupOf(c0+l) : -1;
                    writeLane(sets.data()+setIdx*floatsPerSet, svfSections, hasFirstOrder, l, g >= 0 ? &prepared[g] : nullptr);
                }
                next->blockSet[b] = (int32_t)setIdx;
            }
        }

        const size_t slots = (size_t)svfSections+(hasFirstOrder ? 1 : 0);
        next->coeffs.assign(std::max <size_t> (sets.size(), 1), 0.0f);
        std::copy(sets.begin(), sets.end(), next->coeffs.data());
        next->z1.assign(std::max <size_t> (slots*next->paddedChannels, 1), 0.0f);
        next->z2.assign(std::max <size_t> (slots*next->paddedChannels, 1), 0.0f);

        impl = std::move(next);
        return true;
    }
    catch (const std::bad_alloc &) {
        return false;
    }
}

void MultiChannelIir::reset() {
    impl->z1.fill(0.0f);
    impl->z2.fill(0.0f);
}

uint32_t MultiChannelIir::getChannelsNum() const {
    return impl->channels;
}

bool MultiChannelIir::isBypass() const {
    return !impl->anyFiltered;
}

uint32_t MultiChannelIir::getDecimationPhase() const {
    return impl->phase;
}

void MultiChannelIir::setDecimationPhase(uint32_t phase) {
    impl->phase = phase;
}

size_t MultiChannelIir::process(const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation) {
    Impl &d = *impl;
    if (decimation == 0) {
        decimation = 1;
    }
    if (frames == 0) {
        return 0;
    }
    if (!d.anyFiltered) {
        return copyInt16(d.channels, in, out, frames, offsets, decimation, d.phase);
    }
    const KernelView v = d.view();
    if (offsets == nullptr) {
        offsets = v.zeroOffsets;
    }
    if (d.channels == 1) {
        const int16_t offset = offsets[0];
        return dispatchSections(v, [&](auto k2, auto fo) {
            return processSingle <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, decimation, d.phase,
                [offset](int16_t x) { return (float)subtractWrap(x, offset); },
                [](float y) { return roundSaturate(y); });
        });
    }
#ifdef E384FILTERS_HAS_AVX2
    if (useAvx2()) {
        return processInt16Avx2(v, in, out, frames, offsets, decimation, d.phase);
    }
#endif
    return processInt16Scalar(v, in, out, frames, offsets, decimation, d.phase);
}

size_t MultiChannelIir::process(const float * in, float * out, size_t frames, uint32_t decimation) {
    Impl &d = *impl;
    if (decimation == 0) {
        decimation = 1;
    }
    if (frames == 0) {
        return 0;
    }
    if (!d.anyFiltered) {
        return copyFloat(d.channels, in, out, frames, decimation, d.phase);
    }
    const KernelView v = d.view();
    if (d.channels == 1) {
        return dispatchSections(v, [&](auto k2, auto fo) {
            return processSingle <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, decimation, d.phase,
                [](float x) { return x; },
                [](float y) { return y; });
        });
    }
#ifdef E384FILTERS_HAS_AVX2
    if (useAvx2()) {
        return processFloatAvx2(v, in, out, frames, decimation, d.phase);
    }
#endif
    return processFloatScalar(v, in, out, frames, decimation, d.phase);
}

bool MultiChannelIir::isAvx2Supported() {
    static const bool supported = detectAvx2();
    return supported;
}

void MultiChannelIir::forceScalar(bool flag) {
    scalarForced.store(flag, std::memory_order_relaxed);
}

bool MultiChannelIir::isScalarForced() {
    return scalarForced.load(std::memory_order_relaxed);
}

const char * MultiChannelIir::getKernelName() {
    return useAvx2() ? "avx2" : "scalar";
}

} // namespace e384filters
