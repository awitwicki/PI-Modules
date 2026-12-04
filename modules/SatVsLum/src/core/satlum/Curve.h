// SatVsLum - saturation versus luminance curve for PixInsight.
//
// The curve itself: a list of control points (x = luminance in [0,1],
// y = saturation factor in [0,kMaxFactor]) joined by a monotone cubic
// (Fritsch-Carlson / PCHIP) interpolant, which is smooth but never overshoots
// its control points. Pure C++20, no PCL.
#ifndef SATLUM_CURVE_H
#define SATLUM_CURVE_H

#include <cstddef>
#include <vector>

namespace satlum
{

struct CurvePoint
{
   double x = 0;   // luminance, [0,1]
   double y = 1;   // saturation factor, [0,kMaxFactor]; 1 = unchanged
};

inline constexpr double kMaxFactor = 8.0;
inline constexpr double kMinSpacing = 1.0e-4;   // smallest x distance between two points

class Curve
{
public:

   // The identity curve: (0,1) and (1,1).
   Curve();

   std::size_t Size() const { return m_points.size(); }
   const CurvePoint& operator []( std::size_t i ) const { return m_points[i]; }
   const std::vector<CurvePoint>& Points() const { return m_points; }

   // Raw access for loading points from outside (process parameters). Call
   // Normalize() before evaluating a curve that was filled this way.
   std::vector<CurvePoint>& RawPoints() { return m_points; }

   // Makes any list of points a valid curve: non-finite points are dropped,
   // values are clamped, points are sorted by x, points closer than
   // kMinSpacing are merged (the first one wins) and end points at x = 0 and
   // x = 1 are added if missing (with the y of the nearest point).
   void Normalize();

   void Reset();
   bool IsIdentity() const;

   // Inserts a point; a point that already exists within kMinSpacing of x is
   // moved instead. Returns the index of the point.
   std::size_t Insert( double x, double y );

   // Removes an interior point. The two end points cannot be removed: for
   // them the factor is reset to 1. Returns false if i is out of range.
   bool Remove( std::size_t i );

   // Moves a point. x is confined between the neighbours (the end points keep
   // their x), so the index of the point never changes.
   void Move( std::size_t i, double x, double y );

   // Curve value at x (x is clamped to [0,1]).
   double Evaluate( double x ) const;

   // n >= 2 samples at x = i/(n-1).
   std::vector<double> Sample( std::size_t n ) const;

private:

   std::vector<CurvePoint> m_points;

   std::vector<double> Slopes() const;
   double EvaluateWith( const std::vector<double>& slopes, double x ) const;
};

} // satlum

#endif   // SATLUM_CURVE_H
