---------------------------------------------------------------------------------
-- Copyright (c) 2019-2026 CradleApps, LLC - All Rights Reserved
--
-- This file is part of the Cradle Engine. Unauthorised copying and
-- redistribution is strictly prohibited. Proprietary and confidential.
---------------------------------------------------------------------------------

-- Runs the signMap module (cpp/signMap.cpp) in a CustomDSP node, driven by a slow bipolar LFO,
-- with meters on its input and output, both over [-1, 1].
--
-- Build the module from the repository root (it writes signMap.wasm into this folder), then open
-- "signMap.lua" in the Engine:
--
--   cmake --build <build-dir> --target signMap
--
-- The CustomDSP node binds each parameter.Number declared on it to the module parameter with
-- the same id, and logs an error for any declared parameter the module doesn't have. The
-- parameters below match cpp/signMap.cpp (positive, negative and zero): when you change your
-- module's parameters, change them here to match.

-----------------------------------------------------------------------------------------------------------------------
local app = require("cradle.app")
local audio = require("cradle.audio")
local audioText = require("cradle.audio.text")
local bind = require("cradle.ui.bind")
local layout = require("cradle.ui.layout")
local parameter = require("cradle.audio.parameter")
local scan = require("cradle.media.scan")
local ui = require("cradle.ui")

local moduleFile = "signMap.wasm"

-----------------------------------------------------------------------------------------------------------------------
-- The module's parameters. Ranges and defaults are the module's own; a script may narrow a
-- range, but not widen it.

local parameters = {
    {id = "positive", name = "Positive", min = -1, max = 1, defaultValue = 1},
    {id = "negative", name = "Negative", min = -1, max = 1, defaultValue = -1},
    {id = "zero", name = "Zero", min = -1, max = 1, defaultValue = 0},
}

-----------------------------------------------------------------------------------------------------------------------
local function makeCustomDSP()
    local props = {}

    for _, p in ipairs(parameters) do
        props[p.id] = parameter.Number {
            name = p.name,
            min = p.min,
            max = p.max,
            defaultValue = p.defaultValue,
            toText = audioText.formatter.unit(2, ""),
        }
    end

    return audio.CustomDSP(props)
end

local function SampleMeter()
    return audio.BasicMeter {meteringMode = "sample", meterOutLeft = audio.MeteredValue {}}
end

-- A slow bipolar LFO drives the module so the meters show its sign -> value mapping. The module's output is a
-- control signal, not audio, so it only goes to a meter: the plugin's own audio passes straight through.
app.audio = audio.AudioGraph {
    lfo = audio.LFO {waveform = "sine", seconds = 4},
    signMap = makeCustomDSP(),
    inputMeter = SampleMeter(),
    outputMeter = SampleMeter(),
    audio.Cable {from = "lfo.bipolar", to = "signMap.audioIn"},
    audio.Cable {from = "lfo.bipolar", to = "inputMeter.audioIn"},
    audio.Cable {from = "signMap.audioOut", to = "outputMeter.audioIn"},
    audio.Cable {from = "audioIn", to = "audioOut"},
}

-----------------------------------------------------------------------------------------------------------------------
local controlWidth = 110
local controlHeight = 125

local function DialWithLabel(props)
    local dial = ui.Frame {
        gridRows = {layout.ratio(1), 20, 20},
        gridColumns = 1,
        control = ui.Dial { gridRow = 1 },
        nameField = ui.TextField { fontSize = 15, gridRow = 2, value = props.name },
        valueField = ui.TextField { fontSize = 15, gridRow = 3, editable = true },
    }

    return ui.mergeCommon(dial, props)
end

-- A vertical bar from the 0 line (half way up) to the value, over [-1, 1] (-1 at the bottom, 1 at the top).
local function BipolarMeter(props)
    local meter = ui.Frame {
        gridRows = {layout.ratio(1), 20, 20},
        gridColumns = 1,
        track = ui.Frame {
            gridRow = 1,
            backgroundColor = 0xff22292b,
            fill = ui.Rectangle { backgroundColor = 0xff4fc3a1 },
            zeroMarker = ui.Rectangle { backgroundColor = 0xff9aa5a8, zIndex = 1 },
        },
        nameField = ui.TextField { fontSize = 15, gridRow = 2, value = props.name },
        valueField = ui.TextField { fontSize = 15, gridRow = 3 },
    }

    function meter:bind(meteredValue)
        local function redraw()
            local value = math.max(-1, math.min(meteredValue.value or 0, 1))
            local track = self.track
            local zeroY = track.height / 2
            local valueY = track.height * (1 - value) / 2

            track.zeroMarker.x, track.zeroMarker.width = 0, track.width
            track.zeroMarker.y, track.zeroMarker.height = zeroY - 1, 2
            track.fill.x, track.fill.width = track.width * 0.2, track.width * 0.6
            track.fill.y = math.min(valueY, zeroY)
            track.fill.height = math.abs(valueY - zeroY)
            self.valueField.value = string.format("%.2f", value)
        end

        meteredValue:onChange("value", self, redraw).callNow()
    end

    return ui.mergeCommon(meter, props)
end

app.view = ui.Frame {
    width = 600,
    height = 250,
    backgroundColor = 0xff121211,
    status = ui.TextField {
        x = 25,
        y = 25,
        width = 550,
        height = 22,
        fontSize = 15,
        textColor = 0xffe7f1f4,
        justify = "left",
        value = "Looking for " .. moduleFile .. "...",
    },
    hint = ui.TextField {
        x = 25,
        y = 50,
        width = 550,
        height = 22,
        fontSize = 13,
        textColor = 0xff9aa5a8,
        justify = "left",
    },
    controls = ui.Frame {
        x = 25,
        y = 100,
        width = controlWidth * #parameters,
        height = controlHeight,
    },
    meters = ui.Frame {
        x = 25 + controlWidth * #parameters + 20,
        y = 100,
        width = 200,
        height = controlHeight,
        gridRows = 1,
        gridColumns = 2,
        gridGap = 10,
        input = BipolarMeter { gridColumn = 1, name = "LFO In" },
        output = BipolarMeter { gridColumn = 2, name = "Out" },
    },
}

app.view.meters.input:bind(app.audio.inputMeter.meterOutLeft)
app.view.meters.output:bind(app.audio.outputMeter.meterOutLeft)

local node = app.audio.signMap

for i, p in ipairs(parameters) do
    local control = DialWithLabel {
        x = (i - 1) * controlWidth,
        y = 0,
        width = controlWidth,
        height = controlHeight,
        name = p.name,
    }
    app.view.controls[p.id] = control

    bind.continuous(node[p.id], control.control)
    bind.valueLabel(node[p.id], control.valueField)
end

-----------------------------------------------------------------------------------------------------------------------
-- Load the module only once it's found, so a project without one shows how to build it
-- rather than logging that the file is missing.

scan.register("module", {
    wildcard = {moduleFile},

    initialized = function(result)
        local product = result[app.info.bundleIdentifier]
        local found = product and product.factory and product.factory[1]

        if found then
            node.modelFile = found.path
            app.view.status.value = "Running " .. moduleFile
            app.view.hint.value = "After rebuilding it, reload the project."
        else
            app.view.status.value = moduleFile .. " isn't in this project's folder"
            app.view.hint.value = "Build it with cmake --build <build-dir> --target signMap, then reload the project."
        end
    end
})

-----------------------------------------------------------------------------------------------------------------------
function app.snapshot.make()
    local values = {}

    for _, p in ipairs(parameters) do
        values[p.id] = node[p.id].value
    end

    return {values = values}, {}
end

function app.snapshot.apply(data)
    local saved = data.values or {}

    for _, p in ipairs(parameters) do
        if type(saved[p.id]) == "number" then
            node[p.id].value = saved[p.id]
        end
    end

    return true
end

return app
