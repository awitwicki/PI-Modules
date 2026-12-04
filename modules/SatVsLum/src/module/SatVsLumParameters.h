#ifndef __SatVsLumParameters_h
#define __SatVsLumParameters_h

#include <pcl/MetaParameter.h>

namespace pcl
{

PCL_BEGIN_LOCAL

// ----------------------------------------------------------------------------
// Four curves, each a table of (x, y) rows: x = luminance (CIE L*, [0,1]),
// y = saturation factor ([0,8], 1 = unchanged).
//
//    curve    all colors
//    curveR   reds
//    curveG   greens
//    curveB   blues

namespace SVLChannel
{
   enum { Master, Red, Green, Blue, NumberOfChannels };
}

class SVLCurve : public MetaTable
{
public:

   SVLCurve( MetaProcess*, int channel );

   IsoString Id() const override;

   int Channel() const { return m_channel; }

private:

   int m_channel;
};

extern SVLCurve* TheSVLCurveParameters[ SVLChannel::NumberOfChannels ];

// ----------------------------------------------------------------------------

class SVLCurveX : public MetaDouble
{
public:

   SVLCurveX( SVLCurve* );

   IsoString Id() const override;
   int Precision() const override;
   double DefaultValue() const override;
   double MinimumValue() const override;
   double MaximumValue() const override;

   int Channel() const { return m_channel; }

private:

   int m_channel;
};

extern SVLCurveX* TheSVLCurveXParameters[ SVLChannel::NumberOfChannels ];

// ----------------------------------------------------------------------------

class SVLCurveY : public MetaDouble
{
public:

   SVLCurveY( SVLCurve* );

   IsoString Id() const override;
   int Precision() const override;
   double DefaultValue() const override;
   double MinimumValue() const override;
   double MaximumValue() const override;

   int Channel() const { return m_channel; }

private:

   int m_channel;
};

extern SVLCurveY* TheSVLCurveYParameters[ SVLChannel::NumberOfChannels ];

// ----------------------------------------------------------------------------

PCL_END_LOCAL

} // pcl

#endif   // __SatVsLumParameters_h
