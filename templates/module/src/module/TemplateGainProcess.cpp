#include "TemplateGainProcess.h"
#include "TemplateGainInstance.h"
#include "TemplateGainInterface.h"
#include "TemplateGainParameters.h"

#include <ModuleConfig.h>

namespace pcl
{

TemplateGainProcess* TheTemplateGainProcess = nullptr;

TemplateGainProcess::TemplateGainProcess()
{
   TheTemplateGainProcess = this;

   // Parameters are registered here and owned by PCL.
   new TemplateGainAmount( this );
   new TemplateGainInvert( this );
}

IsoString TemplateGainProcess::Id() const
{
   return "TemplateGain";
}

IsoString TemplateGainProcess::Categories() const
{
   return "Utilities";
}

uint32 TemplateGainProcess::Version() const
{
   return 0x100;
}

String TemplateGainProcess::Description() const
{
   return "<html><p>Example process: multiplies all samples by a factor, clips them to [0,1] "
          "and optionally inverts the result.</p></html>";
}

IsoString TemplateGainProcess::IconImageSVG() const
{
   return kModuleIconSVG;
}

ProcessInterface* TemplateGainProcess::DefaultInterface() const
{
   return TheTemplateGainInterface;
}

ProcessImplementation* TemplateGainProcess::Create() const
{
   return new TemplateGainInstance( this );
}

ProcessImplementation* TemplateGainProcess::Clone( const ProcessImplementation& p ) const
{
   const TemplateGainInstance* instance = dynamic_cast<const TemplateGainInstance*>( &p );
   return (instance != nullptr) ? new TemplateGainInstance( *instance ) : nullptr;
}

} // pcl
