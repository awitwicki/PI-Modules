#ifndef __SatVsLumModule_h
#define __SatVsLumModule_h

#include <pcl/MetaModule.h>

namespace pcl
{

class SatVsLumModule : public MetaModule
{
public:

   SatVsLumModule();

   const char* Version() const override;
   IsoString Name() const override;
   String Description() const override;
   String Company() const override;
   String Author() const override;
   String Copyright() const override;
   String TradeMarks() const override;
   String OriginalFileName() const override;
   void GetReleaseDate( int& year, int& month, int& day ) const override;
};

} // pcl

#endif   // __SatVsLumModule_h
