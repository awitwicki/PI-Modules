#ifndef __SatVsLumProcess_h
#define __SatVsLumProcess_h

#include <pcl/MetaProcess.h>

namespace pcl
{

class SatVsLumProcess : public MetaProcess
{
public:

   SatVsLumProcess();

   IsoString Id() const override;
   IsoString Categories() const override;
   uint32 Version() const override;
   String Description() const override;
   IsoString IconImageSVG() const override;
   ProcessInterface* DefaultInterface() const override;
   ProcessImplementation* Create() const override;
   ProcessImplementation* Clone( const ProcessImplementation& ) const override;
};

PCL_BEGIN_LOCAL
extern SatVsLumProcess* TheSatVsLumProcess;
PCL_END_LOCAL

} // pcl

#endif   // __SatVsLumProcess_h
