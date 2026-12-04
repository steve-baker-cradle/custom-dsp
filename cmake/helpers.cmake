# Helpers for building this repository's DSP modules and their tests. Include it from the
# top-level CMakeLists.txt, after the Engine DSP SDK's CradleWasmModule.cmake, then call
# add_dsp_module (<folder>) once per module.

get_filename_component (DSP_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

# Headers shared by the modules (e.g. SimdMath.h), on every module's include path
set (DSP_COMMON_DIR "${DSP_REPO_ROOT}/common")
file (GLOB DSP_COMMON_HEADERS CONFIGURE_DEPENDS "${DSP_COMMON_DIR}/*.h")

#==============================================================================
# add_dsp_module (<folder>)
#
# Builds modules/<folder>/<folder>.wasm from every .cpp in modules/<folder>/cpp, as a
# target named <folder>. Headers in modules/<folder>/cpp and in common/ are on the include
# path and are dependencies, so editing one rebuilds the module. If the module has a modules/<folder>/test folder, also adds its
# tests (see add_dsp_module_tests below).
#
# Re-run the configure step (or just build: the globs re-check) after adding or removing files.
function (add_dsp_module folder)
    set (moduleDir "${DSP_REPO_ROOT}/modules/${folder}")
    set (sourceDir "${moduleDir}/cpp")

    file (GLOB sources CONFIGURE_DEPENDS "${sourceDir}/*.cpp")
    file (GLOB headers CONFIGURE_DEPENDS "${sourceDir}/*.h" "${sourceDir}/*.hpp")

    if (NOT sources)
        message (FATAL_ERROR "add_dsp_module (${folder}): no .cpp files in ${sourceDir}")
    endif()

    add_cradle_wasm_module (${folder}
        SOURCES ${sources}
        INCLUDE_DIRS "${sourceDir}" "${DSP_COMMON_DIR}"
        DEPENDS ${headers} ${DSP_COMMON_HEADERS}
        OUTPUT_DIRECTORY "${moduleDir}")

    file (GLOB testSources CONFIGURE_DEPENDS "${moduleDir}/test/*.cpp")

    if (testSources)
        add_dsp_module_tests (${folder} "${sources}" "${testSources}" "${sourceDir}" "${headers}")
    endif()
endfunction()

#==============================================================================
# Tests
#
# A module with a modules/<folder>/test folder gets a <folder>Tests target: every .cpp
# in it, plus the module's own sources, built with wasi-sdk into a WASI command module
# (<build>/<folder>/<folder>Tests.wasm) that uses doctest. Tests drive the module
# through its exported cradle_* functions, as the engine does.
#
# Running them needs wasmtime (https://wasmtime.dev), which isn't downloaded:
# install it and either put it on the PATH or pass -DWASMTIME_EXECUTABLE=<path>.
#
#   cmake --build <build-dir>
#   ctest --test-dir <build-dir> --output-on-failure

set (DOCTEST_INCLUDE_DIR "${DSP_REPO_ROOT}/third-party/doctest")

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

# add_dsp_module_tests (<folder> <module sources> <test sources> <module include dir> <module headers>)
#
# Called by add_dsp_module for a module with tests.
function (add_dsp_module_tests folder moduleSources testSources moduleIncludeDir moduleHeaders)
    set (outputDir "${CMAKE_BINARY_DIR}/${folder}")
    set (output "${outputDir}/${folder}Tests.wasm")

    file (GLOB testHeaders CONFIGURE_DEPENDS "${DSP_REPO_ROOT}/modules/${folder}/test/*.h")

    add_custom_command (
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${outputDir}"
        COMMAND "${CRADLE_WASI_CLANGXX}" ${CRADLE_TEST_FLAGS}
                "-I${CRADLE_WASM_SDK_INCLUDE_DIR}" -iquote "${CRADLE_WASM_API_INCLUDE_DIR}"
                "-I${moduleIncludeDir}" "-I${DSP_COMMON_DIR}" "-I${DOCTEST_INCLUDE_DIR}"
                -o "${output}" ${moduleSources} ${testSources}
        DEPENDS ${moduleSources} ${testSources} ${moduleHeaders} ${testHeaders} ${DSP_COMMON_HEADERS}
                "${CRADLE_WASM_API_HEADER}" "${DOCTEST_INCLUDE_DIR}/doctest/doctest.h"
        COMMENT "Compiling ${folder}Tests.wasm with wasi-sdk"
        VERBATIM)

    add_custom_target (${folder}Tests ALL DEPENDS "${output}")

    if (WASMTIME_EXECUTABLE)
        add_test (NAME ${folder}Tests COMMAND "${WASMTIME_EXECUTABLE}" run "${output}")
    endif()
endfunction()
