#pragma once
// The algorithm of the example module: pure C++, no PCL. Replace with yours.

namespace templategain {

struct GainParams
{
   float amount = 1.0f;   // multiplier, 1 = unchanged
   bool  invert = false;  // invert after multiplying
};

// v is a normalized sample in [0,1]; the result is clipped to [0,1].
double ApplyGain( double v, const GainParams& p );

bool IsIdentity( const GainParams& p );

} // namespace templategain
