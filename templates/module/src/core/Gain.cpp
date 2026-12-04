#include "Gain.h"

#include <algorithm>

namespace templategain {

double ApplyGain( double v, const GainParams& p )
{
   const double r = std::clamp( v*p.amount, 0.0, 1.0 );
   return p.invert ? 1.0 - r : r;
}

bool IsIdentity( const GainParams& p )
{
   return p.amount == 1.0f && !p.invert;
}

} // namespace templategain
