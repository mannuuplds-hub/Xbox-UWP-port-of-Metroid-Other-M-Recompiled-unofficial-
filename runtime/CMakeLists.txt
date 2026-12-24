cmake_minimum_required(VERSION 3.25)

# Dawn's pinned macOS artifacts target 12.0. Set the same floor before project()
# initializes the Apple toolchain so direct developer CMake invocations cannot
# accidentally inherit the running SDK's deployment version. This cache entry
# is harmless on non-Apple platforms and remains overridable by a caller.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING
        "Minimum macOS version supported" FORCE)
endif()
project(otherm_recomp)

option(OTHERM_BUILD_PRODUCTS "Build the game (the translated product targets)" ON)
# UWP (Xbox Dev Mode): paths, folders and calls that UWP does not allow take their OTHERM_UWP branch.
option(OTHERM_UWP "Build for UWP (Xbox Dev Mode)" OFF)
if(OTHERM_UWP)
  add_compile_definitions(OTHERM_UWP=1 WINAPI_FAMILY=2 _WIN32_WINNT=0x0A00)
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  endif()
  # clang-cl: Crypto++ needs this permission, and some sources expect <cstdint> to be included already.
  add_compile_definitions(MKW_CRYPTOPP_ALLOW_CLANG_MSVC_ABI)
  add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/FIcstdint>")
  # Crypto++ tests WINAPI_FAMILY_PARTITION without including the header that defines it.
  add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/FIwinapifamily.h>")
  # SDL3 dropped UWP upstream: use the prebuilt UWP fork.
  set(AURORA_SDL3_PROVIDER package CACHE STRING "How to provide SDL3")
  set(AURORA_SDL3_LINKAGE shared CACHE STRING "SDL3 linkage")
  set(AURORA_SDL3_PACKAGE_URL
    "https://github.com/XboxEmulationHub/SDL3-UWP/releases/download/release-uwp-3.4.22-1/SDL-UWP.zip"
    CACHE STRING "SDL3 package for UWP")
endif()
option(OTHERM_BUILD_PSQ_TESTS "Build focused PSQ ISA tests" OFF)

if(OTHERM_UWP AND WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(OTHERM_PLATFORM_UWP TRUE)
    set(OTHERM_PLATFORM_WINDOWS TRUE)
elseif(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "A 64-bit Clang toolchain is required")
endif()

if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    list(LENGTH CMAKE_OSX_ARCHITECTURES OTHERM_OSX_ARCHITECTURE_COUNT)
    if(OTHERM_OSX_ARCHITECTURE_COUNT GREATER 1)
        message(FATAL_ERROR
            "One macOS architecture per build directory; "
            "configure separate arm64 and x86_64 build directories")
    endif()
    list(GET CMAKE_OSX_ARCHITECTURES 0 _otherm_osx_arch)
    set(CMAKE_SYSTEM_PROCESSOR "${_otherm_osx_arch}" CACHE STRING "Target processor architecture" FORCE)
    set(CMAKE_SYSTEM_PROCESSOR "${_otherm_osx_arch}")
endif()

if(OTHERM_PLATFORM_UWP)
    # Validated via clang-cl / MSVC UWP branch in OTHERM_UWP.
elseif(WIN32 AND MINGW AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$")
    set(OTHERM_PLATFORM_WINDOWS TRUE)
elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64|arm64|ARM64)$")
    set(OTHERM_PLATFORM_MACOS TRUE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$")
        set(OTHERM_PLATFORM_MACOS_X86_64 TRUE)
    else()
        set(OTHERM_PLATFORM_MACOS_ARM64 TRUE)
    endif()
elseif(ANDROID AND CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    set(OTHERM_PLATFORM_ANDROID TRUE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64|aarch64|arm64|ARM64)$")
    set(OTHERM_PLATFORM_LINUX TRUE)
else()
    message(FATAL_ERROR
        "Supported: 64-bit LLVM-MinGW Clang on Windows (or clang-cl/MSVC with OTHERM_UWP=ON), "
        "native Linux x86_64/aarch64, Apple Clang on macOS x86_64/arm64, or the NDK for Android arm64-v8a")
endif()

if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    message(FATAL_ERROR "Only Release builds are supported")
endif()

set(OTHERM_PROJECT_COMPILE_DEFINITIONS NOMINMAX)
set(CMAKE_CXX_STANDARD 17)
set(OTHERM_CRYPTOPP_INTERFACE_DEFINITIONS CRYPTOPP_DISABLE_ASM CRYPTOPP_NO_GLOBAL_BYTE)

add_library(otherm_pugixml STATIC third_party/pugixml/pugixml.cpp)
add_library(otherm::pugixml ALIAS otherm_pugixml)
target_include_directories(otherm_pugixml PUBLIC third_party/pugixml)
target_compile_features(otherm_pugixml PUBLIC cxx_std_17)
set_target_properties(otherm_pugixml PROPERTIES UNITY_BUILD OFF)

if(NOT OTHERM_UWP)
    file(GLOB OTHERM_RCHEEVOS_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos/src/*.c"
        "${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos/src/rapi/*.c"
        "${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos/src/rcheevos/*.c"
        "${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos/src/rhash/md5.c")
    add_library(otherm_rcheevos STATIC ${OTHERM_RCHEEVOS_SOURCES})
    add_library(otherm::rcheevos ALIAS otherm_rcheevos)
    target_include_directories(otherm_rcheevos PUBLIC third_party/rcheevos/include)
    target_compile_definitions(otherm_rcheevos PRIVATE RC_DISABLE_LUA=1 _CRT_SECURE_NO_WARNINGS)
    set_target_properties(otherm_rcheevos PROPERTIES UNITY_BUILD OFF)
    if(WIN32)
        set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos/src/rc_client.c" PROPERTIES
            COMPILE_OPTIONS "-include;${CMAKE_CURRENT_LIST_DIR}/third_party/rcheevos_windows_clock.h")
    endif()
    add_library(otherm_qrcodegen STATIC third_party/qrcodegen/qrcodegen.c)
    add_library(otherm::qrcodegen ALIAS otherm_qrcodegen)
    target_include_directories(otherm_qrcodegen PUBLIC third_party/qrcodegen)
    set_target_properties(otherm_qrcodegen PROPERTIES UNITY_BUILD OFF)
else()
    add_library(otherm_rcheevos INTERFACE)
    add_library(otherm::rcheevos ALIAS otherm_rcheevos)
    add_library(otherm_qrcodegen INTERFACE)
    add_library(otherm::qrcodegen ALIAS otherm_qrcodegen)
endif()

if(OTHERM_PLATFORM_LINUX OR OTHERM_PLATFORM_MACOS_X86_64)
    add_library(otherm_libco STATIC third_party/libco/libco.c)
    add_library(otherm::libco ALIAS otherm_libco)
    target_include_directories(otherm_libco PUBLIC third_party/libco)
    set_target_properties(otherm_libco PROPERTIES UNITY_BUILD OFF)
endif()

add_library(otherm_toml11 INTERFACE)
add_library(otherm::toml11 ALIAS otherm_toml11)
target_include_directories(otherm_toml11 SYSTEM INTERFACE third_party/toml11)
target_compile_features(otherm_toml11 INTERFACE cxx_std_17)

file(GLOB OTHERM_CRYPTOPP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/cryptopp/*.cpp")
list(FILTER OTHERM_CRYPTOPP_SOURCES EXCLUDE REGEX
    "/(adhoc|bench[123]|datatest|dlltest|fipsalgt|fipstest|pch|regtest[1234]|simple|test|validat[0-9]+)\\.cpp$")
list(FILTER OTHERM_CRYPTOPP_SOURCES EXCLUDE REGEX
    "(_avx|_ppc|_simd|_sse)\\.cpp$")
add_library(otherm_cryptopp STATIC ${OTHERM_CRYPTOPP_SOURCES})
add_library(otherm::cryptopp ALIAS otherm_cryptopp)
target_include_directories(otherm_cryptopp SYSTEM PUBLIC third_party)
target_compile_features(otherm_cryptopp PUBLIC cxx_std_17)
target_compile_definitions(otherm_cryptopp PUBLIC ${OTHERM_CRYPTOPP_INTERFACE_DEFINITIONS})
target_compile_options(otherm_cryptopp PRIVATE -w)
set_target_properties(otherm_cryptopp PROPERTIES UNITY_BUILD OFF)
if(OTHERM_UWP AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # Crypto++ uses 128-bit division (__udivti3/__umodti3); with clang-cl it lives in compiler-rt.
    get_filename_component(_otherm_llvm_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    file(GLOB _otherm_builtins "${_otherm_llvm_bin}/../lib/clang/*/lib/windows/clang_rt.builtins-x86_64.lib")
    if(NOT _otherm_builtins)
        message(FATAL_ERROR "clang_rt.builtins-x86_64.lib not found next to ${CMAKE_CXX_COMPILER}")
    endif()
    list(GET _otherm_builtins 0 _otherm_builtins)
    target_link_libraries(otherm_cryptopp PUBLIC "${_otherm_builtins}")
endif()
if(OTHERM_PLATFORM_ANDROID)
    set(OTHERM_NDK_CPUFEATURES_DIR "${ANDROID_NDK}/sources/android/cpufeatures")
    target_sources(otherm_cryptopp PRIVATE "${OTHERM_NDK_CPUFEATURES_DIR}/cpu-features.c")
    target_include_directories(otherm_cryptopp PRIVATE "${OTHERM_NDK_CPUFEATURES_DIR}")
endif()

add_library(otherm_mbedtls INTERFACE)
add_library(otherm::mbedtls ALIAS otherm_mbedtls)
if(NOT OTHERM_PLATFORM_WINDOWS)
    include("${CMAKE_CURRENT_LIST_DIR}/cmake/MbedTLSPin.cmake")
    include(FetchContent)
    FetchContent_Declare(otherm_mbedtls_upstream
        URL "https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${OTHERM_MBEDTLS_VERSION}/mbedtls-${OTHERM_MBEDTLS_VERSION}.tar.bz2"
        URL_HASH SHA256=${OTHERM_MBEDTLS_SHA256}
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    )
    set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
    set(DISABLE_PACKAGE_CONFIG_AND_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(otherm_mbedtls_upstream)
    target_link_libraries(otherm_mbedtls INTERFACE MbedTLS::mbedtls MbedTLS::mbedx509 MbedTLS::mbedcrypto)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/Dav1d.cmake")

set(OTHERM_TRANSLATED_COMPILE_JOBS 0 CACHE STRING
    "Cap on concurrently compiling translated shard TUs via a Ninja job pool (0 = uncapped). \
Scheduling only - never affects output bytes, so it is deliberately outside the canonical flag fingerprint.")
set(OTHERM_CPPWINRT_INCLUDE_DIR "" CACHE PATH "Optional self-contained C++/WinRT include directory")
set(OTHERM_AURORA_DIR "${CMAKE_CURRENT_LIST_DIR}/../aurora")
set(OTHERM_TRANSLATED_PPC_FP_OPTIONS -fno-fast-math -ffp-contract=off)
set(OTHERM_QUANTIZED_OPTIONS -O2 -fno-slp-vectorize)
if(OTHERM_UWP)
    # clang-cl silently drops unknown GCC-style flags (with -w); /clang: passes them to the compiler.
    set(OTHERM_TRANSLATED_PPC_FP_OPTIONS /clang:-fno-fast-math /clang:-ffp-contract=off)
    set(OTHERM_QUANTIZED_OPTIONS /clang:-O2 /clang:-fno-slp-vectorize)
endif()

set(OTHERM_PPC_SEMANTIC_RUNTIME_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/src/ppc_helpers.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/fpu_helpers.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/ppc_quantized.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/hle/input/kpad.cpp")
set_source_files_properties(${OTHERM_PPC_SEMANTIC_RUNTIME_SOURCES} PROPERTIES
    SKIP_UNITY_BUILD_INCLUSION ON
    SKIP_PRECOMPILE_HEADERS ON
    COMPILE_OPTIONS "${OTHERM_TRANSLATED_PPC_FP_OPTIONS}")
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/guest_profiler.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/button_icons.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/discord_presence.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/hd_movie.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/movie_download.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/save_sync/recomp_saves_client.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/save_sync/recomp_saves_sync.cpp" PROPERTIES
    SKIP_UNITY_BUILD_INCLUSION ON
    SKIP_PRECOMPILE_HEADERS ON
    COMPILE_OPTIONS "-std=gnu++17")
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/save_sync.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/achievements.cpp" "${CMAKE_CURRENT_LIST_DIR}/src/http.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/ra_web_login.cpp" "${CMAKE_CURRENT_LIST_DIR}/src/ra_phone.cpp" PROPERTIES
    SKIP_UNITY_BUILD_INCLUSION ON
    SKIP_PRECOMPILE_HEADERS ON)
set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/ppc_quantized.cpp" APPEND PROPERTY
    COMPILE_OPTIONS ${OTHERM_QUANTIZED_OPTIONS})

if(NOT EXISTS ${OTHERM_AURORA_DIR}/CMakeLists.txt)
    message(FATAL_ERROR "aurora is missing: ${OTHERM_AURORA_DIR}")
endif()
set(DAWN_ENABLE_D3D11 OFF CACHE BOOL "" FORCE)
if(OTHERM_PLATFORM_WINDOWS)
    set(DAWN_ENABLE_D3D12 ON CACHE BOOL "" FORCE)
    if(OTHERM_PLATFORM_UWP)
        set(DAWN_ENABLE_VULKAN OFF CACHE BOOL "" FORCE)
    else()
        set(DAWN_ENABLE_VULKAN ON CACHE BOOL "" FORCE)
    endif()
    set(DAWN_ENABLE_METAL OFF CACHE BOOL "" FORCE)
    set(TINT_BUILD_HLSL_WRITER ON CACHE BOOL "" FORCE)
elseif(OTHERM_PLATFORM_MACOS)
    set(DAWN_ENABLE_D3D12 OFF CACHE BOOL "" FORCE)
    set(DAWN_ENABLE_VULKAN OFF CACHE BOOL "" FORCE)
    set(DAWN_ENABLE_METAL ON CACHE BOOL "" FORCE)
    set(TINT_BUILD_HLSL_WRITER OFF CACHE BOOL "" FORCE)
else()
    set(DAWN_ENABLE_D3D12 OFF CACHE BOOL "" FORCE)
    set(DAWN_ENABLE_VULKAN ON CACHE BOOL "" FORCE)
    set(DAWN_ENABLE_METAL OFF CACHE BOOL "" FORCE)
    set(TINT_BUILD_HLSL_WRITER OFF CACHE BOOL "" FORCE)
endif()
set(DAWN_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(DAWN_BUILD_TESTS OFF CACHE BOOL "" FORCE)

if(OTHERM_PLATFORM_WINDOWS)
    set(OTHERM_DX_STUB_DIR "${CMAKE_BINARY_DIR}/aurora_dx_stubs")
    if(NOT EXISTS "${OTHERM_DX_STUB_DIR}/DXProgrammableCapture.h")
        file(MAKE_DIRECTORY ${OTHERM_DX_STUB_DIR})
        file(WRITE "${OTHERM_DX_STUB_DIR}/DXProgrammableCapture.h"
"#pragma once\n// Stubbed PIX capture header for Dawn; no functionality when PIX isn't present.\n")
    endif()
endif()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)

set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
add_subdirectory(${OTHERM_AURORA_DIR} ${CMAKE_BINARY_DIR}/aurora-build EXCLUDE_FROM_ALL)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS OFF)

# Third-party libraries that assume the desktop API set.
if(OTHERM_UWP)
    if(TARGET sqlite3)
        target_compile_definitions(sqlite3 PRIVATE SQLITE_OS_WINRT=1)
    endif()
    if(TARGET TracyClient)
        # GetUserFullName() calls GetUserNameExA even with TRACY_ENABLE off, and UWP headers lack its types:
        # remove that line from the downloaded source (the function then returns nullptr).
        get_target_property(_otherm_tracy_dir TracyClient SOURCE_DIR)
        set(_otherm_tracy_file "${_otherm_tracy_dir}/public/common/TracySystem.cpp")
        file(READ "${_otherm_tracy_file}" _otherm_tracy_src)
        string(REPLACE "if( GetUserNameExA( NameDisplay, buf, &size ) ) return buf;" "(void)buf; (void)size;"
               _otherm_tracy_new "${_otherm_tracy_src}")
        if(NOT _otherm_tracy_new STREQUAL _otherm_tracy_src)
            file(WRITE "${_otherm_tracy_file}" "${_otherm_tracy_new}")
        endif()
    endif()
    if(TARGET freetype)
        # Use the portable stdio ftsystem.c instead of the Win32 one (CreateFileA, file mappings).
        get_target_property(_otherm_ft_sources freetype SOURCES)
        get_target_property(_otherm_ft_dir freetype SOURCE_DIR)
        list(FILTER _otherm_ft_sources EXCLUDE REGEX "ftsystem\\.c$")
        list(APPEND _otherm_ft_sources "${_otherm_ft_dir}/src/base/ftsystem.c")
        set_target_properties(freetype PROPERTIES SOURCES "${_otherm_ft_sources}")
    endif()
endif()

set(AURORA_TARGETS aurora_core aurora_gx aurora_pad aurora_si aurora_mtx aurora_vi)
foreach(t ${AURORA_TARGETS})
    if(TARGET ${t})
        set_target_properties(${t} PROPERTIES UNITY_BUILD OFF)
        if(NOT MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(${t} PRIVATE -O3 -ffast-math -w -pipe)
        endif()
        if(OTHERM_PLATFORM_WINDOWS)
            target_include_directories(${t} PRIVATE ${OTHERM_DX_STUB_DIR})
        endif()
        target_compile_definitions(${t} PRIVATE NOMINMAX)
    endif()
endforeach()

if(TARGET aurora_gx)
    if(NOT MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set_source_files_properties("${OTHERM_AURORA_DIR}/lib/gx/frame_interpolation.cpp"
            TARGET_DIRECTORY aurora_gx
            PROPERTIES COMPILE_OPTIONS "-fno-finite-math-only")
    endif()
endif()

if(OTHERM_PROJECT_COMPILE_DEFINITIONS)
    add_compile_definitions(${OTHERM_PROJECT_COMPILE_DEFINITIONS})
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
if(OTHERM_UWP)
    # RetroAchievements is removed on Xbox: achievements_uwp.cpp provides the empty functions.
    list(FILTER SOURCES EXCLUDE REGEX "/src/(achievements|ra_phone|ra_web_login)\\.cpp$")
endif()
if(OTHERM_PLATFORM_MACOS)
    list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/guest_flat_memory.cpp")
    if(OTHERM_PLATFORM_MACOS_ARM64)
        enable_language(ASM)
        list(APPEND SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/platform/macos/co_switch.S")
    endif()
else()
    list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/guest_flat_memory_macos.cpp")
    if(OTHERM_PLATFORM_ANDROID)
        enable_language(ASM)
        list(APPEND SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/platform/android/co_switch.S")
    endif()
endif()
if(NOT OTHERM_PLATFORM_ANDROID)
    list(FILTER SOURCES EXCLUDE REGEX "/src/android/")
endif()
file(GLOB OTHERM_ANDROID_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/android/*.cpp")
set_source_files_properties(${OTHERM_ANDROID_SOURCES} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set(OTHERM_PLATFORM_SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/platform/host_platform.cpp")
set(OTHERM_BASE_PRODUCT_SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/product/base_product.cpp")
list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/product/engine_loader.cpp")
set(OTHERM_CPU_BASELINE_SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/host_cpu_baseline.cpp")
list(REMOVE_ITEM SOURCES ${OTHERM_BASE_PRODUCT_SOURCE} ${OTHERM_CPU_BASELINE_SOURCE} ${OTHERM_PLATFORM_SOURCE})

add_library(otherm_platform STATIC "${OTHERM_PLATFORM_SOURCE}")
target_include_directories(otherm_platform PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_platform PUBLIC cxx_std_20)
set_target_properties(otherm_platform PROPERTIES UNITY_BUILD OFF)

enable_testing()
if(OTHERM_BUILD_PSQ_TESTS)
    add_executable(otherm_psq_helpers_tests
        "${CMAKE_CURRENT_LIST_DIR}/tests/psq_helpers_tests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/src/ppc_quantized.cpp")
    target_include_directories(otherm_psq_helpers_tests PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/tests/psq_memory"
        "${CMAKE_CURRENT_LIST_DIR}/include/isa"
        "${CMAKE_CURRENT_LIST_DIR}/include")
    target_compile_features(otherm_psq_helpers_tests PRIVATE cxx_std_17)
    target_compile_options(otherm_psq_helpers_tests PRIVATE
        -O2 ${OTHERM_TRANSLATED_PPC_FP_OPTIONS} -fno-slp-vectorize)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$")
        target_compile_options(otherm_psq_helpers_tests PRIVATE -march=x86-64-v3)
    endif()
    set_target_properties(otherm_psq_helpers_tests PROPERTIES UNITY_BUILD OFF)
    add_test(NAME otherm_psq_helpers_tests COMMAND otherm_psq_helpers_tests)
    add_test(NAME otherm_psq_reserved_tests COMMAND "${CMAKE_COMMAND}"
        "-DPSQ_TEST_EXECUTABLE=$<TARGET_FILE:otherm_psq_helpers_tests>"
        -P "${CMAKE_CURRENT_LIST_DIR}/tests/psq_reserved_tests.cmake")
endif()

add_executable(otherm_platform_paths_tests "${CMAKE_CURRENT_LIST_DIR}/tests/platform_paths_tests.cpp")
target_link_libraries(otherm_platform_paths_tests PRIVATE otherm_platform)
target_compile_features(otherm_platform_paths_tests PRIVATE cxx_std_20)
add_test(NAME otherm_platform_paths_tests COMMAND otherm_platform_paths_tests)

add_executable(otherm_runtime_config_tests "${CMAKE_CURRENT_LIST_DIR}/tests/runtime_config_tests.cpp")
target_include_directories(otherm_runtime_config_tests PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/include"
    "${CMAKE_CURRENT_LIST_DIR}/third_party/toml11")
target_compile_features(otherm_runtime_config_tests PRIVATE cxx_std_20)
target_link_libraries(otherm_runtime_config_tests PRIVATE otherm_platform)
add_test(NAME otherm_runtime_config_tests COMMAND otherm_runtime_config_tests)

add_executable(otherm_nand_save_tests "${CMAKE_CURRENT_LIST_DIR}/tests/nand_save_tests.cpp")
target_include_directories(otherm_nand_save_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_nand_save_tests PRIVATE cxx_std_17)
add_test(NAME otherm_nand_save_tests COMMAND otherm_nand_save_tests)

add_executable(otherm_nand_settings_tests "${CMAKE_CURRENT_LIST_DIR}/tests/nand_settings_tests.cpp")
find_package(Threads REQUIRED)
target_link_libraries(otherm_nand_settings_tests PRIVATE Threads::Threads)
target_include_directories(otherm_nand_settings_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_nand_settings_tests PRIVATE cxx_std_17)
add_test(NAME otherm_nand_settings_tests COMMAND otherm_nand_settings_tests)

add_executable(otherm_sc_serial_tests "${CMAKE_CURRENT_LIST_DIR}/tests/sc_serial_tests.cpp")
target_include_directories(otherm_sc_serial_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_sc_serial_tests PRIVATE cxx_std_17)
add_test(NAME otherm_sc_serial_tests COMMAND otherm_sc_serial_tests)

add_executable(otherm_input_expr_tests
    "${CMAKE_CURRENT_LIST_DIR}/tests/test_expr.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/input_expr.cpp")
target_include_directories(otherm_input_expr_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_input_expr_tests PRIVATE cxx_std_17)
add_test(NAME otherm_input_expr_tests COMMAND otherm_input_expr_tests)

add_executable(otherm_wiimote_profile_tests
    "${CMAKE_CURRENT_LIST_DIR}/tests/wiimote_profile_tests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/wiimote_profile.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/input_expr.cpp")
target_include_directories(otherm_wiimote_profile_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(otherm_wiimote_profile_tests PRIVATE cxx_std_17)
add_test(NAME otherm_wiimote_profile_tests COMMAND otherm_wiimote_profile_tests
    "${CMAKE_CURRENT_LIST_DIR}/../project/controls/Metroid.ini")

if(OTHERM_PLATFORM_LINUX)
    add_executable(otherm_linux_host_context_tests
        "${CMAKE_CURRENT_LIST_DIR}/tests/host_context_tests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/src/host_context.cpp")
    target_include_directories(otherm_linux_host_context_tests PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/include"
        "${CMAKE_CURRENT_LIST_DIR}/third_party/libco")
    target_compile_features(otherm_linux_host_context_tests PRIVATE cxx_std_17)
    target_link_libraries(otherm_linux_host_context_tests PRIVATE otherm::libco)
    add_test(NAME otherm_linux_host_context_tests COMMAND otherm_linux_host_context_tests)
endif()

if(OTHERM_PLATFORM_MACOS)
    if(OTHERM_PLATFORM_MACOS_ARM64)
        enable_language(ASM)
        add_executable(otherm_macos_context_abi_tests
            "${CMAKE_CURRENT_LIST_DIR}/tests/macos_context_abi_tests.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/platform/macos/co_switch.S")
        target_compile_features(otherm_macos_context_abi_tests PRIVATE cxx_std_17)
        add_test(NAME otherm_macos_context_abi_tests COMMAND otherm_macos_context_abi_tests)

        add_executable(otherm_macos_host_context_tests
            "${CMAKE_CURRENT_LIST_DIR}/tests/host_context_tests.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/host_context.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/platform/macos/co_switch.S")
        target_include_directories(otherm_macos_host_context_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
        add_executable(otherm_save_state_continuation_tests
            "${CMAKE_CURRENT_LIST_DIR}/tests/save_state_continuation_tests.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/host_context.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/platform/macos/co_switch.S")
        target_include_directories(otherm_save_state_continuation_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
        target_compile_features(otherm_save_state_continuation_tests PRIVATE cxx_std_20)
        add_test(NAME otherm_save_state_continuation_tests COMMAND otherm_save_state_continuation_tests)
    else()
        add_executable(otherm_macos_host_context_tests
            "${CMAKE_CURRENT_LIST_DIR}/tests/host_context_tests.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/host_context.cpp")
        target_include_directories(otherm_macos_host_context_tests PRIVATE
            "${CMAKE_CURRENT_LIST_DIR}/include"
            "${CMAKE_CURRENT_LIST_DIR}/third_party/libco")
        target_link_libraries(otherm_macos_host_context_tests PRIVATE otherm::libco)
    endif()
    target_compile_features(otherm_macos_host_context_tests PRIVATE cxx_std_17)
    add_test(NAME otherm_macos_host_context_tests COMMAND otherm_macos_host_context_tests)

    add_executable(otherm_macos_guest_flat_memory_tests
        "${CMAKE_CURRENT_LIST_DIR}/tests/macos_guest_flat_memory_tests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/src/guest_flat_memory_macos.cpp")
    target_include_directories(otherm_macos_guest_flat_memory_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/include")
    target_compile_features(otherm_macos_guest_flat_memory_tests PRIVATE cxx_std_17)
    add_test(NAME otherm_macos_guest_flat_memory_tests COMMAND otherm_macos_guest_flat_memory_tests)
endif()

if(OTHERM_BUILD_PRODUCTS)
    set(OTHERM_TRANSLATED_SHARD_MANIFEST
        "${CMAKE_CURRENT_LIST_DIR}/../generated/build_shards/shards.cmake"
        CACHE FILEPATH "Translator-owned aggregate shard manifest")
    if(NOT EXISTS "${OTHERM_TRANSLATED_SHARD_MANIFEST}")
        message(FATAL_ERROR
            "Missing translator-owned shard manifest: ${OTHERM_TRANSLATED_SHARD_MANIFEST}. "
            "Run Translator.Cli emit-build-shards first; see translator/README.md.")
    endif()
    include("${OTHERM_TRANSLATED_SHARD_MANIFEST}")
    message(STATUS
        "Translator graph: ${OTHERM_BASE_FUNCTION_COUNT} base functions")

    set(OTHERM_RUNTIME_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    include("${CMAKE_CURRENT_LIST_DIR}/cmake/PublicProducts.cmake")
else()
    if(OTHERM_PLATFORM_MACOS)
        set(OTHERM_MACOS_NATIVE_AUDIT_SOURCES ${SOURCES})
        list(REMOVE_ITEM OTHERM_MACOS_NATIVE_AUDIT_SOURCES
            "${CMAKE_CURRENT_LIST_DIR}/src/abi_bridge.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/src/hle/os/os_alarm.cpp")
        add_library(otherm_macos_native_compile OBJECT ${OTHERM_MACOS_NATIVE_AUDIT_SOURCES})
        target_include_directories(otherm_macos_native_compile PRIVATE
            "${CMAKE_CURRENT_LIST_DIR}/include" "${CMAKE_CURRENT_LIST_DIR}/src"
            "${CMAKE_CURRENT_LIST_DIR}/.." "${CMAKE_CURRENT_LIST_DIR}/../aurora/include")
        target_compile_features(otherm_macos_native_compile PRIVATE cxx_std_20)
        target_compile_definitions(otherm_macos_native_compile PRIVATE SDL_MAIN_HANDLED TARGET_PC)
        target_link_libraries(otherm_macos_native_compile PRIVATE
            aurora::gx aurora::pad aurora::si aurora::vi aurora::mtx
            otherm::pugixml otherm::toml11 otherm::cryptopp otherm::mbedtls otherm::dav1d)
        if(OTHERM_PLATFORM_MACOS_X86_64)
            target_link_libraries(otherm_macos_native_compile PRIVATE otherm::libco)
            target_compile_options(otherm_macos_native_compile PRIVATE -march=x86-64-v3)
        endif()
        set_target_properties(otherm_macos_native_compile PROPERTIES UNITY_BUILD OFF)
    endif()
    add_custom_target(otherm_platform_paths_check DEPENDS otherm_platform)
    message(STATUS "Translated product targets disabled (OTHERM_BUILD_PRODUCTS=OFF)")
endif()
