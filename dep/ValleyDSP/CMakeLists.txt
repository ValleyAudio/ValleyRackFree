cmake_minimum_required(VERSION 3.16)
project(ValleyDSP LANGUAGES CXX)

option(VALLEY_SIMD_SCALAR "Force portable scalar SIMD fallback backend" OFF)
option(VALLEY_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(VALLEY_BUILD_TESTS "Build ValleyDSP unit tests" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(VALLEYDSP_ROM_NAMES
    ADD_BANK1
    ADD_BANK2
    ADD_BANK3
    ADD_BANK4
    ADD_SAW
    ADD_SINE
    ADD_SQR
    ALTOSAX
    AM_HARM
    BASIC
    BITCRUSH1
    BITCRUSH2
    BI_PULSE
    CELLO_1
    CELLO_2
    CHIP_1
    CHIP_2
    CHIRP
    DISTORT
    EBASS
    FM1
    FM2
    FM3
    FM4
    FOLD_SINE
    GMTRY_1
    GMTRY_2
    GMTRY_3
    GRIT
    LINEAR
    OBOE
    OPAL
    OVERTONE1
    OVERTONE2
    PIANO
    PLAITS_1
    PLAITS_2
    PLAITS_3
    PLUCK
    PWM
    REED
    RESO_SAW
    RESO_SQR
    SAW_GAP1
    SAW_GAP2
    SAW_PHASE
    SINE_HARM
    SWEEPHARM
    SYMMETRY
    TEE_EKS
    THEREMIN
    TWO_OPFM1
    TWO_OPFM2
    TWO_OP_RAND
    VIDEOGAME
    VIOLIN
    VOICE_1
    VOICE_2
    VOICE_3
    VOICE_4
    VOICE_5
    VOICE_6
    VOX_MACH
    XFADE
)

set(VALLEYDSP_ROM_GEN_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_rom.py")
set(VALLEYDSP_ROM_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/rom")
set(VALLEYDSP_ROM_SOURCES)

foreach(ROM_NAME IN LISTS VALLEYDSP_ROM_NAMES)
    set(ROM_BIN "${CMAKE_CURRENT_SOURCE_DIR}/rom/${ROM_NAME}.bin")
    set(ROM_CPP "${VALLEYDSP_ROM_GEN_DIR}/${ROM_NAME}.cpp")
    add_custom_command(
        OUTPUT "${ROM_CPP}"
        COMMAND "${Python3_EXECUTABLE}" "${VALLEYDSP_ROM_GEN_SCRIPT}" "${ROM_BIN}" "${ROM_CPP}"
        DEPENDS "${ROM_BIN}" "${VALLEYDSP_ROM_GEN_SCRIPT}"
        COMMENT "Generating wavetable ROM C++ source for ${ROM_NAME}"
        VERBATIM
    )
    list(APPEND VALLEYDSP_ROM_SOURCES "${ROM_CPP}")
endforeach()

add_library(ValleyDSP_ROM STATIC ${VALLEYDSP_ROM_SOURCES})
target_compile_features(ValleyDSP_ROM PRIVATE cxx_std_17)

set(VALLEYDSP_SOURCES
    src/rom/WavetableROM.cpp
)

add_library(ValleyDSP STATIC ${VALLEYDSP_SOURCES})

target_compile_features(ValleyDSP PUBLIC cxx_std_17)

target_include_directories(ValleyDSP PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(ValleyDSP PUBLIC ValleyDSP_ROM)

if(VALLEY_SIMD_SCALAR)
    target_compile_definitions(ValleyDSP PUBLIC VALLEY_SIMD_SCALAR=1)
endif()

if(MSVC)
    target_compile_options(ValleyDSP_ROM PRIVATE /W4)
    target_compile_options(ValleyDSP PRIVATE /W4)
else()
    target_compile_options(ValleyDSP_ROM PRIVATE -Wall -Wextra)
    target_compile_options(ValleyDSP PRIVATE -Wall -Wextra)
endif()

if(VALLEY_ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(ValleyDSP_ROM PUBLIC /fsanitize=address)
        target_compile_options(ValleyDSP PUBLIC /fsanitize=address)
    else()
        set(VALLEY_SANITIZER_FLAGS
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_compile_options(ValleyDSP_ROM PUBLIC ${VALLEY_SANITIZER_FLAGS})
        target_link_options(ValleyDSP_ROM PUBLIC ${VALLEY_SANITIZER_FLAGS})
        target_compile_options(ValleyDSP PUBLIC ${VALLEY_SANITIZER_FLAGS})
        target_link_options(ValleyDSP PUBLIC ${VALLEY_SANITIZER_FLAGS})
    endif()
endif()

if(VALLEY_BUILD_TESTS)
    enable_testing()

    add_executable(valleydsp_tests
        tests/test_main.cpp
        tests/test_smoke.cpp
        tests/test_rom.cpp
        tests/test_simd_core.cpp
        tests/test_simd_utilities.cpp
    )

    target_link_libraries(valleydsp_tests PRIVATE ValleyDSP)

    target_compile_definitions(valleydsp_tests PRIVATE
        VALLEYDSP_ROM_DIR="${CMAKE_CURRENT_SOURCE_DIR}/rom"
        VALLEYDSP_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
    )

    target_include_directories(valleydsp_tests SYSTEM PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party
    )

    if(MSVC)
        target_compile_options(valleydsp_tests PRIVATE /W4)
    else()
        target_compile_options(valleydsp_tests PRIVATE -Wall -Wextra)
    endif()

    add_test(NAME valleydsp_tests COMMAND valleydsp_tests)

    # -------------------------------------------------------------------------
    # TEMPORARY Phase 2 Pre-Refactor Golden Baseline Targets
    # Links unmodified ValleyRackFree/src/ scalar DSP to capture/verify golden
    # fixtures before extraction. Scheduled for retirement in Phase 4 / 6.6.
    # Kept strictly separate from standalone ValleyDSP and valleydsp_tests.
    # -------------------------------------------------------------------------
    set(VALLEY_LEGACY_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
    if(EXISTS "${VALLEY_LEGACY_SRC_DIR}/utilities/Utilities.cpp")
        set(VALLEY_LEGACY_SCALAR_SOURCES
            "${VALLEY_LEGACY_SRC_DIR}/utilities/Utilities.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/timers/Metronome.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/timers/Oneshot.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OnePoleFilters.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OTAFilter.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/fx/DiodeRingMod.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/modulation/LinearEnvelope.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Plateau/Dattorro.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Topograph/TopographPatternGenerator.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Dexter/Chords.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Dexter/DexterRoutingMatrix.cpp"
        )

        # Match ValleyRackFree Makefile (-D NDEBUG) for legacy OnePoleFilters.cpp,
        # whose pre-refactor OnePoleLPFilter::setCutoffFreq asserts on member
        # cutoffFreq (> 0) before assigning newCutoffFreq.
        set_source_files_properties(
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OnePoleFilters.cpp"
            PROPERTIES COMPILE_DEFINITIONS "NDEBUG"
        )

        add_executable(valley_golden_legacy_scalar
            tests/test_main.cpp
            tests/test_golden_scalar.cpp
            ${VALLEY_LEGACY_SCALAR_SOURCES}
        )

        target_compile_features(valley_golden_legacy_scalar PRIVATE cxx_std_17)

        target_include_directories(valley_golden_legacy_scalar PRIVATE
            "${VALLEY_LEGACY_SRC_DIR}"
        )

        target_include_directories(valley_golden_legacy_scalar SYSTEM PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party"
        )

        target_compile_definitions(valley_golden_legacy_scalar PRIVATE
            VALLEYDSP_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
        )

        if(VALLEY_SIMD_SCALAR)
            target_compile_definitions(valley_golden_legacy_scalar PRIVATE VALLEY_SIMD_SCALAR=1)
        endif()

        if(MSVC)
            set_source_files_properties(tests/test_golden_scalar.cpp PROPERTIES COMPILE_OPTIONS "/W4")
        else()
            set_source_files_properties(tests/test_golden_scalar.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
        endif()

        if(VALLEY_ENABLE_SANITIZERS)
            if(MSVC)
                target_compile_options(valley_golden_legacy_scalar PRIVATE /fsanitize=address)
            else()
                target_compile_options(valley_golden_legacy_scalar PRIVATE ${VALLEY_SANITIZER_FLAGS})
                target_link_options(valley_golden_legacy_scalar PRIVATE ${VALLEY_SANITIZER_FLAGS})
            endif()
        endif()

        add_test(NAME valley_golden_legacy_scalar COMMAND valley_golden_legacy_scalar)
    endif()

    # -------------------------------------------------------------------------
    # TEMPORARY Phase 2.2 Pre-Refactor SIMD DSP Golden Baseline Target
    # Links unmodified ValleyRackFree/src/ vectorized DSP + ValleyDSP (ROM) and
    # temporarily adds Rack SDK headers strictly for pre-port SIMDUtilities /
    # VecLoopingADSR capture. Guarded so standalone builds never fail if
    # RACK_DIR is absent. Scheduled for retirement in Phase 5 / 6.6.
    # -------------------------------------------------------------------------
    set(VALLEY_RACK_DIR "" CACHE PATH
        "Path to VCV Rack SDK (temporary Phase 2.2 legacy SIMD golden capture only)")
    set(_VALLEY_RACK_DIR_RESOLVED "${VALLEY_RACK_DIR}")
    if(NOT _VALLEY_RACK_DIR_RESOLVED)
        if(DEFINED ENV{RACK_DIR} AND NOT "$ENV{RACK_DIR}" STREQUAL "")
            set(_VALLEY_RACK_DIR_RESOLVED "$ENV{RACK_DIR}")
        elseif(DEFINED ENV{HOME} AND EXISTS "$ENV{HOME}/Dev/Rack-SDK/include/rack.hpp")
            set(_VALLEY_RACK_DIR_RESOLVED "$ENV{HOME}/Dev/Rack-SDK")
        endif()
    endif()

    if(EXISTS "${VALLEY_LEGACY_SRC_DIR}/simd/SIMDUtilities.hpp"
       AND EXISTS "${_VALLEY_RACK_DIR_RESOLVED}/include/rack.hpp"
       AND EXISTS "${_VALLEY_RACK_DIR_RESOLVED}/include/simd/sse_mathfun_extension.h")
        set(VALLEY_LEGACY_SIMD_SOURCES
            "${VALLEY_LEGACY_SRC_DIR}/utilities/Utilities.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/VecOnePoleFilters.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/VecOTAFilter.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/fx/VecDiodeRingMod.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/modulation/VecLoopingADSR.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/shaping/Shaper.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/generators/QuadOsc.cpp"
        )

        add_executable(valley_golden_legacy_simd
            tests/test_main.cpp
            tests/test_golden_simd_dsp.cpp
            ${VALLEY_LEGACY_SIMD_SOURCES}
        )

        target_compile_features(valley_golden_legacy_simd PRIVATE cxx_std_17)

        target_link_libraries(valley_golden_legacy_simd PRIVATE ValleyDSP)

        target_include_directories(valley_golden_legacy_simd SYSTEM PRIVATE
            "${VALLEY_LEGACY_SRC_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party"
            "${_VALLEY_RACK_DIR_RESOLVED}/include"
            "${_VALLEY_RACK_DIR_RESOLVED}/dep/include"
        )

        target_compile_definitions(valley_golden_legacy_simd PRIVATE
            VALLEYDSP_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
        )

        if(MSVC)
            set_source_files_properties(tests/test_golden_simd_dsp.cpp PROPERTIES COMPILE_OPTIONS "/W4")
        else()
            set_source_files_properties(tests/test_golden_simd_dsp.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
        endif()

        add_test(NAME valley_golden_legacy_simd COMMAND valley_golden_legacy_simd)
    endif()

    # -------------------------------------------------------------------------
    # TEMPORARY Phase 2.3 Pre-Refactor Module-Level Engines Golden Target
    # Links unmodified ValleyRackFree/src/ DSP + VecAmalgam + DexterCore +
    # ValleyDSP (ROM) to capture/verify module-level engine golden baselines.
    # Guarded so standalone builds never fail if RACK_DIR is absent.
    # Scheduled for retirement in Phase 6.6.
    # -------------------------------------------------------------------------
    if(EXISTS "${VALLEY_LEGACY_SRC_DIR}/Amalgam/VecAmalgam.cpp"
       AND EXISTS "${VALLEY_LEGACY_SRC_DIR}/Dexter/DexterCore.cpp"
       AND EXISTS "${_VALLEY_RACK_DIR_RESOLVED}/include/rack.hpp"
       AND EXISTS "${_VALLEY_RACK_DIR_RESOLVED}/include/simd/sse_mathfun_extension.h")
        set(VALLEY_LEGACY_ENGINES_SOURCES
            "${VALLEY_LEGACY_SRC_DIR}/utilities/Utilities.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/timers/Metronome.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/timers/Oneshot.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OnePoleFilters.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OTAFilter.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/fx/DiodeRingMod.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/modulation/LinearEnvelope.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Plateau/Dattorro.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Topograph/TopographPatternGenerator.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Dexter/Chords.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Dexter/DexterRoutingMatrix.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/VecOnePoleFilters.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/VecOTAFilter.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/fx/VecDiodeRingMod.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/modulation/VecLoopingADSR.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/shaping/Shaper.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/dsp/generators/QuadOsc.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Amalgam/VecAmalgam.cpp"
            "${VALLEY_LEGACY_SRC_DIR}/Dexter/DexterCore.cpp"
        )

        set_source_files_properties(
            "${VALLEY_LEGACY_SRC_DIR}/dsp/filters/OnePoleFilters.cpp"
            PROPERTIES COMPILE_DEFINITIONS "NDEBUG"
        )

        add_executable(valley_golden_legacy_engines
            tests/test_main.cpp
            tests/test_golden_engines.cpp
            ${VALLEY_LEGACY_ENGINES_SOURCES}
        )

        target_compile_features(valley_golden_legacy_engines PRIVATE cxx_std_17)

        target_link_libraries(valley_golden_legacy_engines PRIVATE ValleyDSP)

        target_include_directories(valley_golden_legacy_engines SYSTEM PRIVATE
            "${VALLEY_LEGACY_SRC_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party"
            "${_VALLEY_RACK_DIR_RESOLVED}/include"
            "${_VALLEY_RACK_DIR_RESOLVED}/dep/include"
        )

        target_compile_definitions(valley_golden_legacy_engines PRIVATE
            VALLEYDSP_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
        )

        if(MSVC)
            set_source_files_properties(tests/test_golden_engines.cpp PROPERTIES COMPILE_OPTIONS "/W4")
        else()
            set_source_files_properties(tests/test_golden_engines.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
        endif()

        add_test(NAME valley_golden_legacy_engines COMMAND valley_golden_legacy_engines)
    endif()
endif()
