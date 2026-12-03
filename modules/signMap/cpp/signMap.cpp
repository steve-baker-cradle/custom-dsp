// Maps each input sample by its sign:
//
//   input > 0:  output = positive
//   input < 0:  output = negative
//   otherwise:  output = zero (for 0, -0 and NaN)

#include "CradleWasmModule.h"

class signMap
{
public:
    static constexpr char name[] = "Sign Map";
    static constexpr int numInputs = 1;
    static constexpr int numOutputs = 1;

    // Indices into parameters[], in the same order
    enum class Parameter
    {
        positive,
        negative,
        zero,
    };

    static const CradleParameterInfo parameters[];

    void prepare (double, int) {}

    void reset() {}

    void setParameter (int index, float value)
    {
        if (index == static_cast<int> (Parameter::positive))
            positive = value;
        else if (index == static_cast<int> (Parameter::negative))
            negative = value;
        else if (index == static_cast<int> (Parameter::zero))
            zero = value;
    }

    void process (float* const* channels, int numSamples)
    {
        auto* samples = channels[0];

        for (int i = 0; i < numSamples; ++i)
        {
            const auto x = samples[i];
            samples[i] = x > 0.0f ? positive : (x < 0.0f ? negative : zero);
        }
    }

private:
    float positive = 1.0f;
    float negative = -1.0f;
    float zero = 0.0f;
};

// The ids are what a script calls the parameters, so keep them stable
const CradleParameterInfo signMap::parameters[] = {
    cradle::wasm::continuousParameter ("positive", "Positive", "", -1.0f, 1.0f, 1.0f),
    cradle::wasm::continuousParameter ("negative", "Negative", "", -1.0f, 1.0f, -1.0f),
    cradle::wasm::continuousParameter ("zero", "Zero", "", -1.0f, 1.0f, 0.0f),
};

CRADLE_WASM_MODULE (signMap)
