---------------------------------------------------------------------------------
-- Copyright (c) 2019-2026 CradleApps, LLC - All Rights Reserved
--
-- This file is part of the Cradle Engine. Unauthorised copying and
-- redistribution is strictly prohibited. Proprietary and confidential.
---------------------------------------------------------------------------------

-- Runs the kijimiCutoffMap module (cpp/kijimiCutoffMap.cpp) in a CustomDSP node, driven by a slow
-- LFO, with meters on its input and output.
--
-- Build the module from the repository root (it writes kijimiCutoffMap.wasm into this folder), then open
-- "kijimiCutoffMap.lua" in the Engine:
--
--   cmake --build <build-dir> --target kijimiCutoffMap
--
-- The CustomDSP node binds each parameter.Number declared on it to the module parameter with
-- the same id, and logs an error for any declared parameter the module doesn't have. The
-- parameters below match cpp/kijimiCutoffMap.cpp (amount, cutoff and routing): when you change your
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

local moduleFile = "kijimiCutoffMap.wasm"

-----------------------------------------------------------------------------------------------------------------------
-- The module's parameters. Ranges and defaults are the module's own; a script may narrow a
-- range, but not widen it.

local function continuous(id, name, min, max, default, toText, curve)
    return {id = id, name = name, min = min, max = max, defaultValue = default, toText = toText, curve = curve}
end

-- A toggle or choice: its values are 0 to #labels - 1
local function choice(id, name, labels, default)
    local exposed = {}
    for i = 1, #labels do
        exposed[i] = i - 1
    end

    return {id = id, name = name, exposed = exposed, defaultValue = default,
            toText = audioText.formatter.choice(labels), labels = labels, isChoice = true}
end

local parameters = {
    continuous("amount", "Amount", 0, 1, 1, audioText.formatter.unit(2, "")),
    continuous("cutoff", "Cutoff", 0, 1, 0.5, audioText.formatter.unit(2, "")),
    choice("routing", "Routing", {"Off", "Up", "Down", "Centre"}, 3),
}

-----------------------------------------------------------------------------------------------------------------------
local function makeCustomDSP()
    local props = {}

    for _, p in ipairs(parameters) do
        props[p.id] = parameter.Number {
            name = p.name,
            min = p.min,
            max = p.max,
            exposed = p.exposed,
            defaultValue = p.defaultValue,
            curve = p.curve,
            toText = p.toText,
        }
    end

    return audio.CustomDSP(props)
end

local function SampleMeter()
    return audio.BasicMeter {meteringMode = "sample", meterOutLeft = audio.MeteredValue {}}
end

-- A slow LFO drives the module so the meters show its [0, 1] -> [min, max] mapping. The module's output is a
-- control signal, not audio, so it only goes to a meter: the plugin's own audio passes straight through.
app.audio = audio.AudioGraph {
    lfo = audio.LFO {waveform = "sine", seconds = 4},
    kijimiCutoffMap = makeCustomDSP(),
    inputMeter = SampleMeter(),
    outputMeter = SampleMeter(),
    audio.Cable {from = "lfo.unipolar", to = "kijimiCutoffMap.audioIn"},
    audio.Cable {from = "lfo.unipolar", to = "inputMeter.audioIn"},
    audio.Cable {from = "kijimiCutoffMap.audioOut", to = "outputMeter.audioIn"},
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

-- Toggles and choices: one button per label. A Button draws its own "on" state; the text colour makes it clearer.
local selectedTextColor = 0xff4fc3a1
local unselectedTextColor = 0xffe7f1f4

local function RadioGroup(props)
    local rows = {}
    for i = 1, #props.labels do
        rows[i] = layout.ratio(1)
    end
    rows[#rows + 1] = 20

    local group = ui.Frame {
        gridRows = rows,
        gridColumns = 1,
        gridGap = 4,
        nameField = ui.TextField { fontSize = 15, gridRow = #rows, value = props.name },
    }

    local buttons = {}

    for i, label in ipairs(props.labels) do
        local button = ui.Button { gridRow = i, text = label, fontSize = 13, cornerRadius = 4 }
        button:onChange("value", group, function()
            button.textColor = button.value == 1 and selectedTextColor or unselectedTextColor
        end).callNow()

        buttons[i] = button
        group["option" .. i] = button
    end

    function group:bind(param)
        local map = {}
        for i, button in ipairs(buttons) do
            map[param.exposed[i]] = button
        end
        bind.radioButtons(param, map)
    end

    props.labels = nil
    return ui.mergeCommon(group, props)
end

-- A vertical bar from a centre line to the value, over [0, 1] (0 at the bottom, 1 at the top). The centre line
-- is at 0.5, or follows a parameter's value if bind is given one.
local function UnitMeter(props)
    local meter = ui.Frame {
        gridRows = {layout.ratio(1), 20, 20},
        gridColumns = 1,
        track = ui.Frame {
            gridRow = 1,
            backgroundColor = 0xff22292b,
            fill = ui.Rectangle { backgroundColor = 0xff4fc3a1 },
            midMarker = ui.Rectangle { backgroundColor = 0xff9aa5a8, zIndex = 1 },
        },
        nameField = ui.TextField { fontSize = 15, gridRow = 2, value = props.name },
        valueField = ui.TextField { fontSize = 15, gridRow = 3 },
    }

    function meter:bind(meteredValue, centreParam)
        local function clamp01(x)
            return math.max(0, math.min(x or 0, 1))
        end

        local function redraw()
            local value = clamp01(meteredValue.value)
            local centre = centreParam and clamp01(centreParam.value) or 0.5
            local track = self.track
            local centreY = track.height * (1 - centre)
            local top = track.height * (1 - value)

            track.midMarker.x, track.midMarker.width = 0, track.width
            track.midMarker.y, track.midMarker.height = centreY - 1, 2
            track.fill.x, track.fill.width = track.width * 0.2, track.width * 0.6
            track.fill.y = math.min(top, centreY)
            track.fill.height = math.abs(top - centreY)
            self.valueField.value = string.format("%.2f", value)
        end

        meteredValue:onChange("value", self, redraw).callNow()

        if centreParam then
            centreParam:onChange("value", self, redraw)
        end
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
        input = UnitMeter { gridColumn = 1, name = "LFO In" },
        output = UnitMeter { gridColumn = 2, name = "Out" },
    },
}

app.view.meters.input:bind(app.audio.inputMeter.meterOutLeft)

local node = app.audio.kijimiCutoffMap

app.view.meters.output:bind(app.audio.outputMeter.meterOutLeft, node.cutoff)

for i, p in ipairs(parameters) do
    local makeControl = p.isChoice and RadioGroup or DialWithLabel
    local control = makeControl {
        x = (i - 1) * controlWidth,
        y = 0,
        width = controlWidth,
        height = controlHeight,
        name = p.name,
        labels = p.labels,
    }
    app.view.controls[p.id] = control

    if p.isChoice then
        control:bind(node[p.id])
    else
        bind.continuous(node[p.id], control.control)
        bind.valueLabel(node[p.id], control.valueField)
    end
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
            app.view.hint.value = "Build the kijimiCutoffMap CMake target, then reload the project."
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
