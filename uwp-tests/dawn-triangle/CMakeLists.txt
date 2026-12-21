cmake_minimum_required(VERSION 3.20)
cmake_policy(SET CMP0091 NEW)

# Prueba aislada: UWP + Dawn (D3D12) pintando un triángulo en un CoreWindow.
# No contiene nada del juego. Se compila con:
#   -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0.xxxxx.0
# y -DDAWN_SOURCE_DIR=<carpeta con el código de Dawn>.

project(DawnTriangleUWP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)  # las cabeceras de Dawn (webgpu_cpp.h) exigen C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# UWP no admite el CRT estático (MSB8024): se usa el dinámico por defecto (/MD)
# y el paquete depende de Microsoft.VCLibs.140.00 (ver AppxManifest.xml).

if(NOT DAWN_SOURCE_DIR)
  message(FATAL_ERROR "Falta -DDAWN_SOURCE_DIR=<ruta a Dawn>")
endif()

# --- Dawn: solo lo necesario, un único .lib estático (monolítico) ---
set(DAWN_FETCH_DEPENDENCIES ON  CACHE BOOL "" FORCE)
set(DAWN_BUILD_SAMPLES      OFF CACHE BOOL "" FORCE)
set(DAWN_BUILD_TESTS        OFF CACHE BOOL "" FORCE)
set(DAWN_BUILD_BENCHMARKS   OFF CACHE BOOL "" FORCE)
set(DAWN_BUILD_PROTOBUF     OFF CACHE BOOL "" FORCE)
set(DAWN_ENABLE_D3D12       ON  CACHE BOOL "" FORCE)
set(DAWN_ENABLE_D3D11       OFF CACHE BOOL "" FORCE)
set(DAWN_ENABLE_NULL        OFF CACHE BOOL "" FORCE)
set(DAWN_ENABLE_VULKAN      OFF CACHE BOOL "" FORCE)
set(TINT_BUILD_TESTS        OFF CACHE BOOL "" FORCE)
set(TINT_BUILD_CMD_TOOLS    OFF CACHE BOOL "" FORCE)
set(DAWN_BUILD_MONOLITHIC_LIBRARY "STATIC" CACHE STRING "" FORCE)

# En UWP MSVC trata funciones "inseguras" (p. ej. localtime en Dawn) como error C4996.
add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
add_compile_options(/sdl-)

add_subdirectory(${DAWN_SOURCE_DIR} dawn EXCLUDE_FROM_ALL)

# --- Cabeceras de C++/WinRT que trae el Windows SDK ---
# Solo las del SDK elegido: con un comodín (*) se tomaba la primera en orden, o sea la versión más vieja.
set(CPPWINRT_INCLUDE_DIR
  "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/Include/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/cppwinrt")
if(NOT EXISTS "${CPPWINRT_INCLUDE_DIR}/winrt/base.h")
  message(FATAL_ERROR "No hay C++/WinRT en ${CPPWINRT_INCLUDE_DIR}")
endif()
message(STATUS "C++/WinRT: ${CPPWINRT_INCLUDE_DIR}")

add_executable(DawnTriangle WIN32 main.cpp)
target_include_directories(DawnTriangle PRIVATE "${CPPWINRT_INCLUDE_DIR}")
target_compile_definitions(DawnTriangle PRIVATE
  WIN32_LEAN_AND_MEAN NOMINMAX _UNICODE UNICODE)
target_compile_options(DawnTriangle PRIVATE /EHsc /permissive-)
target_link_libraries(DawnTriangle PRIVATE dawn::webgpu_dawn WindowsApp.lib d3d12.lib d3dcompiler.lib)
