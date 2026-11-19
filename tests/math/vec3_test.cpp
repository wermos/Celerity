// Runtime (SIMD-path) tests for vec3.
//
// Every operator in vec3 has two implementations: a scalar one used during
// constant evaluation and an SSE one used at runtime. These tests exercise the
// SSE path and check it against plain scalar reference arithmetic, on hand
// picked values, IEEE special values and many random inputs.

#include <cmath>
#include <cstring>
#include <limits>
#include <sstream>
#include <type_traits>

#include <gtest/gtest.h>

#include "test_helpers.hpp"
#include "vec3.hpp"

using celerity_test::nearlyEqual;
using celerity_test::specialFloats;
using celerity_test::vecExact;
using celerity_test::vecNear;
using celerity_test::VecGen;
namespace ref = celerity_test::ref;

namespace {
// Values routed through volatile so the compiler cannot constant-fold and the
// runtime (SIMD) branch is what actually executes.
vec3 rt(float x, float y, float z) {
    volatile float vx = x, vy = y, vz = z;
    return {vx, vy, vz};
}

constexpr int kRandomIterations = 20000;
}  // namespace

// ---------------------------------------------------------------------------
// Layout and type properties
// ---------------------------------------------------------------------------

TEST(Vec3Layout, IsSixteenByteAlignedAndSized) {
    // The SSE code uses aligned 16-byte loads/stores (_mm_load_ps /
    // _mm_store_ps), so both of these are load-bearing.
    EXPECT_EQ(alignof(vec3), 16u);
    EXPECT_EQ(sizeof(vec3), 16u);
}

TEST(Vec3Layout, IsTriviallyCopyable) {
    EXPECT_TRUE(std::is_trivially_copyable_v<vec3>);
    EXPECT_TRUE(std::is_nothrow_default_constructible_v<vec3>);
}

TEST(Vec3Layout, ArrayElementsStayAligned) {
    vec3 arr[4];
    for (auto& v : arr) {
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(&v) % 16, 0u);
    }
}

TEST(Vec3Layout, HeapAllocatedVectorsAreAligned) {
    // Since C++17, operator new honors over-alignment; std::vector<vec3>
    // must hand out 16-byte aligned elements or _mm_load_ps faults.
    std::vector<vec3> vs(37, vec3(1, 2, 3));
    for (const auto& v : vs) {
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(&v) % 16, 0u);
    }
    auto* p = new vec3(1, 2, 3);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(p) % 16, 0u);
    delete p;
}

// ---------------------------------------------------------------------------
// Construction and access
// ---------------------------------------------------------------------------

TEST(Vec3Construct, DefaultIsZero) {
    vec3 v;
    EXPECT_EQ(v.x(), 0.0f);
    EXPECT_EQ(v.y(), 0.0f);
    EXPECT_EQ(v.z(), 0.0f);
}

TEST(Vec3Construct, ComponentConstructor) {
    vec3 v(1.5f, -2.0f, 3.25f);
    EXPECT_EQ(v.x(), 1.5f);
    EXPECT_EQ(v.y(), -2.0f);
    EXPECT_EQ(v.z(), 3.25f);
}

TEST(Vec3Construct, SubscriptMatchesNamedAccessors) {
    vec3 v(4, 5, 6);
    EXPECT_EQ(v[0], v.x());
    EXPECT_EQ(v[1], v.y());
    EXPECT_EQ(v[2], v.z());
}

TEST(Vec3Construct, SubscriptIsWritable) {
    vec3 v(1, 2, 3);
    v[0] = 10;
    v[1] = 20;
    v[2] = 30;
    EXPECT_TRUE(vecExact(v, vec3(10, 20, 30)));
}

TEST(Vec3Construct, ConstSubscriptReturnsReferenceIntoObject) {
    const vec3 v(7, 8, 9);
    EXPECT_EQ(&v[1], &v[0] + 1);
    EXPECT_EQ(&v[2], &v[0] + 2);
}

TEST(Vec3Construct, FromColorPreservesChannelOrder) {
    // KNOWN BUG: vec3(const color&) reads raw_r(), raw_b(), raw_g(), so the
    // green and blue channels are swapped.
    vec3 v(color(0.1f, 0.2f, 0.3f));
    EXPECT_EQ(v.x(), 0.1f);
    EXPECT_EQ(v.y(), 0.2f) << "green ended up in z";
    EXPECT_EQ(v.z(), 0.3f) << "blue ended up in y";
}

TEST(Vec3Construct, CopyAndAssignmentPreserveValue) {
    vec3 a = rt(1, 2, 3);
    vec3 b(a);
    vec3 c;
    c = a;
    EXPECT_TRUE(vecExact(b, a));
    EXPECT_TRUE(vecExact(c, a));
}

// ---------------------------------------------------------------------------
// Element-wise arithmetic: hand-picked values
// ---------------------------------------------------------------------------

TEST(Vec3Arithmetic, Addition) {
    EXPECT_TRUE(vecExact(rt(1, 2, 3) + rt(4, 5, 6), vec3(5, 7, 9)));
    EXPECT_TRUE(vecExact(rt(-1, 0.5f, 3) + rt(1, -0.5f, -3), vec3(0, 0, 0)));
}

TEST(Vec3Arithmetic, Subtraction) {
    EXPECT_TRUE(vecExact(rt(4, 5, 6) - rt(1, 2, 3), vec3(3, 3, 3)));
    EXPECT_TRUE(vecExact(rt(1, 2, 3) - rt(1, 2, 3), vec3(0, 0, 0)));
}

TEST(Vec3Arithmetic, Negation) {
    EXPECT_TRUE(vecExact(-rt(1, -2, 3), vec3(-1, 2, -3)));
}

TEST(Vec3Arithmetic, NegationFlipsSignOfZero) {
    vec3 n = -rt(0.0f, -0.0f, 0.0f);
    EXPECT_TRUE(std::signbit(n.x()));
    EXPECT_FALSE(std::signbit(n.y()));
    EXPECT_TRUE(std::signbit(n.z()));
}

TEST(Vec3Arithmetic, DoubleNegationIsIdentity) {
    vec3 v = rt(1.25f, -7.5f, 1e-20f);
    EXPECT_TRUE(vecExact(-(-v), v));
}

TEST(Vec3Arithmetic, ScalarMultiplicationBothSides) {
    EXPECT_TRUE(vecExact(rt(1, -2, 3) * 2.0f, vec3(2, -4, 6)));
    EXPECT_TRUE(vecExact(2.0f * rt(1, -2, 3), vec3(2, -4, 6)));
    EXPECT_TRUE(vecExact(rt(1, -2, 3) * 0.0f, vec3(0, -0.0f, 0)));
}

TEST(Vec3Arithmetic, ScalarDivision) {
    EXPECT_TRUE(vecExact(rt(2, -4, 8) / 2.0f, vec3(1, -2, 4)));
    EXPECT_TRUE(vecExact(rt(2, -4, 8) / 0.5f, vec3(4, -8, 16)));
}

TEST(Vec3Arithmetic, ScalarDivisionMatchesTrueDivisionWithinTwoUlps) {
    // operator/ is implemented as v * (1 / t), which is not correctly
    // rounded (two roundings). It should still be within two ulps.
    VecGen gen(1);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 v = gen.vec();
        float t = gen.scalar(0.01f, 50.0f);
        vec3 q = v / t;
        for (int k = 0; k < 3; ++k) {
            const float exact = v[k] / t;
            EXPECT_LE(std::fabs(q[k] - exact),
                      2.0f * std::fabs(std::nextafter(exact, INFINITY) - exact))
                << v << " / " << t;
        }
    }
}

TEST(Vec3Arithmetic, DivisionByTinyScalarDoesNotTurnZeroIntoNaN) {
    // KNOWN BUG: 1 / denorm_min overflows to inf, so the zero components
    // become 0 * inf = NaN instead of 0 / denorm_min = 0.
    const float tiny = std::numeric_limits<float>::denorm_min();
    vec3 q = rt(0.0f, 1.0f, 0.0f) / tiny;
    EXPECT_EQ(q.x(), 0.0f) << "got " << q.x();
    EXPECT_TRUE(std::isinf(q.y()));
    EXPECT_EQ(q.z(), 0.0f) << "got " << q.z();
}

TEST(Vec3Arithmetic, DivisionByZeroGivesSignedInfinities) {
    vec3 q = rt(1.0f, -1.0f, 2.0f) / 0.0f;
    EXPECT_EQ(q.x(), std::numeric_limits<float>::infinity());
    EXPECT_EQ(q.y(), -std::numeric_limits<float>::infinity());
    EXPECT_EQ(q.z(), std::numeric_limits<float>::infinity());
}

// ---------------------------------------------------------------------------
// Compound assignment
// ---------------------------------------------------------------------------

TEST(Vec3CompoundAssign, PlusEqualsReturnsSelfAndMutates) {
    vec3 a = rt(1, 2, 3);
    vec3& r = (a += rt(1, 1, 1));
    EXPECT_EQ(&r, &a);
    EXPECT_TRUE(vecExact(a, vec3(2, 3, 4)));
}

TEST(Vec3CompoundAssign, MinusEqualsReturnsSelfAndMutates) {
    vec3 a = rt(1, 2, 3);
    vec3& r = (a -= rt(1, 1, 1));
    EXPECT_EQ(&r, &a);
    EXPECT_TRUE(vecExact(a, vec3(0, 1, 2)));
}

TEST(Vec3CompoundAssign, TimesEqualsReturnsSelfAndMutates) {
    vec3 a = rt(1, 2, 3);
    vec3& r = (a *= 3.0f);
    EXPECT_EQ(&r, &a);
    EXPECT_TRUE(vecExact(a, vec3(3, 6, 9)));
}

TEST(Vec3CompoundAssign, DivideEqualsReturnsSelfAndMutates) {
    vec3 a = rt(3, 6, 9);
    vec3& r = (a /= 3.0f);
    EXPECT_EQ(&r, &a);
    EXPECT_TRUE(vecNear(a, vec3(1, 2, 3)));
}

TEST(Vec3CompoundAssign, SelfAliasing) {
    vec3 a = rt(1, 2, 3);
    a += a;
    EXPECT_TRUE(vecExact(a, vec3(2, 4, 6)));
    a -= a;
    EXPECT_TRUE(vecExact(a, vec3(0, 0, 0)));
}

TEST(Vec3CompoundAssign, DoesNotTouchNeighboringMemory) {
    // _mm_store_ps writes 16 bytes. Make sure that never spills past the
    // vec3 object into a neighboring one.
    struct alignas(16) Pair {
        vec3 a;
        vec3 b;
    } p{rt(1, 2, 3), rt(7, 8, 9)};
    p.a += rt(1, 1, 1);
    p.a *= 2.0f;
    p.a -= rt(1, 1, 1);
    p.a = -p.a;
    EXPECT_TRUE(vecExact(p.b, vec3(7, 8, 9)));
}

TEST(Vec3CompoundAssign, FloatTimesEqualsVecShouldNotCompile) {
    // KNOWN BUG / API smell: `friend vec3& operator*=(const float t, vec3& v)`
    // means `float t = 2; t *= v;` compiles and silently scales v while
    // leaving t unchanged. No arithmetic type behaves like that.
    constexpr bool compiles = requires(float t, vec3 v) { t *= v; };
    EXPECT_FALSE(compiles);
}

// ---------------------------------------------------------------------------
// SIMD path vs. scalar reference on special values
// ---------------------------------------------------------------------------

TEST(Vec3SpecialValues, ElementwiseOpsMatchScalarExactly) {
    const auto sv = specialFloats();
    for (float a : sv) {
        for (float b : sv) {
            const vec3 u = rt(a, b, a);
            const vec3 v = rt(b, a, -b);

            EXPECT_TRUE(vecExact(u + v, vec3(a + b, b + a, a + -b)))
                << a << " + " << b;
            EXPECT_TRUE(vecExact(u - v, vec3(a - b, b - a, a - -b)))
                << a << " - " << b;
            EXPECT_TRUE(vecExact(u * b, vec3(a * b, b * b, a * b)))
                << a << " * " << b;
            EXPECT_TRUE(vecExact(-u, vec3(-a, -b, -a))) << "-" << a;
        }
    }
}

TEST(Vec3SpecialValues, NaNPropagatesThroughArithmetic) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    vec3 v = rt(nan, 1, 2) + rt(1, 1, 1);
    EXPECT_TRUE(std::isnan(v.x()));
    EXPECT_EQ(v.y(), 2.0f);
    EXPECT_EQ(v.z(), 3.0f);
    EXPECT_TRUE(std::isnan(vec3::dot(rt(nan, 0, 0), rt(1, 1, 1))));
}

TEST(Vec3SpecialValues, DotIgnoresPaddingLane) {
    // The dot product uses mask 0x71: multiply lanes 0..2, write lane 0.
    // Whatever lives in the 4th (padding) lane must not leak into the result,
    // even if it's inf/NaN.
    vec3 a = rt(1, 2, 3);
    vec3 b = rt(4, 5, 6);
    const float inf = std::numeric_limits<float>::infinity();
    // Poke the padding bytes through the object representation.
    std::memcpy(reinterpret_cast<unsigned char*>(&a) + 3 * sizeof(float), &inf,
                sizeof(float));
    std::memcpy(reinterpret_cast<unsigned char*>(&b) + 3 * sizeof(float), &inf,
                sizeof(float));
    EXPECT_EQ(vec3::dot(a, b), 32.0f);
    EXPECT_EQ(a.length_squared(), 14.0f);
}

// ---------------------------------------------------------------------------
// Dot / cross / length against scalar reference on random inputs
// ---------------------------------------------------------------------------

TEST(Vec3Dot, KnownValues) {
    EXPECT_EQ(vec3::dot(rt(1, 2, 3), rt(4, 5, 6)), 32.0f);
    EXPECT_EQ(vec3::dot(rt(1, 0, 0), rt(0, 1, 0)), 0.0f);
    EXPECT_EQ(vec3::dot(rt(-1, -1, -1), rt(1, 1, 1)), -3.0f);
}

TEST(Vec3Dot, MatchesScalarReference) {
    VecGen gen(2);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(), b = gen.vec();
        const float scale = a.length() * b.length();
        EXPECT_TRUE(nearlyEqual(vec3::dot(a, b), ref::dot(a, b), 1e-5f,
                                1e-6f * scale))
            << a << " . " << b;
    }
}

TEST(Vec3Dot, IsCommutativeAndBilinear) {
    VecGen gen(3);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(), b = gen.vec(), c = gen.vec();
        float s = gen.scalar(-10, 10);
        EXPECT_EQ(vec3::dot(a, b), vec3::dot(b, a));
        const float scale = (a.length() + b.length()) * c.length() * 10;
        EXPECT_TRUE(nearlyEqual(vec3::dot(a + b, c),
                                vec3::dot(a, c) + vec3::dot(b, c), 1e-4f,
                                1e-5f * scale));
        EXPECT_TRUE(nearlyEqual(vec3::dot(a * s, c), s * vec3::dot(a, c),
                                1e-4f, 1e-5f * scale));
    }
}

TEST(Vec3Cross, BasisVectors) {
    const vec3 x = rt(1, 0, 0), y = rt(0, 1, 0), z = rt(0, 0, 1);
    EXPECT_TRUE(vecExact(vec3::cross(x, y), z));
    EXPECT_TRUE(vecExact(vec3::cross(y, z), x));
    EXPECT_TRUE(vecExact(vec3::cross(z, x), y));
    // vecNear with zero tolerance: equal values, but the sign of the zero
    // components may differ (0 - 0 = +0, -(+0) = -0).
    EXPECT_TRUE(vecNear(vec3::cross(y, x), -z, 0, 0));
}

TEST(Vec3Cross, KnownValue) {
    EXPECT_TRUE(vecExact(vec3::cross(rt(1, 2, 3), rt(4, 5, 6)), vec3(-3, 6, -3)));
}

TEST(Vec3Cross, ParallelVectorsGiveZero) {
    EXPECT_TRUE(vecNear(vec3::cross(rt(1, 2, 3), rt(2, 4, 6)), vec3(0, 0, 0)));
    vec3 c = vec3::cross(rt(1, 2, 3), rt(1, 2, 3));
    EXPECT_EQ(c.length_squared(), 0.0f);
}

TEST(Vec3Cross, MatchesScalarReference) {
    VecGen gen(4);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(), b = gen.vec();
        const float scale = a.length() * b.length();
        EXPECT_TRUE(vecNear(vec3::cross(a, b), ref::cross(a, b), 1e-5f,
                            1e-6f * scale))
            << a << " x " << b;
    }
}

TEST(Vec3Cross, IsAntiCommutativeAndOrthogonal) {
    VecGen gen(5);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(), b = gen.vec();
        vec3 c = vec3::cross(a, b);
        const float scale = a.length() * b.length();
        // Not exact: with -march=native GCC contracts the _mm_mul_ps /
        // _mm_sub_ps pair into an FMA, and fma(a, b, -c*d) is not
        // antisymmetric. See Vec3Cross.ExactAntiSymmetryWithoutFma.
        EXPECT_TRUE(vecNear(vec3::cross(b, a), -c, 1e-6f, 1e-6f * scale));
        EXPECT_TRUE(nearlyEqual(vec3::dot(c, a), 0.0f, 0, 1e-5f * scale * a.length()));
        EXPECT_TRUE(nearlyEqual(vec3::dot(c, b), 0.0f, 0, 1e-5f * scale * b.length()));
    }
}

TEST(Vec3Cross, ExactAntiSymmetryWithoutFma) {
    // KNOWN ISSUE: a x b == -(b x a) holds exactly in IEEE arithmetic with
    // separately rounded multiplies. It breaks when the compiler fuses the
    // SSE multiply and subtract into an FMA (GCC does this by default with
    // -march=native on FMA-capable CPUs, because -ffp-contract=fast is the
    // GNU default). Results then depend on the build machine's ISA.
    VecGen gen(55);
    int mismatches = 0;
    for (int i = 0; i < 2000; ++i) {
        vec3 a = gen.vec(), b = gen.vec();
        vec3 c = vec3::cross(a, b), d = vec3::cross(b, a);
        for (int k = 0; k < 3; ++k) mismatches += (c[k] != -d[k]);
    }
    EXPECT_EQ(mismatches, 0);
}

TEST(Vec3Cross, LagrangeIdentity) {
    // |a x b|^2 = |a|^2 |b|^2 - (a . b)^2
    VecGen gen(6);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(-10, 10), b = gen.vec(-10, 10);
        const double lhs = vec3::cross(a, b).length_squared();
        const double d = ref::dot(a, b);
        const double rhs = static_cast<double>(a.length_squared()) *
                               b.length_squared() -
                           d * d;
        const double scale =
            static_cast<double>(a.length_squared()) * b.length_squared();
        EXPECT_NEAR(lhs, rhs, 1e-5 * scale + 1e-6);
    }
}

TEST(Vec3Cross, RightHandedTriple) {
    // (a x b) . c is the signed volume, invariant under cyclic permutation.
    VecGen gen(7);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(-10, 10), b = gen.vec(-10, 10), c = gen.vec(-10, 10);
        const float v1 = vec3::dot(vec3::cross(a, b), c);
        const float v2 = vec3::dot(vec3::cross(b, c), a);
        const float v3 = vec3::dot(vec3::cross(c, a), b);
        const float scale = a.length() * b.length() * c.length();
        EXPECT_TRUE(nearlyEqual(v1, v2, 1e-4f, 1e-5f * scale));
        EXPECT_TRUE(nearlyEqual(v1, v3, 1e-4f, 1e-5f * scale));
    }
}

TEST(Vec3Length, KnownValues) {
    EXPECT_EQ(rt(3, 4, 0).length(), 5.0f);
    EXPECT_EQ(rt(0, 0, 0).length(), 0.0f);
    EXPECT_EQ(rt(1, 2, 2).length(), 3.0f);
    EXPECT_EQ(rt(1, 2, 3).length_squared(), 14.0f);
    EXPECT_EQ(rt(-1, -2, -3).length_squared(), 14.0f);
}

TEST(Vec3Length, MatchesScalarReference) {
    VecGen gen(8);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec();
        EXPECT_TRUE(nearlyEqual(a.length_squared(), ref::dot(a, a)));
        EXPECT_TRUE(nearlyEqual(a.length(), std::sqrt(ref::dot(a, a))));
    }
}

TEST(Vec3Length, TriangleInequality) {
    VecGen gen(9);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec(), b = gen.vec();
        EXPECT_LE((a + b).length(), (a.length() + b.length()) * (1 + 1e-6f));
    }
}

TEST(Vec3Length, ScalesLinearly) {
    VecGen gen(10);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec();
        float s = gen.scalar(-10, 10);
        EXPECT_TRUE(nearlyEqual((a * s).length(), std::fabs(s) * a.length(),
                                1e-5f));
    }
}

TEST(Vec3Length, InfinityComponentGivesInfiniteLength) {
    EXPECT_TRUE(std::isinf(rt(INFINITY, 0, 0).length()));
}

// ---------------------------------------------------------------------------
// normalize
// ---------------------------------------------------------------------------

TEST(Vec3Normalize, ProducesUnitVectors) {
    VecGen gen(11);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec();
        if (a.length_squared() < 1e-6f) continue;
        EXPECT_TRUE(nearlyEqual(vec3::normalize(a).length(), 1.0f, 1e-6f));
    }
}

TEST(Vec3Normalize, PreservesDirection) {
    VecGen gen(12);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 a = gen.vec();
        vec3 n = vec3::normalize(a);
        EXPECT_TRUE(vecNear(n * a.length(), a, 1e-5f, 1e-5f));
        EXPECT_GT(vec3::dot(n, a), 0.0f);
    }
}

TEST(Vec3Normalize, IsIdempotent) {
    VecGen gen(13);
    for (int i = 0; i < 1000; ++i) {
        vec3 n = vec3::normalize(gen.vec());
        EXPECT_TRUE(vecNear(vec3::normalize(n), n, 1e-6f));
    }
}

TEST(Vec3Normalize, AxisAligned) {
    EXPECT_TRUE(vecExact(vec3::normalize(rt(5, 0, 0)), vec3(1, 0, 0)));
    EXPECT_TRUE(vecExact(vec3::normalize(rt(0, -0.25f, 0)), vec3(0, -1, 0)));
}

TEST(Vec3Normalize, ZeroVectorGivesNaN) {
    // Documents current behavior: normalizing the zero vector is 0 * inf.
    vec3 n = vec3::normalize(rt(0, 0, 0));
    EXPECT_TRUE(std::isnan(n.x()));
    EXPECT_TRUE(std::isnan(n.y()));
    EXPECT_TRUE(std::isnan(n.z()));
}

TEST(Vec3Normalize, VerySmallButNonzeroVector) {
    // length_squared underflows to zero for components below ~1e-23, so the
    // result is garbage (inf/NaN) even though the direction is perfectly well
    // defined. This documents the precision limit rather than demanding a
    // fix; a ray tracer never legitimately normalizes vectors that short.
    vec3 n = vec3::normalize(rt(1e-10f, 0, 0));
    EXPECT_TRUE(vecNear(n, vec3(1, 0, 0), 1e-5f));
    vec3 tiny = vec3::normalize(rt(1e-25f, 0, 0));
    EXPECT_FALSE(std::isfinite(tiny.x()));
    EXPECT_TRUE(std::isnan(tiny.y()));
}

// ---------------------------------------------------------------------------
// nearZero
// ---------------------------------------------------------------------------

TEST(Vec3NearZero, Threshold) {
    EXPECT_TRUE(rt(0, 0, 0).nearZero());
    EXPECT_TRUE(rt(-0.0f, 0, 0).nearZero());
    EXPECT_TRUE(rt(9e-9f, -9e-9f, 1e-20f).nearZero());
    EXPECT_FALSE(rt(1e-8f, 0, 0).nearZero());  // strict inequality
    EXPECT_FALSE(rt(0, 1e-7f, 0).nearZero());
    EXPECT_FALSE(rt(0, 0, -1e-7f).nearZero());
    EXPECT_FALSE(rt(1, 1, 1).nearZero());
}

TEST(Vec3NearZero, NaNIsNotNearZero) {
    EXPECT_FALSE(rt(NAN, 0, 0).nearZero());
}

// ---------------------------------------------------------------------------
// reflect
// ---------------------------------------------------------------------------

TEST(Vec3Reflect, KnownValues) {
    const vec3 up = rt(0, 1, 0);
    EXPECT_TRUE(vecExact(vec3::reflect(rt(1, -1, 0), up), vec3(1, 1, 0)));
    EXPECT_TRUE(vecExact(vec3::reflect(rt(0, -1, 0), up), vec3(0, 1, 0)));
    // Grazing ray is unchanged.
    EXPECT_TRUE(vecExact(vec3::reflect(rt(1, 0, 0), up), vec3(1, 0, 0)));
}

TEST(Vec3Reflect, PreservesLengthAndIsInvolution) {
    VecGen gen(14);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 v = gen.vec(-10, 10);
        vec3 n = gen.unit();
        vec3 r = vec3::reflect(v, n);
        EXPECT_TRUE(nearlyEqual(r.length(), v.length(), 1e-4f, 1e-5f));
        EXPECT_TRUE(vecNear(vec3::reflect(r, n), v, 1e-4f, 1e-4f));
        // The normal component flips, tangential component is preserved.
        EXPECT_TRUE(nearlyEqual(vec3::dot(r, n), -vec3::dot(v, n), 1e-4f,
                                1e-4f));
    }
}

// ---------------------------------------------------------------------------
// refract
// ---------------------------------------------------------------------------

TEST(Vec3Refract, NormalIncidenceIsUnbent) {
    const vec3 n = rt(0, 1, 0);
    const vec3 in = rt(0, -1, 0);
    for (float eta : {0.5f, 1.0f / 1.5f, 1.0f, 1.5f}) {
        EXPECT_TRUE(vecNear(vec3::refract(in, n, eta), in)) << eta;
    }
}

TEST(Vec3Refract, RatioOneIsIdentity) {
    VecGen gen(15);
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 n = gen.unit();
        vec3 in = gen.unit();
        if (vec3::dot(in, n) >= 0) in = -in;  // must hit the front face
        if (-vec3::dot(in, n) < 0.05f) continue;  // see GrazingPrecision
        EXPECT_TRUE(vecNear(vec3::refract(in, n, 1.0f), in, 1e-4f, 1e-4f));
    }
}

TEST(Vec3Refract, GrazingIncidencePrecision) {
    // KNOWN ISSUE: refract() computes the parallel part as
    // sqrt(1 - |r_perp|^2). Near grazing incidence |r_perp|^2 is ~1, so the
    // subtraction cancels catastrophically and any rounding in |in| (which
    // is only approximately unit) is amplified by 1 / cos(theta). Computing
    // k = (1 - eta^2) + eta^2 * cos^2(theta) from cos(theta) directly and
    // using out = eta * in + (eta * cos - sqrt(k)) * n is exact for eta = 1
    // (measured: worst error 0 vs ~1e-4 today). With eta = 1 the
    // transmitted direction must equal the incident one.
    const vec3 n(0, 1, 0);
    double worst = 0;
    for (int i = 1; i <= 2000; ++i) {
        const double c = 1e-3 + 9e-3 * i / 2000.0;  // cos(theta) in [1e-3, 1e-2]
        const double s = std::sqrt(1 - c * c);
        const double phi = 0.0031 * i;
        const vec3 in = vec3::normalize(
            vec3(static_cast<float>(s * std::cos(phi)), static_cast<float>(-c),
                 static_cast<float>(s * std::sin(phi))));
        const vec3 out = vec3::refract(in, n, 1.0f);
        worst = std::max(worst, static_cast<double>((out - in).length()));
    }
    EXPECT_LT(worst, 1e-5) << "worst angular error near grazing: " << worst;
}

TEST(Vec3Refract, ObeysSnellsLaw) {
    // eta_i sin(theta_i) = eta_t sin(theta_t); refract takes eta_i / eta_t.
    VecGen gen(16);
    int checked = 0;
    for (int i = 0; i < kRandomIterations; ++i) {
        vec3 n = gen.unit();
        vec3 in = gen.unit();
        if (vec3::dot(in, n) >= 0) in = -in;
        const float eta = gen.scalar(0.4f, 2.5f);
        const float cosI = -vec3::dot(in, n);
        const float sinI = std::sqrt(std::max(0.0f, 1 - cosI * cosI));
        if (eta * sinI >= 0.999f) continue;  // total internal reflection

        vec3 out = vec3::refract(in, n, eta);
        EXPECT_TRUE(nearlyEqual(out.length(), 1.0f, 1e-4f)) << "not unit";
        const float cosT = -vec3::dot(out, n);
        EXPECT_GT(cosT, 0.0f) << "transmitted ray points back out";
        const float sinT = std::sqrt(std::max(0.0f, 1 - cosT * cosT));
        EXPECT_TRUE(nearlyEqual(sinT, eta * sinI, 1e-3f, 1e-3f));
        // Incident, normal and transmitted ray are coplanar.
        EXPECT_TRUE(nearlyEqual(vec3::dot(vec3::cross(in, n), out), 0.0f, 0,
                                1e-4f));
        ++checked;
    }
    EXPECT_GT(checked, kRandomIterations / 4);
}

TEST(Vec3Refract, TotalInternalReflectionYieldsNaN) {
    // refract() itself does not detect TIR; callers (Dielectric) must check
    // eta * sin(theta) > 1 first. Pin down that behavior.
    const vec3 n = rt(0, 1, 0);
    const vec3 in = vec3::normalize(rt(1, -0.1f, 0));
    vec3 out = vec3::refract(in, n, 1.5f);
    EXPECT_TRUE(std::isnan(out.x()) || std::isnan(out.y()));
}

// ---------------------------------------------------------------------------
// Streaming
// ---------------------------------------------------------------------------

TEST(Vec3Stream, FormatsSpaceSeparated) {
    std::ostringstream os;
    os << rt(1, -2.5f, 3);
    EXPECT_EQ(os.str(), "1 -2.5 3");
}

TEST(Vec3Stream, Point3IsAnAlias) {
    EXPECT_TRUE((std::is_same_v<point3, vec3>));
}
