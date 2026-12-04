// Bump the version and the release date for every release: PixInsight and
// scripts/package.sh both read them from here.
#define MODULE_VERSION_MAJOR     0
#define MODULE_VERSION_MINOR     1
#define MODULE_VERSION_REVISION  0
#define MODULE_VERSION_BUILD     1
#define MODULE_VERSION_LANGUAGE  eng

#define MODULE_RELEASE_YEAR      2026
#define MODULE_RELEASE_MONTH     1
#define MODULE_RELEASE_DAY       1

#include "TemplateGainModule.h"
#include "TemplateGainProcess.h"
#include "TemplateGainInterface.h"

#include <ModuleConfig.h>

namespace pcl
{

TemplateGainModule::TemplateGainModule()
{
}

const char* TemplateGainModule::Version() const
{
   return PCL_MODULE_VERSION( MODULE_VERSION_MAJOR,
                              MODULE_VERSION_MINOR,
                              MODULE_VERSION_REVISION,
                              MODULE_VERSION_BUILD,
                              MODULE_VERSION_LANGUAGE );
}

IsoString TemplateGainModule::Name() const
{
   return "TemplateGain";
}

String TemplateGainModule::Description() const
{
   return "TemplateGain - example PixInsight process module";
}

String TemplateGainModule::Company() const
{
   return String();
}

String TemplateGainModule::Author() const
{
   return String::UTF8ToUTF16( MODULE_CONFIG_AUTHOR );
}

String TemplateGainModule::Copyright() const
{
   return "Copyright (c) " + String( MODULE_RELEASE_YEAR ) + ' ' + Author();
}

String TemplateGainModule::TradeMarks() const
{
   return "PixInsight";
}

String TemplateGainModule::OriginalFileName() const
{
#ifdef __PCL_MACOSX
   return "TemplateGain-pxm.dylib";
#else
   return "TemplateGain-pxm.dll";
#endif
}

void TemplateGainModule::GetReleaseDate( int& year, int& month, int& day ) const
{
   year  = MODULE_RELEASE_YEAR;
   month = MODULE_RELEASE_MONTH;
   day   = MODULE_RELEASE_DAY;
}

} // pcl

PCL_MODULE_EXPORT int InstallPixInsightModule( int mode )
{
   new pcl::TemplateGainModule;

   if ( mode == pcl::InstallMode::FullInstall )
   {
      new pcl::TemplateGainProcess;
      new pcl::TemplateGainInterface;
   }

   return 0;
}
