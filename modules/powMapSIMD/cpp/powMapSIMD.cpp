// Outputs the base raised to the power of each input sample, in base 2, e or 10:
//
//   output = base ^ input
//
// The output is always a finite, normal float: NaN is treated as 0 (giving 1),
// and the input is clamped so that the output stays between about 2^-125.5 and
// 2^127.5 (for base 2, an input from -125.5 to 127.49).
//
// The work is done four samples at a time with SIMD (see common/SimdMath.h).
//
// The module is stateless, so a CustomDSP node can also run it with controlRate
// on, but then it processes only two samples a block: powMap does the same without
// SIMD, for control rate.

#include <array>
#include <string_view>
#include "CradleWasmModule.h"
#include "SimdMath.h"

class powMapSIMD
{
public:
    static constexpr std::string_view name = "Pow Map SIMD";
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
        powBase = powBases[static_cast<std::size_t> (values[Parameter::base] + 0.5f)];
    }

    void process (cradle::wasm::AudioBlock<maxOutputChannels> block)
    {
        const auto base = powBase;

        for (auto channel : block)
            dsp::simd::transform (channel, [&] (v128_t x) { return dsp::simd::pow (x, base); });
    }

private:
    static constexpr std::array powBases {
        dsp::simd::PowBase::fromLn (dsp::simd::ln2),
        dsp::simd::PowBase::fromLn (1.0),
        dsp::simd::PowBase::fromLn (dsp::simd::ln10),
    };

    cradle::wasm::ParameterValues<Parameter, parameters> values;
    dsp::simd::PowBase powBase = powBases[static_cast<std::size_t> (Base::e)];
};

CRADLE_WASM_MODULE (powMapSIMD)
