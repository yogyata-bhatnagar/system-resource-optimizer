cmake_minimum_required(VERSION 3.16)
project(SystemResourceOptimizer VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---- Simulation engines (plain C++, no Qt) ----
add_library(sro_core STATIC
  src/core/cpu_scheduler.cpp
  src/core/memory_manager.cpp
  src/core/disk_scheduler.cpp
  src/core/workloads.cpp
  src/core/analyzer.cpp
  src/core/csv_io.cpp)
target_include_directories(sro_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_compile_options(sro_core PRIVATE -Wall -Wextra)

# ---- Tests ----
enable_testing()
add_executable(sro_tests tests/core_tests.cpp)
target_link_libraries(sro_tests PRIVATE sro_core)
add_test(NAME core_tests COMMAND sro_tests)

# ---- Qt desktop application ----
find_package(QT NAMES Qt6 Qt5 COMPONENTS Widgets QUIET)
if(QT_VERSION_MAJOR)
  find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
  set(CMAKE_AUTOMOC ON)
  add_executable(system_resource_optimizer
    src/gui/main.cpp
    src/gui/mainwindow.cpp
    src/gui/mainwindow.h
    src/gui/ganttwidget.cpp
    src/gui/ganttwidget.h
    src/gui/diskchartwidget.cpp
    src/gui/diskchartwidget.h)
  target_include_directories(system_resource_optimizer PRIVATE ${CMAKE_SOURCE_DIR}/src)
  target_link_libraries(system_resource_optimizer PRIVATE sro_core Qt${QT_VERSION_MAJOR}::Widgets)
  message(STATUS "Building GUI with Qt${QT_VERSION_MAJOR}")
else()
  message(WARNING "Qt not found - only the core library and tests will be built. "
                  "Run ./install_deps.sh to install Qt.")
endif()
