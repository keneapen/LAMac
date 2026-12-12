cmake_minimum_required(VERSION 3.24)

project(LANoireRecomp
    VERSION 0.1.0
    DESCRIPTION "L.A. Noire Xbox 360 static recompilation starter repo for macOS arm64"
    LANGUAGES CXX ASM
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LANOIRE_WERROR "Treat warnings in project code as errors" OFF)

if(NOT APPLE OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
    message(WARNING "This starter repository targets macOS arm64 (Apple Silicon).")
endif()

# Upstream XenonRecomp and its bundled third-party headers are SYSTEM includes so
# our own targets stay -Wall -Wextra -Wpedantic clean without patching the submodule.
set(XENON_RECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/XenonRecomp")
set(XENON_SYSTEM_INCLUDES
    "${XENON_RECOMP_ROOT}"
    "${XENON_RECOMP_ROOT}/XenonUtils"
    "${XENON_RECOMP_ROOT}/thirdparty/simde"
    "${XENON_RECOMP_ROOT}/thirdparty/fmt/include"
    "${XENON_RECOMP_ROOT}/thirdparty/tomlplusplus/include"
)
foreach(_dir IN LISTS XENON_SYSTEM_INCLUDES)
    if(NOT EXISTS "${_dir}")
        message(FATAL_ERROR "Missing include dir: ${_dir} (run: git submodule update --init --recursive, or fix the path)")
    endif()
endforeach()

add_library(lanoire_warnings INTERFACE)
target_compile_options(lanoire_warnings INTERFACE -Wall -Wextra -Wpedantic)
if(LANOIRE_WERROR)
    target_compile_options(lanoire_warnings INTERFACE -Werror)
endif()

add_library(lanoire_recomp_stub STATIC
    src/recomp/stub_recomp.cpp
)
target_include_directories(lanoire_recomp_stub
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_recomp_stub
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_recomp_stub PRIVATE lanoire_warnings)

add_library(lanoire_kernel STATIC
    src/kernel/guest_memory.cpp
    src/kernel/ppc_context_check.cpp
    src/kernel/timebase.cpp
    src/kernel/fiber.cpp
    src/kernel/fiber_arm64.S
    src/kernel/func_table.cpp
    src/kernel/kernel_sync.cpp
    src/kernel/kernel_mem.cpp
    src/kernel/vfs.cpp
)
target_include_directories(lanoire_kernel
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_kernel
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_kernel PRIVATE lanoire_warnings)

add_library(lanoire_loader STATIC
    src/loader/xex_stfs_meta.cpp
    src/loader/xex_image_loader.cpp
)
target_include_directories(lanoire_loader
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_loader
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_loader PRIVATE lanoire_kernel lanoire_warnings)

add_library(lanoire_media_input STATIC
    src/graphics/render_backend.cpp
    src/audio/audio_engine.cpp
    src/input/controller_state.cpp
)
target_include_directories(lanoire_media_input
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_media_input
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_media_input PRIVATE lanoire_warnings)

add_library(lanoire_game_runtime STATIC
    src/game/runtime_loop.cpp
)
target_include_directories(lanoire_game_runtime
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_game_runtime
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_game_runtime PRIVATE lanoire_kernel lanoire_loader lanoire_media_input lanoire_warnings)

add_executable(lanoire_recomp_app
    src/game/main.cpp
)
target_include_directories(lanoire_recomp_app
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_recomp_app
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_recomp_app PRIVATE lanoire_recomp_stub lanoire_game_runtime lanoire_warnings)

enable_testing()

add_executable(lanoire_stub_tests tests/stub_recomp_test.cpp)
target_include_directories(lanoire_stub_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_include_directories(lanoire_stub_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_stub_tests PRIVATE lanoire_recomp_stub lanoire_warnings)
add_test(NAME lanoire_stub_tests COMMAND lanoire_stub_tests)

add_executable(lanoire_guest_memory_tests tests/guest_memory_test.cpp)
target_include_directories(lanoire_guest_memory_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_guest_memory_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_guest_memory_tests PRIVATE lanoire_kernel lanoire_warnings)
add_test(NAME lanoire_guest_memory_tests COMMAND lanoire_guest_memory_tests)

add_executable(lanoire_phase3_core_tests tests/phase3_core_test.cpp)
target_include_directories(lanoire_phase3_core_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_phase3_core_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_phase3_core_tests PRIVATE lanoire_kernel lanoire_warnings)
add_test(NAME lanoire_phase3_core_tests COMMAND lanoire_phase3_core_tests)

add_executable(lanoire_phase3_shims_tests tests/phase3_shims_test.cpp)
target_include_directories(lanoire_phase3_shims_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_phase3_shims_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_phase3_shims_tests PRIVATE lanoire_kernel lanoire_warnings)
add_test(NAME lanoire_phase3_shims_tests COMMAND lanoire_phase3_shims_tests)

add_executable(lanoire_phase4_media_input_tests tests/phase4_media_input_test.cpp)
target_include_directories(lanoire_phase4_media_input_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_phase4_media_input_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_phase4_media_input_tests PRIVATE lanoire_media_input lanoire_warnings)
add_test(NAME lanoire_phase4_media_input_tests COMMAND lanoire_phase4_media_input_tests)

add_executable(lanoire_runtime_loop_tests tests/runtime_loop_test.cpp)
target_include_directories(lanoire_runtime_loop_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_runtime_loop_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_runtime_loop_tests PRIVATE lanoire_game_runtime lanoire_warnings)
add_test(NAME lanoire_runtime_loop_tests COMMAND lanoire_runtime_loop_tests)

add_executable(lanoire_phase5_loader_meta_tests tests/phase5_loader_meta_test.cpp)
target_include_directories(lanoire_phase5_loader_meta_tests
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
)
target_include_directories(lanoire_phase5_loader_meta_tests
    SYSTEM PRIVATE ${XENON_SYSTEM_INCLUDES}
)
target_link_libraries(lanoire_phase5_loader_meta_tests PRIVATE lanoire_loader lanoire_warnings)
add_test(NAME lanoire_phase5_loader_meta_tests COMMAND lanoire_phase5_loader_meta_tests)
