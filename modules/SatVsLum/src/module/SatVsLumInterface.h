#ifndef __SatVsLumInterface_h
#define __SatVsLumInterface_h

#include <pcl/Bitmap.h>
#include <pcl/ComboBox.h>
#include <pcl/Control.h>
#include <pcl/Label.h>
#include <pcl/NumericControl.h>
#include <pcl/ProcessInterface.h>
#include <pcl/Sizer.h>
#include <pcl/Thread.h>
#include <pcl/Timer.h>
#include <pcl/ToolButton.h>

#include "SatVsLumInstance.h"

namespace pcl
{

class VectorGraphics;

class SatVsLumInterface : public ProcessInterface
{
public:

   SatVsLumInterface();
   virtual ~SatVsLumInterface();

   IsoString Id() const override;
   MetaProcess* Process() const override;
   IsoString IconImageSVG() const override;
   InterfaceFeatures Features() const override;
   void ApplyInstance() const override;
   void RealTimePreviewUpdated( bool active ) override;
   void ResetInstance() override;
   bool Launch( const MetaProcess&, const ProcessImplementation*, bool& dynamic, unsigned& /*flags*/ ) override;
   ProcessImplementation* NewProcess() const override;
   bool ValidateProcess( const ProcessImplementation&, String& whyNot ) const override;
   bool RequiresInstanceValidation() const override;
   bool ImportProcess( const ProcessImplementation& ) override;
   bool RequiresRealTimePreviewUpdate( const UInt16Image&, const View&, const Rect&, int zoomLevel ) const override;
   bool GenerateRealTimePreview( UInt16Image&, const View&, const Rect&, int zoomLevel, String& info ) const override;
   bool WantsReadoutNotifications() const override;
   void BeginReadout( const View& ) override;
   void UpdateReadout( const View&, const DPoint&, double R, double G, double B, double A ) override;
   void EndReadout( const View& ) override;

private:

   // Always holds a normalized curve.
   SatVsLumInstance m_instance;

   class RealTimeThread : public Thread
   {
   public:

      UInt16Image m_image;

      RealTimeThread();

      void Reset( const UInt16Image&, const SatVsLumInstance& );
      void Run() override;

   private:

      SatVsLumInstance m_instance;
   };

   mutable RealTimeThread* m_realTimeThread = nullptr;

   struct GUIData
   {
      GUIData( SatVsLumInterface& );

      VerticalSizer     Global_Sizer;
         Control           Curve_Control;
         HorizontalSizer   Point_Sizer;
            ToolButton        Channel_ToolButtons[ 4 ];   // indexed by SVLChannel
            NumericEdit       Lum_NumericEdit;
            NumericEdit       Sat_NumericEdit;
            Label             Range_Label;
            ComboBox          Range_ComboBox;
            ToolButton        ClearCurve_ToolButton;
         Label             Info_Label;

      Timer UpdateRealTimePreview_Timer;
   };

   GUIData* GUI = nullptr;

   int       m_channel       = 0;      // SVLChannel: the curve being edited
   size_type m_currentPoint  = 0;
   double    m_range         = 2;      // top of the vertical axis: 2, 4 or 8
   bool      m_dragging      = false;
   DPoint    m_dragOffset    = 0.0;    // point - cursor at the start of a drag, curve coordinates
   bool      m_cursorInside  = false;
   DPoint    m_cursorPos     = 0.0;    // curve coordinates
   bool      m_readoutActive = false;
   double    m_readoutLum    = 0;
   double    m_readoutSat    = 0;
   Bitmap    m_background    = Bitmap::Null();   // luminance ramp + grid

   // The curve being edited.
   satlum::Curve& Curve() { return m_instance.p_curves[m_channel]; }
   const satlum::Curve& Curve() const { return m_instance.p_curves[m_channel]; }

   // Curve <-> control (physical pixel) coordinates.
   Rect PlotRect() const;
   DPoint CurveToControl( double x, double y ) const;
   DPoint ControlToCurve( const Point& ) const;
   size_type FindPoint( const Point& ) const;

   void FitRange();
   void SelectChannel( int );
   void SelectPoint( size_type );
   void PlotCurve( VectorGraphics&, const satlum::Curve&, RGBA color, bool active ) const;
   void CurveEdited();
   void UpdateControls();
   void UpdatePointControls();
   void UpdateInfo();
   void UpdateRealTimePreview();
   void RegenerateBackground();

   void e_Paint( Control& sender, const Rect& updateRect );
   void e_Resize( Control& sender, int newWidth, int newHeight, int oldWidth, int oldHeight );
   void e_Enter( Control& sender );
   void e_Leave( Control& sender );
   void e_MousePress( Control& sender, const Point& pos, int button, unsigned buttons, unsigned modifiers );
   void e_MouseRelease( Control& sender, const Point& pos, int button, unsigned buttons, unsigned modifiers );
   void e_MouseMove( Control& sender, const Point& pos, unsigned buttons, unsigned modifiers );
   void e_ValueUpdated( NumericEdit& sender, double value );
   void e_Click( Button& sender, bool checked );
   void e_ItemSelected( ComboBox& sender, int itemIndex );
   void e_Timer( Timer& sender );

   friend struct GUIData;
};

PCL_BEGIN_LOCAL
extern SatVsLumInterface* TheSatVsLumInterface;
PCL_END_LOCAL

} // pcl

#endif   // __SatVsLumInterface_h
