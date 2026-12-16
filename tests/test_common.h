#ifndef E384COMMLIB_TEST_COMMON_H
#define E384COMMLIB_TEST_COMMON_H

/*! \file test_common.h
 *  \brief Minimal helpers shared by the e384commlib test executables (no test framework).
 *  Each test executable returns 0 when all the checks pass, 1 otherwise (CTest convention).
 */

#include <cstdint>
#include <cstdio>
#include <string>

namespace e384test {

inline int & failures() {
    static int count = 0;
    return count;
}

/*! \brief Record a check: prints a line on failure and counts it. */
inline bool check(bool condition, const std::string &what) {
    if (!condition) {
        failures()++;
        std::printf("FAIL: %s\n", what.c_str());
    }
    return condition;
}

/*! \brief Print the summary and return the process exit code. */
inline int summary(const char * testName) {
    if (failures() == 0) {
        std::printf("%s: all checks passed\n", testName);
        return 0;
    }
    std::printf("%s: %d check(s) failed\n", testName, failures());
    return 1;
}

/*! \brief Deterministic 32-bit pseudo random generator (xorshift), identical on every platform/compiler. */
class Rng {
public:
    explicit Rng(uint32_t seed) : state(seed ? seed : 0x12345678u) {}
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    /*! \brief Uniform integer in [lo, hi]. */
    int32_t range(int32_t lo, int32_t hi) {
        return lo + (int32_t)(next() % (uint32_t)(hi - lo + 1));
    }

private:
    uint32_t state;
};

} // namespace e384test

#endif // E384COMMLIB_TEST_COMMON_H
