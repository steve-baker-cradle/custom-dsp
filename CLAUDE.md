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

The top-level `CMakeLists.txt` builds every module, using the helpers in `cmake/helpers.cmake`. Each module
is a folder `modules/<name>/` with its C++ sources in `modules/<name>/cpp/` (no CMakeLists.txt there),
registered with one `add_dsp_module (<name>)` line in the top-level file. Headers shared by several modules
(such as `SimdMath.h`, SIMD log and pow) live in `common/`, which is on every module's include path. That builds every `.cpp` in
`modules/<name>/cpp/` into `modules/<name>/<name>.wasm`, next to its `main.lua`, as a target named `<name>`.

On macOS, use the `macos` preset from `CMakePresets.json`. It uses Ninja, builds into
`../build-macos-ninja-wasm`, and expects wasi-sdk at `/Users/steve/externaldev/wasi-sdk-34.0-arm64-macos`:

    cmake --preset macos
    cmake --build --preset macos

Without a preset (e.g. on Windows), pass the wasi-sdk location yourself:

    cmake -S . -B <build-dir> -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
    cmake --build <build-dir>

If the Engine DSP SDK isn't at the default location above, add `-DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>`.

On a Windows VM, use the `windows-vm` preset (wasi-sdk at `C:\working\wasi-sdk-34.0-x86_64-windows`).

## Tests

A module with a `modules/<name>/test/` folder also gets a `<name>Tests` target: every `.cpp` in it
plus the module's own sources, built with wasi-sdk into a WASI command module
(`<build-dir>/<name>/<name>Tests.wasm`) using doctest. Tests drive the module through its exported
`cradle_*` functions, as the engine does. Exceptions stay off, as in the modules, so a failed `REQUIRE`
ends the whole run.

doctest is a git submodule in `third-party/doctest`; after cloning, run `git submodule update --init`.

Running the tests needs wasmtime (https://wasmtime.dev), which the build does not download: install it
and put it on the PATH, or pass `-DWASMTIME_EXECUTABLE=<path>`. Without it the tests still build, but
CTest has nothing to run. Then:

    cmake --build --preset <preset>
    ctest --test-dir <build-dir> --output-on-failure
