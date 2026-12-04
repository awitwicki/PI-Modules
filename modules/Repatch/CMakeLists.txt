cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_DEPLOYMENT_TARGET "14" CACHE STRING "Minimum macOS version")
project(Repatch LANGUAGES CXX)
include(../../cmake/PixInsightModule.cmake)
pi_setup()

# Core: pure C++20, no PCL, no fast math (the determinism tests rely on it).
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS src/core/repatch/*.cpp)
pi_add_core(repatch_core SOURCES ${CORE_SOURCES} INCLUDE_DIRS src/core)

# CLI harness with a minimal FITS reader/writer.
file(GLOB CLI_SOURCES CONFIGURE_DEPENDS src/cli/*.cpp)
add_executable(repatch-cli ${CLI_SOURCES})
target_include_directories(repatch-cli PRIVATE src/cli)
target_link_libraries(repatch-cli PRIVATE repatch_core)

# Tests. Case names start with their group prefix; a new group needs an entry
# in the list below.
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
list(FILTER CLI_SOURCES EXCLUDE REGEX "main\\.cpp$")
add_executable(repatch_tests ${TEST_SOURCES} ${CLI_SOURCES})
target_include_directories(repatch_tests PRIVATE tests src/cli)
target_link_libraries(repatch_tests PRIVATE repatch_core)
pi_plain_cxx(repatch-cli repatch_tests)

foreach(group mask parallel random pyramid stretch diffusion patchmatch backend fits stroke)
  add_test(NAME ${group} COMMAND repatch_tests ${group}_)
endforeach()
pi_add_no_pcl_test("${CMAKE_SOURCE_DIR}/src/core")

# CLI smoke run on a synthetic image.
add_test(NAME cli_synth
         COMMAND repatch-cli --synth 256 256 smoke_in.fits smoke_mask.fits)
add_test(NAME cli_fill
         COMMAND repatch-cli smoke_in.fits smoke_mask.fits smoke_out.fits --seed 1)
set_tests_properties(cli_synth PROPERTIES FIXTURES_SETUP smoke_images)
set_tests_properties(cli_fill PROPERTIES FIXTURES_REQUIRED smoke_images)

# The core sources are compiled into the module a second time, with PCL's flags.
file(GLOB MODULE_SOURCES CONFIGURE_DEPENDS src/module/*.cpp)
pi_add_module(SOURCES ${MODULE_SOURCES} ${CORE_SOURCES} INCLUDE_DIRS src/core src/module)
