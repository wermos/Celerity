// Tests for Celerity/include/shared/utility.hpp (constants, angle
// conversion, and the global random number helpers).

#include <cmath>
#include <limits>
#include <numbers>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "shared/utility.hpp"
#include "test_helpers.hpp"

using celerity_test::nearlyEqual;

TEST(Utility, InfinityConstant) {
    EXPECT_TRUE(std::isinf(infinity));
    EXPECT_GT(infinity, 0.0f);
    EXPECT_GT(infinity, std::numeric_limits<float>::max());
}

TEST(Utility, DegreesToRadiansKnownValues) {
    constexpr float pi = std::numbers::pi_v<float>;
    EXPECT_EQ(degreesToRadians(0), 0.0f);
    EXPECT_TRUE(nearlyEqual(degreesToRadians(90), pi / 2, 1e-7f));
    EXPECT_TRUE(nearlyEqual(degreesToRadians(180), pi, 1e-7f));
    EXPECT_TRUE(nearlyEqual(degreesToRadians(360), 2 * pi, 1e-7f));
    EXPECT_TRUE(nearlyEqual(degreesToRadians(-45), -pi / 4, 1e-7f));
    EXPECT_TRUE(nearlyEqual(degreesToRadians(20), 0.34906585f, 1e-7f));
}

TEST(Utility, DegreesToRadiansIsLinear) {
    for (float d = -720; d <= 720; d += 7.5f) {
        EXPECT_TRUE(nearlyEqual(degreesToRadians(d) + degreesToRadians(30),
                                degreesToRadians(d + 30), 1e-5f, 1e-6f));
    }
}

TEST(UtilityRandom, UnitRandomFloatStaysInUnitInterval) {
    for (int i = 0; i < 100000; ++i) {
        const float f = randomFloat();
        ASSERT_GE(f, 0.0f);
        ASSERT_LE(f, 1.0f);
    }
}

TEST(UtilityRandom, UnitRandomFloatIsUniform) {
    constexpr int n = 200000;
    double sum = 0, sumSq = 0;
    int buckets[10] = {};
    for (int i = 0; i < n; ++i) {
        const double f = randomFloat();
        sum += f;
        sumSq += f * f;
        ++buckets[std::min(9, static_cast<int>(f * 10))];
    }
    const double mean = sum / n;
    EXPECT_NEAR(mean, 0.5, 0.005);
    EXPECT_NEAR(sumSq / n - mean * mean, 1.0 / 12.0, 0.005);
    for (int b : buckets) {
        EXPECT_NEAR(b, n / 10, n / 100) << "histogram bucket is off";
    }
}

TEST(UtilityRandom, ConsecutiveValuesAreNotCorrelated) {
    constexpr int n = 100000;
    double prev = randomFloat(), cov = 0;
    for (int i = 0; i < n; ++i) {
        const double cur = randomFloat();
        cov += (prev - 0.5) * (cur - 0.5);
        prev = cur;
    }
    EXPECT_NEAR(cov / n, 0.0, 0.003);
}

TEST(UtilityRandom, RangedRandomFloatRespectsEachCallsRange) {
    // KNOWN BUG: randomFloat(min, max) holds a *static* distribution, so
    // only the first call's [min, max] is ever used. scene.cpp calls
    // randomFloat(0, 0.5) for metal fuzz; anything else that calls it
    // first changes the fuzz range.
    for (int i = 0; i < 1000; ++i) {
        const float f = randomFloat(10.0f, 20.0f);
        ASSERT_GE(f, 10.0f);
        ASSERT_LE(f, 20.0f);
    }
    for (int i = 0; i < 1000; ++i) {
        const float f = randomFloat(-5.0f, -3.0f);
        ASSERT_GE(f, -5.0f) << "range of the previous call was reused";
        ASSERT_LE(f, -3.0f) << "range of the previous call was reused";
    }
}

TEST(UtilityRandom, ConcurrentCallsStayInRange) {
    // randomFloat() shares one static std::mt19937 between every thread in
    // the renderer. That's a data race, and not a benign one: under
    // -fsanitize=undefined the racing threads corrupt the engine's state
    // index and it reads _M_x[624], past the end of its 624-word state
    // array. -fsanitize=thread reports the race directly. Without a
    // sanitizer this only checks that nothing obviously breaks.
    const unsigned threads = std::max(2u, std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    std::vector<int> outOfRange(threads, 0);
    for (unsigned t = 0; t < threads; ++t) {
        pool.emplace_back([t, &outOfRange] {
            for (int i = 0; i < 20000; ++i) {
                const float f = randomFloat();
                outOfRange[t] += (f < 0.0f || f > 1.0f);
            }
        });
    }
    for (auto& th : pool) th.join();
    for (int c : outOfRange) EXPECT_EQ(c, 0);
}
