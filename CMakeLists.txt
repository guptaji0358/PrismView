cmake_minimum_required(VERSION 3.21)
project(PrismView VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(PV_BUILD_TESTS "Build C++ unit tests" ON)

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

# Rust core shared library (built by Cargo via build.ps1 or ExternalProject)
set(PV_CORE_LIB_DIR "${CMAKE_SOURCE_DIR}/core/target/release" CACHE PATH "Directory containing pv_core.dll / import library")
if(EXISTS "${PV_CORE_LIB_DIR}/libpv_core.dll.a")
    set(PV_CORE_IMPLIB "${PV_CORE_LIB_DIR}/libpv_core.dll.a")
elseif(EXISTS "${PV_CORE_LIB_DIR}/pv_core.dll.lib")
    set(PV_CORE_IMPLIB "${PV_CORE_LIB_DIR}/pv_core.dll.lib")
else()
    message(FATAL_ERROR "Rust pv_core import library not found in ${PV_CORE_LIB_DIR}. Run cargo build --release in core/ first (or use build.ps1).")
endif()
set(PV_CORE_DLL "${PV_CORE_LIB_DIR}/pv_core.dll")
if(NOT EXISTS "${PV_CORE_DLL}")
    message(FATAL_ERROR "Rust pv_core.dll not found in ${PV_CORE_LIB_DIR}. Run cargo build --release in core/ first.")
endif()

add_library(pv_core SHARED IMPORTED GLOBAL)
set_target_properties(pv_core PROPERTIES
    IMPORTED_LOCATION "${PV_CORE_DLL}"
    IMPORTED_IMPLIB "${PV_CORE_IMPLIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/core/include"
)

add_subdirectory(engine)
add_subdirectory(app)

if(PV_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
