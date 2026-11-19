#include <type_traits>

#include <gtest/gtest.h>

#include "ray.hpp"
#include "test_helpers.hpp"

using celerity_test::vecExact;
using celerity_test::vecNear;
using celerity_test::VecGen;

TEST(Ray, DefaultConstructedIsAllZero) {
    ray r;
    EXPECT_TRUE(vecExact(r.origin(), vec3(0, 0, 0)));
    EXPECT_TRUE(vecExact(r.direction(), vec3(0, 0, 0)));
}

TEST(Ray, StoresOriginAndDirectionVerbatim) {
    // The direction is deliberately NOT normalized by the constructor;
    // several call sites rely on that (e.g. sphere hit uses a = |d|^2).
    ray r(point3(1, 2, 3), vec3(0, 0, 10));
    EXPECT_TRUE(vecExact(r.origin(), vec3(1, 2, 3)));
    EXPECT_TRUE(vecExact(r.direction(), vec3(0, 0, 10)));
}

TEST(Ray, AtZeroIsOrigin) {
    ray r(point3(1, -2, 3), vec3(4, 5, 6));
    EXPECT_TRUE(vecExact(r.at(0), r.origin()));
}

TEST(Ray, AtOneIsOriginPlusDirection) {
    ray r(point3(1, -2, 3), vec3(4, 5, 6));
    EXPECT_TRUE(vecExact(r.at(1), vec3(5, 3, 9)));
}

TEST(Ray, AtNegativeParameterGoesBackwards) {
    ray r(point3(0, 0, 0), vec3(1, 2, 3));
    EXPECT_TRUE(vecExact(r.at(-2), vec3(-2, -4, -6)));
}

TEST(Ray, AtIsAffineInT) {
    VecGen gen(21);
    for (int i = 0; i < 10000; ++i) {
        ray r(gen.vec(), gen.vec());
        const float t1 = gen.scalar(-10, 10), t2 = gen.scalar(-10, 10);
        const vec3 lhs = r.at(t1 + t2);
        const vec3 rhs = r.at(t1) + t2 * r.direction();
        const float scale =
            r.origin().length() + 20 * r.direction().length() + 1;
        EXPECT_TRUE(vecNear(lhs, rhs, 1e-5f, 1e-5f * scale));
    }
}

TEST(Ray, PointsLieOnTheLine) {
    VecGen gen(22);
    for (int i = 0; i < 10000; ++i) {
        ray r(gen.vec(), gen.vec());
        const vec3 p = r.at(gen.scalar(-5, 5));
        // (p - o) x d == 0 for any point on the line.
        const vec3 c = vec3::cross(p - r.origin(), r.direction());
        // p carries rounding error proportional to |o| + |t d|, so scale the
        // tolerance by that rather than by |p - o| alone.
        const float scale = (r.origin().length() + (p - r.origin()).length()) *
                            r.direction().length();
        EXPECT_LE(c.length(), 1e-6f * scale + 1e-6f);
    }
}

TEST(Ray, IsCheapToCopy) {
    EXPECT_TRUE(std::is_trivially_copyable_v<ray>);
    EXPECT_EQ(sizeof(ray), 2 * sizeof(vec3));
}

TEST(Ray, CopiesAreIndependent) {
    ray a(point3(1, 1, 1), vec3(0, 1, 0));
    ray b = a;
    a = ray(point3(9, 9, 9), vec3(1, 0, 0));
    EXPECT_TRUE(vecExact(b.origin(), vec3(1, 1, 1)));
    EXPECT_TRUE(vecExact(b.direction(), vec3(0, 1, 0)));
}
