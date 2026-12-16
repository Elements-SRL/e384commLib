#ifndef E384FILTERS_INTERNAL_H
#define E384FILTERS_INTERNAL_H

/*! \file e384filters_internal.h
 *  \brief Internal data shared by the kernels of e384filters (not installed).
 *
 *  Numerical structure: the coefficients designed by Iir1 (biquads) are converted in double to
 *  - a trapezoidal state variable filter (SVF, A. Simper / V. Zavalishin) for each second order section. Unlike the
 *    direct forms, the SVF keeps its accuracy in float when the poles are close to z = 1 (cut off frequency much
 *    lower than the sampling rate): with float direct form II the 4th order anti-alias filter at fs/4000 was off by
 *    more than 1000 LSB, with the float SVF it stays within 2 LSB of Iir1 in double;
 *  - a transposed direct form II for at most one first order section (accurate in float, and cheaper).
 *
 *  SVF of a section, with v3 = x-ic2:
 *    v1 = A1*ic1+A2*v3;  v2 = ic2+A2*ic1+A3*v3;  ic1 = 2*v1-ic1;  ic2 = 2*v2-ic2;  y = m0*x+m1*v1+m2*v2
 *  First order section (TDF-II):
 *    y = b0*x+s;  s = b1*x-a1*y
 *
 *  Layout:
 *  - Channels are processed in blocks of kLanes (8) channels; paddedChannels is a multiple of kLanes.
 *  - A coefficient set holds the coefficients of the kLanes channels of a block: first the svfSections SVF sections
 *    (kSvfCoeffs coefficients each: A1, A2, A3, m0, m1, m2), then, if hasFirstOrder, the first order section
 *    (kFoCoeffs coefficients: b0, b1, a1); each coefficient is a vector of kLanes floats. All the blocks of a channel
 *    group share the same set (all the lanes equal); a block that spans more groups has its own set. Sections and
 *    lanes that are not filtered hold identity sections (output = input exactly).
 *  - blockSet[block] is the index of the coefficient set of the block, or -1 if all its channels are bypassed.
 *  - The state is a structure of arrays, one slot per section (SVF sections first, then the first order section):
 *    z1[slot*paddedChannels+channel] (ic1, or s for the first order section), z2[...] (ic2).
 */

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace e384filters {
namespace detail {

constexpr uint32_t kLanes = 8;
constexpr uint32_t kSvfCoeffs = 6;
constexpr uint32_t kFoCoeffs = 3;
constexpr uint32_t kAlignment = 32;

/*! \brief Floats in a coefficient set. */
constexpr size_t setSize(uint32_t svfSections, bool hasFirstOrder) {
    return ((size_t)svfSections*kSvfCoeffs+(hasFirstOrder ? kFoCoeffs : 0))*kLanes;
}

/*! \brief Read only view of a configuration and of its state, passed to the kernels. */
struct KernelView {
    uint32_t channels;          /*!< Channels per frame. */
    uint32_t paddedChannels;    /*!< channels rounded up to a multiple of kLanes. */
    uint32_t blocks;            /*!< paddedChannels/kLanes. */
    uint32_t svfSections;       /*!< SVF (second order) sections per channel, 0..4. */
    bool hasFirstOrder;         /*!< One first order section after the SVF sections. */
    const float * coeffs;       /*!< Coefficient sets, setSize() floats each, 32 byte aligned. */
    const int32_t * blockSet;   /*!< Coefficient set of each block, -1 = bypass. */
    float * z1;                 /*!< State, (svfSections+hasFirstOrder)*paddedChannels floats, 32 byte aligned. */
    float * z2;                 /*!< State, same size as z1. */
    const int16_t * zeroOffsets;/*!< paddedChannels zeros, used when no offsets are given. */
};

/*! \brief Call f(std::integral_constant <int, K2> (), std::bool_constant <FO> ()) with the compile time values that
 *  match the configuration (K2 = SVF sections, FO = first order section), so that the kernels are specialized. */
template <class F>
decltype(auto) dispatchSections(const KernelView &v, F &&f) {
    if (v.hasFirstOrder) {
        switch (v.svfSections) {
        case 0:
            return f(std::integral_constant <int, 0> (), std::true_type());
        case 1:
            return f(std::integral_constant <int, 1> (), std::true_type());
        case 2:
            return f(std::integral_constant <int, 2> (), std::true_type());
        case 3:
            return f(std::integral_constant <int, 3> (), std::true_type());
        default:
            return f(std::integral_constant <int, 4> (), std::true_type());
        }
    }
    switch (v.svfSections) {
    case 1:
        return f(std::integral_constant <int, 1> (), std::false_type());
    case 2:
        return f(std::integral_constant <int, 2> (), std::false_type());
    case 3:
        return f(std::integral_constant <int, 3> (), std::false_type());
    default:
        return f(std::integral_constant <int, 4> (), std::false_type());
    }
}

/*! \brief Decimation: true if the current frame must be written.
 *  \note static: each translation unit gets its own copy, so that the linker never shares the copy compiled with
 *  /arch:AVX2 with the baseline code (the same holds for dispatchSections, instantiated with lambdas local to each
 *  translation unit). */
static inline bool emitFrame(uint32_t &phase, uint32_t decimation) {
    if (decimation <= 1) {
        return true;
    }
    if (++phase >= decimation) {
        phase = 0;
        return true;
    }
    return false;
}

/*! Scalar kernels (baseline x64), e384filters_multichannel.cpp */
size_t processInt16Scalar(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase);
size_t processFloatScalar(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase);

#ifdef E384FILTERS_HAS_AVX2
/*! AVX2+FMA kernels, e384filters_kernel_avx2.cpp (compiled with /arch:AVX2, called only if the CPU supports it) */
size_t processInt16Avx2(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase);
size_t processFloatAvx2(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase);
#endif

} // namespace detail
} // namespace e384filters

#endif // E384FILTERS_INTERNAL_H
