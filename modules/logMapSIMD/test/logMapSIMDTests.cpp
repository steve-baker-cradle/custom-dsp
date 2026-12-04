// Tests for the logMapSIMD module, driven through its exported cradle_* functions
// as the engine drives it. The module keeps one global instance, so every test
// starts by preparing it and setting its parameter.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#include "WasmModuleApi.h"

namespace
{
    constexpr int baseIndex = 0;

    enum Base
    {
        two,
        e,
        ten,
    };

    constexpr double sampleRate = 48000.0;
    constexpr int maxBlockSize = 256;

    // The largest error allowed against log in double precision, in ULP of the result
    constexpr double maxUlpError = 2.5;

    constexpr auto smallestNormal = std::numeric_limits<float>::min();
    constexpr auto largest = std::numeric_limits<float>::max();
    constexpr auto infinity = std::numeric_limits<float>::infinity();
    constexpr auto quietNaN = std::numeric_limits<float>::quiet_NaN();

    void prepare (Base base)
    {
        cradle_prepare (sampleRate, maxBlockSize);
        cradle_set_parameter (baseIndex, float (base));
        cradle_reset();
    }

    double lnOfBase (Base base)
    {
        return base == two ? std::log (2.0) : (base == e ? 1.0 : std::log (10.0));
    }

    double reference (double x, Base base) { return std::log (x) / lnOfBase (base); }

    // Processes input (any length) through both channels, in blocks of at most
    // maxBlockSize, and returns channel 0's output (checking channel 1 matches)
    std::vector<float> process (const std::vector<float>& input)
    {
        std::vector<float> output;
        output.reserve (input.size());

        for (std::size_t start = 0; start < input.size(); start += maxBlockSize)
        {
            const auto size = std::min (input.size() - start, std::size_t (maxBlockSize));

            for (int ch = 0; ch < 2; ++ch)
            {
                auto* in = cradle_get_input_buffer (ch);
                REQUIRE (in != nullptr);
                std::copy_n (input.begin() + std::ptrdiff_t (start), size, in);
            }

            cradle_process (int (size));

            const auto* left = cradle_get_output_buffer (0);
            const auto* right = cradle_get_output_buffer (1);
            REQUIRE (left != nullptr);
            REQUIRE (right != nullptr);
            REQUIRE (std::memcmp (left, right, size * sizeof (float)) == 0);
            output.insert (output.end(), left, left + size);
        }

        return output;
    }

    float processOne (float x) { return process ({x})[0]; }

    // How far result is from the exact value, in ULP of the exact value rounded to float
    double ulpError (float result, double exact)
    {
        const auto rounded = std::abs (float (exact));
        const auto ulp = double (std::nextafter (rounded, infinity) - rounded);
        return std::abs (double (result) - exact) / ulp;
    }

    // Checks every positive normal float from first to last whose bits are a multiple of
    // stride apart, and returns the largest error found
    double measureError (Base base, float first, float last, std::uint32_t stride)
    {
        std::vector<float> input;

        for (auto bits = std::bit_cast<std::uint32_t> (first); bits <= std::bit_cast<std::uint32_t> (last); bits += stride)
            input.push_back (std::bit_cast<float> (bits));

        const auto output = process (input);
        double maxError = 0.0;

        for (std::size_t i = 0; i < input.size(); ++i)
        {
            const auto error = ulpError (output[i], reference (input[i], base));

            if (error > maxError)
                maxError = error;
        }

        return maxError;
    }
} // namespace

//==============================================================================
TEST_CASE ("module info")
{
    CHECK (cradle_get_api_version() == CRADLE_WASM_API_VERSION);

    const auto* info = cradle_get_module_info();
    REQUIRE (info != nullptr);
    CHECK (std::strcmp (info->name, "Log Map SIMD") == 0);
    CHECK (info->max_input_channels == 2);
    CHECK (info->max_output_channels == 2);
    CHECK (info->num_parameters == 1);
    CHECK (info->flags == CRADLE_MODULE_STATELESS);

    SUBCASE ("parameters")
    {
        const auto* base = cradle_get_parameter_info (baseIndex);
        REQUIRE (base != nullptr);

        // Scripts refer to the parameter by this id
        CHECK (std::strcmp (base->id, "base") == 0);
        CHECK (base->type == CRADLE_PARAMETER_CHOICE);
        CHECK (std::strcmp (base->choices, "2|e|10") == 0);
        CHECK (base->min_value == 0.0f);
        CHECK (base->max_value == 2.0f);
        CHECK (base->default_value == float (e));
    }

    SUBCASE ("an index out of range has no info")
    {
        CHECK (cradle_get_parameter_info (-1) == nullptr);
        CHECK (cradle_get_parameter_info (1) == nullptr);
    }
}

TEST_CASE ("processes two channels in place")
{
    cradle_prepare (sampleRate, maxBlockSize);

    CHECK (cradle_get_input_buffer (0) == cradle_get_output_buffer (0));
    CHECK (cradle_get_input_buffer (1) == cradle_get_output_buffer (1));
    CHECK (cradle_get_input_buffer (2) == nullptr);
    CHECK (cradle_get_output_buffer (2) == nullptr);
}

//==============================================================================
TEST_CASE ("log of 1 is exactly 0 in every base")
{
    for (auto base : {two, e, ten})
    {
        prepare (base);
        CHECK (processOne (1.0f) == 0.0f);
    }
}

TEST_CASE ("log2 of a power of two is exact")
{
    prepare (two);

    std::vector<float> input;

    for (int n = -126; n <= 127; ++n)
        input.push_back (std::ldexp (1.0f, n));

    const auto output = process (input);

    for (int n = -126; n <= 127; ++n)
        CHECK (output[std::size_t (n + 126)] == float (n));
}

TEST_CASE ("simple values")
{
    prepare (e);
    CHECK (ulpError (processOne (float (M_E)), 1.0) <= maxUlpError);
    CHECK (ulpError (processOne (0.5f), std::log (0.5)) <= maxUlpError);

    prepare (ten);
    CHECK (ulpError (processOne (10.0f), 1.0) <= maxUlpError);
    CHECK (ulpError (processOne (1000.0f), 3.0) <= maxUlpError);
    CHECK (ulpError (processOne (0.01f), -2.0) <= maxUlpError);

    prepare (two);
    CHECK (ulpError (processOne (3.0f), std::log2 (3.0)) <= maxUlpError);
}

TEST_CASE ("accuracy across every positive normal float")
{
    for (auto base : {two, e, ten})
    {
        CAPTURE (base);
        prepare (base);

        // Densely around 1, where the result is near 0 and the relative error is hardest to keep small
        const auto nearOne = measureError (base, 0.5f, 2.0f, 7);

        // Sparsely across the whole range
        const auto whole = measureError (base, smallestNormal, largest, 1009);

        MESSAGE ("base " << base << ": max error " << nearOne << " ULP in [0.5, 2], " << whole << " ULP overall");
        CHECK (nearOne <= maxUlpError);
        CHECK (whole <= maxUlpError);
    }
}

//==============================================================================
TEST_CASE ("inputs without a finite log give the log of the smallest normal float")
{
    for (auto base : {two, e, ten})
    {
        CAPTURE (base);
        prepare (base);

        const auto floor = processOne (smallestNormal);
        CHECK (ulpError (floor, reference (smallestNormal, base)) <= maxUlpError);

        const auto denormal = std::numeric_limits<float>::denorm_min();

        for (auto x : process ({0.0f, -0.0f, denormal, smallestNormal / 2.0f, -1.0f, -largest, -infinity, quietNaN, -quietNaN}))
            CHECK (x == floor);
    }
}

TEST_CASE ("infinity gives the log of the largest float")
{
    for (auto base : {two, e, ten})
    {
        CAPTURE (base);
        prepare (base);

        const auto ceiling = processOne (largest);
        CHECK (ulpError (ceiling, reference (largest, base)) <= maxUlpError);
        CHECK (processOne (infinity) == ceiling);
        CHECK (std::isfinite (ceiling));
    }
}

TEST_CASE ("each channel is processed on its own")
{
    prepare (two);

    auto* left = cradle_get_input_buffer (0);
    auto* right = cradle_get_input_buffer (1);

    for (int i = 0; i < 8; ++i)
    {
        left[i] = std::ldexp (1.0f, i);
        right[i] = std::ldexp (1.0f, -i);
    }

    cradle_process (8);

    for (int i = 0; i < 8; ++i)
    {
        CHECK (cradle_get_output_buffer (0)[i] == float (i));
        CHECK (cradle_get_output_buffer (1)[i] == float (-i));
    }
}

TEST_CASE ("a block that isn't a multiple of 4 samples is processed exactly to its end")
{
    prepare (two);

    for (int size = 1; size <= 9; ++size)
    {
        CAPTURE (size);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* buffer = cradle_get_input_buffer (ch);
            std::fill (buffer, buffer + 16, 8.0f);
        }

        cradle_process (size);

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* buffer = cradle_get_output_buffer (ch);

            for (int i = 0; i < 16; ++i)
                CHECK (buffer[i] == (i < size ? 3.0f : 8.0f));
        }
    }
}

//==============================================================================
// A stateless module may be processed one sample at a time, in any order, as a
// CustomDSP node with controlRate on does: each sample must give what it gives
// in a whole block.
TEST_CASE ("one sample at a time, in any order, matches a whole block")
{
    for (auto base : { two, e, ten })
    {
        CAPTURE (base);
        prepare (base);

        constexpr int size = 17;
        std::vector<float> input (size);

        for (int i = 0; i < size; ++i)
            input[std::size_t (i)] = 0.01f + 1.37f * float (i * i);

        const auto whole = process (input);

        // 7 is coprime with 17, so this visits every sample once, out of order
        for (int step = 0; step < size; ++step)
        {
            const auto i = std::size_t ((step * 7) % size);
            CAPTURE (i);
            CHECK (processOne (input[i]) == whole[i]);
        }
    }
}

//==============================================================================
TEST_CASE ("a base change applies from the next block")
{
    prepare (two);
    CHECK (processOne (8.0f) == 3.0f);

    cradle_set_parameter (baseIndex, float (ten));
    CHECK (ulpError (processOne (100.0f), 2.0) <= maxUlpError);

    cradle_set_parameter (baseIndex, float (e));
    CHECK (ulpError (processOne (100.0f), std::log (100.0)) <= maxUlpError);
}

TEST_CASE ("reset keeps the base")
{
    prepare (two);
    cradle_reset();
    CHECK (processOne (8.0f) == 3.0f);
}

TEST_CASE ("the host clamps the base to its choices")
{
    SUBCASE ("above the last choice is base 10")
    {
        cradle_prepare (sampleRate, maxBlockSize);
        cradle_set_parameter (baseIndex, 7.0f);
        CHECK (ulpError (processOne (1000.0f), 3.0) <= maxUlpError);
    }

    SUBCASE ("below the first choice is base 2")
    {
        cradle_prepare (sampleRate, maxBlockSize);
        cradle_set_parameter (baseIndex, -3.0f);
        CHECK (processOne (8.0f) == 3.0f);
    }

    SUBCASE ("NaN is the default, base e")
    {
        prepare (two);
        cradle_set_parameter (baseIndex, NAN);
        CHECK (ulpError (processOne (100.0f), std::log (100.0)) <= maxUlpError);
    }
}

TEST_CASE ("a block longer than prepared for is cut to the prepared size")
{
    cradle_prepare (sampleRate, 4);
    cradle_set_parameter (baseIndex, float (two));

    for (int ch = 0; ch < 2; ++ch)
    {
        auto* buffer = cradle_get_input_buffer (ch);
        std::fill (buffer, buffer + 4, 4.0f);
    }

    // Must not touch memory past the 4 prepared samples
    cradle_process (1000);

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 4; ++i)
            CHECK (cradle_get_output_buffer (ch)[i] == 2.0f);
}
