cmake_minimum_required(VERSION 3.24)

project(LANoireRecomp
    VERSION 0.1.0
    DESCRIPTION "L.A. Noire Xbox 360 static recompilation starter repo for macOS arm64"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT APPLE OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
    message(WARNING "This starter repository targets macOS arm64 (Apple Silicon).")
endif()

# Keep upstream XenonRecomp and bundled third-party headers as SYSTEM includes so
# our own targets stay strictly -Wall -Wextra -Wpedantic warning-clean.
set(XENON_RECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/XenonRecomp")
set(XENON_SYSTEM_INCLUDES
    "${XENON_RECOMP_ROOT}"
    "${XENON_RECOMP_ROOT}/XenonUtils"
    "${XENON_RECOMP_ROOT}/thirdparty/simde"
    "${XENON_RECOMP_ROOT}/thirdparty/fmt/include"
    "${XENON_RECOMP_ROOT}/thirdparty/tomlplusplus/include"
)

add_library(lanoire_warnings INTERFACE)
target_compile_options(lanoire_warnings INTERFACE
    -Wall
    -Wextra
    -Wpedantic
)

add_library(lanoire_recomp_stub STATIC
    src/recomp/stub_recomp.cpp
)
target_include_directories(lanoire_recomp_stub
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    SYSTEM PRIVATE
        ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_recomp_stub PRIVATE lanoire_warnings)

add_executable(lanoire_recomp_app
    src/runtime/main.cpp
)
target_include_directories(lanoire_recomp_app
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    SYSTEM PRIVATE
        ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_recomp_app PRIVATE
    lanoire_recomp_stub
    lanoire_warnings
)

enable_testing()
add_executable(lanoire_stub_tests
    tests/stub_recomp_test.cpp
)
target_include_directories(lanoire_stub_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    SYSTEM PRIVATE
        ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_stub_tests PRIVATE
    lanoire_recomp_stub
    lanoire_warnings
)
add_test(NAME lanoire_stub_tests COMMAND lanoire_stub_tests)
