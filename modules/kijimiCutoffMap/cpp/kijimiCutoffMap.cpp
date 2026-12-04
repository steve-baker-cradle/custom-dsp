//==============================================================================
// Copyright (c) 2019-2026 CradleApps, LLC - All Rights Reserved
//
// This file is part of the Cradle Engine. Unauthorised copying and
// redistribution is strictly prohibited. Proprietary and confidential.
//==============================================================================

// Scales a [0, 1] input signal to a [min, max] range set by the amount (a),
// cutoff (k) and routing parameters:
//
//   routing Off:    [0, 0], so the output is silent
//   routing Up:     [k, k + a * (1 - k)], from k up towards 1
//   routing Down:   [k, (1 - a) * k], from k down towards 0
//   routing Centre: [c - a / 2, c + a / 2], a window of width a centred on
//                   c = k, with c moved as needed to keep the window inside [0, 1]
//
// output = min + input * (max - min)

#include <algorithm>
#include <array>
#include <string_view>
#include "CradleWasmModule.h"

class kijimiCutoffMap
{
public:
    static constexpr std::string_view name = "Kijimi Cutoff Map";
    static constexpr int maxInputChannels = 2;
    static constexpr int maxOutputChannels = 2;

    // The parameters, in the same order as the parameters array; count must stay last
    enum class Parameter
    {
        amount,
        cutoff,
        routing,
        count
    };

    enum class Routing
    {
        off,
        up,
        down,
        centre,
    };

    // The ids are what a script calls the parameters, so keep them stable
    static constexpr std::array parameters {
        cradle::wasm::continuous ({.id = "amount", .name = "Amount", .min = 0.0f, .max = 1.0f, .defaultValue = 0.0f}),
        cradle::wasm::continuous ({.id = "cutoff", .name = "Cutoff", .min = 0.0f, .max = 1.0f, .defaultValue = 0.0f}),
        cradle::wasm::choice ({.id = "routing", .name = "Routing", .choices = "Off|Up|Down|Centre", .defaultIndex = 0}),
    };

    // How long the range takes to reach new parameter values, whatever the block size
    static constexpr double smoothingSeconds = 0.02;

    void prepare (double sampleRate, int)
    {
        rampLength = std::max (1, static_cast<int> (sampleRate * smoothingSeconds + 0.5));
        reset();
    }

    void reset()
    {
        currentMin = targetMin;
        currentMax = targetMax;
        rampRemaining = 0;
    }

    void setParameter (Parameter parameter, float value)
    {
        switch (parameter)
        {
            case Parameter::amount:  amount = value; break;
            case Parameter::cutoff:  cutoff = value; break;
            case Parameter::routing: routing = static_cast<Routing> (static_cast<int> (value + 0.5f)); break;
            case Parameter::count:   break;
        }

        updateRange();
    }

    void process (cradle::wasm::AudioBlock<maxOutputChannels> block)
    {
        for (int i = 0; i < block.getNumSamples(); ++i)
        {
            advanceRamp();

            for (auto channel : block)
                channel[std::size_t (i)] = currentMin + channel[std::size_t (i)] * (currentMax - currentMin);
        }
    }

private:
    void advanceRamp()
    {
        if (rampRemaining == 0)
            return;

        if (--rampRemaining == 0)
        {
            // Land exactly on the target, whatever rounding the steps gathered
            currentMin = targetMin;
            currentMax = targetMax;
        }
        else
        {
            currentMin += minStep;
            currentMax += maxStep;
        }
    }

    // Starts a linear ramp from the current range to the target over rampLength samples
    void updateRange()
    {
        computeTargetRange();

        minStep = (targetMin - currentMin) / float (rampLength);
        maxStep = (targetMax - currentMax) / float (rampLength);
        rampRemaining = rampLength;
    }

    void computeTargetRange()
    {
        const auto a = amount;
        const auto k = cutoff;

        switch (routing)
        {
            case Routing::up:
                targetMin = k;
                targetMax = k + a * (1.0f - k);
                break;

            case Routing::down:
                targetMin = k;
                targetMax = (1.0f - a) * k;
                break;

            case Routing::centre:
            {
                const auto centre = std::min (std::max (k, a / 2.0f), 1.0f - a / 2.0f);
                targetMin = centre - a / 2.0f;
                targetMax = centre + a / 2.0f;
                break;
            }

            default:
                targetMin = 0.0f;
                targetMax = 0.0f;
                break;
        }
    }

    float amount = 0.0f;
    float cutoff = 0.0f;
    Routing routing = Routing::off;

    float targetMin = 0.0f, targetMax = 0.0f;
    float currentMin = 0.0f, currentMax = 0.0f;
    float minStep = 0.0f, maxStep = 0.0f;
    int rampLength = 1;
    int rampRemaining = 0;
};

CRADLE_WASM_MODULE (kijimiCutoffMap)
