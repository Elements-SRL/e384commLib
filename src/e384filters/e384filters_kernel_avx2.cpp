/*! \file e384filters_kernel_avx2.cpp
 *  \brief AVX2+FMA kernels of MultiChannelIir.
 *  \note This is the only file compiled with /arch:AVX2 (-mavx2 -mfma): its functions are called only after the run
 *  time check of the CPU and OS support (MultiChannelIir::isAvx2Supported), so that the rest of the library runs on
 *  any x64 CPU. Do not include headers with inline functions that could be shared with other translation units
 *  (e.g. by the linker picking this AVX2 copy): only intrinsics and the plain data of e384filters_internal.h.
 *
 *  Vectorization is across channels: 8 channels (one block) per instruction, transposed direct form II in float.
 *  - >= 8 channels: for each frame and for each block, int16 -> float, offsets, all the sections (state in memory,
 *    structure of arrays), float -> int16 with saturation. The last partial block goes through small local buffers,
 *    so that nothing is read or written outside the caller buffers.
 *  - 2..7 channels: a single vector per frame, state in registers.
 */

#include "e384filters_internal.h"

#include <cstring>
#include <immintrin.h>

namespace e384filters {
namespace detail {

namespace {

inline __m256 int16ToFloat(__m128i x) {
    return _mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(x));
}

/*! \brief Saturate to [-32768, 32767], round to nearest (ties to even) and pack to 8 int16. */
inline __m128i floatToInt16(__m256 y) {
    y = _mm256_min_ps(_mm256_max_ps(y, _mm256_set1_ps(-32768.0f)), _mm256_set1_ps(32767.0f));
    const __m256i i = _mm256_cvtps_epi32(y);
    return _mm_packs_epi32(_mm256_castsi256_si128(i), _mm256_extracti128_si256(i, 1));
}

/*! \brief Mask of the first n lanes (n <= 8). */
inline __m256i laneMask(uint32_t n) {
    return _mm256_cmpgt_epi32(_mm256_set1_epi32((int)n), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
}

/*! \brief Store the first n (1..7) int16 of v, without writing beyond dst+n. */
inline void storeInt16Partial(int16_t * dst, __m128i v, uint32_t n) {
    switch (n) {
    case 1:
        dst[0] = (int16_t)_mm_extract_epi16(v, 0);
        break;
    case 2:
        _mm_storeu_si32(dst, v);
        break;
    case 3:
        _mm_storeu_si32(dst, v);
        dst[2] = (int16_t)_mm_extract_epi16(v, 2);
        break;
    case 4:
        _mm_storel_epi64((__m128i *)dst, v);
        break;
    case 5:
        _mm_storel_epi64((__m128i *)dst, v);
        dst[4] = (int16_t)_mm_extract_epi16(v, 4);
        break;
    case 6:
        _mm_storel_epi64((__m128i *)dst, v);
        _mm_storeu_si32(dst+4, _mm_srli_si128(v, 8));
        break;
    case 7:
        _mm_storel_epi64((__m128i *)dst, v);
        _mm_storeu_si32(dst+4, _mm_srli_si128(v, 8));
        dst[6] = (int16_t)_mm_extract_epi16(v, 6);
        break;
    default:
        _mm_storeu_si128((__m128i *)dst, v);
        break;
    }
}

/*! \brief One SVF section (see e384filters_internal.h); c: its coefficients (A1, A2, A3, m0, m1, m2). */
inline __m256 svfSection(__m256 x, const float * c, __m256 &ic1, __m256 &ic2) {
    const __m256 two = _mm256_set1_ps(2.0f);
    const __m256 v3 = _mm256_sub_ps(x, ic2);
    const __m256 v1 = _mm256_fmadd_ps(_mm256_load_ps(c), ic1, _mm256_mul_ps(_mm256_load_ps(c+kLanes), v3));
    const __m256 v2 = _mm256_fmadd_ps(_mm256_load_ps(c+2*kLanes), v3, _mm256_fmadd_ps(_mm256_load_ps(c+kLanes), ic1, ic2));
    ic1 = _mm256_fmsub_ps(two, v1, ic1);
    ic2 = _mm256_fmsub_ps(two, v2, ic2);
    return _mm256_fmadd_ps(_mm256_load_ps(c+5*kLanes), v2, _mm256_fmadd_ps(_mm256_load_ps(c+4*kLanes), v1, _mm256_mul_ps(_mm256_load_ps(c+3*kLanes), x)));
}

/*! \brief First order section, transposed direct form II; c: its coefficients (b0, b1, a1). */
inline __m256 firstOrderSection(__m256 x, const float * c, __m256 &s) {
    const __m256 y = _mm256_fmadd_ps(_mm256_load_ps(c), x, s);
    s = _mm256_fnmadd_ps(_mm256_load_ps(c+2*kLanes), y, _mm256_mul_ps(_mm256_load_ps(c+kLanes), x));
    return y;
}

/*! \brief All the sections of a block, state in memory. cs: coefficient set of the block; z1, z2: state of the first
 *  channel of the block for section 0; stride: distance between the states of consecutive sections. */
template <int K2, bool FO>
inline __m256 runSections(__m256 x, const float * cs, float * z1, float * z2, size_t stride) {
    for (int k = 0; k < K2; k++) {
        float * p1 = z1+k*stride;
        float * p2 = z2+k*stride;
        __m256 ic1 = _mm256_load_ps(p1);
        __m256 ic2 = _mm256_load_ps(p2);
        x = svfSection(x, cs+(size_t)k*kSvfCoeffs*kLanes, ic1, ic2);
        _mm256_store_ps(p1, ic1);
        _mm256_store_ps(p2, ic2);
    }
    if constexpr (FO) {
        float * p1 = z1+K2*stride;
        __m256 s = _mm256_load_ps(p1);
        x = firstOrderSection(x, cs+(size_t)K2*kSvfCoeffs*kLanes, s);
        _mm256_store_ps(p1, s);
    }
    return x;
}

/*! \brief State of one block kept in registers (few channels); the coefficients are read from L1. */
template <int K2, bool FO>
struct RegisterBlock {
    static constexpr int N = K2 > 0 ? K2 : 1;
    const float * cs;
    __m256 ic1[N], ic2[N], s;

    RegisterBlock(const KernelView &v) : cs(v.coeffs+(size_t)v.blockSet[0]*setSize(K2, FO)) {
        for (int k = 0; k < K2; k++) {
            ic1[k] = _mm256_load_ps(v.z1+(size_t)k*v.paddedChannels);
            ic2[k] = _mm256_load_ps(v.z2+(size_t)k*v.paddedChannels);
        }
        s = FO ? _mm256_load_ps(v.z1+(size_t)K2*v.paddedChannels) : _mm256_setzero_ps();
    }

    void save(const KernelView &v) const {
        for (int k = 0; k < K2; k++) {
            _mm256_store_ps(v.z1+(size_t)k*v.paddedChannels, ic1[k]);
            _mm256_store_ps(v.z2+(size_t)k*v.paddedChannels, ic2[k]);
        }
        if constexpr (FO) {
            _mm256_store_ps(v.z1+(size_t)K2*v.paddedChannels, s);
        }
    }

    inline __m256 run(__m256 x) {
        for (int k = 0; k < K2; k++) {
            x = svfSection(x, cs+(size_t)k*kSvfCoeffs*kLanes, ic1[k], ic2[k]);
        }
        if constexpr (FO) {
            x = firstOrderSection(x, cs+(size_t)K2*kSvfCoeffs*kLanes, s);
        }
        return x;
    }
};

/*! int16, >= 8 channels */
template <int K2, bool FO>
size_t blocksInt16(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    const uint32_t fullBlocks = chs/kLanes;
    const uint32_t tail = chs%kLanes;
    const size_t stride = v.paddedChannels;

    alignas(16) int16_t tailOffsets[kLanes] = {0};
    alignas(16) int16_t tailIn[kLanes] = {0};
    alignas(16) int16_t tailOut[kLanes];
    for (uint32_t l = 0; l < tail; l++) {
        tailOffsets[l] = offsets[fullBlocks*kLanes+l];
    }
    const __m128i tailOffsetsV = _mm_load_si128((const __m128i *)tailOffsets);
    const int32_t tailSet = tail ? v.blockSet[fullBlocks] : -1;

    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        const bool emit = emitFrame(phase, decimation);
        const int16_t * xi = in+t*chs;
        int16_t * yo = out+outFrames*chs;
        for (uint32_t b = 0; b < fullBlocks; b++) {
            const uint32_t c0 = b*kLanes;
            const __m128i xs = _mm_sub_epi16(_mm_loadu_si128((const __m128i *)(xi+c0)), _mm_loadu_si128((const __m128i *)(offsets+c0)));
            const int32_t set = v.blockSet[b];
            if (set < 0) {
                if (emit) {
                    _mm_storeu_si128((__m128i *)(yo+c0), xs);
                }
                continue;
            }
            const __m256 y = runSections <K2, FO> (int16ToFloat(xs), v.coeffs+(size_t)set*setSize(K2, FO), v.z1+c0, v.z2+c0, stride);
            if (emit) {
                _mm_storeu_si128((__m128i *)(yo+c0), floatToInt16(y));
            }
        }
        if (tail) {
            const uint32_t c0 = fullBlocks*kLanes;
            for (uint32_t l = 0; l < tail; l++) {
                tailIn[l] = xi[c0+l];
            }
            const __m128i xs = _mm_sub_epi16(_mm_load_si128((const __m128i *)tailIn), tailOffsetsV);
            if (tailSet < 0) {
                _mm_store_si128((__m128i *)tailOut, xs);
            }
            else {
                const __m256 y = runSections <K2, FO> (int16ToFloat(xs), v.coeffs+(size_t)tailSet*setSize(K2, FO), v.z1+c0, v.z2+c0, stride);
                _mm_store_si128((__m128i *)tailOut, floatToInt16(y));
            }
            if (emit) {
                for (uint32_t l = 0; l < tail; l++) {
                    yo[c0+l] = tailOut[l];
                }
            }
        }
        if (emit) {
            outFrames++;
        }
    }
    return outFrames;
}

/*! int16, 2..7 channels: one vector per frame, state in registers */
template <int K2, bool FO>
size_t fewInt16(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    RegisterBlock <K2, FO> r(v);

    alignas(16) int16_t paddedOffsets[kLanes] = {0};
    alignas(16) int16_t lastIn[kLanes] = {0};
    for (uint32_t l = 0; l < chs; l++) {
        paddedOffsets[l] = offsets[l];
    }
    const __m128i offsetsV = _mm_load_si128((const __m128i *)paddedOffsets);
    const size_t total = frames*chs;

    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        const size_t base = t*chs;
        __m128i xs;
        if (base+kLanes <= total) {
            /*! The extra lanes read the next frame: inside the buffer, ignored */
            xs = _mm_loadu_si128((const __m128i *)(in+base));
        }
        else {
            for (uint32_t l = 0; l < chs; l++) {
                lastIn[l] = in[base+l];
            }
            xs = _mm_load_si128((const __m128i *)lastIn);
        }
        const __m256 y = r.run(int16ToFloat(_mm_sub_epi16(xs, offsetsV)));
        if (emitFrame(phase, decimation)) {
            storeInt16Partial(out+outFrames*chs, floatToInt16(y), chs);
            outFrames++;
        }
    }
    r.save(v);
    return outFrames;
}

/*! float, >= 8 channels */
template <int K2, bool FO>
size_t blocksFloat(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    const uint32_t fullBlocks = chs/kLanes;
    const uint32_t tail = chs%kLanes;
    const size_t stride = v.paddedChannels;
    const __m256i tailMask = laneMask(tail);
    const int32_t tailSet = tail ? v.blockSet[fullBlocks] : -1;

    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        const bool emit = emitFrame(phase, decimation);
        const float * xi = in+t*chs;
        float * yo = out+outFrames*chs;
        for (uint32_t b = 0; b < fullBlocks; b++) {
            const uint32_t c0 = b*kLanes;
            const __m256 x = _mm256_loadu_ps(xi+c0);
            const int32_t set = v.blockSet[b];
            if (set < 0) {
                if (emit) {
                    _mm256_storeu_ps(yo+c0, x);
                }
                continue;
            }
            const __m256 y = runSections <K2, FO> (x, v.coeffs+(size_t)set*setSize(K2, FO), v.z1+c0, v.z2+c0, stride);
            if (emit) {
                _mm256_storeu_ps(yo+c0, y);
            }
        }
        if (tail) {
            const uint32_t c0 = fullBlocks*kLanes;
            __m256 y = _mm256_maskload_ps(xi+c0, tailMask);
            if (tailSet >= 0) {
                y = runSections <K2, FO> (y, v.coeffs+(size_t)tailSet*setSize(K2, FO), v.z1+c0, v.z2+c0, stride);
            }
            if (emit) {
                _mm256_maskstore_ps(yo+c0, tailMask, y);
            }
        }
        if (emit) {
            outFrames++;
        }
    }
    return outFrames;
}

/*! float, 2..7 channels */
template <int K2, bool FO>
size_t fewFloat(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    const uint32_t chs = v.channels;
    RegisterBlock <K2, FO> r(v);
    const __m256i mask = laneMask(chs);
    size_t outFrames = 0;
    for (size_t t = 0; t < frames; t++) {
        const __m256 y = r.run(_mm256_maskload_ps(in+t*chs, mask));
        if (emitFrame(phase, decimation)) {
            _mm256_maskstore_ps(out+outFrames*chs, mask, y);
            outFrames++;
        }
    }
    r.save(v);
    return outFrames;
}

} // namespace

size_t processInt16Avx2(const KernelView &v, const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets, uint32_t decimation, uint32_t &phase) {
    if (v.channels < kLanes) {
        return dispatchSections(v, [&](auto k2, auto fo) {
            return fewInt16 <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, offsets, decimation, phase);
        });
    }
    return dispatchSections(v, [&](auto k2, auto fo) {
        return blocksInt16 <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, offsets, decimation, phase);
    });
}

size_t processFloatAvx2(const KernelView &v, const float * in, float * out, size_t frames, uint32_t decimation, uint32_t &phase) {
    if (v.channels < kLanes) {
        return dispatchSections(v, [&](auto k2, auto fo) {
            return fewFloat <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, decimation, phase);
        });
    }
    return dispatchSections(v, [&](auto k2, auto fo) {
        return blocksFloat <decltype(k2)::value, decltype(fo)::value> (v, in, out, frames, decimation, phase);
    });
}

} // namespace detail
} // namespace e384filters
