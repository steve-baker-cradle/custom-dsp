// Tests for the signMap module, driven through its exported cradle_* functions
// as the engine drives it. The module keeps one global instance, so every test
// starts by preparing it and setting every parameter.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>
#include "WasmModuleApi.h"

namespace
{
    constexpr int positiveIndex = 0;
    constexpr int negativeIndex = 1;
    constexpr int zeroIndex = 2;

    constexpr double sampleRate = 48000.0;
    constexpr int maxBlockSize = 256;

    void prepare (float positive, float negative, float zero)
    {
        cradle_prepare (sampleRate, maxBlockSize);
        cradle_set_parameter (positiveIndex, positive);
        cradle_set_parameter (negativeIndex, negative);
        cradle_set_parameter (zeroIndex, zero);
        cradle_reset();
    }

    // Prepares with the parameters at their defaults, as the host sends them
    void prepareWithDefaults()
    {
        prepare (cradle_get_parameter_info (positiveIndex)->default_value,
                 cradle_get_parameter_info (negativeIndex)->default_value,
                 cradle_get_parameter_info (zeroIndex)->default_value);
    }

    // Processes input (at most maxBlockSize samples) and returns the output
    std::vector<float> process (const std::vector<float>& input)
    {
        REQUIRE (int (input.size()) <= maxBlockSize);

        auto* in = cradle_get_input_buffer (0);
        REQUIRE (in != nullptr);
        std::copy (input.begin(), input.end(), in);

        cradle_process (int (input.size()));

        const auto* out = cradle_get_output_buffer (0);
        REQUIRE (out != nullptr);
        return {out, out + input.size()};
    }
} // namespace

//==============================================================================
TEST_CASE ("module info")
{
    CHECK (cradle_get_api_version() == CRADLE_WASM_API_VERSION);

    const auto* info = cradle_get_module_info();
    REQUIRE (info != nullptr);
    CHECK (std::strcmp (info->name, "Sign Map") == 0);
    CHECK (info->max_input_channels == 1);
    CHECK (info->max_output_channels == 1);
    CHECK (info->num_parameters == 3);

    SUBCASE ("parameters")
    {
        const auto* positive = cradle_get_parameter_info (positiveIndex);
        const auto* negative = cradle_get_parameter_info (negativeIndex);
        const auto* zero = cradle_get_parameter_info (zeroIndex);

        REQUIRE (positive != nullptr);
        REQUIRE (negative != nullptr);
        REQUIRE (zero != nullptr);

        // Scripts refer to the parameters by these ids
        CHECK (std::strcmp (positive->id, "positive") == 0);
        CHECK (std::strcmp (negative->id, "negative") == 0);
        CHECK (std::strcmp (zero->id, "zero") == 0);

        CHECK (positive->type == CRADLE_PARAMETER_CONTINUOUS);
        CHECK (positive->default_value == 1.0f);
        CHECK (positive->min_value == -1.0f);
        CHECK (positive->max_value == 1.0f);

        CHECK (negative->type == CRADLE_PARAMETER_CONTINUOUS);
        CHECK (negative->default_value == -1.0f);
        CHECK (negative->min_value == -1.0f);
        CHECK (negative->max_value == 1.0f);

        CHECK (zero->type == CRADLE_PARAMETER_CONTINUOUS);
        CHECK (zero->default_value == 0.0f);
        CHECK (zero->min_value == -1.0f);
        CHECK (zero->max_value == 1.0f);
    }

    SUBCASE ("an index out of range has no info")
    {
        CHECK (cradle_get_parameter_info (-1) == nullptr);
        CHECK (cradle_get_parameter_info (3) == nullptr);
    }
}

TEST_CASE ("processes one channel in place")
{
    cradle_prepare (sampleRate, maxBlockSize);

    CHECK (cradle_get_input_buffer (0) == cradle_get_output_buffer (0));
    CHECK (cradle_get_input_buffer (1) == nullptr);
    CHECK (cradle_get_output_buffer (1) == nullptr);
}

//==============================================================================
TEST_CASE ("with the defaults, the output is the input's sign")
{
    prepareWithDefaults();

    CHECK (process ({0.5f, -0.5f, 0.0f, 1.0f, -1.0f, 1e-30f, -1e-30f})
           == std::vector<float> {1.0f, -1.0f, 0.0f, 1.0f, -1.0f, 1.0f, -1.0f});
}

TEST_CASE ("a positive input outputs the positive value")
{
    prepare (0.25f, -0.75f, 0.5f);

    const auto denormal = std::numeric_limits<float>::denorm_min();
    const auto infinity = std::numeric_limits<float>::infinity();

    for (auto x : process ({denormal, 1e-30f, 0.001f, 0.5f, 1.0f, 2.0f, 1000.0f, infinity}))
        CHECK (x == 0.25f);
}

TEST_CASE ("a negative input outputs the negative value")
{
    prepare (0.25f, -0.75f, 0.5f);

    const auto denormal = std::numeric_limits<float>::denorm_min();
    const auto infinity = std::numeric_limits<float>::infinity();

    for (auto x : process ({-denormal, -1e-30f, -0.001f, -0.5f, -1.0f, -2.0f, -1000.0f, -infinity}))
        CHECK (x == -0.75f);
}

TEST_CASE ("zero and negative zero output the zero value")
{
    prepare (0.25f, -0.75f, 0.5f);
    CHECK (process ({0.0f, -0.0f}) == std::vector<float> {0.5f, 0.5f});

    SUBCASE ("with zero at its default of 0, the output is +0")
    {
        prepare (0.25f, -0.75f, 0.0f);

        for (auto x : process ({0.0f, -0.0f}))
        {
            CHECK (x == 0.0f);
            CHECK_FALSE (std::signbit (x));
        }
    }
}

TEST_CASE ("NaN, being neither above nor below 0, outputs the zero value")
{
    prepare (0.25f, -0.75f, 0.5f);

    const auto nan = std::numeric_limits<float>::quiet_NaN();
    CHECK (process ({nan, -nan}) == std::vector<float> {0.5f, 0.5f});
}

TEST_CASE ("each sample is mapped on its own")
{
    prepare (0.6f, -0.2f, 0.1f);

    std::vector<float> input (maxBlockSize);
    std::vector<float> expected (maxBlockSize);

    for (int i = 0; i < maxBlockSize; ++i)
    {
        // Cycles through positive, zero and negative
        const auto x = float ((i % 3) - 1) * float (i + 1) / float (maxBlockSize);
        input[std::size_t (i)] = x;
        expected[std::size_t (i)] = x > 0.0f ? 0.6f : (x < 0.0f ? -0.2f : 0.1f);
    }

    CHECK (process (input) == expected);
}

TEST_CASE ("the parameters can take any value in their range, in any order")
{
    SUBCASE ("swapped")
    {
        prepare (-1.0f, 1.0f, 0.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {-1.0f, 1.0f, 0.0f});
    }

    SUBCASE ("zero above positive")
    {
        prepare (0.2f, -0.2f, 1.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.2f, -0.2f, 1.0f});
    }

    SUBCASE ("zero below negative")
    {
        prepare (0.2f, -0.2f, -1.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.2f, -0.2f, -1.0f});
    }

    SUBCASE ("all the same")
    {
        prepare (0.3f, 0.3f, 0.3f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.3f, 0.3f, 0.3f});
    }

    SUBCASE ("all zero")
    {
        prepare (0.0f, 0.0f, 0.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.0f, 0.0f, 0.0f});
    }
}

TEST_CASE ("a parameter change applies from the next block")
{
    prepare (1.0f, -1.0f, 0.0f);
    CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {1.0f, -1.0f, 0.0f});

    cradle_set_parameter (positiveIndex, 0.5f);
    CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.5f, -1.0f, 0.0f});

    cradle_set_parameter (negativeIndex, -0.25f);
    CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.5f, -0.25f, 0.0f});

    cradle_set_parameter (zeroIndex, 0.75f);
    CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.5f, -0.25f, 0.75f});
}

TEST_CASE ("reset keeps the parameter values")
{
    prepare (0.4f, -0.6f, 0.2f);
    cradle_reset();
    CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {0.4f, -0.6f, 0.2f});
}

//==============================================================================
TEST_CASE ("the host clamps parameter values to their ranges")
{
    SUBCASE ("above 1")
    {
        prepare (5.0f, 2.0f, 3.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {1.0f, 1.0f, 1.0f});
    }

    SUBCASE ("below -1")
    {
        prepare (-3.0f, -10.0f, -2.0f);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {-1.0f, -1.0f, -1.0f});
    }

    SUBCASE ("NaN becomes the default")
    {
        prepare (0.5f, 0.5f, 0.5f);
        cradle_set_parameter (positiveIndex, NAN);
        cradle_set_parameter (negativeIndex, NAN);
        cradle_set_parameter (zeroIndex, NAN);
        CHECK (process ({0.5f, -0.5f, 0.0f}) == std::vector<float> {1.0f, -1.0f, 0.0f});
    }
}

TEST_CASE ("a block longer than prepared for is cut to the prepared size")
{
    cradle_prepare (sampleRate, 4);
    cradle_set_parameter (positiveIndex, 0.5f);
    cradle_set_parameter (negativeIndex, -0.5f);
    cradle_set_parameter (zeroIndex, 0.0f);

    auto* buffer = cradle_get_input_buffer (0);
    std::fill (buffer, buffer + 4, 0.9f);

    // Must not touch memory past the 4 prepared samples
    cradle_process (1000);

    for (int i = 0; i < 4; ++i)
        CHECK (cradle_get_output_buffer (0)[i] == 0.5f);
}
