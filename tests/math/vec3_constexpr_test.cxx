// Compile-time tests for vec3, plus checks that the constant-evaluation
// (scalar) branch and the runtime (SSE) branch of every operation agree.
//
// The static_asserts below run entirely inside the compiler: if one of them
// regresses, the test binary stops building.

#include <array>
#include <cmath>
#include <cstddef>

#include <gtest/gtest.h>

#include "color.hpp"
#include "ray.hpp"
#include "test_helpers.hpp"
#include "vec3.hpp"

using celerity_test::nearlyEqual;
using celerity_test::vecNear;

// ---------------------------------------------------------------------------
// Pure compile-time checks
// ---------------------------------------------------------------------------

namespace {
constexpr bool eq(const vec3& a, float x, float y, float z) {
    return a.x() == x && a.y() == y && a.z() == z;
}
}  // namespace

static_assert(eq(vec3{}, 0, 0, 0));
static_assert(eq(vec3{1, 2, 3}, 1, 2, 3));
static_assert(vec3{1, 2, 3}[0] == 1 && vec3{1, 2, 3}[2] == 3);

static_assert(eq(vec3{1, 2, 3} + vec3{4, 5, 6}, 5, 7, 9));
static_assert(eq(vec3{4, 5, 6} - vec3{1, 2, 3}, 3, 3, 3));
static_assert(eq(-vec3{1, -2, 3}, -1, 2, -3));
static_assert(eq(vec3{1, 2, 3} * 2.0f, 2, 4, 6));
static_assert(eq(2.0f * vec3{1, 2, 3}, 2, 4, 6));
static_assert(eq(vec3{2, 4, 8} / 2.0f, 1, 2, 4));

static_assert([] {
    vec3 v{1, 2, 3};
    v += vec3{1, 1, 1};
    v -= vec3{0, 1, 2};
    v *= 3.0f;
    v /= 3.0f;
    return eq(v, 2, 2, 2);
}());

static_assert(vec3::dot(vec3{1, 2, 3}, vec3{4, 5, 6}) == 32);
static_assert(eq(vec3::cross(vec3{1, 0, 0}, vec3{0, 1, 0}), 0, 0, 1));
static_assert(eq(vec3::cross(vec3{1, 2, 3}, vec3{4, 5, 6}), -3, 6, -3));
static_assert(vec3{1, 2, 3}.length_squared() == 14);
static_assert(eq(vec3::reflect(vec3{1, -1, 0}, vec3{0, 1, 0}), 1, 1, 0));
static_assert(vec3{}.nearZero());
static_assert(!vec3{1, 0, 0}.nearZero());

// The following rely on std::sqrt / std::fabs being usable in constant
// expressions, which libstdc++ allows as an extension but libc++ and MSVC do
// not (that is exactly what shared/constexpr.hpp's CMATH_CONSTEXPR macro was
// meant to paper over, but vec3.hpp doesn't use it).
#if defined(__GLIBCXX__) && !defined(__clang__)
static_assert(vec3{3, 4, 0}.length() == 5);
static_assert(eq(vec3::normalize(vec3{0, 0, 5}), 0, 0, 1));
static_assert(eq(vec3::refract(vec3{0, -1, 0}, vec3{0, 1, 0}, 1.5f), 0, -1, 0));
#define CELERITY_CMATH_IS_CONSTEXPR 1
#else
#define CELERITY_CMATH_IS_CONSTEXPR 0
#endif

static_assert(eq(ray(point3{1, 2, 3}, vec3{1, 0, 0}).at(2), 3, 2, 3));
static_assert(eq(ray{}.origin(), 0, 0, 0));

constexpr color kConstexprColor = color(0.25f, 0.5f, 0.75f) * 2.0f;
static_assert(kConstexprColor.raw_r() == 0.5f && kConstexprColor.raw_b() == 1.5f);
static_assert(color(1, 0, 0).r() == 255 && color(0.5f, 0, 0).r() == 127);

TEST(Vec3Constexpr, CompileTimeChecksBuilt) {
    // The real assertions are the static_asserts above; this test exists so
    // the suite shows up in the test report.
    SUCCEED();
}

TEST(Vec3Constexpr, CmathIsConstexprOnThisToolchain) {
    // Informational: whether length()/normalize()/refract() can actually be
    // constant-evaluated with this compiler + standard library.
    if (!CELERITY_CMATH_IS_CONSTEXPR) {
        GTEST_SKIP() << "std::sqrt is not constexpr on this toolchain; "
                        "vec3::length() is constexpr in name only";
    }
}

TEST(Vec3Constexpr, ColorConversionIsConstexprAndPreservesOrder) {
    // KNOWN BUG: vec3(const color&) swaps green and blue (also in the
    // constant-evaluated path).
    constexpr vec3 v{color(1, 2, 3)};
    EXPECT_EQ(v.x(), 1);
    EXPECT_EQ(v.y(), 2);
    EXPECT_EQ(v.z(), 3);
}

// ---------------------------------------------------------------------------
// Constant-evaluated branch vs. runtime SIMD branch
// ---------------------------------------------------------------------------

namespace {
struct Pair {
    vec3 a, b;
    float s;
};

constexpr std::array<Pair, 8> kInputs{{
    {{1, 2, 3}, {4, 5, 6}, 2.0f},
    {{-1.5f, 0.25f, 8}, {3, -7, 0.5f}, -0.75f},
    {{0, 0, 0}, {1, 1, 1}, 1.0f},
    {{1e-3f, 2e-3f, -3e-3f}, {1e3f, -2e3f, 3e3f}, 1e-2f},
    {{123.456f, -654.321f, 0.001f}, {-0.5f, 0.5f, -0.5f}, 3.0f},
    {{1, 0, 0}, {0, 1, 0}, 0.5f},
    {{-0.0f, 0.0f, -0.0f}, {2, 2, 2}, -1.0f},
    {{7, 7, 7}, {7, 7, 7}, 7.0f},
}};

struct Results {
    vec3 add, sub, neg, mulR, mulL, div, cross;
    float dot, len2;
};

constexpr Results compute(const Pair& p) {
    return {p.a + p.b,
            p.a - p.b,
            -p.a,
            p.a * p.s,
            p.s * p.a,
            p.a / p.s,
            vec3::cross(p.a, p.b),
            vec3::dot(p.a, p.b),
            p.a.length_squared()};
}

constexpr auto kCompileTime = [] {
    std::array<Results, kInputs.size()> out{};
    for (std::size_t i = 0; i < kInputs.size(); ++i) {
        out[i] = compute(kInputs[i]);
    }
    return out;
}();

Pair launder(const Pair& p) {
    volatile float v[7] = {p.a.x(), p.a.y(), p.a.z(), p.b.x(),
                           p.b.y(), p.b.z(), p.s};
    return {{v[0], v[1], v[2]}, {v[3], v[4], v[5]}, v[6]};
}
}  // namespace

TEST(Vec3Constexpr, ScalarAndSimdBranchesAgree) {
    for (std::size_t i = 0; i < kInputs.size(); ++i) {
        const Results rt = compute(launder(kInputs[i]));
        const Results& ct = kCompileTime[i];
        SCOPED_TRACE(::testing::Message() << "input #" << i);

        EXPECT_TRUE(vecNear(rt.add, ct.add, 0, 0));
        EXPECT_TRUE(vecNear(rt.sub, ct.sub, 0, 0));
        EXPECT_TRUE(vecNear(rt.neg, ct.neg, 0, 0));
        EXPECT_TRUE(vecNear(rt.mulR, ct.mulR, 0, 0));
        EXPECT_TRUE(vecNear(rt.mulL, ct.mulL, 0, 0));
        EXPECT_TRUE(vecNear(rt.div, ct.div, 0, 0));
        // dot/cross may legitimately differ in the last bit because
        // _mm_dp_ps and FMA contraction change the rounding order.
        EXPECT_TRUE(vecNear(rt.cross, ct.cross, 1e-6f, 1e-6f));
        EXPECT_TRUE(nearlyEqual(rt.dot, ct.dot, 1e-6f, 1e-6f));
        EXPECT_TRUE(nearlyEqual(rt.len2, ct.len2, 1e-6f, 1e-6f));
    }
}
