#pragma once

#include <pcl/MetaProcess.h>

namespace pcl
{

class TemplateGainProcess : public MetaProcess
{
public:

   TemplateGainProcess();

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
extern TemplateGainProcess* TheTemplateGainProcess;
PCL_END_LOCAL

} // pcl
