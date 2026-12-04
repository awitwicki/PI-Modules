#include "Curve.h"

#include <algorithm>
#include <cmath>

namespace satlum
{

static double Clamp( double v, double lo, double hi )
{
   return (v < lo) ? lo : ((v > hi) ? hi : v);
}

Curve::Curve()
{
   Reset();
}

void Curve::Reset()
{
   m_points = { CurvePoint{ 0.0, 1.0 }, CurvePoint{ 1.0, 1.0 } };
}

void Curve::Normalize()
{
   std::vector<CurvePoint> in;
   in.reserve( m_points.size() );
   for ( const CurvePoint& p : m_points )
      if ( std::isfinite( p.x ) && std::isfinite( p.y ) )
         in.push_back( CurvePoint{ Clamp( p.x, 0.0, 1.0 ), Clamp( p.y, 0.0, kMaxFactor ) } );
   std::stable_sort( in.begin(), in.end(),
                     []( const CurvePoint& a, const CurvePoint& b ) { return a.x < b.x; } );

   if ( in.empty() )
   {
      Reset();
      return;
   }

   std::vector<CurvePoint> out;
   out.reserve( in.size() + 2 );
   out.push_back( CurvePoint{ 0.0, in.front().y } );
   for ( const CurvePoint& p : in )
      if ( p.x - out.back().x >= kMinSpacing && 1.0 - p.x >= kMinSpacing )
         out.push_back( p );
   // The last input point decides the right end if it sits on it.
   out.push_back( CurvePoint{ 1.0, in.back().y } );
   m_points.swap( out );
}

bool Curve::IsIdentity() const
{
   for ( const CurvePoint& p : m_points )
      if ( p.y != 1.0 )
         return false;
   return true;
}

std::size_t Curve::Insert( double x, double y )
{
   x = Clamp( x, 0.0, 1.0 );
   y = Clamp( y, 0.0, kMaxFactor );
   std::size_t i = 0;
   while ( i < m_points.size() && m_points[i].x < x )
      ++i;
   // i is the first point with x' >= x; reuse it or its left neighbour if close.
   if ( i < m_points.size() && m_points[i].x - x < kMinSpacing )
   {
      m_points[i].y = y;
      return i;
   }
   if ( i > 0 && x - m_points[i-1].x < kMinSpacing )
   {
      m_points[i-1].y = y;
      return i-1;
   }
   m_points.insert( m_points.begin() + std::ptrdiff_t( i ), CurvePoint{ x, y } );
   return i;
}

bool Curve::Remove( std::size_t i )
{
   if ( i >= m_points.size() )
      return false;
   if ( i == 0 || i == m_points.size()-1 )
      m_points[i].y = 1.0;
   else
      m_points.erase( m_points.begin() + std::ptrdiff_t( i ) );
   return true;
}

void Curve::Move( std::size_t i, double x, double y )
{
   if ( i >= m_points.size() )
      return;
   m_points[i].y = Clamp( y, 0.0, kMaxFactor );
   if ( i > 0 && i < m_points.size()-1 )
      m_points[i].x = Clamp( x, m_points[i-1].x + kMinSpacing, m_points[i+1].x - kMinSpacing );
}

// Shape-preserving one-sided slope at an end point (as in SciPy's PCHIP).
static double EndSlope( double h0, double h1, double d0, double d1 )
{
   double m = ((2*h0 + h1)*d0 - h0*d1)/(h0 + h1);
   if ( m*d0 <= 0 )
      m = 0;
   else if ( d0*d1 <= 0 && std::abs( m ) > 3*std::abs( d0 ) )
      m = 3*d0;
   return m;
}

std::vector<double> Curve::Slopes() const
{
   const std::size_t n = m_points.size();
   std::vector<double> m( n, 0.0 );
   if ( n < 2 )
      return m;

   std::vector<double> h( n-1 ), d( n-1 );
   for ( std::size_t i = 0; i < n-1; ++i )
   {
      h[i] = m_points[i+1].x - m_points[i].x;
      d[i] = (m_points[i+1].y - m_points[i].y)/h[i];
   }

   if ( n == 2 )
   {
      m[0] = m[1] = d[0];
      return m;
   }

   for ( std::size_t i = 1; i < n-1; ++i )
      if ( d[i-1]*d[i] > 0 )
      {
         const double w1 = 2*h[i] + h[i-1];
         const double w2 = h[i] + 2*h[i-1];
         m[i] = (w1 + w2)/(w1/d[i-1] + w2/d[i]);
      }
   m[0] = EndSlope( h[0], h[1], d[0], d[1] );
   m[n-1] = EndSlope( h[n-2], h[n-3], d[n-2], d[n-3] );
   return m;
}

double Curve::EvaluateWith( const std::vector<double>& slopes, double x ) const
{
   const std::size_t n = m_points.size();
   if ( n == 0 )
      return 1.0;
   if ( n == 1 || !(x > m_points.front().x) )
      return m_points.front().y;
   if ( x >= m_points.back().x )
      return m_points.back().y;

   // Segment [i, i+1] containing x.
   std::size_t lo = 0, hi = n-1;
   while ( hi - lo > 1 )
   {
      const std::size_t mid = (lo + hi)/2;
      if ( m_points[mid].x <= x )
         lo = mid;
      else
         hi = mid;
   }

   const CurvePoint& a = m_points[lo];
   const CurvePoint& b = m_points[lo+1];
   const double h = b.x - a.x;
   const double t = (x - a.x)/h;
   const double t2 = t*t, t3 = t2*t;
   const double y = (2*t3 - 3*t2 + 1)*a.y + (t3 - 2*t2 + t)*h*slopes[lo]
                  + (-2*t3 + 3*t2)*b.y    + (t3 - t2)*h*slopes[lo+1];
   return Clamp( y, 0.0, kMaxFactor );
}

double Curve::Evaluate( double x ) const
{
   return EvaluateWith( Slopes(), x );
}

std::vector<double> Curve::Sample( std::size_t n ) const
{
   if ( n < 2 )
      n = 2;
   const std::vector<double> slopes = Slopes();
   std::vector<double> out( n );
   for ( std::size_t i = 0; i < n; ++i )
      out[i] = EvaluateWith( slopes, double( i )/double( n-1 ) );
   return out;
}

} // satlum
