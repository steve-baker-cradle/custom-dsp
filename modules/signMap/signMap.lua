--** Cradle Engine config **--
-- Runs the signMap DSP module (`signMap.wasm`, built from cpp/ into this folder) in an
-- `audio.CustomDSP` node, driven by a slow bipolar LFO, with controls for its positive,
-- negative and zero values and meters on its input and output. Open this file in the Engine.
return {
    root = "main.lua",
    projectType = "AudioPluginApp",
    buildStandalone = true,
    buildVST3 = true,
    buildAU = true,
    buildAAX = true,

    name = "Sign Map",
    version = "0.0.1.0",
    companyName = "My Company",
    bundleIdentifier = "com.mycompany.signMap",
    manufacturerCode = "Myco",
    pluginCode = "Sgnm",
}
