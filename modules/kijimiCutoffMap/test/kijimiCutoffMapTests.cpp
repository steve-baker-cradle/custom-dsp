// Tests for the kijimiCutoffMap module, driven through its exported cradle_*
// functions as the engine drives it. The module keeps one global instance, so
// every test starts by preparing it and setting every parameter.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>
#include "WasmModuleApi.h"

namespace
{
    constexpr int amountIndex = 0;
    constexpr int cutoffIndex = 1;
    constexpr int routingIndex = 2;

    enum Routing
    {
        off = 0,
        up = 1,
        down = 2,
        centre = 3,
    };

    constexpr int numChannels = 2;
    constexpr double sampleRate = 48000.0;
    constexpr int maxBlockSize = 512;

    // The module's smoothing time is 0.02 s
    constexpr int rampLength = 960;

    struct Range
    {
        float min, max;
    };

    void setParameters (Routing routing, float amount, float cutoff)
    {
        cradle_set_parameter (amountIndex, amount);
        cradle_set_parameter (cutoffIndex, cutoff);
        cradle_set_parameter (routingIndex, float (routing));
    }

    // Prepares the module and settles it on the given parameters, with no ramp in progress
    void settle (Routing routing, float amount, float cutoff)
    {
        cradle_prepare (sampleRate, maxBlockSize);
        setParameters (routing, amount, cutoff);
        cradle_reset();
    }

    // Prepares the module settled on silence ([0, 0]), so a following parameter change ramps from there
    void settleSilent()
    {
        settle (off, 0.0f, 0.0f);
    }

    // Processes input (at most maxBlockSize samples) on every channel, returning each channel's output
    std::array<std::vector<float>, numChannels> process (const std::vector<float>& input)
    {
        REQUIRE (int (input.size()) <= maxBlockSize);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* buffer = cradle_get_input_buffer (ch);
            REQUIRE (buffer != nullptr);
            std::copy (input.begin(), input.end(), buffer);
        }

        cradle_process (int (input.size()));

        std::array<std::vector<float>, numChannels> outputs;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* buffer = cradle_get_output_buffer (ch);
            REQUIRE (buffer != nullptr);
            outputs[std::size_t (ch)].assign (buffer, buffer + input.size());
        }

        return outputs;
    }

    // numSamples samples rising evenly from 0 to 1
    std::vector<float> unitRamp (int numSamples)
    {
        std::vector<float> ramp (std::size_t (numSamples), 0.0f);

        for (int i = 0; i < numSamples; ++i)
            ramp[std::size_t (i)] = float (i) / float (numSamples - 1);

        return ramp;
    }

    // Settles on the parameters, maps a 0 to 1 ramp through the module, and checks every
    // channel's output is expected.min + input * (expected.max - expected.min)
    void checkMapsOnto (Routing routing, float amount, float cutoff, Range expected)
    {
        CAPTURE (routing);
        CAPTURE (amount);
        CAPTURE (cutoff);

        settle (routing, amount, cutoff);

        const auto input = unitRamp (101);
        const auto outputs = process (input);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            CAPTURE (ch);
            const auto& output = outputs[std::size_t (ch)];

            CHECK (output.front() == doctest::Approx (expected.min).epsilon (1e-6));
            CHECK (output.back() == doctest::Approx (expected.max).epsilon (1e-6));

            for (std::size_t i = 0; i < input.size(); ++i)
                CHECK (output[i] == doctest::Approx (expected.min + input[i] * (expected.max - expected.min)).epsilon (1e-6));
        }
    }
} // namespace

//==============================================================================
TEST_CASE ("module info")
{
    CHECK (cradle_get_api_version() == CRADLE_WASM_API_VERSION);

    const auto* info = cradle_get_module_info();
    REQUIRE (info != nullptr);
    CHECK (std::strcmp (info->name, "Kijimi Cutoff Map") == 0);
    CHECK (info->max_input_channels == 2);
    CHECK (info->max_output_channels == 2);
    CHECK (info->num_parameters == 3);

    SUBCASE ("parameters")
    {
        const auto* amount = cradle_get_parameter_info (amountIndex);
        const auto* cutoff = cradle_get_parameter_info (cutoffIndex);
        const auto* routing = cradle_get_parameter_info (routingIndex);

        REQUIRE (amount != nullptr);
        REQUIRE (cutoff != nullptr);
        REQUIRE (routing != nullptr);

        // Scripts refer to the parameters by these ids
        CHECK (std::strcmp (amount->id, "amount") == 0);
        CHECK (std::strcmp (cutoff->id, "cutoff") == 0);
        CHECK (std::strcmp (routing->id, "routing") == 0);

        CHECK (amount->type == CRADLE_PARAMETER_CONTINUOUS);
        CHECK (amount->min_value == 0.0f);
        CHECK (amount->max_value == 1.0f);

        CHECK (cutoff->type == CRADLE_PARAMETER_CONTINUOUS);
        CHECK (cutoff->min_value == 0.0f);
        CHECK (cutoff->max_value == 1.0f);

        CHECK (routing->type == CRADLE_PARAMETER_CHOICE);
        CHECK (std::strcmp (routing->choices, "Off|Up|Down|Centre") == 0);
        CHECK (routing->min_value == 0.0f);
        CHECK (routing->max_value == 3.0f);
    }

    SUBCASE ("an index out of range has no info")
    {
        CHECK (cradle_get_parameter_info (-1) == nullptr);
        CHECK (cradle_get_parameter_info (3) == nullptr);
    }
}

TEST_CASE ("processes in place on both channels")
{
    cradle_prepare (sampleRate, maxBlockSize);

    for (int ch = 0; ch < numChannels; ++ch)
        CHECK (cradle_get_input_buffer (ch) == cradle_get_output_buffer (ch));

    CHECK (cradle_get_input_buffer (numChannels) == nullptr);
    CHECK (cradle_get_output_buffer (numChannels) == nullptr);
}

//==============================================================================
TEST_CASE ("Off is silent")
{
    checkMapsOnto (off, 0.0f, 0.0f, {0.0f, 0.0f});
    checkMapsOnto (off, 1.0f, 0.5f, {0.0f, 0.0f});
    checkMapsOnto (off, 0.3f, 1.0f, {0.0f, 0.0f});
}

TEST_CASE ("Up maps onto [k, k + a * (1 - k)]")
{
    checkMapsOnto (up, 0.5f, 0.2f, {0.2f, 0.6f});
    checkMapsOnto (up, 1.0f, 0.0f, {0.0f, 1.0f});
    checkMapsOnto (up, 1.0f, 0.75f, {0.75f, 1.0f});
    checkMapsOnto (up, 0.0f, 0.4f, {0.4f, 0.4f});
}

TEST_CASE ("Down maps onto [k, (1 - a) * k]")
{
    checkMapsOnto (down, 0.5f, 0.8f, {0.8f, 0.4f});
    checkMapsOnto (down, 1.0f, 1.0f, {1.0f, 0.0f});
    checkMapsOnto (down, 1.0f, 0.3f, {0.3f, 0.0f});
    checkMapsOnto (down, 0.0f, 0.6f, {0.6f, 0.6f});
}

TEST_CASE ("Centre maps onto a window of width a around k, kept inside [0, 1]")
{
    SUBCASE ("centred on k")
    {
        checkMapsOnto (centre, 0.4f, 0.5f, {0.3f, 0.7f});
        checkMapsOnto (centre, 0.2f, 0.25f, {0.15f, 0.35f});
        checkMapsOnto (centre, 0.0f, 0.6f, {0.6f, 0.6f});
    }

    SUBCASE ("moved up off 0")
    {
        checkMapsOnto (centre, 0.4f, 0.1f, {0.0f, 0.4f});
        checkMapsOnto (centre, 0.5f, 0.0f, {0.0f, 0.5f});
    }

    SUBCASE ("moved down off 1")
    {
        checkMapsOnto (centre, 0.4f, 0.95f, {0.6f, 1.0f});
        checkMapsOnto (centre, 0.5f, 1.0f, {0.5f, 1.0f});
    }

    SUBCASE ("full width")
    {
        checkMapsOnto (centre, 1.0f, 0.5f, {0.0f, 1.0f});
        checkMapsOnto (centre, 1.0f, 0.1f, {0.0f, 1.0f});
        checkMapsOnto (centre, 1.0f, 0.9f, {0.0f, 1.0f});
    }
}

TEST_CASE ("a [0, 1] input always maps inside [0, 1]")
{
    const auto input = unitRamp (21);

    for (auto routing : {off, up, down, centre})
    {
        for (int ai = 0; ai <= 10; ++ai)
        {
            for (int ki = 0; ki <= 10; ++ki)
            {
                const auto amount = float (ai) / 10.0f;
                const auto cutoff = float (ki) / 10.0f;
                CAPTURE (routing);
                CAPTURE (amount);
                CAPTURE (cutoff);

                settle (routing, amount, cutoff);

                for (const auto& output : process (input))
                {
                    for (auto sample : output)
                    {
                        CHECK (sample >= 0.0f);
                        CHECK (sample <= 1.0f + 1e-6f);
                    }
                }
            }
        }
    }
}

//==============================================================================
TEST_CASE ("parameter changes ramp linearly over 20 ms")
{
    settleSilent();

    // Up, amount 1, cutoff 0 is [0, 1]: with an input of 1, the output is the range's max
    setParameters (up, 1.0f, 0.0f);

    std::vector<float> output;

    SUBCASE ("in one large block, then the rest")
    {
        for (int done = 0; done < rampLength + 100; done += maxBlockSize)
        {
            const auto n = std::min (maxBlockSize, rampLength + 100 - done);
            const auto block = process (std::vector<float> (std::size_t (n), 1.0f));
            output.insert (output.end(), block[0].begin(), block[0].end());
        }
    }

    SUBCASE ("in small blocks")
    {
        for (int done = 0; done < rampLength + 100; done += 32)
        {
            const auto n = std::min (32, rampLength + 100 - done);
            const auto block = process (std::vector<float> (std::size_t (n), 1.0f));
            output.insert (output.end(), block[0].begin(), block[0].end());
        }
    }

    REQUIRE (output.size() == std::size_t (rampLength + 100));

    // Sample i (from 0) has taken i + 1 steps of 1 / rampLength
    for (int i = 0; i < rampLength; ++i)
    {
        CAPTURE (i);
        CHECK (output[std::size_t (i)] == doctest::Approx (float (i + 1) / float (rampLength)).epsilon (1e-4));
    }

    // Lands exactly on the target, and stays there
    for (int i = rampLength - 1; i < int (output.size()); ++i)
    {
        CAPTURE (i);
        CHECK (output[std::size_t (i)] == 1.0f);
    }
}

TEST_CASE ("the ramp length follows the sample rate")
{
    cradle_prepare (96000.0, maxBlockSize);
    setParameters (off, 0.0f, 0.0f);
    cradle_reset();

    setParameters (up, 1.0f, 0.0f);

    std::vector<float> output;

    for (int done = 0; done < 2 * rampLength; done += maxBlockSize)
    {
        const auto n = std::min (maxBlockSize, 2 * rampLength - done);
        const auto block = process (std::vector<float> (std::size_t (n), 1.0f));
        output.insert (output.end(), block[0].begin(), block[0].end());
    }

    // 0.02 s at 96 kHz is twice as many samples
    CHECK (output[std::size_t (rampLength - 1)] == doctest::Approx (0.5f).epsilon (1e-4));
    CHECK (output[std::size_t (2 * rampLength - 2)] < 1.0f);
    CHECK (output[std::size_t (2 * rampLength - 1)] == 1.0f);
}

TEST_CASE ("a change mid-ramp ramps from where the range has got to")
{
    settleSilent();
    setParameters (up, 1.0f, 0.0f);

    // Halfway up to 1
    auto block = process (std::vector<float> (std::size_t (rampLength / 2), 1.0f));
    CHECK (block[0].back() == doctest::Approx (0.5f).epsilon (1e-4));

    // Back down to silence: a fresh ramp of rampLength samples from 0.5 down to 0
    setParameters (off, 1.0f, 0.0f);
    block = process (std::vector<float> (std::size_t (rampLength / 2), 1.0f));
    CHECK (block[0].front() == doctest::Approx (0.5f - 0.5f / float (rampLength)).epsilon (1e-4));
    CHECK (block[0].back() == doctest::Approx (0.25f).epsilon (1e-4));

    block = process (std::vector<float> (std::size_t (rampLength / 2), 1.0f));
    CHECK (block[0].back() == 0.0f);
}

TEST_CASE ("reset jumps straight to the target range")
{
    settleSilent();
    setParameters (up, 1.0f, 0.0f);
    cradle_reset();

    const auto output = process (std::vector<float> (8, 1.0f));

    for (auto sample : output[0])
        CHECK (sample == 1.0f);
}

//==============================================================================
TEST_CASE ("the host clamps parameter values to their ranges")
{
    SUBCASE ("amount and cutoff above 1")
    {
        // As Up, amount 1, cutoff 1: [1, 1]
        settle (up, 2.0f, 5.0f);
        CHECK (process ({0.0f, 0.5f, 1.0f})[0] == std::vector<float> {1.0f, 1.0f, 1.0f});
    }

    SUBCASE ("amount and cutoff below 0")
    {
        // As Centre, amount 0, cutoff 0: [0, 0]
        settle (centre, -1.0f, -1.0f);
        CHECK (process ({0.0f, 0.5f, 1.0f})[0] == std::vector<float> {0.0f, 0.0f, 0.0f});
    }

    SUBCASE ("routing above Centre")
    {
        settle (Routing (7), 0.4f, 0.5f);
        const auto output = process ({0.0f, 1.0f})[0];
        CHECK (output[0] == doctest::Approx (0.3f));
        CHECK (output[1] == doctest::Approx (0.7f));
    }

    SUBCASE ("NaN becomes the default")
    {
        // amount and cutoff default to 0, so Up gives [0, 0]
        settle (up, NAN, NAN);
        CHECK (process ({0.0f, 0.5f, 1.0f})[0] == std::vector<float> {0.0f, 0.0f, 0.0f});
    }
}

TEST_CASE ("routing rounds to the nearest choice")
{
    cradle_prepare (sampleRate, maxBlockSize);
    cradle_set_parameter (amountIndex, 0.5f);
    cradle_set_parameter (cutoffIndex, 0.2f);

    SUBCASE ("1.4 is Up")
    {
        cradle_set_parameter (routingIndex, 1.4f);
        cradle_reset();
        const auto output = process ({0.0f, 1.0f})[0];
        CHECK (output[0] == doctest::Approx (0.2f));
        CHECK (output[1] == doctest::Approx (0.6f));
    }

    SUBCASE ("1.6 is Down")
    {
        cradle_set_parameter (routingIndex, 1.6f);
        cradle_reset();
        const auto output = process ({0.0f, 1.0f})[0];
        CHECK (output[0] == doctest::Approx (0.2f));
        CHECK (output[1] == doctest::Approx (0.1f));
    }
}

TEST_CASE ("a block longer than prepared for is cut to the prepared size")
{
    cradle_prepare (sampleRate, 4);
    setParameters (up, 1.0f, 0.0f);
    cradle_reset();

    auto* buffer = cradle_get_input_buffer (0);
    std::fill (buffer, buffer + 4, 0.5f);

    // Must not touch memory past the 4 prepared samples
    cradle_process (1000);

    for (int i = 0; i < 4; ++i)
        CHECK (cradle_get_output_buffer (0)[i] == doctest::Approx (0.5f));
}
