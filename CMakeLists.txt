# Builds every custom DSP module in this repository. Each module's .wasm is written
# to its own Cradle project folder, next to its main.lua.
#
#   cmake -S . -B build -G Ninja -DWASI_SDK_PATH=<wasi-sdk>
#   cmake --build build                    # builds every module
#   cmake --build build --target <module>  # builds just one
#
# If the Engine DSP SDK isn't in its default install location, add
# -DCRADLE_DSP_SDK_PATH=<Engine DSP SDK>.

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

# add_dsp_module (<folder>)
#
# Builds <folder>/<folder>.wasm from every .cpp in <folder>/cpp, as a target named <folder>.
# Headers in <folder>/cpp are dependencies, so editing one rebuilds the module.
# Re-run the configure step (or just build: the globs re-check) after adding or removing files.
function (add_dsp_module folder)
    set (moduleDir "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
    set (sourceDir "${moduleDir}/cpp")

    file (GLOB sources CONFIGURE_DEPENDS "${sourceDir}/*.cpp")
    file (GLOB headers CONFIGURE_DEPENDS "${sourceDir}/*.h" "${sourceDir}/*.hpp")

    if (NOT sources)
        message (FATAL_ERROR "add_dsp_module (${folder}): no .cpp files in ${sourceDir}")
    endif()

    add_cradle_wasm_module (${folder}
        SOURCES ${sources}
        INCLUDE_DIRS "${sourceDir}"
        DEPENDS ${headers}
        OUTPUT_DIRECTORY "${moduleDir}")
endfunction()

add_dsp_module (kijimiCutoffMap)
