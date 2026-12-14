cmake_minimum_required(VERSION 3.21)

project(carlink_obd_bt
    VERSION 1.0.0
    DESCRIPTION "OBD-II/CAN Bluetooth telemetry core in C11 for Android car head units"
    LANGUAGES C
)

# ------------------------------------------------------------------------------
# Padrao estrito C11 (sem extensoes GNU/MSVC) e exportacao para linters
# ------------------------------------------------------------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CARLINK_BUILD_TESTS "Build unit tests with CMocka" ON)
option(CARLINK_ENABLE_SANITIZERS "Enable ASan and UBSan on supported compilers" OFF)
option(CARLINK_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(CARLINK_USE_FETCHCONTENT "Fallback to CMake FetchContent when vcpkg is unavailable" OFF)
option(CARLINK_AUTO_SETUP_HOOKS "Configure git core.hooksPath to .githooks automatically" ON)

# ------------------------------------------------------------------------------
# Protecao automatica: vincula .githooks ao configurar o projeto
# ------------------------------------------------------------------------------
if(CARLINK_AUTO_SETUP_HOOKS AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" config --local core.hooksPath .githooks
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            RESULT_VARIABLE _git_hook_res
            OUTPUT_QUIET
            ERROR_QUIET
        )
        if(_git_hook_res EQUAL 0)
            message(STATUS "CarLink: Git hooks configurados em .githooks/")
        endif()
    endif()
endif()

# ------------------------------------------------------------------------------
# Gerenciamento de dependencias (vcpkg primario + FetchContent fallback)
# ------------------------------------------------------------------------------
if(CARLINK_USE_FETCHCONTENT)
    include(FetchContent)

    FetchContent_Declare(
        cjson
        GIT_REPOSITORY https://github.com/DaveGamble/cJSON.git
        GIT_TAG v1.7.18
    )
    set(ENABLE_CJSON_TEST OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_AND_STATIC_LIBS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(cjson)

    if(CARLINK_BUILD_TESTS)
        FetchContent_Declare(
            cmocka
            GIT_REPOSITORY https://git.cryptomilk.org/projects/cmocka.git
            GIT_TAG cmocka-1.1.7
        )
        set(WITH_EXAMPLES OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(cmocka)
    endif()
else()
    find_package(cJSON CONFIG REQUIRED)
    find_package(ZLIB REQUIRED)
    if(CARLINK_BUILD_TESTS)
        find_package(cmocka CONFIG REQUIRED)
    endif()
endif()

# ------------------------------------------------------------------------------
# Flags rigorosas de compilacao (primeira linha de analise estatica)
# ------------------------------------------------------------------------------
function(carlink_apply_strict_flags target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /utf-8)
        if(CARLINK_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wsign-conversion
            -Wstrict-prototypes
            -Wmissing-prototypes
            -Wformat=2
            -Wundef
        )
        if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_C_COMPILER_VERSION VERSION_GREATER_EQUAL "10.0")
            target_compile_options(${target_name} PRIVATE -fanalyzer)
        endif()
        if(CARLINK_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE -Werror)
        endif()
        if(CARLINK_ENABLE_SANITIZERS)
            target_compile_options(${target_name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target_name} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endfunction()

# ------------------------------------------------------------------------------
# Biblioteca nucleo: carlink_core
# ------------------------------------------------------------------------------
add_library(carlink_core STATIC
    src/obd_protocol.c
    src/vehicle_telemetry.c
    src/bt_transport.c
)

target_include_directories(carlink_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(TARGET cjson)
    target_link_libraries(carlink_core PUBLIC cjson)
else()
    target_link_libraries(carlink_core PUBLIC cjson::cjson)
endif()

if(TARGET ZLIB::ZLIB)
    target_link_libraries(carlink_core PUBLIC ZLIB::ZLIB)
endif()

carlink_apply_strict_flags(carlink_core)

# ------------------------------------------------------------------------------
# Ponte JNI compartilhada para Android Multimida (Android NDK)
# ------------------------------------------------------------------------------
if(ANDROID)
    add_library(carlink_jni SHARED
        src/jni_bridge.c
    )
    find_library(ANDROID_LOG_LIB log)
    target_link_libraries(carlink_jni
        PRIVATE
            carlink_core
            ${ANDROID_LOG_LIB}
    )
    carlink_apply_strict_flags(carlink_jni)
endif()

# ------------------------------------------------------------------------------
# Executavel CLI / Simulador de conector OBD-II -> Bluetooth
# ------------------------------------------------------------------------------
if(NOT ANDROID)
    add_executable(carlink_bridge
        src/main.c
    )
    target_link_libraries(carlink_bridge PRIVATE carlink_core)
    carlink_apply_strict_flags(carlink_bridge)
endif()

# ------------------------------------------------------------------------------
# Testes unitarios (CMocka + CTest)
# ------------------------------------------------------------------------------
if(CARLINK_BUILD_TESTS AND NOT ANDROID)
    enable_testing()
    add_executable(test_obd_bt
        tests/test_obd_bt.c
    )
    if(TARGET cmocka::cmocka)
        target_link_libraries(test_obd_bt PRIVATE carlink_core cmocka::cmocka)
    else()
        target_link_libraries(test_obd_bt PRIVATE carlink_core cmocka)
    endif()
    carlink_apply_strict_flags(test_obd_bt)

    add_test(NAME carlink_unit_tests COMMAND test_obd_bt)
endif()
