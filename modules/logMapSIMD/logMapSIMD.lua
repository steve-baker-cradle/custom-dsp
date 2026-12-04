--** Cradle Engine config **--
-- Runs the logMapSIMD DSP module (`logMapSIMD.wasm`, built from cpp/ into this folder) in an
-- `audio.CustomDSP` node, driven by a slow unipolar ([0, 1]) LFO, with a control for its base
-- (2, e or 10) and meters on its input and output. Open this file in the Engine.
return {
    root = "main.lua",
    projectType = "AudioPluginApp",
    buildStandalone = true,
    buildVST3 = true,
    buildAU = true,
    buildAAX = true,

    name = "Log Map SIMD",
    version = "0.0.1.0",
    companyName = "My Company",
    bundleIdentifier = "com.mycompany.logMapSIMD",
    manufacturerCode = "Myco",
    pluginCode = "LogS",
}
