/*! \file e384filters_design.cpp
 *  \brief Filter design: wrapper of Iir1. This is the only file of e384filters that includes the Iir1 headers.
 */

#include "e384filters/e384filters.h"

#include <cmath>
#include <exception>

#include <Iir.h>

namespace e384filters {

namespace {

bool fail(std::string * errorMessage, const char * message) {
    if (errorMessage != nullptr) {
        *errorMessage = message;
    }
    return false;
}

const char * validationError(const FilterDesign &design) {
    if (design.family != FilterFamily::Butterworth) {
        return "Unsupported filter family";
    }
    if (design.response != FilterResponse::LowPass && design.response != FilterResponse::HighPass) {
        return "Unsupported filter response";
    }
    if (design.order < 1 || design.order > kMaxOrder) {
        return "Filter order out of range";
    }
    if (!std::isfinite(design.sampleRateHz) || design.sampleRateHz <= 0.0) {
        return "Sampling rate must be positive";
    }
    if (!std::isfinite(design.cutoffHz) || design.cutoffHz <= 0.0 || design.cutoffHz >= 0.5*design.sampleRateHz) {
        return "Cut off frequency must be between 0 and half the sampling rate";
    }
    return nullptr;
}

/*! \brief Copy the sections of an Iir1 cascade, normalized by a0 (the gain is already included in the sections). */
template <class Filter>
bool extractSections(Filter &filter, std::vector <Biquad> &sections) {
    const int stagesNum = filter.getNumStages();
    sections.reserve(stagesNum);
    for (int k = 0; k < stagesNum; k++) {
        const Iir::Biquad &stage = filter[k];
        const double a0 = stage.getA0();
        if (!std::isfinite(a0) || a0 == 0.0) {
            return false;
        }
        Biquad s;
        s.b0 = stage.getB0()/a0;
        s.b1 = stage.getB1()/a0;
        s.b2 = stage.getB2()/a0;
        s.a1 = stage.getA1()/a0;
        s.a2 = stage.getA2()/a0;
        if (!std::isfinite(s.b0) || !std::isfinite(s.b1) || !std::isfinite(s.b2) || !std::isfinite(s.a1) || !std::isfinite(s.a2)) {
            return false;
        }
        sections.push_back(s);
    }
    return true;
}

} // namespace

bool isValidDesign(const FilterDesign &design) noexcept {
    return validationError(design) == nullptr;
}

bool designSos(const FilterDesign &design, std::vector <Biquad> &sections, std::string * errorMessage) noexcept {
    sections.clear();
    const char * error = validationError(design);
    if (error != nullptr) {
        return fail(errorMessage, error);
    }

    try {
        bool ok = false;
        switch (design.response) {
        case FilterResponse::LowPass: {
            Iir::Butterworth::LowPass <kMaxOrder> filter;
            filter.setup(design.order, design.sampleRateHz, design.cutoffHz);
            ok = extractSections(filter, sections);
            break;
        }
        case FilterResponse::HighPass: {
            Iir::Butterworth::HighPass <kMaxOrder> filter;
            filter.setup(design.order, design.sampleRateHz, design.cutoffHz);
            ok = extractSections(filter, sections);
            break;
        }
        }
        if (!ok || (int)sections.size() != sectionsNum(design.order)) {
            sections.clear();
            return fail(errorMessage, "Iir1 returned invalid coefficients");
        }
    }
    catch (const std::exception &e) {
        sections.clear();
        if (errorMessage != nullptr) {
            *errorMessage = e.what();
        }
        return false;
    }
    catch (...) {
        sections.clear();
        return fail(errorMessage, "Unknown error in Iir1");
    }
    return true;
}

} // namespace e384filters
