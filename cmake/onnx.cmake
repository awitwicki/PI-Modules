# ONNX inference with the ONNX Runtime library bundled with PixInsight.
# Included through pi_use_onnx() after pi_add_module(). macOS arm64 only.
#
# Defines `pi_nn`: shared/nn compiled without fast math. OrtSession.cpp is the
# only file that sees the ONNX Runtime headers. Link `pi_nn` into command line
# tools and tests as well, with BUILD_RPATH "${PIXINSIGHT_BIN}", so that they
# run the same library the module does.
if(NOT APPLE)
  message(FATAL_ERROR "cmake/onnx.cmake supports macOS only; see references/onnx.md in the pixinsight-pcl-module skill.")
endif()

set(PIXINSIGHT_BIN "/Applications/PixInsight/bin" CACHE PATH "Directory containing libonnxruntime.X.Y.Z.dylib")
set(ORT_DIR "${PI_REPO_ROOT}/third_party/onnxruntime")
if(NOT EXISTS "${ORT_DIR}/include/onnxruntime_c_api.h" OR NOT EXISTS "${ORT_DIR}/VERSION")
  message(FATAL_ERROR "ONNX Runtime headers missing - run scripts/fetch_ort_headers.sh")
endif()
file(STRINGS "${ORT_DIR}/VERSION" ORT_VERSION LIMIT_COUNT 1)
set(ORT_LIBRARY "${PIXINSIGHT_BIN}/libonnxruntime.${ORT_VERSION}.dylib")
if(NOT EXISTS "${ORT_LIBRARY}")
  message(FATAL_ERROR "Missing ${ORT_LIBRARY}: the headers do not match PixInsight, rerun scripts/fetch_ort_headers.sh")
endif()

add_library(onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime PROPERTIES IMPORTED_LOCATION "${ORT_LIBRARY}")

file(GLOB PI_NN_SOURCES CONFIGURE_DEPENDS "${PI_REPO_ROOT}/shared/nn/*.cpp")
add_library(pi_nn STATIC ${PI_NN_SOURCES})
target_include_directories(pi_nn PUBLIC "${PI_REPO_ROOT}/shared" PRIVATE "${ORT_DIR}/include")
target_compile_options(pi_nn PRIVATE -O3 -fno-fast-math -ffp-contract=off -Wall -Wextra)
set_target_properties(pi_nn PROPERTIES
  POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_link_libraries(pi_nn PUBLIC onnxruntime)

if(TARGET ${PROJECT_NAME}-pxm)
  target_link_libraries(${PROJECT_NAME}-pxm PRIVATE pi_nn)
  # From PixInsight.app/Contents/MacOS/PixInsight this is <PixInsight>/bin,
  # wherever the module itself is installed. PixInsight's own
  # MachineLearning module carries the same rpath.
  set_target_properties(${PROJECT_NAME}-pxm PROPERTIES
    BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path/../../../bin")
endif()
