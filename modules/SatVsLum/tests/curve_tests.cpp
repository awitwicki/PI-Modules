// Tests of the curve core. Plain asserts, no framework: returns non-zero and
// prints the failed expression on the first failure of each check.
#include <satlum/Curve.h>

#include <cmath>
#include <cstdio>

static int s_failures = 0;

#define CHECK( expr ) \
   do { if ( !(expr) ) { ++s_failures; std::printf( "FAILED %s:%d: %s\n", __FILE__, __LINE__, #expr ); } } while ( 0 )
#define CHECK_NEAR( a, b, eps ) CHECK( std::abs( (a) - (b) ) <= (eps) )

using satlum::Curve;
using satlum::CurvePoint;

int main()
{
   {  // identity
      Curve c;
      CHECK( c.Size() == 2 );
      CHECK( c.IsIdentity() );
      for ( double x = -0.5; x <= 1.5; x += 0.125 )
         CHECK( c.Evaluate( x ) == 1.0 );
   }

   {  // passes through its control points, and two points make a straight line
      Curve c;
      c.Move( 0, 0, 0.5 );
      c.Move( 1, 1, 1.5 );
      CHECK( !c.IsIdentity() );
      CHECK_NEAR( c.Evaluate( 0.25 ), 0.75, 1e-12 );
      const std::size_t i = c.Insert( 0.3, 0.2 );
      CHECK( i == 1 && c.Size() == 3 );
      CHECK_NEAR( c.Evaluate( 0.0 ), 0.5, 1e-12 );
      CHECK_NEAR( c.Evaluate( 0.3 ), 0.2, 1e-12 );
      CHECK_NEAR( c.Evaluate( 1.0 ), 1.5, 1e-12 );
   }

   {  // no overshoot: every sample stays within the range of the neighbouring points
      Curve c;
      c.Insert( 0.10, 0.0 );
      c.Insert( 0.12, 2.0 );
      c.Insert( 0.50, 2.0 );
      c.Insert( 0.55, 0.3 );
      c.Insert( 0.90, 0.31 );
      const std::vector<double> s = c.Sample( 4001 );
      for ( std::size_t k = 0; k < s.size(); ++k )
      {
         const double x = double( k )/4000;
         std::size_t j = 0;
         while ( j+2 < c.Size() && c[j+1].x <= x )
            ++j;
         const double lo = std::fmin( c[j].y, c[j+1].y ), hi = std::fmax( c[j].y, c[j+1].y );
         CHECK( s[k] >= lo - 1e-12 && s[k] <= hi + 1e-12 );
      }
      // a flat stretch between two equal points stays flat
      CHECK_NEAR( c.Evaluate( 0.3 ), 2.0, 1e-12 );
   }

   {  // smooth: C1 at an interior point of a monotone run
      Curve c;
      c.Move( 0, 0, 0.0 );
      c.Insert( 0.5, 1.0 );
      c.Move( 2, 1, 1.2 );
      const double e = 1e-6;
      const double left = (c.Evaluate( 0.5 ) - c.Evaluate( 0.5 - e ))/e;
      const double right = (c.Evaluate( 0.5 + e ) - c.Evaluate( 0.5 ))/e;
      CHECK_NEAR( left, right, 1e-4 );
   }

   {  // editing: move is confined between the neighbours, end points keep x
      Curve c;
      const std::size_t i = c.Insert( 0.4, 1.3 );
      c.Insert( 0.6, 0.7 );
      c.Move( i, 0.9, 5.0 );
      CHECK( c[i].x < c[i+1].x && c[i].x > 0.59 );
      CHECK( c[i].y == 5.0 );
      c.Move( i, 0.2, 99.0 );
      CHECK( c[i].y == satlum::kMaxFactor );
      c.Move( 0, 0.5, 0.25 );
      CHECK( c[0].x == 0.0 && c[0].y == 0.25 );
      // inserting on top of an existing point reuses it
      const std::size_t n = c.Size();
      CHECK( c.Insert( c[i].x + satlum::kMinSpacing/4, 1.0 ) == i && c.Size() == n );
      // removing: interior points go away, end points are reset
      CHECK( c.Remove( i ) && c.Size() == n-1 );
      CHECK( c.Remove( 0 ) && c.Size() == n-1 && c[0].y == 1.0 );
      CHECK( !c.Remove( 100 ) );
   }

   {  // normalization of arbitrary input (e.g. a table set from a script)
      Curve c;
      c.RawPoints() = { CurvePoint{ 0.7, 1.5 }, CurvePoint{ 0.2, 0.5 }, CurvePoint{ 0.2, 9.0 },
                        CurvePoint{ std::nan( "" ), 1.0 }, CurvePoint{ 2.0, -1.0 } };
      c.Normalize();
      CHECK( c.Size() == 4 );
      CHECK( c[0].x == 0.0 && c[0].y == 0.5 );
      CHECK( c[1].x == 0.2 && c[1].y == 0.5 );
      CHECK( c[2].x == 0.7 && c[2].y == 1.5 );
      CHECK( c[3].x == 1.0 && c[3].y == 0.0 );
      for ( std::size_t i = 1; i < c.Size(); ++i )
         CHECK( c[i].x - c[i-1].x >= satlum::kMinSpacing );
      c.RawPoints().clear();
      c.Normalize();
      CHECK( c.IsIdentity() && c.Size() == 2 );
   }

   {  // Sample agrees with Evaluate
      Curve c;
      c.Insert( 0.25, 0.4 );
      c.Insert( 0.75, 1.9 );
      const std::vector<double> s = c.Sample( 101 );
      for ( std::size_t k = 0; k < s.size(); ++k )
         CHECK( s[k] == c.Evaluate( double( k )/100 ) );
   }

   if ( s_failures == 0 )
      std::printf( "all curve tests passed\n" );
   return s_failures == 0 ? 0 : 1;
}
