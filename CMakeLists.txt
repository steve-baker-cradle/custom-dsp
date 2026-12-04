# Builds every custom DSP module in this repository. Each module's .wasm is written
# to its own Cradle project folder, next to its main.lua.
#
#   cmake -S . -B build -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
#   cmake --build build                    # builds every module
#   cmake --build build --target <module>  # builds just one
#
# If the Engine DSP SDK isn't in its default install location, add
# -DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>.
#
# The helpers (add_dsp_module and the test setup) are in cmake/helpers.cmake.

cmake_minimum_required (VERSION 3.21)
project (CradleCustomDsp LANGUAGES NONE)

if (CMAKE_HOST_WIN32)
    set (defaultSdkPath "C:/Users/Public/Documents/Cradle/Engine DSP SDK")
else()
    set (defaultSdkPath "/Users/Shared/Cradle/Engine DSP SDK")
endif()

set (CRADLE_DSP_SDK_PATH "${defaultSdkPath}" CACHE PATH "Where the Engine DSP SDK is installed")

if (NOT EXISTS "${CRADLE_DSP_SDK_PATH}/cmake/CradleWasmModule.cmake")
    message (FATAL_ERROR "Engine DSP SDK not found at '${CRADLE_DSP_SDK_PATH}': set CRADLE_DSP_SDK_PATH")
endif()

include ("${CRADLE_DSP_SDK_PATH}/cmake/CradleWasmModule.cmake")
include (cmake/helpers.cmake)

add_dsp_module (kijimiCutoffMap)
add_dsp_module (signMap)
add_dsp_module (logMap)
add_dsp_module (powMap)
add_dsp_module (logMapSIMD)
add_dsp_module (powMapSIMD)
