// SatVsLum - saturation versus luminance curve for PixInsight.

#define MODULE_VERSION_MAJOR     0
#define MODULE_VERSION_MINOR     1
#define MODULE_VERSION_REVISION  0
#define MODULE_VERSION_BUILD     1
#define MODULE_VERSION_LANGUAGE  eng

#define MODULE_RELEASE_YEAR      2026
#define MODULE_RELEASE_MONTH     12
#define MODULE_RELEASE_DAY       3

#include "SatVsLumModule.h"
#include "SatVsLumProcess.h"
#include "SatVsLumInterface.h"

namespace pcl
{

SatVsLumModule::SatVsLumModule()
{
}

const char* SatVsLumModule::Version() const
{
   return PCL_MODULE_VERSION( MODULE_VERSION_MAJOR,
                              MODULE_VERSION_MINOR,
                              MODULE_VERSION_REVISION,
                              MODULE_VERSION_BUILD,
                              MODULE_VERSION_LANGUAGE );
}

IsoString SatVsLumModule::Name() const
{
   return "SatVsLum";
}

String SatVsLumModule::Description() const
{
   return "SatVsLum - Saturation versus luminance curve for PixInsight";
}

String SatVsLumModule::Company() const
{
   return String();
}

String SatVsLumModule::Author() const
{
   return "A. Witwicki";
}

String SatVsLumModule::Copyright() const
{
   return "Copyright (c) 2026 A. Witwicki";
}

String SatVsLumModule::TradeMarks() const
{
   return "PixInsight";
}

String SatVsLumModule::OriginalFileName() const
{
#ifdef __PCL_MACOSX
   return "SatVsLum-pxm.dylib";
#else
   return "SatVsLum-pxm.dll";
#endif
}

void SatVsLumModule::GetReleaseDate( int& year, int& month, int& day ) const
{
   year  = MODULE_RELEASE_YEAR;
   month = MODULE_RELEASE_MONTH;
   day   = MODULE_RELEASE_DAY;
}

} // pcl

PCL_MODULE_EXPORT int InstallPixInsightModule( int mode )
{
   new pcl::SatVsLumModule;

   if ( mode == pcl::InstallMode::FullInstall )
   {
      new pcl::SatVsLumProcess;
      new pcl::SatVsLumInterface;
   }

   return 0;
}
