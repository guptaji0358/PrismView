cmake_minimum_required(VERSION 3.21)
project(PrismView VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# windows.h must not define min/max macros over std::min/std::max.
if(MSVC)
    add_compile_definitions(NOMINMAX)
endif()

option(PV_BUILD_TESTS "Build C++ unit tests" ON)

# The Qml package also looks up this unused plugin module, which needs the
# optional Qt6TaskTree. Without TaskTree in the kit, skip it to avoid a warning.
find_package(Qt6TaskTree QUIET)
if(NOT Qt6TaskTree_FOUND)
    set(CMAKE_DISABLE_FIND_PACKAGE_Qt6QmlAssetDownloaderPrivate ON)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    OpenGL
    Concurrent
)

if(WIN32)
    enable_language(RC)
endif()

if(COMMAND qt_policy)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

# Rust core shared library (built by Cargo via scripts/PowerShell/build.ps1 or ExternalProject)
set(PV_CORE_LIB_DIR "${CMAKE_SOURCE_DIR}/scripts/Rust/target/x86_64-pc-windows-msvc/release" CACHE PATH "Directory containing pv_core.dll / import library")
set(PV_CORE_IMPLIB "${PV_CORE_LIB_DIR}/pv_core.dll.lib")
if(NOT EXISTS "${PV_CORE_IMPLIB}")
    message(FATAL_ERROR "Rust pv_core import library not found in ${PV_CORE_LIB_DIR}. Run run.bat or scripts/PowerShell/build.ps1.")
endif()
set(PV_CORE_DLL "${PV_CORE_LIB_DIR}/pv_core.dll")
if(NOT EXISTS "${PV_CORE_DLL}")
    message(FATAL_ERROR "Rust pv_core.dll not found in ${PV_CORE_LIB_DIR}. Run run.bat or scripts/PowerShell/build.ps1.")
endif()

add_library(pv_core SHARED IMPORTED GLOBAL)
set_target_properties(pv_core PROPERTIES
    IMPORTED_LOCATION "${PV_CORE_DLL}"
    IMPORTED_IMPLIB "${PV_CORE_IMPLIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/scripts/Rust/include"
)

# Google Draco (third_party/draco, Apache-2.0): decodes compressed glTF geometry. Only the library is built.
add_subdirectory(third_party/draco draco_build EXCLUDE_FROM_ALL)

# Assimp (third_party/assimp, BSD-3-Clause): importers for the formats PrismView has no loader of its own for.
set(BUILD_SHARED_LIBS OFF)
foreach(option BUILD_TESTS BUILD_ASSIMP_TOOLS BUILD_SAMPLES INSTALL WARNINGS_AS_ERRORS INJECT_DEBUG_POSTFIX
        BUILD_ALL_IMPORTERS_BY_DEFAULT BUILD_ALL_EXPORTERS_BY_DEFAULT)
    set(ASSIMP_${option} OFF CACHE BOOL "" FORCE)
endforeach()
set(ASSIMP_NO_EXPORT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
# The converter reads and writes these with Assimp so materials, textures and animation are kept.
foreach(importer OBJ STL PLY GLTF FBX)
    set(ASSIMP_BUILD_${importer}_IMPORTER ON CACHE BOOL "" FORCE)
endforeach()
foreach(exporter OBJ 3DS 3MF COLLADA X3D FBX GLTF X)
    set(ASSIMP_BUILD_${exporter}_EXPORTER ON CACHE BOOL "" FORCE)
endforeach()
foreach(importer 3DS 3MF AC AMF ASE B3D COB COLLADA DXF HMP IFC IQM IRR IRRMESH LWO LWS MD2 MD3 MD5 MDC MDL
        MMD MS3D NDO NFF OFF Q3D SIB SMD TERRAGEN X X3D XGL)
    set(ASSIMP_BUILD_${importer}_IMPORTER ON CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(third_party/assimp assimp_build EXCLUDE_FROM_ALL)

add_subdirectory(scripts/Cpp engine)   # second argument: build tree folder
add_subdirectory(scripts/Qml app)

if(PV_BUILD_TESTS)
    enable_testing()
    add_subdirectory(scripts/Tests tests)
endif()
