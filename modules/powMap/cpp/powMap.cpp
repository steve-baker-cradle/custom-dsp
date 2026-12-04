// Outputs the base raised to the power of each input sample, in base 2, e or 10:
//
//   output = base ^ input
//
// The output is always a finite, normal float: NaN is treated as 0 (giving 1),
// and the input is clamped so that the output stays between about 2^-125.5 and
// 2^127.5 (for base 2, an input from -125.5 to 127.49).
//
// The module is stateless, and is meant to run in a CustomDSP node with controlRate
// on, which processes only two samples a block: so it uses libm one sample at a
// time. powMapSIMD does the same four samples at a time, for audio rate.

#include <array>
#include <cmath>
#include <string_view>
#include "CradleWasmModule.h"

namespace
{
    struct PowBase
    {
        float (*pow) (float);

        // The input range that keeps the result a finite, normal float: base^x from
        // 2^-125.5 to 2^127.49
        float minInput;
        float maxInput;

        /** log2Base is log2(base) */
        static constexpr PowBase make (float (*pow) (float), double log2Base) noexcept
        {
            return {pow, float (-125.5 / log2Base), float (127.49 / log2Base)};
        }
    };

    constexpr double log2e = 1.442695040888963407359924681001892137;
    constexpr double log2of10 = 3.321928094887362347870319429489390175;
} // namespace

class powMap
{
public:
    static constexpr std::string_view name = "Pow Map";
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
            for (auto& x : channel)
                x = base.pow (std::isnan (x) ? 0.0f : std::fmin (std::fmax (x, base.minInput), base.maxInput));
    }

private:
    // In the same order as Base
    static constexpr std::array powBases {
        PowBase::make ([] (float x) { return std::exp2 (x); }, 1.0),
        PowBase::make ([] (float x) { return std::exp (x); }, log2e),
        PowBase::make ([] (float x) { return std::pow (10.0f, x); }, log2of10),
    };

    cradle::wasm::ParameterValues<Parameter, parameters> values;
    PowBase powBase = powBases[static_cast<std::size_t> (Base::e)];
};

CRADLE_WASM_MODULE (powMap)
