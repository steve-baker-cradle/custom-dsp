// Outputs the logarithm of each input sample, in base 2, e or 10:
//
//   output = log_base(input)
//
// The output is always finite: an input below the smallest normal float (0,
// negatives, denormals) or NaN is treated as the smallest normal float, 2^-126
// (giving -126, about -87.3 or about -37.9), and +inf as the largest float.
//
// The module is stateless, and is meant to run in a CustomDSP node with controlRate
// on, which processes only two samples a block: so it uses libm one sample at a
// time. logMapSIMD does the same four samples at a time, for audio rate.

#include <array>
#include <cmath>
#include <limits>
#include <string_view>
#include "CradleWasmModule.h"

class logMap
{
public:
    static constexpr std::string_view name = "Log Map";
    static constexpr int maxInputChannels = 2;
    static constexpr int maxOutputChannels = 2;

    // Each output sample depends only on the input sample at the same position and the base
    static constexpr bool stateless = true;

    // The parameters, in the same order as the parameters array; count must stay last
    enum class Parameter
    {
        base,
        count
    };

    // In the same order as the base parameter's choices
    enum class Base
    {
        two,
        e,
        ten,
    };

    // The ids are what a script calls the parameters, so keep them stable
    static constexpr std::array parameters {
        cradle::wasm::choice ({.id = "base", .name = "Base", .choices = "2|e|10", .defaultIndex = 1}),
    };

    void prepare (double, int) {}

    void reset() {}

    void setParameter (Parameter parameter, float value)
    {
        values.set (parameter, value);
        logFunction = logFunctions[static_cast<std::size_t> (values[Parameter::base] + 0.5f)];
    }

    void process (cradle::wasm::AudioBlock<maxOutputChannels> block)
    {
        const auto log = logFunction;

        for (auto channel : block)
            for (auto& x : channel)
                x = log (clamp (x));
    }

private:
    using LogFunction = float (*) (float);

    // In the same order as Base
    static constexpr std::array<LogFunction, 3> logFunctions {
        [] (float x) { return std::log2 (x); },
        [] (float x) { return std::log (x); },
        [] (float x) { return std::log10 (x); },
    };

    // The smallest normal float for anything below it (and NaN), and the largest float for +inf
    static float clamp (float x)
    {
        // fmax and fmin return the other argument when one is NaN
        x = std::fmax (x, std::numeric_limits<float>::min());
        return std::fmin (x, std::numeric_limits<float>::max());
    }

    cradle::wasm::ParameterValues<Parameter, parameters> values;
    LogFunction logFunction = logFunctions[static_cast<std::size_t> (Base::e)];
};

CRADLE_WASM_MODULE (logMap)
