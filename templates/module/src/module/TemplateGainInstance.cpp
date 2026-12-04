#include "TemplateGainInstance.h"
#include "TemplateGainParameters.h"

#include <pcl/AutoViewLock.h>
#include <pcl/Console.h>
#include <pcl/ReferenceArray.h>
#include <pcl/StandardStatus.h>
#include <pcl/Thread.h>
#include <pcl/View.h>

#include <Gain.h>

namespace pcl
{

TemplateGainInstance::TemplateGainInstance( const MetaProcess* m )
   : ProcessImplementation( m )
   , p_amount( TheTemplateGainAmountParameter->DefaultValue() )
   , p_invert( TheTemplateGainInvertParameter->DefaultValue() )
{
}

TemplateGainInstance::TemplateGainInstance( const TemplateGainInstance& x )
   : ProcessImplementation( x )
{
   Assign( x );
}

void TemplateGainInstance::Assign( const ProcessImplementation& p )
{
   const TemplateGainInstance* x = dynamic_cast<const TemplateGainInstance*>( &p );
   if ( x != nullptr )
   {
      p_amount = x->p_amount;
      p_invert = x->p_invert;
   }
}

UndoFlags TemplateGainInstance::UndoMode( const View& ) const
{
   return UndoFlag::PixelData;
}

bool TemplateGainInstance::CanExecuteOn( const View& view, String& whyNot ) const
{
   if ( view.Image().IsComplexSample() )
   {
      whyNot = "TemplateGain cannot be executed on complex images.";
      return false;
   }
   return true;
}

// ----------------------------------------------------------------------------

class TemplateGainEngine
{
public:

   // Calls f with the concrete image type behind an ImageVariant.
   template <class F>
   static void Dispatch( ImageVariant& image, F f )
   {
      if ( image.IsFloatSample() )
         switch ( image.BitsPerSample() )
         {
         case 32 : f( static_cast<Image&>( *image ) ); break;
         case 64 : f( static_cast<DImage&>( *image ) ); break;
         }
      else
         switch ( image.BitsPerSample() )
         {
         case  8 : f( static_cast<UInt8Image&>( *image ) ); break;
         case 16 : f( static_cast<UInt16Image&>( *image ) ); break;
         case 32 : f( static_cast<UInt32Image&>( *image ) ); break;
         }
   }

   // Multithreaded, with progress monitoring and abort support.
   template <class P>
   static void Apply( GenericImage<P>& image, const templategain::GainParams& params )
   {
      const size_type N = image.NumberOfPixels();
      image.Status().Initialize( "Applying gain", N );

      AbstractImage::ThreadData data( image, N );
      Array<size_type> loads = Thread::OptimalThreadLoads( N, 16/*overheadLimit*/ );
      ReferenceArray<EngineThread<P>> threads;
      for ( size_type i = 0, n = 0; i < loads.Length(); n += loads[i++] )
         threads.Add( new EngineThread<P>( data, image, params, n, n + loads[i] ) );
      AbstractImage::RunThreads( threads, data );
      threads.Destroy();

      image.Status() = data.status;
   }

   // Pixels [start,end) of all nominal channels (alpha channels are left alone).
   template <class P>
   static void ApplyRange( GenericImage<P>& image, const templategain::GainParams& params,
                           size_type start, size_type end )
   {
      for ( int c = 0; c < image.NumberOfNominalChannels(); ++c )
      {
         typename P::sample* s = image[c];
         for ( size_type i = start; i < end; ++i )
         {
            double v;
            P::FromSample( v, s[i] );
            s[i] = P::ToSample( templategain::ApplyGain( v, params ) );
         }
      }
   }

private:

   template <class P>
   class EngineThread : public Thread
   {
   public:

      EngineThread( const AbstractImage::ThreadData& data, GenericImage<P>& image,
                    const templategain::GainParams& params, size_type start, size_type end )
         : m_data( data )
         , m_image( image )
         , m_params( params )
         , m_start( start )
         , m_end( end )
      {
      }

      void Run() override
      {
         INIT_THREAD_MONITOR()

         // Only full chunks are counted, so the monitor never exceeds its total.
         const size_type chunk = 4096;
         for ( size_type i = m_start; i < m_end; i += chunk )
         {
            const size_type j = Min( i + chunk, m_end );
            ApplyRange( m_image, m_params, i, j );
            if ( j - i == chunk )
            {
               UPDATE_THREAD_MONITOR_CHUNK( 4096, 4096 )
            }
         }
      }

   private:

      const AbstractImage::ThreadData& m_data;
      GenericImage<P>&                 m_image;
      const templategain::GainParams&  m_params;
      size_type                        m_start;
      size_type                        m_end;
   };
};

// ----------------------------------------------------------------------------

bool TemplateGainInstance::ExecuteOn( View& view )
{
   AutoViewLock lock( view );

   ImageVariant image = view.Image();
   if ( image.IsComplexSample() )
      return false;

   const templategain::GainParams params{ p_amount, bool( p_invert ) };
   if ( templategain::IsIdentity( params ) )
   {
      Console().WriteLn( "<end><cbr>&lt;* identity *&gt;" );
      return true;
   }

   Console().EnableAbort();

   StandardStatus status;
   image.SetStatusCallback( &status );

   TemplateGainEngine::Dispatch( image, [&params]( auto& img ){ TemplateGainEngine::Apply( img, params ); } );

   return true;
}

void TemplateGainInstance::Preview( UInt16Image& image ) const
{
   TemplateGainEngine::ApplyRange( image, { p_amount, bool( p_invert ) }, 0, image.NumberOfPixels() );
}

// Tables and strings also need AllocateParameter() and ParameterLength().
void* TemplateGainInstance::LockParameter( const MetaParameter* p, size_type /*tableRow*/ )
{
   if ( p == TheTemplateGainAmountParameter )
      return &p_amount;
   if ( p == TheTemplateGainInvertParameter )
      return &p_invert;
   return nullptr;
}

} // pcl
