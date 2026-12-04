#include "OrtSession.h"

#include <onnxruntime_c_api.h>

#include <cstring>

namespace ortw
{

namespace
{

// The API table of the library that is actually loaded. Requesting a version
// newer than the library supports yields nullptr rather than a crash.
const OrtApi* Api()
{
   static const OrtApi* api = []() -> const OrtApi*
   {
      const OrtApiBase* base = OrtGetApiBase();
      return (base != nullptr) ? base->GetApi( ORT_API_VERSION ) : nullptr;
   }();
   return api;
}

// Converts (and releases) a status; returns true on success.
bool Ok( OrtStatus* status, std::string& error, const char* what )
{
   if ( status == nullptr )
      return true;
   error = std::string( what ) + ": " + Api()->GetErrorMessage( status );
   Api()->ReleaseStatus( status );
   return false;
}

const char* ElementTypeName( ONNXTensorElementDataType t )
{
   switch ( t )
   {
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT:   return "float32";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_DOUBLE:  return "float64";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16: return "float16";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT8:   return "uint8";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT8:    return "int8";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT16:  return "uint16";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT16:   return "int16";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT32:   return "int32";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64:   return "int64";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_BOOL:    return "bool";
   case ONNX_TENSOR_ELEMENT_DATA_TYPE_STRING:  return "string";
   default:                                    return "other";
   }
}

} // namespace

std::string TensorInfo::ShapeString() const
{
   std::string s = "[";
   for ( size_t i = 0; i < shape.size(); ++i )
   {
      if ( i > 0 )
         s += ',';
      s += (shape[i] < 0) ? std::string( "?" ) : std::to_string( shape[i] );
   }
   return s + "]";
}

struct OrtSessionWrapper::Impl
{
   OrtEnv*            env = nullptr;
   OrtSessionOptions* options = nullptr;
   OrtSession*        session = nullptr;
   std::vector<TensorInfo> inputs, outputs;

   ~Impl()
   {
      if ( const OrtApi* api = Api() )
      {
         if ( session != nullptr ) api->ReleaseSession( session );
         if ( options != nullptr ) api->ReleaseSessionOptions( options );
         if ( env != nullptr )     api->ReleaseEnv( env );
      }
   }

   bool Describe( bool input, std::string& error )
   {
      const OrtApi* api = Api();
      OrtAllocator* allocator = nullptr;
      if ( !Ok( api->GetAllocatorWithDefaultOptions( &allocator ), error, "GetAllocatorWithDefaultOptions" ) )
         return false;

      size_t count = 0;
      if ( !Ok( input ? api->SessionGetInputCount( session, &count )
                      : api->SessionGetOutputCount( session, &count ), error, "SessionGet*Count" ) )
         return false;

      std::vector<TensorInfo>& list = input ? inputs : outputs;
      list.clear();
      for ( size_t i = 0; i < count; ++i )
      {
         TensorInfo info;

         char* name = nullptr;
         if ( !Ok( input ? api->SessionGetInputName( session, i, allocator, &name )
                         : api->SessionGetOutputName( session, i, allocator, &name ), error, "SessionGet*Name" ) )
            return false;
         info.name = name;
         (void)api->AllocatorFree( allocator, name );

         OrtTypeInfo* typeInfo = nullptr;
         if ( !Ok( input ? api->SessionGetInputTypeInfo( session, i, &typeInfo )
                         : api->SessionGetOutputTypeInfo( session, i, &typeInfo ), error, "SessionGet*TypeInfo" ) )
            return false;

         const OrtTensorTypeAndShapeInfo* tensor = nullptr;
         bool ok = Ok( api->CastTypeInfoToTensorInfo( typeInfo, &tensor ), error, "CastTypeInfoToTensorInfo" );
         if ( ok && tensor != nullptr )
         {
            ONNXTensorElementDataType type = ONNX_TENSOR_ELEMENT_DATA_TYPE_UNDEFINED;
            size_t rank = 0;
            ok = Ok( api->GetTensorElementType( tensor, &type ), error, "GetTensorElementType" )
              && Ok( api->GetDimensionsCount( tensor, &rank ), error, "GetDimensionsCount" );
            if ( ok )
            {
               info.shape.resize( rank );
               ok = rank == 0 || Ok( api->GetDimensions( tensor, info.shape.data(), rank ), error, "GetDimensions" );
               info.type = ElementTypeName( type );
               info.isTensor = true;
            }
         }
         else if ( ok )
            info.type = "non-tensor";
         api->ReleaseTypeInfo( typeInfo );
         if ( !ok )
            return false;

         list.push_back( std::move( info ) );
      }
      return true;
   }
};

OrtSessionWrapper::OrtSessionWrapper() : m( new Impl )
{
}

OrtSessionWrapper::~OrtSessionWrapper() = default;

int OrtSessionWrapper::RequestedApiVersion()
{
   return ORT_API_VERSION;
}

std::string OrtSessionWrapper::RuntimeVersion()
{
   const OrtApiBase* base = OrtGetApiBase();
   if ( base == nullptr )
      return std::string();
   const char* v = base->GetVersionString();
   return (v != nullptr) ? std::string( v ) : std::string();
}

const std::vector<TensorInfo>& OrtSessionWrapper::Inputs() const
{
   return m->inputs;
}

const std::vector<TensorInfo>& OrtSessionWrapper::Outputs() const
{
   return m->outputs;
}

bool OrtSessionWrapper::Load( const std::string& modelPath, int threads, std::string& error )
{
   const OrtApi* api = Api();
   if ( api == nullptr )
   {
      error = "The ONNX Runtime library bundled with PixInsight (version '" + RuntimeVersion()
            + "') does not provide API version " + std::to_string( ORT_API_VERSION )
            + ", which this module was built against. Rebuild the module with headers matching the bundled library.";
      return false;
   }

   m.reset( new Impl );

   if ( !Ok( api->CreateEnv( ORT_LOGGING_LEVEL_WARNING, "PixInsightModule", &m->env ), error, "CreateEnv" ) )
      return false;
   if ( !Ok( api->CreateSessionOptions( &m->options ), error, "CreateSessionOptions" ) )
      return false;
   if ( !Ok( api->SetSessionGraphOptimizationLevel( m->options, ORT_ENABLE_ALL ), error, "SetSessionGraphOptimizationLevel" ) )
      return false;
   if ( threads > 0 )
      if ( !Ok( api->SetIntraOpNumThreads( m->options, threads ), error, "SetIntraOpNumThreads" ) )
         return false;
   // No execution provider is appended: the session runs on the default CPU provider only.
   if ( !Ok( api->CreateSession( m->env, modelPath.c_str(), m->options, &m->session ), error, "CreateSession" ) )
      return false;

   return m->Describe( true, error ) && m->Describe( false, error );
}

bool OrtSessionWrapper::Run( const std::string& inputName, const float* input, const std::vector<int64_t>& inputShape,
                             size_t outputIndex, std::vector<float>& output, std::vector<int64_t>& outputShape,
                             std::string& error )
{
   const OrtApi* api = Api();
   if ( api == nullptr || m->session == nullptr )
   {
      error = "no ONNX Runtime session";
      return false;
   }
   if ( outputIndex >= m->outputs.size() )
   {
      error = "output index out of range";
      return false;
   }

   size_t count = 1;
   for ( int64_t d : inputShape )
      count *= size_t( d );

   OrtMemoryInfo* memory = nullptr;
   if ( !Ok( api->CreateCpuMemoryInfo( OrtArenaAllocator, OrtMemTypeDefault, &memory ), error, "CreateCpuMemoryInfo" ) )
      return false;

   OrtValue* inputValue = nullptr;
   OrtValue* outputValue = nullptr;
   bool ok = Ok( api->CreateTensorWithDataAsOrtValue( memory, const_cast<float*>( input ), count*sizeof( float ),
                                                      inputShape.data(), inputShape.size(),
                                                      ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &inputValue ),
                 error, "CreateTensorWithDataAsOrtValue" );
   if ( ok )
   {
      const char* inputNames[] = { inputName.c_str() };
      const char* outputNames[] = { m->outputs[outputIndex].name.c_str() };
      ok = Ok( api->Run( m->session, nullptr, inputNames, &inputValue, 1, outputNames, 1, &outputValue ), error, "Run" );
   }
   if ( ok )
   {
      OrtTensorTypeAndShapeInfo* info = nullptr;
      ok = Ok( api->GetTensorTypeAndShape( outputValue, &info ), error, "GetTensorTypeAndShape" );
      if ( ok )
      {
         ONNXTensorElementDataType type = ONNX_TENSOR_ELEMENT_DATA_TYPE_UNDEFINED;
         size_t rank = 0, elements = 0;
         ok = Ok( api->GetTensorElementType( info, &type ), error, "GetTensorElementType" )
           && Ok( api->GetDimensionsCount( info, &rank ), error, "GetDimensionsCount" )
           && Ok( api->GetTensorShapeElementCount( info, &elements ), error, "GetTensorShapeElementCount" );
         if ( ok )
         {
            outputShape.resize( rank );
            ok = rank == 0 || Ok( api->GetDimensions( info, outputShape.data(), rank ), error, "GetDimensions" );
         }
         if ( ok && type != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT )
         {
            error = std::string( "the model output is " ) + ElementTypeName( type ) + ", float32 expected";
            ok = false;
         }
         if ( ok )
         {
            float* data = nullptr;
            ok = Ok( api->GetTensorMutableData( outputValue, reinterpret_cast<void**>( &data ) ), error, "GetTensorMutableData" );
            if ( ok )
               output.assign( data, data + elements );
         }
         api->ReleaseTensorTypeAndShapeInfo( info );
      }
   }

   if ( outputValue != nullptr ) api->ReleaseValue( outputValue );
   if ( inputValue != nullptr )  api->ReleaseValue( inputValue );
   api->ReleaseMemoryInfo( memory );
   return ok;
}

} // namespace ortw
