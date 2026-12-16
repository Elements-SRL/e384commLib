#ifndef E384FILTERS_H
#define E384FILTERS_H

/*! \file e384filters.h
 *  \brief Digital filters shared by e384commlib and by the applications that use it.
 *
 *  The coefficients are designed with Iir1 (https://github.com/berndporr/iir1, MIT license) and the samples are
 *  processed by a multichannel kernel (float, transposed direct form II, vectorized across channels with AVX2+FMA
 *  when the CPU supports it, with a scalar fallback otherwise).
 *
 *  This header does not depend on the other e384commlib headers nor on the Iir1 headers: link the CMake target
 *  e384commlib::e384filters to use it.
 *
 *  Typical use:
 *  \code
 *  e384filters::FilterDesign design;
 *  design.response = e384filters::FilterResponse::LowPass;
 *  design.order = 4;
 *  design.sampleRateHz = 20000.0;
 *  design.cutoffHz = 1000.0;
 *  std::vector <e384filters::Biquad> sections;
 *  if (e384filters::designSos(design, sections)) {
 *      e384filters::MultiChannelIir filter;
 *      filter.configure(channelsNum, {{0, channelsNum, sections}});
 *      size_t framesOut = filter.process(in, out, frames);
 *  }
 *  \endcode
 */

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace e384filters {

/*! \brief Maximum filter order. */
constexpr int kMaxOrder = 8;

/*! \brief Maximum number of second order sections of a filter (a filter of order N has (N+1)/2 sections). */
constexpr int kMaxSections = (kMaxOrder+1)/2;

/*! \brief Number of second order sections of a filter of the given order. */
constexpr int sectionsNum(int order) {
    return (order+1)/2;
}

/*! \brief Filter family. Only Butterworth is available: the enum allows adding further families in the future
 *  without breaking the API. */
enum class FilterFamily {
    Butterworth /*!< Maximally flat pass band. */
};

/*! \brief Filter response. */
enum class FilterResponse {
    LowPass,    /*!< Low pass. */
    HighPass    /*!< High pass. */
};

/*! \brief Filter specification. */
struct FilterDesign {
    FilterFamily family = FilterFamily::Butterworth;    /*!< Filter family. */
    FilterResponse response = FilterResponse::LowPass;  /*!< Filter response. */
    int order = 1;                                      /*!< Filter order, 1 to kMaxOrder. */
    double sampleRateHz = 0.0;                          /*!< Sampling rate [Hz], > 0. */
    double cutoffHz = 0.0;                              /*!< Cut off frequency (-3 dB) [Hz], 0 < cutoffHz < sampleRateHz/2. */
};

/*! \brief Second order section, with a0 normalized to 1:
 *  H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2).
 *  First order sections have b2 = a2 = 0. The default value is the identity section.
 */
struct Biquad {
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;
};

/*! \brief Check a filter specification.
 *
 * \param design [in] Filter specification.
 * \return true if designSos would accept it.
 */
bool isValidDesign(const FilterDesign &design) noexcept;

/*! \brief Design a filter as a cascade of second order sections.
 *  \note The coefficients are computed by Iir1 (bilinear transform with frequency pre-warping) and normalized by a0.
 *  The overall gain is included in the sections. Iir1 exceptions are caught: this function never throws.
 *
 * \param design [in] Filter specification.
 * \param sections [out] Sections of the filter, sectionsNum(design.order) elements; empty on failure.
 * \param errorMessage [out] Optional: reason of the failure.
 * \return true on success, false if the specification is not valid.
 */
bool designSos(const FilterDesign &design, std::vector <Biquad> &sections, std::string * errorMessage = nullptr) noexcept;

/*! \brief A range of contiguous channels that share the same filter. */
struct ChannelGroup {
    uint32_t firstChannel = 0;      /*!< Index of the first channel of the group. */
    uint32_t channelsNum = 0;       /*!< Number of channels of the group. */
    std::vector <Biquad> sections;  /*!< Sections of the filter, at most kMaxSections; empty: bypass (the samples are copied unchanged). */
};

/*! \brief Multichannel IIR filter for interleaved data (one frame = one sample per channel).
 *
 *  Each channel belongs to at most one ChannelGroup; channels that do not belong to a group, and groups without
 *  sections, are bypassed: their samples are copied (minus the optional offset) without rounding errors, and
 *  blocks of bypassed channels do not pay the cost of the filter.
 *
 *  The samples are processed in float with the transposed direct form II. The int16 variant rounds to the nearest
 *  integer (ties to even) and saturates to [-32768, 32767].
 *
 *  The kernel is selected at run time: AVX2+FMA if the CPU and the OS support it (8 channels per instruction),
 *  otherwise a portable scalar implementation that gives the same results within 1 LSB.
 *
 *  \note Thread safety: an object is not thread safe. configure(), reset(), setDecimationPhase() and process() must
 *  not be called concurrently on the same object: the caller is responsible for the synchronization.
 *  process() does not allocate memory.
 */
class MultiChannelIir {
public:
    MultiChannelIir();
    ~MultiChannelIir();
    MultiChannelIir(MultiChannelIir &&) noexcept;
    MultiChannelIir & operator = (MultiChannelIir &&) noexcept;
    MultiChannelIir(const MultiChannelIir &) = delete;
    MultiChannelIir & operator = (const MultiChannelIir &) = delete;

    /*! \brief Configure channels and filters.
     *  \note The filter state is reset to zero; the decimation phase is kept.
     *
     * \param channelsNum [in] Number of channels of a frame.
     * \param groups [in] Channel groups: they must not overlap and must lie within [0, channelsNum).
     * \return true on success; false if the arguments are not valid, in which case the previous configuration is kept.
     */
    bool configure(uint32_t channelsNum, const std::vector <ChannelGroup> &groups);

    /*! \brief Reset the filter state to zero. The decimation phase is kept. */
    void reset();

    /*! \brief Get the number of channels per frame. */
    uint32_t getChannelsNum() const;

    /*! \brief true if no channel is filtered (all the channels are bypassed). */
    bool isBypass() const;

    /*! \brief Get the decimation phase: number of frames processed since the last emitted frame. */
    uint32_t getDecimationPhase() const;

    /*! \brief Set the decimation phase. */
    void setDecimationPhase(uint32_t phase);

    /*! \brief Filter int16 interleaved frames.
     *  \note With decimation > 1 all the frames update the filter state, but a frame is written only when
     *  ++phase >= decimation (then phase is reset to 0): the first frame written is the decimation-th one, and the
     *  phase is kept between calls. With decimation == 1 every frame is written and the phase is not changed.
     *  \note in and out may be the same buffer.
     *
     * \param in [in] Input frames, frames*getChannelsNum() samples.
     * \param out [out] Output frames: room for at least (frames/decimation+1)*getChannelsNum() samples is enough.
     * \param frames [in] Number of input frames.
     * \param offsets [in] Optional, getChannelsNum() values: offsets[ch] is subtracted from each sample of channel ch
     *                     before the filter, with int16 wrap-around arithmetic. nullptr: no offset.
     * \param decimation [in] Decimation ratio, >= 1 (0 is treated as 1).
     * \return Number of frames written to out.
     */
    size_t process(const int16_t * in, int16_t * out, size_t frames, const int16_t * offsets = nullptr, uint32_t decimation = 1);

    /*! \brief Filter float interleaved frames (no rounding, no saturation).
     *  \note Same decimation semantics as the int16 variant. in and out may be the same buffer.
     *
     * \param in [in] Input frames, frames*getChannelsNum() samples.
     * \param out [out] Output frames.
     * \param frames [in] Number of input frames.
     * \param decimation [in] Decimation ratio, >= 1 (0 is treated as 1).
     * \return Number of frames written to out.
     */
    size_t process(const float * in, float * out, size_t frames, uint32_t decimation = 1);

    /*! \brief true if the CPU and the OS support AVX2 and FMA. */
    static bool isAvx2Supported();

    /*! \brief Force the scalar kernel even if AVX2 is available (for tests and benchmarks). Affects all the objects. */
    static void forceScalar(bool flag);

    /*! \brief true if the scalar kernel is forced. */
    static bool isScalarForced();

    /*! \brief Name of the kernel used by the next call to process(): "avx2" or "scalar". */
    static const char * getKernelName();

private:
    struct Impl;
    std::unique_ptr <Impl> impl;
};

} // namespace e384filters

#endif // E384FILTERS_H
