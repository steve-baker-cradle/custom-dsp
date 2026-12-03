# ==============================================================================
#  Copyright (c) 2019-2026 CradleApps, LLC - All Rights Reserved
#
#  This file is part of the Cradle Engine. Unauthorised copying and
#  redistribution is strictly prohibited. Proprietary and confidential.
# ==============================================================================

# A Cradle WASM module written in C++. From the Cradle project folder (the parent of this one):
#
#   cmake -S cpp -B build -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
#   cmake --build build                    # builds kijimiCutoffMap.wasm, next to main.lua
#
# The .wasm is written to the Cradle project folder (the parent of this one); add
# -DMODULE_OUTPUT_DIR=<folder> to write it elsewhere. If the Engine DSP SDK isn't
# in its default install location, add -DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>.

cmake_minimum_required (VERSION 3.21)
project (kijimiCutoffMap LANGUAGES NONE)

if (CMAKE_HOST_WIN32)
    set (defaultSdkPath "C:/Users/Public/Documents/Cradle/Engine DSP SDK")
else()
    set (defaultSdkPath "/Users/Shared/Cradle/Engine DSP SDK")
endif()

set (CRADLE_DSP_SDK_PATH "${defaultSdkPath}" CACHE PATH "Where the Engine DSP SDK is installed")
set (MODULE_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "Where to write the .wasm file")

if (NOT EXISTS "${CRADLE_DSP_SDK_PATH}/cmake/CradleWasmModule.cmake")
    message (FATAL_ERROR "Engine DSP SDK not found at '${CRADLE_DSP_SDK_PATH}': set CRADLE_DSP_SDK_PATH")
endif()

include ("${CRADLE_DSP_SDK_PATH}/cmake/CradleWasmModule.cmake")

add_cradle_wasm_module (kijimiCutoffMap
    SOURCES kijimiCutoffMap.cpp
    OUTPUT_DIRECTORY "${MODULE_OUTPUT_DIR}")
