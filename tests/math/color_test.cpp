#include <cmath>
#include <limits>
#include <sstream>

#include <gtest/gtest.h>

#include "color.hpp"
#include "test_helpers.hpp"

using celerity_test::colorNear;

// ---------------------------------------------------------------------------
// Construction and accessors
// ---------------------------------------------------------------------------

TEST(Color, DefaultIsBlack) {
    color c;
    EXPECT_EQ(c.raw_r(), 0.0f);
    EXPECT_EQ(c.raw_g(), 0.0f);
    EXPECT_EQ(c.raw_b(), 0.0f);
}

TEST(Color, PartialConstructorDefaultsRemainingChannelsToZero) {
    color c(0.5f);
    EXPECT_EQ(c.raw_r(), 0.5f);
    EXPECT_EQ(c.raw_g(), 0.0f);
    EXPECT_EQ(c.raw_b(), 0.0f);
}

TEST(Color, RawAccessorsReturnChannelsInOrder) {
    color c(0.1f, 0.2f, 0.3f);
    EXPECT_EQ(c.raw_r(), 0.1f);
    EXPECT_EQ(c.raw_g(), 0.2f);
    EXPECT_EQ(c.raw_b(), 0.3f);
}

TEST(Color, IntegerAccessorsScaleAndTruncate) {
    color c(1.0f, 0.5f, 0.0f);
    EXPECT_EQ(c.r(), 255);
    EXPECT_EQ(c.g(), 127);  // 127.5 truncates
    EXPECT_EQ(c.b(), 0);
    EXPECT_EQ(c.r(100.0f), 100);
    EXPECT_EQ(c.g(100.0f), 50);
}

TEST(Color, Size) {
    EXPECT_EQ(sizeof(color), 3 * sizeof(float));
}

// ---------------------------------------------------------------------------
// Arithmetic
// ---------------------------------------------------------------------------

TEST(ColorArithmetic, Addition) {
    EXPECT_TRUE(colorNear(color(0.1f, 0.2f, 0.3f) + color(0.4f, 0.5f, 0.6f),
                          color(0.5f, 0.7f, 0.9f)));
    color c(1, 1, 1);
    color& ref = (c += color(1, 2, 3));
    EXPECT_EQ(&ref, &c);
    EXPECT_TRUE(colorNear(c, color(2, 3, 4)));
}

TEST(ColorArithmetic, HadamardProduct) {
    EXPECT_TRUE(colorNear(color(0.5f, 2, 1) * color(0.5f, 0.25f, 0),
                          color(0.25f, 0.5f, 0)));
    color c(2, 3, 4);
    color& ref = (c *= color(0.5f, 0.5f, 0.5f));
    EXPECT_EQ(&ref, &c);
    EXPECT_TRUE(colorNear(c, color(1, 1.5f, 2)));
}

TEST(ColorArithmetic, ScalarProductBothSides) {
    EXPECT_TRUE(colorNear(color(1, 2, 3) * 0.5f, color(0.5f, 1, 1.5f)));
    EXPECT_TRUE(colorNear(0.5f * color(1, 2, 3), color(0.5f, 1, 1.5f)));
    color c(1, 2, 3);
    color& ref = (c *= 2.0f);
    EXPECT_EQ(&ref, &c);
    EXPECT_TRUE(colorNear(c, color(2, 4, 6)));
}

TEST(ColorArithmetic, BlackAbsorbsEverything) {
    EXPECT_TRUE(colorNear(color(0.3f, 0.7f, 0.9f) * color(), color()));
}

TEST(ColorArithmetic, LerpLikeTheSkyGradient) {
    // The renderer's sky: (1 - t) * white + t * blue.
    const color white(1, 1, 1), blue(0.5f, 0.7f, 1.0f);
    EXPECT_TRUE(colorNear((1 - 0.0f) * white + 0.0f * blue, white));
    EXPECT_TRUE(colorNear((1 - 1.0f) * white + 1.0f * blue, blue));
    EXPECT_TRUE(colorNear(0.5f * white + 0.5f * blue, color(0.75f, 0.85f, 1)));
}

// ---------------------------------------------------------------------------
// combine (average + gamma + clamp)
// ---------------------------------------------------------------------------

TEST(ColorCombine, AveragesThenAppliesGammaTwo) {
    color sum(1.0f, 0.25f, 0.0f);
    const color out = sum.combine(4);  // average = (0.25, 0.0625, 0)
    EXPECT_TRUE(colorNear(out, color(0.5f, 0.25f, 0.0f)));
}

TEST(ColorCombine, SingleSampleIsJustGamma) {
    color c(0.81f, 0.49f, 0.04f);
    EXPECT_TRUE(colorNear(c.combine(1), color(0.9f, 0.7f, 0.2f), 1e-6f));
}

TEST(ColorCombine, ReturnedValueIsClampedBelowOne) {
    color c(100, 4, 1);
    const color out = c.combine(1);
    EXPECT_LT(out.raw_r(), 1.0f);
    EXPECT_LT(out.raw_g(), 1.0f);
    EXPECT_LT(out.raw_b(), 1.0f);
    EXPECT_GE(out.raw_r(), 0.0f);
}

TEST(ColorCombine, PureWhiteMapsTo255) {
    // KNOWN BUG: combine clamps to 0.999 and r() multiplies by 255, so the
    // brightest representable value is int(254.745) = 254. The book uses
    // 256 * clamp(x, 0, 0.999) to reach 255.
    color c(1, 1, 1);
    const color out = c.combine(1);
    EXPECT_EQ(out.r(), 255);
    EXPECT_EQ(out.g(), 255);
    EXPECT_EQ(out.b(), 255);
}

TEST(ColorCombine, MutatedStateMatchesReturnedValue) {
    // KNOWN BUG: combine() mutates *this to the *unclamped* gamma-corrected
    // value but returns a separately clamped copy. renderer.cpp calls
    // `pixelColor.combine(spp)` and then uses pixelColor, i.e. the
    // unclamped value, so any radiance > 1 wraps around in the uint8 cast.
    color c(4, 4, 4);
    const color out = c.combine(1);
    EXPECT_TRUE(colorNear(c, out))
        << "object holds " << c.raw_r() << ", returned " << out.raw_r();
}

TEST(ColorCombine, NegativeInputDoesNotProduceNaN) {
    // KNOWN BUG: sqrt of a negative channel yields NaN, and clamp() lets NaN
    // straight through (both comparisons are false). Negative sums happen in
    // practice because color::random() returns negative channels (see
    // ColorRandom.RandomColorHasNonNegativeChannels).
    color c(-0.25f, 0.25f, 0.25f);
    const color out = c.combine(1);
    EXPECT_FALSE(std::isnan(out.raw_r()));
    EXPECT_GE(out.raw_r(), 0.0f);
}

TEST(ColorCombine, ZeroSamplesIsHandled) {
    // Dividing by zero samples is a caller error; pin down that it at least
    // does not crash. (Result is inf then clamped.)
    color c(1, 1, 1);
    const color out = c.combine(0);
    EXPECT_LE(out.raw_r(), 1.0f);
}

// ---------------------------------------------------------------------------
// Random colors
// ---------------------------------------------------------------------------

TEST(ColorRandom, RandomFloatMatchesDocumentedRange) {
    // color::randomFloat() is documented as returning [-1, 1].
    double sum = 0;
    for (int i = 0; i < 100000; ++i) {
        const float f = color::randomFloat();
        ASSERT_GE(f, -1.0f);
        ASSERT_LE(f, 1.0f);
        sum += f;
    }
    EXPECT_NEAR(sum / 100000, 0.0, 0.02);
}

TEST(ColorRandom, RandomColorHasNonNegativeChannels) {
    // KNOWN BUG: color::random() is built from color::randomFloat(), which
    // returns [-1, 1], so roughly half of all random albedos have negative
    // channels. scene.cpp multiplies two of these for diffuse spheres.
    int negative = 0;
    for (int i = 0; i < 1000; ++i) {
        const color c = color::random();
        negative += (c.raw_r() < 0) + (c.raw_g() < 0) + (c.raw_b() < 0);
    }
    EXPECT_EQ(negative, 0);
}

TEST(ColorRandom, RandomRangeIsRespectedAcrossDifferentRanges) {
    // KNOWN BUG: color::randomFloat(min, max) caches a static distribution
    // built from the *first* call's arguments and ignores later ones.
    for (int i = 0; i < 1000; ++i) {
        const color a = color::random(0.5f, 1.0f);
        EXPECT_GE(a.raw_r(), 0.5f);
        EXPECT_LE(a.raw_r(), 1.0f);
    }
    for (int i = 0; i < 1000; ++i) {
        const color b = color::random(0.0f, 0.1f);
        ASSERT_GE(b.raw_g(), 0.0f);
        ASSERT_LE(b.raw_g(), 0.1f) << "range of the previous call was reused";
    }
}

TEST(ColorRandom, RandomColorChannelsAreNotIdentical) {
    const color c = color::random();
    EXPECT_FALSE(c.raw_r() == c.raw_g() && c.raw_g() == c.raw_b());
}

// ---------------------------------------------------------------------------
// Streaming
// ---------------------------------------------------------------------------

TEST(ColorStream, WritesIntegerChannels) {
    std::ostringstream os;
    os << color(1.0f, 0.5f, 0.0f);
    EXPECT_EQ(os.str(), "255 127 0");
}
