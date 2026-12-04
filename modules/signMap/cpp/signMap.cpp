// Maps each input sample by its sign:
//
//   input > 0:  output = positive
//   input < 0:  output = negative
//   otherwise:  output = zero (for 0, -0 and NaN)

#include <array>
#include <string_view>
#include "CradleWasmModule.h"

class signMap
{
public:
    static constexpr std::string_view name = "Sign Map";
    static constexpr int maxInputChannels = 1;
    static constexpr int maxOutputChannels = 1;

    // The parameters, in the same order as the parameters array; count must stay last
    enum class Parameter
    {
        positive,
        negative,
        zero,
        count
    };

    // The ids are what a script calls the parameters, so keep them stable
    static constexpr std::array parameters {
        cradle::wasm::continuous ({.id = "positive", .name = "Positive", .min = -1.0f, .max = 1.0f, .defaultValue = 1.0f}),
        cradle::wasm::continuous ({.id = "negative", .name = "Negative", .min = -1.0f, .max = 1.0f, .defaultValue = -1.0f}),
        cradle::wasm::continuous ({.id = "zero", .name = "Zero", .min = -1.0f, .max = 1.0f, .defaultValue = 0.0f}),
    };

    void prepare (double, int) {}

    void reset() {}

    void setParameter (Parameter parameter, float value)
    {
        values.set (parameter, value);
    }

    void process (cradle::wasm::AudioBlock<maxOutputChannels> block)
    {
        const auto positive = values[Parameter::positive];
        const auto negative = values[Parameter::negative];
        const auto zero = values[Parameter::zero];

        for (auto& x : block[0])
            x = x > 0.0f ? positive : (x < 0.0f ? negative : zero);
    }

private:
    cradle::wasm::ParameterValues<Parameter, parameters> values;
};

CRADLE_WASM_MODULE (signMap)
