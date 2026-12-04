#include "TemplateGainInterface.h"
#include "TemplateGainParameters.h"
#include "TemplateGainProcess.h"

#include <pcl/RealTimePreview.h>

namespace pcl
{

TemplateGainInterface* TheTemplateGainInterface = nullptr;

TemplateGainInterface::TemplateGainInterface()
   : m_instance( TheTemplateGainProcess )
{
   TheTemplateGainInterface = this;
}

TemplateGainInterface::~TemplateGainInterface()
{
   if ( GUI != nullptr )
      delete GUI, GUI = nullptr;
}

IsoString TemplateGainInterface::Id() const
{
   return "TemplateGain";
}

MetaProcess* TemplateGainInterface::Process() const
{
   return TheTemplateGainProcess;
}

IsoString TemplateGainInterface::IconImageSVG() const
{
   return TheTemplateGainProcess->IconImageSVG();
}

InterfaceFeatures TemplateGainInterface::Features() const
{
   return InterfaceFeature::Default | InterfaceFeature::RealTimeButton;
}

void TemplateGainInterface::ApplyInstance() const
{
   m_instance.LaunchOnCurrentView();
}

void TemplateGainInterface::RealTimePreviewUpdated( bool active )
{
   if ( GUI != nullptr )
      if ( active )
         RealTimePreview::SetOwner( *this ); // implicitly updates the preview
      else
         RealTimePreview::SetOwner( ProcessInterface::Null() );
}

void TemplateGainInterface::ResetInstance()
{
   TemplateGainInstance defaultInstance( TheTemplateGainProcess );
   ImportProcess( defaultInstance );
}

bool TemplateGainInterface::Launch( const MetaProcess& P, const ProcessImplementation*, bool& dynamic, unsigned& /*flags*/ )
{
   if ( GUI == nullptr )
   {
      GUI = new GUIData( *this );
      SetWindowTitle( "TemplateGain" );
      UpdateControls();
   }

   dynamic = false;
   return &P == TheTemplateGainProcess;
}

ProcessImplementation* TemplateGainInterface::NewProcess() const
{
   return new TemplateGainInstance( m_instance );
}

bool TemplateGainInterface::ValidateProcess( const ProcessImplementation& p, String& whyNot ) const
{
   if ( dynamic_cast<const TemplateGainInstance*>( &p ) != nullptr )
      return true;
   whyNot = "Not a TemplateGain instance.";
   return false;
}

bool TemplateGainInterface::RequiresInstanceValidation() const
{
   return true;
}

bool TemplateGainInterface::ImportProcess( const ProcessImplementation& p )
{
   m_instance.Assign( p );
   UpdateControls();
   UpdateRealTimePreview();
   return true;
}

bool TemplateGainInterface::RequiresRealTimePreviewUpdate( const UInt16Image&, const View&, const Rect&, int ) const
{
   return true;
}

// A cheap per-pixel operation can run synchronously. Anything slower needs an
// abortable worker thread (see the skill's PCL patterns reference).
bool TemplateGainInterface::GenerateRealTimePreview( UInt16Image& image, const View&, const Rect&, int, String& ) const
{
   m_instance.Preview( image );
   return true;
}

void TemplateGainInterface::UpdateControls()
{
   if ( GUI != nullptr )
   {
      GUI->Amount_NumericControl.SetValue( m_instance.p_amount );
      GUI->Invert_CheckBox.SetChecked( m_instance.p_invert );
   }
}

void TemplateGainInterface::UpdateRealTimePreview()
{
   if ( IsRealTimePreviewActive() )
      RealTimePreview::Update();
}

void TemplateGainInterface::e_ValueUpdated( NumericEdit& sender, double value )
{
   if ( sender == GUI->Amount_NumericControl )
   {
      m_instance.p_amount = value;
      UpdateRealTimePreview();
   }
}

void TemplateGainInterface::e_Click( Button& sender, bool checked )
{
   if ( sender == GUI->Invert_CheckBox )
   {
      m_instance.p_invert = checked;
      UpdateRealTimePreview();
   }
}

// ----------------------------------------------------------------------------

TemplateGainInterface::GUIData::GUIData( TemplateGainInterface& w )
{
   const int labelWidth = w.Font().Width( String( "Amount:" ) + 'M' );

   Amount_NumericControl.label.SetText( "Amount:" );
   Amount_NumericControl.label.SetFixedWidth( labelWidth );
   Amount_NumericControl.slider.SetRange( 0, 1000 );
   Amount_NumericControl.slider.SetScaledMinWidth( 250 );
   Amount_NumericControl.SetReal();
   Amount_NumericControl.SetRange( TheTemplateGainAmountParameter->MinimumValue(),
                                   TheTemplateGainAmountParameter->MaximumValue() );
   Amount_NumericControl.SetPrecision( TheTemplateGainAmountParameter->Precision() );
   Amount_NumericControl.SetToolTip( "<p>Multiplier applied to every sample. 1 leaves the image unchanged.</p>" );
   Amount_NumericControl.OnValueUpdated( (NumericEdit::value_event_handler)&TemplateGainInterface::e_ValueUpdated, w );

   Invert_CheckBox.SetText( "Invert" );
   Invert_CheckBox.SetToolTip( "<p>Invert the result.</p>" );
   Invert_CheckBox.OnClick( (pcl::Button::click_event_handler)&TemplateGainInterface::e_Click, w );

   Invert_Sizer.AddUnscaledSpacing( labelWidth + w.LogicalPixelsToPhysical( 4 ) );
   Invert_Sizer.Add( Invert_CheckBox );
   Invert_Sizer.AddStretch();

   Global_Sizer.SetMargin( 8 );
   Global_Sizer.SetSpacing( 6 );
   Global_Sizer.Add( Amount_NumericControl );
   Global_Sizer.Add( Invert_Sizer );

   w.SetSizer( Global_Sizer );
   w.EnsureLayoutUpdated();
   w.AdjustToContents();
   w.SetFixedSize();
}

} // pcl
