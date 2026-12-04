# Shared build logic for every module under modules/<Name>/ (and for
# templates/module). A module's CMakeLists.txt is:
#
#   cmake_minimum_required(VERSION 3.20)
#   set(CMAKE_OSX_DEPLOYMENT_TARGET "14" CACHE STRING "Minimum macOS version")
#   project(<Name> LANGUAGES CXX)
#   include(../../cmake/PixInsightModule.cmake)
#   pi_setup()
#   pi_add_core(<lib> SOURCES ... INCLUDE_DIRS ...)       # pure C++, no PCL
#   ... tests and tools of the module, plain CMake ...
#   pi_add_module(SOURCES ... [LIBS <lib>] [INCLUDE_DIRS ...])
#
# The module target is <Name>-pxm. Its flags mirror PCL's own build files,
# because the module is loaded into the PixInsight process and has to match
# the ABI PCL was built with:
#   macOS arm64 - src/modules/processes/CloneStamp/macosx/g++/makefile-arm64
#   Windows x64 - src/pcl/windows/vc17/PCL.vcxproj
include_guard(GLOBAL)

get_filename_component(PI_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(PI_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Reads KEY="value" lines into CFG_<KEY>. Only the keys CMake needs are read,
# so free text in the other values can never be misparsed as a CMake list.
macro(pi_read_cfg file)
  if(EXISTS "${file}")
    file(STRINGS "${file}" _pi_lines REGEX "^(MODULE_NAME|MODULE_AUTHOR)=\".*\"")
    foreach(_pi_line IN LISTS _pi_lines)
      if(_pi_line MATCHES "^([A-Z_]+)=\"([^\"]*)\"")
        set(CFG_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
      endif()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
  endif()
endmacro()

# Call once, right after project().
macro(pi_setup)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
  endif()

  pi_read_cfg("${PI_REPO_ROOT}/repo.cfg")
  pi_read_cfg("${CMAKE_SOURCE_DIR}/module.cfg")   # overrides repo.cfg
  if(NOT CFG_MODULE_NAME STREQUAL PROJECT_NAME)
    message(FATAL_ERROR "project(${PROJECT_NAME}) and MODULE_NAME=\"${CFG_MODULE_NAME}\" in module.cfg differ")
  endif()

  # ON by default only when a PCL location is known, so that a bare
  # `cmake -S . -B build` configures the core and tests without PCL. The
  # default goes through a differently named variable: with CMP0077, option()
  # creates no cache entry when a normal variable of the same name exists.
  if(DEFINED BUILD_MODULE)
    set(_pi_build_module_default ${BUILD_MODULE})
  elseif(PCL_DIR OR NOT "$ENV{PCLDIR}" STREQUAL "")
    set(_pi_build_module_default ON)
  else()
    set(_pi_build_module_default OFF)
  endif()
  option(BUILD_MODULE "Build the PixInsight module (requires PCL_DIR)" ${_pi_build_module_default})
  set(PCL_DIR "$ENV{PCLDIR}" CACHE PATH "PCL root directory (contains include/ and lib/)")

  find_package(Threads REQUIRED)

  # MSVC injects /EHsc globally; the module needs PCL's /EHa, so the model is
  # set per target (pi_plain_cxx for everything that is not the module).
  if(MSVC)
    string(REGEX REPLACE "/EHsc *" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  endif()

  enable_testing()
endmacro()

# Compiler settings for targets that are not the module: standard exceptions
# and strict floating point on MSVC.
function(pi_plain_cxx)
  foreach(target ${ARGN})
    if(MSVC)
      target_compile_options(${target} PRIVATE /EHsc /fp:precise)
      # std::fopen and friends
      target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
  endforeach()
endfunction()

# pi_add_core(<target> SOURCES <files...> INCLUDE_DIRS <dirs...> [OPTIONS <flags...>])
# The algorithm: pure C++20, no PCL, no fast math, unit-testable without
# PixInsight. Position independent and with hidden visibility, so that it can
# also be linked into the module (pi_add_module LIBS).
function(pi_add_core target)
  cmake_parse_arguments(A "" "" "SOURCES;INCLUDE_DIRS;OPTIONS" ${ARGN})
  add_library(${target} STATIC ${A_SOURCES})
  target_include_directories(${target} PUBLIC ${A_INCLUDE_DIRS})
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
  if(A_OPTIONS)
    target_compile_options(${target} PRIVATE ${A_OPTIONS})
  endif()
  pi_plain_cxx(${target})
  set_target_properties(${target} PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
  target_link_libraries(${target} PUBLIC Threads::Threads)
endfunction()

# pi_add_no_pcl_test(<dir>): a ctest that fails when a file under <dir>
# includes a PCL header.
function(pi_add_no_pcl_test dir)
  add_test(NAME no_pcl_deps
           COMMAND ${CMAKE_COMMAND} "-DDIR=${dir}" -P "${PI_CMAKE_DIR}/check_no_pcl.cmake")
endfunction()

# pi_add_module(SOURCES <files...> [LIBS <targets...>] [INCLUDE_DIRS <dirs...>])
# Does nothing unless BUILD_MODULE is ON. SOURCES may include the core sources
# (compiled a second time, with PCL's flags, fast math included); LIBS links
# static libraries made with pi_add_core instead (strict floating point).
function(pi_add_module)
  if(NOT BUILD_MODULE)
    return()
  endif()
  cmake_parse_arguments(A "" "" "SOURCES;LIBS;INCLUDE_DIRS" ${ARGN})
  set(name "${PROJECT_NAME}")
  set(target "${name}-pxm")

  # build.ps1 passes a native Windows path; normalize it so that no backslash
  # is ever parsed as an escape.
  file(TO_CMAKE_PATH "${PCL_DIR}" pcl)
  if(NOT pcl OR NOT EXISTS "${pcl}/include/pcl/Version.h")
    message(FATAL_ERROR "BUILD_MODULE is ON but PCL_DIR='${pcl}' is not a PCL checkout. Pass -DPCL_DIR=<path> or -DBUILD_MODULE=OFF.")
  endif()
  if(APPLE)
    set(platform macosx)
    set(arch arm64)
  elseif(WIN32 AND MSVC)
    set(platform windows)
    set(arch x64)
  else()
    message(FATAL_ERROR "Modules build on macOS (arm64, clang) and Windows (x64, MSVC) only.")
  endif()
  set(pcl_lib_dir "${pcl}/lib/${platform}/${arch}")
  set(pcl_libs PCL-pxi lz4-pxi zstd-pxi zlib-pxi RFC6234-pxi lcms-pxi)
  foreach(lib ${pcl_libs})
    if(WIN32)
      set(lib_file "${pcl_lib_dir}/${lib}.lib")
    else()
      set(lib_file "${pcl_lib_dir}/lib${lib}.a")
    endif()
    if(NOT EXISTS "${lib_file}")
      message(FATAL_ERROR "Missing ${lib_file} - run scripts/build_pcl.sh (macOS) or scripts/build_pcl.ps1 (Windows) first.")
    endif()
  endforeach()

  # Author and icon, embedded at configure time: #include <ModuleConfig.h>
  set(MODULE_AUTHOR "${CFG_MODULE_AUTHOR}")
  set(MODULE_ICON_SVG "")
  set(icon "${CMAKE_SOURCE_DIR}/rsc/icons/${name}.svg")
  if(EXISTS "${icon}")
    file(READ "${icon}" MODULE_ICON_SVG)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${icon}")
  endif()
  configure_file("${PI_CMAKE_DIR}/ModuleConfig.h.in" "${CMAKE_BINARY_DIR}/generated/ModuleConfig.h" @ONLY)

  add_library(${target} SHARED ${A_SOURCES})
  target_include_directories(${target} PRIVATE
    ${A_INCLUDE_DIRS} "${CMAKE_BINARY_DIR}/generated" "${pcl}/include" "${pcl}/src/3rdparty")
  target_link_directories(${target} PRIVATE "${pcl_lib_dir}")
  set(bin_dir "${CMAKE_SOURCE_DIR}/bin/${platform}/${arch}")

  if(APPLE)
    set_target_properties(${target} PROPERTIES
      PREFIX "" OUTPUT_NAME "${target}" SUFFIX ".dylib" OSX_ARCHITECTURES ${arch}
      CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_definitions(${target} PRIVATE _REENTRANT __PCL_MACOSX)
    target_compile_options(${target} PRIVATE
      -pipe -pthread -fPIC -O3 -ffunction-sections -fdata-sections -ffast-math -ffp-contract=on -Wno-overriding-option -stdlib=libc++
      -Wall -Wno-parentheses -Wno-missing-braces -Wno-nan-infinity-disabled -Wno-extern-c-compat)
    target_link_options(${target} PRIVATE
      -stdlib=libc++ -Wl,-dead_strip -rdynamic -headerpad_max_install_names
      "-Wl,-install_name,@executable_path/${target}.dylib")
    target_link_libraries(${target} PRIVATE ${A_LIBS} "-framework AppKit" pthread ${pcl_libs})
    # Ad-hoc signature: required by the loader on Apple Silicon. This is not
    # the PixInsight .xsgn signature (scripts/sign.sh).
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND codesign -s - -f "$<TARGET_FILE:${target}>"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${bin_dir}"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${target}>" "${bin_dir}/${target}.dylib"
      COMMENT "Ad-hoc signing ${target}.dylib and copying it to bin/")
  else()
    set_target_properties(${target} PROPERTIES
      PREFIX "" OUTPUT_NAME "${target}" SUFFIX ".dll"
      # PCL uses the DLL runtime in both of its configurations.
      MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    target_compile_definitions(${target} PRIVATE
      WIN32 WIN64 _WINDOWS UNICODE _UNICODE
      __PCL_WINDOWS __PCL_NO_WIN32_MINIMUM_VERSIONS __PCL_AVX2 __PCL_FMA)
    # /EHa, /fp:fast, /arch:AVX2 and /GS- come from PCL.vcxproj;
    # /Zc:__cplusplus and /permissive- keep PCL's headers conforming.
    target_compile_options(${target} PRIVATE
      /EHa /fp:fast /arch:AVX2 /GS- /GR /Oi /Ot /Oy /GF /Gy /Zc:__cplusplus /permissive- /MP /W3)
    target_link_options(${target} PRIVATE /OPT:REF /OPT:ICF)
    # dbghelp: PCL's Win32Exception stack traces; userenv: pcl::File::HomeDirectory.
    target_link_libraries(${target} PRIVATE ${A_LIBS} ${pcl_libs} dbghelp userenv)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${bin_dir}"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${target}>" "${bin_dir}/${target}.dll"
      COMMENT "Copying ${target}.dll to bin/")
  endif()
endfunction()

# pi_use_onnx(): neural network inference through the ONNX Runtime library
# bundled with PixInsight. Defines the static library `pi_nn` (shared/nn:
# OrtSession, ImageOps) and, when the module is built, links it and sets the
# module's rpath. See the pixinsight-pcl-module skill, references/onnx.md.
macro(pi_use_onnx)
  include("${PI_CMAKE_DIR}/onnx.cmake")
endmacro()
