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

    file (GLOB testSources CONFIGURE_DEPENDS "${moduleDir}/test/*.cpp")

    if (testSources)
        add_dsp_module_tests (${folder} "${sources}" "${testSources}" "${sourceDir}" "${headers}")
    endif()
endfunction()

#==============================================================================
# Tests
#
# A module with a <folder>/test folder gets a <folder>Tests target: every .cpp in
# <folder>/test, plus the module's own sources, built with wasi-sdk into a WASI
# command module (<build>/<folder>/<folder>Tests.wasm) that uses doctest. Tests
# drive the module through its exported cradle_* functions, as the engine does.
#
# Running them needs wasmtime (https://wasmtime.dev), which isn't downloaded:
# install it and either put it on the PATH or pass -DWASMTIME_EXECUTABLE=<path>.
#
#   cmake --build <build-dir>
#   ctest --test-dir <build-dir> --output-on-failure

set (DOCTEST_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest")

if (NOT EXISTS "${DOCTEST_INCLUDE_DIR}/doctest/doctest.h")
    message (FATAL_ERROR "doctest not found in ${DOCTEST_INCLUDE_DIR}: run 'git submodule update --init'")
endif()

find_program (WASMTIME_EXECUTABLE wasmtime DOC "wasmtime, which runs the module tests")

if (NOT WASMTIME_EXECUTABLE)
    message (STATUS "wasmtime not found: module tests will build but not run (install it from https://wasmtime.dev)")
endif()

enable_testing()

# The module flags, but a command module (with main) instead of a reactor, and with
# debug info kept so failures and traps are readable. Exceptions stay off, as in the
# modules, so a failed REQUIRE ends the test run rather than just its test case.
set (CRADLE_TEST_FLAGS ${CRADLE_WASM_FLAGS})
list (REMOVE_ITEM CRADLE_TEST_FLAGS -mexec-model=reactor -Wl,--strip-debug)
list (APPEND CRADLE_TEST_FLAGS -mexec-model=command -DDOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)

function (add_dsp_module_tests folder moduleSources testSources moduleIncludeDir moduleHeaders)
    set (outputDir "${CMAKE_CURRENT_BINARY_DIR}/${folder}")
    set (output "${outputDir}/${folder}Tests.wasm")

    file (GLOB testHeaders CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/test/*.h")

    add_custom_command (
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${outputDir}"
        COMMAND "${CRADLE_WASI_CLANGXX}" ${CRADLE_TEST_FLAGS}
                "-I${CRADLE_WASM_SDK_INCLUDE_DIR}" -iquote "${CRADLE_WASM_API_INCLUDE_DIR}"
                "-I${moduleIncludeDir}" "-I${DOCTEST_INCLUDE_DIR}"
                -o "${output}" ${moduleSources} ${testSources}
        DEPENDS ${moduleSources} ${testSources} ${moduleHeaders} ${testHeaders}
                "${CRADLE_WASM_API_HEADER}" "${DOCTEST_INCLUDE_DIR}/doctest/doctest.h"
        COMMENT "Compiling ${folder}Tests.wasm with wasi-sdk"
        VERBATIM)

    add_custom_target (${folder}Tests ALL DEPENDS "${output}")

    if (WASMTIME_EXECUTABLE)
        add_test (NAME ${folder}Tests COMMAND "${WASMTIME_EXECUTABLE}" run "${output}")
    endif()
endfunction()

add_dsp_module (kijimiCutoffMap)
add_dsp_module (signMap)
