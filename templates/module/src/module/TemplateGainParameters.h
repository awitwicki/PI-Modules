#pragma once

#include <pcl/MetaParameter.h>

namespace pcl
{

PCL_BEGIN_LOCAL

// Parameter ids are the public scripting and process-icon interface: once a
// release is out, do not rename or remove them.

class TemplateGainAmount : public MetaFloat
{
public:

   TemplateGainAmount( MetaProcess* );

   IsoString Id() const override;
   int Precision() const override;
   double DefaultValue() const override;
   double MinimumValue() const override;
   double MaximumValue() const override;
};

extern TemplateGainAmount* TheTemplateGainAmountParameter;

class TemplateGainInvert : public MetaBoolean
{
public:

   TemplateGainInvert( MetaProcess* );

   IsoString Id() const override;
   bool DefaultValue() const override;
};

extern TemplateGainInvert* TheTemplateGainInvertParameter;

PCL_END_LOCAL

} // pcl
