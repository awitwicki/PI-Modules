#include "SatVsLumProcess.h"
#include "SatVsLumInstance.h"
#include "SatVsLumInterface.h"
#include "SatVsLumParameters.h"

#include <ModuleConfig.h>

namespace pcl
{

SatVsLumProcess* TheSatVsLumProcess = nullptr;

SatVsLumProcess::SatVsLumProcess()
{
   TheSatVsLumProcess = this;

   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
   {
      new SVLCurve( this, c );
      new SVLCurveX( TheSVLCurveParameters[c] );
      new SVLCurveY( TheSVLCurveParameters[c] );
   }
}

IsoString SatVsLumProcess::Id() const
{
   return "SatVsLum";
}

IsoString SatVsLumProcess::Categories() const
{
   return "IntensityTransformations";
}

uint32 SatVsLumProcess::Version() const
{
   return 0x100;
}

String SatVsLumProcess::Description() const
{
   return "<html>"
          "<p>Changes color saturation as a function of luminance, with a curve: the horizontal axis is the "
          "lightness of a pixel (CIE L*, from black to white) and the vertical axis is the factor its "
          "saturation is multiplied by (1 leaves the pixel unchanged). This does in one step what otherwise "
          "needs a luminance mask and ColorSaturation or CurvesTransformation.</p>"
          "<p>Besides the main curve, which acts on all colors, there is one curve for reds, one for greens "
          "and one for blues. They act according to the hue of a pixel: a pure red pixel follows the red "
          "curve only, a yellow one follows the red and green curves half and half, and so on. The result "
          "is multiplied by the main curve.</p>"
          "<p>Saturation is the S component of the HSVL space of the image's RGB working space, as in "
          "ColorSaturation: hue, value and lightness are preserved.</p>"
          "</html>";
}

IsoString SatVsLumProcess::IconImageSVG() const
{
   return kModuleIconSVG;
}

ProcessInterface* SatVsLumProcess::DefaultInterface() const
{
   return TheSatVsLumInterface;
}

ProcessImplementation* SatVsLumProcess::Create() const
{
   return new SatVsLumInstance( this );
}

ProcessImplementation* SatVsLumProcess::Clone( const ProcessImplementation& p ) const
{
   const SatVsLumInstance* instance = dynamic_cast<const SatVsLumInstance*>( &p );
   return (instance != nullptr) ? new SatVsLumInstance( *instance ) : nullptr;
}

} // pcl
