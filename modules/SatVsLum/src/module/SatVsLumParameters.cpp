#include "SatVsLumParameters.h"

#include <satlum/Curve.h>

namespace pcl
{

SVLCurve*  TheSVLCurveParameters[ SVLChannel::NumberOfChannels ] = {};
SVLCurveX* TheSVLCurveXParameters[ SVLChannel::NumberOfChannels ] = {};
SVLCurveY* TheSVLCurveYParameters[ SVLChannel::NumberOfChannels ] = {};

// ----------------------------------------------------------------------------

SVLCurve::SVLCurve( MetaProcess* P, int channel ) : MetaTable( P ), m_channel( channel )
{
   TheSVLCurveParameters[channel] = this;
}

IsoString SVLCurve::Id() const
{
   switch ( m_channel )
   {
   default:
   case SVLChannel::Master: return "curve";
   case SVLChannel::Red:    return "curveR";
   case SVLChannel::Green:  return "curveG";
   case SVLChannel::Blue:   return "curveB";
   }
}

// ----------------------------------------------------------------------------

SVLCurveX::SVLCurveX( SVLCurve* T ) : MetaDouble( T ), m_channel( T->Channel() )
{
   TheSVLCurveXParameters[m_channel] = this;
}

IsoString SVLCurveX::Id() const
{
   return "x";
}

int SVLCurveX::Precision() const
{
   return 5;
}

double SVLCurveX::DefaultValue() const
{
   return 0.0;
}

double SVLCurveX::MinimumValue() const
{
   return 0.0;
}

double SVLCurveX::MaximumValue() const
{
   return 1.0;
}

// ----------------------------------------------------------------------------

SVLCurveY::SVLCurveY( SVLCurve* T ) : MetaDouble( T ), m_channel( T->Channel() )
{
   TheSVLCurveYParameters[m_channel] = this;
}

IsoString SVLCurveY::Id() const
{
   return "y";
}

int SVLCurveY::Precision() const
{
   return 4;
}

double SVLCurveY::DefaultValue() const
{
   return 1.0;
}

double SVLCurveY::MinimumValue() const
{
   return 0.0;
}

double SVLCurveY::MaximumValue() const
{
   return satlum::kMaxFactor;
}

// ----------------------------------------------------------------------------

} // pcl
