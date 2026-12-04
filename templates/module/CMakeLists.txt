cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_DEPLOYMENT_TARGET "14" CACHE STRING "Minimum macOS version")
project(TemplateGain LANGUAGES CXX)
include(../../cmake/PixInsightModule.cmake)
pi_setup()

# Core: your algorithm. Pure C++20, no PCL, unit-testable without PixInsight.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS src/core/*.cpp)
pi_add_core(core SOURCES ${CORE_SOURCES} INCLUDE_DIRS src/core)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
add_executable(unit_tests ${TEST_SOURCES})
target_include_directories(unit_tests PRIVATE tests)
target_link_libraries(unit_tests PRIVATE core)
pi_plain_cxx(unit_tests)
add_test(NAME unit COMMAND unit_tests)
pi_add_no_pcl_test("${CMAKE_SOURCE_DIR}/src/core")

# The core is compiled a second time here, with PCL's flags.
file(GLOB MODULE_SOURCES CONFIGURE_DEPENDS src/module/*.cpp)
pi_add_module(SOURCES ${MODULE_SOURCES} ${CORE_SOURCES} INCLUDE_DIRS src/core src/module)
