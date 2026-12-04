#include "TemplateGainParameters.h"

namespace pcl
{

TemplateGainAmount* TheTemplateGainAmountParameter = nullptr;
TemplateGainInvert* TheTemplateGainInvertParameter = nullptr;

// ----------------------------------------------------------------------------

TemplateGainAmount::TemplateGainAmount( MetaProcess* P ) : MetaFloat( P )
{
   TheTemplateGainAmountParameter = this;
}

IsoString TemplateGainAmount::Id() const
{
   return "amount";
}

int TemplateGainAmount::Precision() const
{
   return 4;
}

double TemplateGainAmount::DefaultValue() const
{
   return 1;
}

double TemplateGainAmount::MinimumValue() const
{
   return 0;
}

double TemplateGainAmount::MaximumValue() const
{
   return 10;
}

// ----------------------------------------------------------------------------

TemplateGainInvert::TemplateGainInvert( MetaProcess* P ) : MetaBoolean( P )
{
   TheTemplateGainInvertParameter = this;
}

IsoString TemplateGainInvert::Id() const
{
   return "invert";
}

bool TemplateGainInvert::DefaultValue() const
{
   return false;
}

} // pcl
