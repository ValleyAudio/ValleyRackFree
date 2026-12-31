cmake_minimum_required(VERSION 3.16)
project(ValleyDSP LANGUAGES CXX)

option(VALLEY_SIMD_SCALAR "Force portable scalar SIMD fallback backend" OFF)
option(VALLEY_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(VALLEY_BUILD_TESTS "Build ValleyDSP unit tests" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(VALLEYDSP_SOURCES
    # DSP library source files will be added here in subsequent slices.
)

if(NOT VALLEYDSP_SOURCES)
    set(VALLEYDSP_PLACEHOLDER_SRC "${CMAKE_CURRENT_BINARY_DIR}/valleydsp_empty.cpp")
    if(NOT EXISTS "${VALLEYDSP_PLACEHOLDER_SRC}")
        file(WRITE "${VALLEYDSP_PLACEHOLDER_SRC}"
            "// Generated placeholder translation unit while ValleyDSP has no compiled sources.\n"
        )
    endif()
    list(APPEND VALLEYDSP_SOURCES "${VALLEYDSP_PLACEHOLDER_SRC}")
endif()

add_library(ValleyDSP STATIC ${VALLEYDSP_SOURCES})

target_compile_features(ValleyDSP PUBLIC cxx_std_17)

target_include_directories(ValleyDSP PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(VALLEY_SIMD_SCALAR)
    target_compile_definitions(ValleyDSP PUBLIC VALLEY_SIMD_SCALAR=1)
endif()

if(MSVC)
    target_compile_options(ValleyDSP PRIVATE /W4)
else()
    target_compile_options(ValleyDSP PRIVATE -Wall -Wextra)
endif()

if(VALLEY_ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(ValleyDSP PUBLIC /fsanitize=address)
    else()
        set(VALLEY_SANITIZER_FLAGS
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_compile_options(ValleyDSP PUBLIC ${VALLEY_SANITIZER_FLAGS})
        target_link_options(ValleyDSP PUBLIC ${VALLEY_SANITIZER_FLAGS})
    endif()
endif()

if(VALLEY_BUILD_TESTS)
    enable_testing()

    add_executable(valleydsp_tests
        tests/test_main.cpp
        tests/test_smoke.cpp
    )

    target_link_libraries(valleydsp_tests PRIVATE ValleyDSP)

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
