#include "ImageOps.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nnops
{

namespace
{

// Source index and interpolation weight for each destination coordinate,
// following cv::resize's linear path (resize.cpp, resizeGeneric_ setup):
//   f = (float)((d + 0.5)*scale - 0.5);  s = floor(f);  f -= s;
// with the weight forced to zero where the 2-tap window leaves the source.
struct LinearTaps
{
   std::vector<int>   i0, i1;
   std::vector<float> w0, w1;

   LinearTaps( int srcSize, int dstSize )
      : i0( size_t( dstSize ) ), i1( size_t( dstSize ) ), w0( size_t( dstSize ) ), w1( size_t( dstSize ) )
   {
      const double scale = double( srcSize )/double( dstSize );
      for ( int d = 0; d < dstSize; ++d )
      {
         float f = float( (d + 0.5)*scale - 0.5 );
         int s = int( std::floor( f ) );
         f -= float( s );
         if ( s < 0 )
         {
            s = 0;
            f = 0;
         }
         if ( s >= srcSize - 1 )
         {
            s = srcSize - 1;
            f = 0;
         }
         i0[size_t( d )] = s;
         i1[size_t( d )] = std::min( s + 1, srcSize - 1 );
         w0[size_t( d )] = 1.0f - f;
         w1[size_t( d )] = f;
      }
   }
};

inline int Reflect101( int i, int n )
{
   if ( n == 1 )
      return 0;
   while ( i < 0 || i >= n )
      i = (i < 0) ? -i : 2*n - 2 - i;
   return i;
}

// Python's round() and OpenCV's cvRound(): round half to even.
inline long RoundHalfEven( double x )
{
   return std::lrint( std::nearbyint( x ) );
}

} // namespace

void ResizeBilinear( const float* src, int srcW, int srcH, int channels,
                     float* dst, int dstW, int dstH )
{
   const LinearTaps tx( srcW, dstW ), ty( srcH, dstH );
   const size_t rowLen = size_t( dstW )*size_t( channels );

   // Two horizontally interpolated source rows, cached by source row index:
   // OpenCV interpolates horizontally first, then blends the two rows.
   std::vector<float> rowA( rowLen ), rowB( rowLen );
   int idxA = -1, idxB = -1;

   auto hresize = [&]( int sy, std::vector<float>& out )
   {
      const float* S = src + size_t( sy )*size_t( srcW )*size_t( channels );
      for ( int dx = 0; dx < dstW; ++dx )
      {
         const float* p0 = S + size_t( tx.i0[size_t( dx )] )*size_t( channels );
         const float* p1 = S + size_t( tx.i1[size_t( dx )] )*size_t( channels );
         const float a0 = tx.w0[size_t( dx )], a1 = tx.w1[size_t( dx )];
         float* o = out.data() + size_t( dx )*size_t( channels );
         for ( int c = 0; c < channels; ++c )
            o[c] = p0[c]*a0 + p1[c]*a1;
      }
   };

   for ( int dy = 0; dy < dstH; ++dy )
   {
      const int s0 = ty.i0[size_t( dy )], s1 = ty.i1[size_t( dy )];
      if ( s0 == idxB )
      {
         rowA.swap( rowB );
         std::swap( idxA, idxB );
      }
      if ( s0 != idxA )
      {
         hresize( s0, rowA );
         idxA = s0;
      }
      if ( s1 == s0 )
      {
         rowB = rowA;
         idxB = s1;
      }
      else if ( s1 != idxB )
      {
         hresize( s1, rowB );
         idxB = s1;
      }

      const float b0 = ty.w0[size_t( dy )], b1 = ty.w1[size_t( dy )];
      float* D = dst + size_t( dy )*rowLen;
      for ( size_t i = 0; i < rowLen; ++i )
         D[i] = rowA[i]*b0 + rowB[i]*b1;
   }
}

void PadEdge( const float* src, int w, int h, int channels, int pad, float* dst )
{
   const int W = w + 2*pad, H = h + 2*pad;
   for ( int y = 0; y < H; ++y )
   {
      const int sy = std::clamp( y - pad, 0, h - 1 );
      for ( int x = 0; x < W; ++x )
      {
         const int sx = std::clamp( x - pad, 0, w - 1 );
         std::memcpy( dst + (size_t( y )*size_t( W ) + size_t( x ))*size_t( channels ),
                      src + (size_t( sy )*size_t( w ) + size_t( sx ))*size_t( channels ),
                      size_t( channels )*sizeof( float ) );
      }
   }
}

void Crop( const float* src, int srcW, int channels, int x0, int y0, int w, int h, float* dst )
{
   for ( int y = 0; y < h; ++y )
      std::memcpy( dst + size_t( y )*size_t( w )*size_t( channels ),
                   src + (size_t( y0 + y )*size_t( srcW ) + size_t( x0 ))*size_t( channels ),
                   size_t( w )*size_t( channels )*sizeof( float ) );
}

float Median( std::vector<float>& v )
{
   const size_t n = v.size();
   if ( n == 0 )
      return 0;
   const size_t m = n/2;
   std::nth_element( v.begin(), v.begin() + std::ptrdiff_t( m ), v.end() );
   const float hi = v[m];
   if ( n & 1 )
      return hi;
   const float lo = *std::max_element( v.begin(), v.begin() + std::ptrdiff_t( m ) );
   return (lo + hi)/2.0f;
}

float ChannelMedian( const float* image, size_t pixels, int channels, int c )
{
   std::vector<float> v( pixels );
   for ( size_t i = 0; i < pixels; ++i )
      v[i] = image[i*size_t( channels ) + size_t( c )];
   return Median( v );
}

float ChannelMAD( const float* image, size_t pixels, int channels, int c, float center )
{
   std::vector<float> v( pixels );
   for ( size_t i = 0; i < pixels; ++i )
      v[i] = std::fabs( image[i*size_t( channels ) + size_t( c )] - center );
   return Median( v );
}

int GaussianKernelSize( double sigma )
{
   // GraXpert: ksize = round(sigma*4) - 1 if round(sigma*4) is even, else round(sigma*4)
   const long r = RoundHalfEven( sigma*4.0 );
   long k = (r % 2 == 0) ? r - 1 : r;
   // OpenCV (createGaussianKernels): a non-positive size is derived from sigma;
   // for float images that is cvRound(sigma*4*2 + 1) | 1.
   if ( k <= 0 )
      k = RoundHalfEven( sigma*4.0*2.0 + 1.0 ) | 1;
   return int( std::max( 1L, k ) );
}

std::vector<float> GaussianKernel( int n, double sigma )
{
   // cv::getGaussianKernel: computed in double, normalized, then cast to float.
   if ( sigma <= 0 )
      sigma = ((n - 1)*0.5 - 1)*0.3 + 0.8;
   const double scale2X = -0.5/(sigma*sigma);
   std::vector<double> k( static_cast<size_t>( n ) );
   double sum = 0;
   for ( int i = 0; i < n; ++i )
   {
      const double x = i - (n - 1)*0.5;
      k[size_t( i )] = std::exp( scale2X*x*x );
      sum += k[size_t( i )];
   }
   std::vector<float> out( static_cast<size_t>( n ) );
   for ( int i = 0; i < n; ++i )
      out[size_t( i )] = float( k[size_t( i )]/sum );
   return out;
}

void GaussianBlur( float* image, int w, int h, int channels, int ksize, double sigma )
{
   if ( ksize <= 1 || w <= 0 || h <= 0 )
      return;   // cv::GaussianBlur copies the source for a 1x1 kernel

   const std::vector<float> kernel = GaussianKernel( ksize, sigma );
   const int r = ksize/2;
   const size_t C = size_t( channels );

   // Horizontal pass into a temporary, vertical pass back into the image.
   std::vector<float> tmp( size_t( w )*size_t( h )*C );
   std::vector<int> xi( size_t( w + 2*r ) );
   for ( int i = 0; i < w + 2*r; ++i )
      xi[size_t( i )] = Reflect101( i - r, w );

   for ( int y = 0; y < h; ++y )
   {
      const float* S = image + size_t( y )*size_t( w )*C;
      float* D = tmp.data() + size_t( y )*size_t( w )*C;
      for ( int x = 0; x < w; ++x )
         for ( size_t c = 0; c < C; ++c )
         {
            // symmetric form, as in OpenCV's symmetric row filter
            float s = kernel[size_t( r )]*S[size_t( xi[size_t( x + r )] )*C + c];
            for ( int k = 1; k <= r; ++k )
               s += kernel[size_t( r + k )]*(S[size_t( xi[size_t( x + r - k )] )*C + c]
                                           + S[size_t( xi[size_t( x + r + k )] )*C + c]);
            D[size_t( x )*C + c] = s;
         }
   }

   std::vector<int> yi( size_t( h + 2*r ) );
   for ( int i = 0; i < h + 2*r; ++i )
      yi[size_t( i )] = Reflect101( i - r, h );

   const size_t rowLen = size_t( w )*C;
   for ( int y = 0; y < h; ++y )
   {
      float* D = image + size_t( y )*rowLen;
      const float* S0 = tmp.data() + size_t( yi[size_t( y + r )] )*rowLen;
      for ( size_t i = 0; i < rowLen; ++i )
         D[i] = kernel[size_t( r )]*S0[i];
      for ( int k = 1; k <= r; ++k )
      {
         const float* Sa = tmp.data() + size_t( yi[size_t( y + r - k )] )*rowLen;
         const float* Sb = tmp.data() + size_t( yi[size_t( y + r + k )] )*rowLen;
         const float kk = kernel[size_t( r + k )];
         for ( size_t i = 0; i < rowLen; ++i )
            D[i] += kk*(Sa[i] + Sb[i]);
      }
   }
}

} // namespace nnops
