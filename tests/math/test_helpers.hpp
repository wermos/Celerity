#pragma once

#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "color.hpp"
#include "vec3.hpp"

namespace celerity_test {

// Relative + absolute tolerance comparison for floats.
inline ::testing::AssertionResult nearlyEqual(float actual, float expected,
                                              float relTol = 1e-5f,
                                              float absTol = 1e-6f) {
    if (std::isnan(expected)) {
        return std::isnan(actual) ? ::testing::AssertionSuccess()
                                  : ::testing::AssertionFailure()
                                        << actual << " is not NaN";
    }
    if (std::isinf(expected)) {
        return actual == expected ? ::testing::AssertionSuccess()
                                  : ::testing::AssertionFailure()
                                        << actual << " != " << expected;
    }
    const float diff = std::fabs(actual - expected);
    const float tol = std::max(absTol, relTol * std::fabs(expected));
    if (diff <= tol) {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << actual << " differs from " << expected << " by " << diff
           << " (tolerance " << tol << ")";
}

inline ::testing::AssertionResult vecNear(const vec3& actual,
                                          const vec3& expected,
                                          float relTol = 1e-5f,
                                          float absTol = 1e-6f) {
    for (int i = 0; i < 3; ++i) {
        auto r = nearlyEqual(actual[i], expected[i], relTol, absTol);
        if (!r) {
            return ::testing::AssertionFailure()
                   << "component " << i << " of (" << actual
                   << ") vs expected (" << expected << "): " << r.message();
        }
    }
    return ::testing::AssertionSuccess();
}

// Exact (bitwise-value) equality, treating NaN == NaN.
inline ::testing::AssertionResult vecExact(const vec3& actual,
                                           const vec3& expected) {
    for (int i = 0; i < 3; ++i) {
        const bool bothNaN = std::isnan(actual[i]) && std::isnan(expected[i]);
        if (!bothNaN && actual[i] != expected[i]) {
            return ::testing::AssertionFailure()
                   << "component " << i << ": " << actual[i]
                   << " != " << expected[i];
        }
        if (!bothNaN && std::signbit(actual[i]) != std::signbit(expected[i])) {
            return ::testing::AssertionFailure()
                   << "component " << i << ": sign of zero differs";
        }
    }
    return ::testing::AssertionSuccess();
}

inline ::testing::AssertionResult colorNear(const color& actual,
                                            const color& expected,
                                            float tol = 1e-6f) {
    const std::array<float, 3> a{actual.raw_r(), actual.raw_g(),
                                 actual.raw_b()};
    const std::array<float, 3> e{expected.raw_r(), expected.raw_g(),
                                 expected.raw_b()};
    for (int i = 0; i < 3; ++i) {
        auto r = nearlyEqual(a[i], e[i], tol, tol);
        if (!r) {
            return ::testing::AssertionFailure()
                   << "channel " << i << ": " << r.message();
        }
    }
    return ::testing::AssertionSuccess();
}

// Plain scalar reference implementations, used to check the SIMD paths.
namespace ref {
inline float dot(const vec3& a, const vec3& b) {
    return a.x() * b.x() + a.y() * b.y() + a.z() * b.z();
}
inline vec3 cross(const vec3& a, const vec3& b) {
    return {a.y() * b.z() - a.z() * b.y(), a.z() * b.x() - a.x() * b.z(),
            a.x() * b.y() - a.y() * b.x()};
}
}  // namespace ref

// Deterministic generator of "interesting" test vectors, independent of the
// RNGs under test.
class VecGen {
   public:
    explicit VecGen(std::uint32_t seed = 12345) : m_rng(seed) {}

    float scalar(float lo = -100.0f, float hi = 100.0f) {
        return std::uniform_real_distribution<float>(lo, hi)(m_rng);
    }

    vec3 vec(float lo = -100.0f, float hi = 100.0f) {
        return {scalar(lo, hi), scalar(lo, hi), scalar(lo, hi)};
    }

    vec3 unit() {
        vec3 v;
        do {
            v = vec(-1.0f, 1.0f);
        } while (ref::dot(v, v) < 1e-4f || ref::dot(v, v) > 1.0f);
        const float len = std::sqrt(ref::dot(v, v));
        return {v.x() / len, v.y() / len, v.z() / len};
    }

   private:
    std::mt19937 m_rng;
};

// Special values used to check that the SIMD and scalar paths agree even at
// the edges of the float range.
inline std::vector<float> specialFloats() {
    using lim = std::numeric_limits<float>;
    return {0.0f,          -0.0f,           1.0f,           -1.0f,
            0.5f,          lim::min(),      -lim::min(),    lim::denorm_min(),
            lim::max(),    -lim::max(),     lim::infinity(), -lim::infinity(),
            lim::epsilon(), 1e-30f,          3.14159265f,    -2.5e7f};
}

}  // namespace celerity_test
