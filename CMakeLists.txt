# Builds every custom DSP module in this repository. Each module's .wasm is written
# to its own Cradle project folder, next to its main.lua.
#
#   cmake -S . -B build -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
#   cmake --build build
#
# If the Engine DSP SDK isn't in its default install location, add
# -DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>.

cmake_minimum_required (VERSION 3.21)
project (CradleCustomDsp LANGUAGES NONE)

add_subdirectory (kijimiCutoffMap/cpp kijimiCutoffMap)
