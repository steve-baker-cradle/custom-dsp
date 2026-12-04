// Outputs the logarithm of each input sample, in base 2, e or 10:
//
//   output = log_base(input)
//
// The output is always finite: an input below the smallest normal float (0,
// negatives, denormals) or NaN is treated as the smallest normal float, 2^-126
// (giving -126, about -87.3 or about -37.9), and +inf as the largest float.
//
// The work is done four samples at a time with SIMD (see common/SimdMath.h).
//
// The module is stateless, so a CustomDSP node can also run it with controlRate
// on, but then it processes only two samples a block: logMap does the same without
// SIMD, for control rate.

#include <array>
#include <string_view>
#include "CradleWasmModule.h"
#include "SimdMath.h"

class logMapSIMD
{
public:
    static constexpr std::string_view name = "Log Map SIMD";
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
        logBase = logBases[static_cast<std::size_t> (values[Parameter::base] + 0.5f)];
    }

    void process (cradle::wasm::AudioBlock<maxOutputChannels> block)
    {
        const auto base = logBase;

        for (auto channel : block)
            dsp::simd::transform (channel, [&] (v128_t x) { return dsp::simd::log (x, base); });
    }

private:
    static constexpr std::array logBases {
        dsp::simd::LogBase::fromLn (dsp::simd::ln2),
        dsp::simd::LogBase::fromLn (1.0),
        dsp::simd::LogBase::fromLn (dsp::simd::ln10),
    };

    cradle::wasm::ParameterValues<Parameter, parameters> values;
    dsp::simd::LogBase logBase = logBases[static_cast<std::size_t> (Base::e)];
};

CRADLE_WASM_MODULE (logMapSIMD)
