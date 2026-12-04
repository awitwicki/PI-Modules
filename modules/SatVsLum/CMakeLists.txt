cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_DEPLOYMENT_TARGET "14" CACHE STRING "Minimum macOS version")
project(SatVsLum LANGUAGES CXX)
include(../../cmake/PixInsightModule.cmake)
pi_setup()

# Core: the curve. Pure C++20, no PCL. Built once, without fast math, for the
# module and the tests.
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS src/core/satlum/*.cpp)
if(MSVC)
  set(CORE_OPTIONS "")
else()
  set(CORE_OPTIONS -O3 -ffp-contract=off -fno-fast-math)
endif()
pi_add_core(satlum_core SOURCES ${CORE_SOURCES} INCLUDE_DIRS src/core OPTIONS ${CORE_OPTIONS})

add_executable(satlum_tests tests/curve_tests.cpp)
target_link_libraries(satlum_tests PRIVATE satlum_core)
pi_plain_cxx(satlum_tests)
add_test(NAME curve COMMAND satlum_tests)
pi_add_no_pcl_test("${CMAKE_SOURCE_DIR}/src/core")

file(GLOB MODULE_SOURCES CONFIGURE_DEPENDS src/module/*.cpp)
pi_add_module(SOURCES ${MODULE_SOURCES} LIBS satlum_core INCLUDE_DIRS src/module)
