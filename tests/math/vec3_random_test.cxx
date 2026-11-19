// Statistical tests for vec3's random sampling helpers.
//
// The sample counts and tolerances are chosen so that a correct
// implementation passes with overwhelming probability (tolerances are
// >= 7 standard errors) while the bugs these tests target fail by a wide
// margin.

#include <cmath>
#include <cstdlib>

#include <gtest/gtest.h>

#include "vec3.hpp"

namespace {
constexpr int kSamples = 200000;

struct Moments {
    double meanX = 0, meanY = 0, meanZ = 0;
    double meanX2 = 0, meanY2 = 0, meanZ2 = 0;
    double fracInsideHalfRadius = 0;
    double maxLength = 0;
    double minLength = 1e30;
    int outsideUnit = 0;
};

template <typename Sampler>
Moments sample(Sampler&& f, int n = kSamples) {
    Moments m;
    for (int i = 0; i < n; ++i) {
        const vec3 p = f();
        const double len = std::sqrt(static_cast<double>(p.x()) * p.x() +
                                     static_cast<double>(p.y()) * p.y() +
                                     static_cast<double>(p.z()) * p.z());
        m.meanX += p.x();
        m.meanY += p.y();
        m.meanZ += p.z();
        m.meanX2 += static_cast<double>(p.x()) * p.x();
        m.meanY2 += static_cast<double>(p.y()) * p.y();
        m.meanZ2 += static_cast<double>(p.z()) * p.z();
        m.fracInsideHalfRadius += len < 0.5 ? 1 : 0;
        m.maxLength = std::max(m.maxLength, len);
        m.minLength = std::min(m.minLength, len);
        m.outsideUnit += len > 1.0 ? 1 : 0;
    }
    m.meanX /= n;
    m.meanY /= n;
    m.meanZ /= n;
    m.meanX2 /= n;
    m.meanY2 /= n;
    m.meanZ2 /= n;
    m.fracInsideHalfRadius /= n;
    return m;
}
// Runs in a fresh child process (see below). Exits with 0 if the disk
// samples cover the negative half-planes, 1 otherwise.
[[noreturn]] void sampleDiskAfterSphereAndExit() {
    (void)vec3::randomInUnitSphere();
    int negX = 0, negY = 0;
    for (int i = 0; i < 10000; ++i) {
        const vec3 p = vec3::randomInUnitDisk();
        negX += p.x() < 0;
        negY += p.y() < 0;
    }
    std::exit(negX > 4000 && negY > 4000 ? 0 : 1);
}
}  // namespace

// ---------------------------------------------------------------------------
// randomInUnitDisk
// ---------------------------------------------------------------------------

TEST(Vec3RandomInUnitDisk, LiesInXYPlaneInsideUnitCircle) {
    for (int i = 0; i < 10000; ++i) {
        const vec3 p = vec3::randomInUnitDisk();
        EXPECT_EQ(p.z(), 0.0f);
        EXPECT_LT(p.length_squared(), 1.0f);
    }
}

TEST(Vec3RandomInUnitDisk, IsUniformOverTheDisk) {
    const Moments m = sample([] { return vec3::randomInUnitDisk(); });
    // Uniform disk: E[x] = E[y] = 0, E[x^2] = E[y^2] = 1/4,
    // P(r < 1/2) = 1/4.
    EXPECT_NEAR(m.meanX, 0.0, 0.01);
    EXPECT_NEAR(m.meanY, 0.0, 0.01);
    EXPECT_NEAR(m.meanX2, 0.25, 0.01);
    EXPECT_NEAR(m.meanY2, 0.25, 0.01);
    EXPECT_NEAR(m.fracInsideHalfRadius, 0.25, 0.01);
}

// Death-test suites run before everything else, and the "threadsafe" style
// re-executes the binary, so the function-local static RNG state inside vec3
// starts fresh. That makes the next test independent of test ordering.
TEST(Vec3RandomDeathTest, DiskStillCoversAllQuadrantsAfterSphereSampling) {
    // KNOWN BUG: vec3::randomfloat(min, max) keeps a *static*
    // uniform_real_distribution built from the arguments of its first call.
    // If randomInUnitSphere() (which asks for [0, 1]) runs first, every later
    // call - including randomInUnitDisk()'s requests for [-1, 1] - silently
    // returns values in [0, 1], so the lens samples only one quadrant.
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(sampleDiskAfterSphereAndExit(), ::testing::ExitedWithCode(0),
                "");
}

// ---------------------------------------------------------------------------
// randomInUnitSphere
// ---------------------------------------------------------------------------

TEST(Vec3RandomInUnitSphere, NeverLeavesTheUnitBall) {
    const Moments m = sample([] { return vec3::randomInUnitSphere(); });
    EXPECT_LE(m.maxLength, 1.0 + 1e-6);
}

TEST(Vec3RandomInUnitSphere, IsCenteredOnTheOrigin) {
    const Moments m = sample([] { return vec3::randomInUnitSphere(); });
    EXPECT_NEAR(m.meanX, 0.0, 0.01);
    EXPECT_NEAR(m.meanY, 0.0, 0.01);
    EXPECT_NEAR(m.meanZ, 0.0, 0.01);
}

TEST(Vec3RandomInUnitSphere, IsIsotropic) {
    // KNOWN BUG: theta is drawn uniformly instead of cos(theta), which
    // concentrates samples around the +/- z poles. For any isotropic
    // distribution E[x^2] = E[y^2] = E[z^2].
    const Moments m = sample([] { return vec3::randomInUnitSphere(); });
    EXPECT_NEAR(m.meanX2, m.meanZ2, 0.01) << "z axis is over-represented";
    EXPECT_NEAR(m.meanY2, m.meanZ2, 0.01) << "z axis is over-represented";
}

TEST(Vec3RandomInUnitSphere, FillsTheBallNotJustTheSurface) {
    // KNOWN BUG: the function is named "in unit sphere" (and Lambertian
    // relies on that), but it always returns points *on* the sphere
    // (radius exactly 1). For a uniform ball, P(r < 1/2) = 1/8 and
    // E[|p|^2] = 3/5.
    const Moments m = sample([] { return vec3::randomInUnitSphere(); });
    EXPECT_NEAR(m.fracInsideHalfRadius, 0.125, 0.01);
    EXPECT_NEAR(m.meanX2 + m.meanY2 + m.meanZ2, 0.6, 0.01);
}

TEST(Vec3RandomInUnitSphere, ProducesDistinctSamples) {
    const vec3 a = vec3::randomInUnitSphere();
    const vec3 b = vec3::randomInUnitSphere();
    EXPECT_FALSE(a.x() == b.x() && a.y() == b.y() && a.z() == b.z());
}
