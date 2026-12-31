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
    )

    target_link_libraries(valleydsp_tests PRIVATE ValleyDSP)

    target_compile_definitions(valleydsp_tests PRIVATE
        VALLEYDSP_ROM_DIR="${CMAKE_CURRENT_SOURCE_DIR}/rom"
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
endif()
