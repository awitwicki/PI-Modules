// Minimal ONNX Runtime session wrapper (C API, CPU only).
//
// The ONNX Runtime headers are confined to OrtSession.cpp, so that code
// including this header (the PCL module) never sees them. No
// exception leaves this class: every operation returns false and fills an
// error string instead.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ortw
{

struct TensorInfo
{
   std::string          name;
   std::string          type;      // "float32", "uint8", ... or "non-tensor"
   std::vector<int64_t> shape;     // -1 for dynamic dimensions
   bool                 isTensor = false;

   std::string ShapeString() const;   // e.g. "[?,256,256,3]"
};

class OrtSessionWrapper
{
public:

   OrtSessionWrapper();
   ~OrtSessionWrapper();
   OrtSessionWrapper( const OrtSessionWrapper& ) = delete;
   OrtSessionWrapper& operator =( const OrtSessionWrapper& ) = delete;

   // Version string of the ONNX Runtime library actually loaded, or an empty
   // string when the library does not provide the API version this code was
   // compiled against.
   static std::string RuntimeVersion();
   static int RequestedApiVersion();

   // Creates a CPU-only session for the model file (UTF-8 path). threads is
   // the intra-op thread count; 0 leaves the choice to ONNX Runtime.
   bool Load( const std::string& modelPath, int threads, std::string& error );

   const std::vector<TensorInfo>& Inputs() const;
   const std::vector<TensorInfo>& Outputs() const;

   // Runs the model with one float32 input tensor and fetches one float32
   // output tensor by index.
   bool Run( const std::string& inputName, const float* input, const std::vector<int64_t>& inputShape,
             size_t outputIndex, std::vector<float>& output, std::vector<int64_t>& outputShape,
             std::string& error );

private:

   struct Impl;
   std::unique_ptr<Impl> m;
};

} // namespace ortw
