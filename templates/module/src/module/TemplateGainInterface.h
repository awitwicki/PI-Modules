#pragma once

#include <pcl/CheckBox.h>
#include <pcl/NumericControl.h>
#include <pcl/ProcessInterface.h>
#include <pcl/Sizer.h>

#include "TemplateGainInstance.h"

namespace pcl
{

class TemplateGainInterface : public ProcessInterface
{
public:

   TemplateGainInterface();
   virtual ~TemplateGainInterface();

   IsoString Id() const override;
   MetaProcess* Process() const override;
   IsoString IconImageSVG() const override;
   InterfaceFeatures Features() const override;
   void ApplyInstance() const override;
   void RealTimePreviewUpdated( bool active ) override;
   void ResetInstance() override;
   bool Launch( const MetaProcess&, const ProcessImplementation*, bool& dynamic, unsigned& flags ) override;
   ProcessImplementation* NewProcess() const override;
   bool ValidateProcess( const ProcessImplementation&, String& whyNot ) const override;
   bool RequiresInstanceValidation() const override;
   bool ImportProcess( const ProcessImplementation& ) override;
   bool RequiresRealTimePreviewUpdate( const UInt16Image&, const View&, const Rect&, int zoomLevel ) const override;
   bool GenerateRealTimePreview( UInt16Image&, const View&, const Rect&, int zoomLevel, String& info ) const override;

private:

   TemplateGainInstance m_instance;

   struct GUIData
   {
      GUIData( TemplateGainInterface& );

      VerticalSizer     Global_Sizer;
         NumericControl    Amount_NumericControl;
         HorizontalSizer   Invert_Sizer;
            CheckBox          Invert_CheckBox;
   };

   GUIData* GUI = nullptr;

   void UpdateControls();
   void UpdateRealTimePreview();

   void e_ValueUpdated( NumericEdit& sender, double value );
   void e_Click( Button& sender, bool checked );

   friend struct GUIData;
};

PCL_BEGIN_LOCAL
extern TemplateGainInterface* TheTemplateGainInterface;
PCL_END_LOCAL

} // pcl
