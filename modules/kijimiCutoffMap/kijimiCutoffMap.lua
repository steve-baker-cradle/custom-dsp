--** Cradle Engine config **--
-- Runs the kijimiCutoffMap DSP module (`kijimiCutoffMap.wasm`, built from cpp/ into this
-- folder) in an `audio.CustomDSP` node, driven by a slow LFO, with controls for its amount,
-- cutoff and routing and meters on its input and output. Open this file in the Engine.
return {
    root = "main.lua",
    projectType = "AudioPluginApp",
    buildStandalone = true,
    buildVST3 = true,
    buildAU = true,
    buildAAX = true,

    name = "Kijimi Cutoff Map",
    version = "0.0.1.0",
    companyName = "My Company",
    bundleIdentifier = "com.mycompany.kijimiCutoffMap",
    manufacturerCode = "Myco",
    pluginCode = "Kcmp",
}
