This is a selection of custom DSP to use with Cradle Engine.

This repo will be cloned in one of the following environments:

* macOS bare metal
* macOS VM
* Windows bare metal
* Windows VM

On macOS:
Cradle Engine documentation: '/Users/Shared/Cradle/Engine Agent Skill'
Custom DSP SDK: '/Users/Shared/Cradle/Engine DSP SDK'

On Windows:
Cradle Engine documentation: 'C:\Users\Public\Documents\Cradle\Engine Agent Skill'
Custom DSP SDK: 'C:\Users\Public\Documents\Cradle\Engine DSP SDK'

## Building

The top-level `CMakeLists.txt` builds every module. Each module is a folder `<name>/` with its C++ sources in
`<name>/cpp/` (no CMakeLists.txt there), registered with one `add_dsp_module (<name>)` line in the top-level
file. That builds every `.cpp` in `<name>/cpp/` into `<name>/<name>.wasm`, next to its `main.lua`, as a target
named `<name>`.

On macOS, use the `macos` preset from `CMakePresets.json`. It uses Ninja, builds into
`../build-macos-ninja-wasm`, and expects wasi-sdk at `/Users/steve/externaldev/wasi-sdk-34.0-arm64-macos`:

    cmake --preset macos
    cmake --build --preset macos

Without a preset (e.g. on Windows), pass the wasi-sdk location yourself:

    cmake -S . -B <build-dir> -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
    cmake --build <build-dir>

If the Engine DSP SDK isn't at the default location above, add `-DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>`.
