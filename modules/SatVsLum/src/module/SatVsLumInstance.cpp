#include "SatVsLumInstance.h"
#include "SatVsLumParameters.h"

#include <pcl/AutoViewLock.h>
#include <pcl/Console.h>
#include <pcl/MuteStatus.h>
#include <pcl/ReferenceArray.h>
#include <pcl/StandardStatus.h>
#include <pcl/Thread.h>
#include <pcl/View.h>

#include <vector>

namespace pcl
{

SatVsLumInstance::SatVsLumInstance( const MetaProcess* m )
   : ProcessImplementation( m )
{
}

SatVsLumInstance::SatVsLumInstance( const SatVsLumInstance& x )
   : ProcessImplementation( x )
{
   Assign( x );
}

void SatVsLumInstance::Assign( const ProcessImplementation& p )
{
   const SatVsLumInstance* x = dynamic_cast<const SatVsLumInstance*>( &p );
   if ( x != nullptr )
      for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
         p_curves[c] = x->p_curves[c];
}

UndoFlags SatVsLumInstance::UndoMode( const View& ) const
{
   return UndoFlag::PixelData;
}

bool SatVsLumInstance::CanExecuteOn( const View& view, String& whyNot ) const
{
   if ( view.Image().IsComplexSample() )
   {
      whyNot = "SatVsLum cannot be executed on complex images.";
      return false;
   }
   if ( !view.Image()->IsColor() )
   {
      whyNot = "SatVsLum cannot be executed on grayscale images.";
      return false;
   }
   return true;
}

// ----------------------------------------------------------------------------

// Saturation factors as functions of lightness, sampled finely enough for
// linear interpolation to be exact for all practical purposes.
struct SatVsLumLUT
{
   static const int length = 65536;
   static const int maxIndex = length - 1;

   std::vector<double> factors[ SVLChannel::NumberOfChannels ];
   bool                hasMaster = false;   // the main curve is not the identity
   bool                hasColors = false;   // at least one of the color curves is not the identity

   // Returns false if every curve is the identity (nothing to do).
   bool Build( const satlum::Curve* curves )
   {
      for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
      {
         satlum::Curve curve = curves[c];
         curve.Normalize();
         if ( !curve.IsIdentity() )
            ((c == SVLChannel::Master) ? hasMaster : hasColors) = true;
         factors[c] = curve.Sample( length );
         factors[c].push_back( factors[c].back() );   // so that [i+1] is always valid
      }
      return hasMaster || hasColors;
   }

   // Saturation factor of a pixel of lightness L and hue H (both in [0,1]).
   double operator ()( double L, double H ) const
   {
      // The comparisons are written so that a NaN lightness maps to index 0.
      double t = L*maxIndex;
      if ( !(t > 0) )
         t = 0;
      else if ( t > maxIndex )
         t = maxIndex;
      const int i = int( t );
      const double f = t - i;

      double k = 1;
      if ( hasMaster )
         k = At( SVLChannel::Master, i, f );
      if ( hasColors )
      {
         // Hue weights: 1 at the primary (red 0, green 1/3, blue 2/3), falling
         // linearly to 0 at the two other primaries. They always add up to 1.
         const double wR = Max( 0.0, 1 - 3*Min( H, 1 - H ) );
         const double wG = Max( 0.0, 1 - 3*Abs( H - 1.0/3 ) );
         const double wB = Max( 0.0, 1 - wR - wG );
         k *= wR*At( SVLChannel::Red, i, f ) + wG*At( SVLChannel::Green, i, f ) + wB*At( SVLChannel::Blue, i, f );
      }
      return k;
   }

private:

   double At( int c, int i, double f ) const
   {
      const double* lut = factors[c].data();
      return lut[i] + f*(lut[i+1] - lut[i]);
   }
};

class SatVsLumEngine
{
public:

   static void Apply( ImageVariant& image, const SatVsLumLUT& lut )
   {
      if ( image.IsFloatSample() )
         switch ( image.BitsPerSample() )
         {
         case 32 : Apply( static_cast<Image&>( *image ), lut ); break;
         case 64 : Apply( static_cast<DImage&>( *image ), lut ); break;
         }
      else
         switch ( image.BitsPerSample() )
         {
         case  8 : Apply( static_cast<UInt8Image&>( *image ), lut ); break;
         case 16 : Apply( static_cast<UInt16Image&>( *image ), lut ); break;
         case 32 : Apply( static_cast<UInt32Image&>( *image ), lut ); break;
         }
   }

   template <class P>
   static void Apply( GenericImage<P>& image, const SatVsLumLUT& lut )
   {
      const size_type N = image.NumberOfPixels();
      image.Status().Initialize( "Saturation versus luminance curves, HSVL space", N );

      AbstractImage::ThreadData data( image, N );
      Array<size_type> L = Thread::OptimalThreadLoads( N, 16/*overheadLimit*/ );
      ReferenceArray<EngineThread<P>> threads;
      for ( size_type i = 0, n = 0; i < L.Length(); n += L[i++] )
         threads.Add( new EngineThread<P>( data, image, lut, n, n + L[i] ) );
      AbstractImage::RunThreads( threads, data );
      threads.Destroy();

      image.Status() = data.status;
   }

   // One pixel range, in the calling thread. Returns false if 'owner' was
   // aborted before the end (checked every few thousand pixels).
   template <class P>
   static bool ApplyRange( GenericImage<P>& image, const SatVsLumLUT& lut,
                           size_type start, size_type end, const Thread* owner )
   {
      const RGBColorSystem& rgbws = image.RGBWorkingSpace();

      typename P::sample* pR = image[0] + start;
      typename P::sample* pG = image[1] + start;
      typename P::sample* pB = image[2] + start;

      for ( size_type i = start, n = 0; i < end; ++i, ++pR, ++pG, ++pB )
      {
         RGBColorSystem::sample R, G, B, H, S, V, L;
         P::FromSample( R, *pR );
         P::FromSample( G, *pG );
         P::FromSample( B, *pB );

         rgbws.RGBToHSVL( H, S, V, L, R, G, B );

         const double k = lut( L, H );
         if ( Abs( k - 1 ) > 1.0e-7 )
         {
            rgbws.HSVLToRGB( R, G, B, H, Range( S*k, 0.0, 1.0 ), V, L );
            *pR = P::ToSample( R );
            *pG = P::ToSample( G );
            *pB = P::ToSample( B );
         }

         if ( owner != nullptr )
            if ( ++n == 4096 )
            {
               n = 0;
               if ( owner->IsAborted() )
                  return false;
            }
      }
      return true;
   }

private:

   template <class P>
   class EngineThread : public Thread
   {
   public:

      EngineThread( const AbstractImage::ThreadData& data, GenericImage<P>& image,
                    const SatVsLumLUT& lut, size_type start, size_type end )
         : m_data( data )
         , m_image( image )
         , m_lut( lut )
         , m_start( start )
         , m_end( end )
      {
      }

      void Run() override
      {
         INIT_THREAD_MONITOR()

         // Chunks keep the status monitor and abort requests responsive. Only
         // full chunks are counted, so the monitor never exceeds its total.
         const size_type chunk = 4096;
         for ( size_type i = m_start; i < m_end; i += chunk )
         {
            const size_type j = Min( i + chunk, m_end );
            ApplyRange( m_image, m_lut, i, j, nullptr );
            if ( j - i == chunk )
            {
               UPDATE_THREAD_MONITOR_CHUNK( 4096, 4096 )
            }
         }
      }

   private:

      const AbstractImage::ThreadData& m_data;
      GenericImage<P>&                 m_image;
      const SatVsLumLUT&               m_lut;
      size_type                        m_start;
      size_type                        m_end;
   };
};

// ----------------------------------------------------------------------------

void SatVsLumInstance::Preview( UInt16Image& image, const Thread* owner ) const
{
   if ( !image.IsColor() )
      return;
   SatVsLumLUT lut;
   if ( !lut.Build( p_curves ) )
      return;
   image.ResetSelections();
   SatVsLumEngine::ApplyRange( image, lut, 0, image.NumberOfPixels(), owner );
}

bool SatVsLumInstance::ExecuteOn( View& view )
{
   AutoViewLock lock( view );

   ImageVariant image = view.Image();
   if ( image.IsComplexSample() || !image.IsColor() )
      return false;

   SatVsLumLUT lut;
   if ( !lut.Build( p_curves ) )
   {
      Console().WriteLn( "<end><cbr>&lt;* identity *&gt;" );
      return true;
   }

   Console().EnableAbort();

   StandardStatus status;
   image.SetStatusCallback( &status );

   SatVsLumEngine::Apply( image, lut );

   return true;
}

// ----------------------------------------------------------------------------

void* SatVsLumInstance::LockParameter( const MetaParameter* p, size_type tableRow )
{
   if ( const SVLCurveX* x = dynamic_cast<const SVLCurveX*>( p ) )
   {
      std::vector<satlum::CurvePoint>& points = p_curves[x->Channel()].RawPoints();
      return (tableRow < points.size()) ? &points[tableRow].x : nullptr;
   }
   if ( const SVLCurveY* y = dynamic_cast<const SVLCurveY*>( p ) )
   {
      std::vector<satlum::CurvePoint>& points = p_curves[y->Channel()].RawPoints();
      return (tableRow < points.size()) ? &points[tableRow].y : nullptr;
   }
   return nullptr;
}

bool SatVsLumInstance::AllocateParameter( size_type sizeOrLength, const MetaParameter* p, size_type /*tableRow*/ )
{
   const SVLCurve* table = dynamic_cast<const SVLCurve*>( p );
   if ( table == nullptr )
      return false;
   p_curves[table->Channel()].RawPoints().assign( sizeOrLength, satlum::CurvePoint{ 0.0, 1.0 } );
   return true;
}

size_type SatVsLumInstance::ParameterLength( const MetaParameter* p, size_type /*tableRow*/ ) const
{
   const SVLCurve* table = dynamic_cast<const SVLCurve*>( p );
   return (table != nullptr) ? p_curves[table->Channel()].Size() : 0;
}

} // pcl
