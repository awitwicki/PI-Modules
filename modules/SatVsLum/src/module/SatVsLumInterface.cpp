#include "SatVsLumInterface.h"
#include "SatVsLumParameters.h"
#include "SatVsLumProcess.h"

#include <pcl/Graphics.h>
#include <pcl/ImageWindow.h>
#include <pcl/RealTimePreview.h>
#include <pcl/View.h>

#include <vector>

namespace pcl
{

SatVsLumInterface* TheSatVsLumInterface = nullptr;

static const size_type kNoPoint = ~size_type( 0 );

// Logical pixels.
static const int kPointRadius = 5;

// Curve colors, indexed by SVLChannel: saturated primaries, as on the channel
// buttons. Blue is slightly lifted, or it would vanish on the dark end of the ramp.
static const RGBA kChannelColors[] = { 0xFFFFFFFF, 0xFFFF0000, 0xFF00E800, 0xFF2050FF };
static const char* const kChannelIcons[] = { ":/toolbar/image-display-rgb.png", ":/toolbar/image-display-red.png",
                                             ":/toolbar/image-display-green.png", ":/toolbar/image-display-blue.png" };
static const char* const kChannelNames[] = { "RGB", "R", "G", "B" };
static const int kPickTolerance = 9;

SatVsLumInterface::SatVsLumInterface()
   : m_instance( TheSatVsLumProcess )
{
   TheSatVsLumInterface = this;
}

SatVsLumInterface::~SatVsLumInterface()
{
   if ( GUI != nullptr )
      delete GUI, GUI = nullptr;
}

IsoString SatVsLumInterface::Id() const
{
   return "SatVsLum";
}

MetaProcess* SatVsLumInterface::Process() const
{
   return TheSatVsLumProcess;
}

IsoString SatVsLumInterface::IconImageSVG() const
{
   return TheSatVsLumProcess->IconImageSVG();
}

InterfaceFeatures SatVsLumInterface::Features() const
{
   // No documentation page.
   return InterfaceFeature::DragObject | InterfaceFeature::ApplyToViewButton
        | InterfaceFeature::RealTimeButton | InterfaceFeature::ResetButton;
}

void SatVsLumInterface::ApplyInstance() const
{
   m_instance.LaunchOnCurrentView();
}

void SatVsLumInterface::RealTimePreviewUpdated( bool active )
{
   if ( GUI != nullptr )
      if ( active )
         RealTimePreview::SetOwner( *this ); // implicitly updates the real-time preview
      else
         RealTimePreview::SetOwner( ProcessInterface::Null() );
}

void SatVsLumInterface::ResetInstance()
{
   SatVsLumInstance defaultInstance( TheSatVsLumProcess );
   ImportProcess( defaultInstance );
}

bool SatVsLumInterface::Launch( const MetaProcess& P, const ProcessImplementation*, bool& dynamic, unsigned& /*flags*/ )
{
   if ( GUI == nullptr )
   {
      GUI = new GUIData( *this );
      SetWindowTitle( "SatVsLum" );
      UpdateControls();
   }

   dynamic = false;
   return &P == TheSatVsLumProcess;
}

ProcessImplementation* SatVsLumInterface::NewProcess() const
{
   return new SatVsLumInstance( m_instance );
}

bool SatVsLumInterface::ValidateProcess( const ProcessImplementation& p, String& whyNot ) const
{
   if ( dynamic_cast<const SatVsLumInstance*>( &p ) != nullptr )
      return true;
   whyNot = "Not a SatVsLum instance.";
   return false;
}

bool SatVsLumInterface::RequiresInstanceValidation() const
{
   return true;
}

bool SatVsLumInterface::ImportProcess( const ProcessImplementation& p )
{
   m_instance.Assign( p );
   for ( satlum::Curve& curve : m_instance.p_curves )
      curve.Normalize();
   m_currentPoint = 0;
   m_dragging = false;
   UpdateControls();
   UpdateRealTimePreview();
   return true;
}

// ----------------------------------------------------------------------------
// Real-time preview, as in PCL's ColorSaturation: the work runs in a thread
// that is aborted and restarted whenever the curve changes meanwhile.

bool SatVsLumInterface::RequiresRealTimePreviewUpdate( const UInt16Image& image, const View&, const Rect&, int ) const
{
   return image.IsColor();
}

SatVsLumInterface::RealTimeThread::RealTimeThread()
   : m_instance( TheSatVsLumProcess )
{
}

void SatVsLumInterface::RealTimeThread::Reset( const UInt16Image& image, const SatVsLumInstance& instance )
{
   image.ResetSelections();
   m_image.Assign( image );
   m_instance.Assign( instance );
}

void SatVsLumInterface::RealTimeThread::Run()
{
   m_instance.Preview( m_image, this );
}

bool SatVsLumInterface::GenerateRealTimePreview( UInt16Image& image, const View&, const Rect&, int, String& ) const
{
   if ( !image.IsColor() )
      return true;

   m_realTimeThread = new RealTimeThread;

   for ( ;; )
   {
      m_realTimeThread->Reset( image, m_instance );
      m_realTimeThread->Start();

      while ( m_realTimeThread->IsActive() )
      {
         ProcessEvents();

         if ( !IsRealTimePreviewActive() )
         {
            m_realTimeThread->Abort();
            m_realTimeThread->Wait();

            delete m_realTimeThread;
            m_realTimeThread = nullptr;
            return false;
         }
      }

      if ( !m_realTimeThread->IsAborted() )
      {
         image.Assign( m_realTimeThread->m_image );

         delete m_realTimeThread;
         m_realTimeThread = nullptr;
         return true;
      }
   }
}

void SatVsLumInterface::UpdateRealTimePreview()
{
   if ( IsRealTimePreviewActive() )
   {
      if ( m_realTimeThread != nullptr )
         m_realTimeThread->Abort();
      GUI->UpdateRealTimePreview_Timer.Start();
   }
}

void SatVsLumInterface::e_Timer( Timer& sender )
{
   if ( sender == GUI->UpdateRealTimePreview_Timer )
   {
      if ( m_realTimeThread != nullptr )
         if ( m_realTimeThread->IsActive() )
            return;

      if ( IsRealTimePreviewActive() )
         RealTimePreview::Update();
   }
}

// ----------------------------------------------------------------------------
// Readouts: while the mouse is pressed on an image, the lightness of the pixel
// under the cursor is marked on the curve.

bool SatVsLumInterface::WantsReadoutNotifications() const
{
   return true;
}

void SatVsLumInterface::BeginReadout( const View& )
{
   if ( GUI != nullptr )
      if ( IsVisible() )
         m_readoutActive = true;
}

void SatVsLumInterface::UpdateReadout( const View& v, const DPoint&, double R, double G, double B, double /*A*/ )
{
   if ( m_readoutActive )
   {
      RGBColorSystem rgbws;
      v.Window().GetRGBWS( rgbws );
      m_readoutLum = Range( double( rgbws.Lightness( R, G, B ) ), 0.0, 1.0 );
      m_readoutSat = rgbws.HSVSaturation( R, G, B );
      UpdateInfo();
      GUI->Curve_Control.Update();
   }
}

void SatVsLumInterface::EndReadout( const View& )
{
   if ( m_readoutActive )
   {
      m_readoutActive = false;
      UpdateInfo();
      GUI->Curve_Control.Update();
   }
}

// ----------------------------------------------------------------------------
// Geometry

Rect SatVsLumInterface::PlotRect() const
{
   // The plot fills the whole control. BoundsRect() and not ClientRect():
   // the latter is in the coordinates of the parent, so it is offset by the
   // margin of the sizer.
   Rect r = GUI->Curve_Control.BoundsRect();
   r.x1 = Max( 2, r.x1 );
   r.y1 = Max( 2, r.y1 );
   return r;
}

DPoint SatVsLumInterface::CurveToControl( double x, double y ) const
{
   const Rect r = PlotRect();
   return DPoint( r.x0 + x*(r.Width() - 1),
                  r.y1 - 1 - (y/m_range)*(r.Height() - 1) );
}

DPoint SatVsLumInterface::ControlToCurve( const Point& p ) const
{
   const Rect r = PlotRect();
   return DPoint( double( p.x - r.x0 )/(r.Width() - 1),
                  double( r.y1 - 1 - p.y )/(r.Height() - 1)*m_range );
}

size_type SatVsLumInterface::FindPoint( const Point& pos ) const
{
   const double tolerance = LogicalPixelsToPhysical( kPickTolerance );
   size_type best = kNoPoint;
   double bestDistance = 0;
   for ( size_type i = 0; i < Curve().Size(); ++i )
   {
      const DPoint c = CurveToControl( Curve()[i].x, Curve()[i].y );
      const double dx = c.x - pos.x;
      const double dy = c.y - pos.y;
      const double d = dx*dx + dy*dy;
      if ( d <= tolerance*tolerance )
         if ( best == kNoPoint || d < bestDistance )
            best = i, bestDistance = d;
   }
   return best;
}

// ----------------------------------------------------------------------------
// State changes and GUI updates

// Grows the vertical axis so that every point is inside it.
void SatVsLumInterface::FitRange()
{
   double top = 0;
   for ( const satlum::Curve& curve : m_instance.p_curves )
      for ( const satlum::CurvePoint& p : curve.Points() )
         top = Max( top, p.y );
   double range = m_range;
   while ( range < top && range < satlum::kMaxFactor )
      range *= 2;
   if ( range != m_range )
   {
      m_range = range;
      m_background = Bitmap::Null();
   }
}

void SatVsLumInterface::SelectChannel( int channel )
{
   m_channel = Range( channel, 0, int( SVLChannel::NumberOfChannels ) - 1 );
   m_currentPoint = 0;
   m_dragging = false;
   UpdatePointControls();
   UpdateInfo();
   GUI->Curve_Control.Update();
}

void SatVsLumInterface::SelectPoint( size_type i )
{
   m_currentPoint = Min( i, size_type( Curve().Size() - 1 ) );
   UpdatePointControls();
   GUI->Curve_Control.Update();
}

void SatVsLumInterface::CurveEdited()
{
   FitRange();
   UpdatePointControls();
   UpdateInfo();
   GUI->Curve_Control.Update();
   UpdateRealTimePreview();
}

void SatVsLumInterface::UpdateControls()
{
   FitRange();
   m_background = Bitmap::Null();
   UpdatePointControls();
   UpdateInfo();
   GUI->Curve_Control.Update();
}

void SatVsLumInterface::UpdatePointControls()
{
   const size_type n = Curve().Size();
   if ( m_currentPoint >= n )
      m_currentPoint = n - 1;
   const satlum::CurvePoint& p = Curve()[m_currentPoint];
   const bool isEndPoint = m_currentPoint == 0 || m_currentPoint == n-1;

   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
      GUI->Channel_ToolButtons[c].SetChecked( c == m_channel );
   GUI->Lum_NumericEdit.SetValue( p.x );
   GUI->Lum_NumericEdit.Enable( !isEndPoint );
   GUI->Sat_NumericEdit.SetValue( p.y );
   GUI->Range_ComboBox.SetCurrentItem( (m_range <= 2) ? 0 : ((m_range <= 4) ? 1 : 2) );
}

void SatVsLumInterface::UpdateInfo()
{
   String text;
   if ( m_readoutActive )
      text.Format( "Readout: Lum %.4f | saturation %.4f | %s curve %.3f",
                   m_readoutLum, m_readoutSat, kChannelNames[m_channel], Curve().Evaluate( m_readoutLum ) );
   else if ( m_cursorInside || m_dragging )
   {
      const double x = Range( m_cursorPos.x, 0.0, 1.0 );
      text.Format( "%s curve | Lum %.4f | curve %.3f | point %u of %u", kChannelNames[m_channel],
                   x, Curve().Evaluate( x ), unsigned( m_currentPoint + 1 ), unsigned( Curve().Size() ) );
   }
   else
      text = "Click: add a point | Drag: move (Shift: vertical only) | Right-click: delete";
   GUI->Info_Label.SetText( text );
}

// ----------------------------------------------------------------------------
// Drawing

// The part that does not depend on the curve: the luminance ramp and the grid.
void SatVsLumInterface::RegenerateBackground()
{
   const Rect client = GUI->Curve_Control.BoundsRect();
   const Rect r = PlotRect();
   const int w = r.Width();
   const int h = r.Height();

   m_background = Bitmap( Max( 1, client.Width() ), Max( 1, client.Height() ), BitmapFormat::RGB32 );
   m_background.Fill( RGBAColor( 0x1C, 0x1C, 0x1C ) );

   // Black to light gray, as a reminder of what the horizontal axis is. It
   // stops short of white so that the curve remains visible on the right.
   for ( int i = 0; i < w; ++i )
   {
      const int v = RoundInt( 208.0*i/(w - 1) );
      m_background.Fill( Rect( r.x0 + i, r.y0, r.x0 + i + 1, r.y1 ), RGBAColor( v, v, v ) );
   }

   VectorGraphics g( m_background );
   g.EnableAntialiasing();
   const float f = float( DisplayPixelRatio() );
   const Pen minorPen( RGBAColor( 0xFF, 0xFF, 0xFF, 0x26 ), f );
   const Pen majorPen( RGBAColor( 0xFF, 0xFF, 0xFF, 0x60 ), f );
   const Pen unityPen( RGBAColor( 0xFF, 0xFF, 0xFF, 0xD0 ), f );

   // Vertical lines: every 0.05 of luminance, emphasized every 0.25.
   for ( int i = 1; i < 20; ++i )
   {
      const double x = RoundInt( r.x0 + i*(w - 1)/20.0 ) + 0.5;
      g.SetPen( (i % 5 == 0) ? majorPen : minorPen );
      g.DrawLine( x, r.y0, x, r.y1 );
   }

   // Horizontal lines: 16 divisions, emphasized every fourth; factor 1 stands out.
   for ( int i = 1; i < 16; ++i )
   {
      const double factor = i*m_range/16;
      const double y = RoundInt( r.y1 - 1 - (factor/m_range)*(h - 1) ) + 0.5;
      g.SetPen( (factor == 1.0) ? unityPen : ((i % 4 == 0) ? majorPen : minorPen) );
      g.DrawLine( r.x0, y, r.x1, y );
   }

   g.SetPen( Pen( RGBAColor( 0x80, 0x80, 0x80 ), f ) );
   g.SetBrush( Brush::Null() );
   g.DrawRect( r.x0 + 0.5, r.y0 + 0.5, r.x1 - 0.5, r.y1 - 0.5 );
}

void SatVsLumInterface::e_Paint( Control& sender, const Rect& /*updateRect*/ )
{
   if ( GUI == nullptr )
      return;

   const Rect client = sender.BoundsRect();
   if ( m_background.IsNull() || m_background.Width() != client.Width() || m_background.Height() != client.Height() )
      RegenerateBackground();

   const Rect r = PlotRect();
   const float f = float( DisplayPixelRatio() );

   VectorGraphics g( sender );
   g.DrawBitmap( 0, 0, m_background );
   g.EnableAntialiasing();

   if ( m_readoutActive )
   {
      const double x = CurveToControl( m_readoutLum, 0 ).x;
      g.SetPen( Pen( RGBAColor( 0xFF, 0xA0, 0x20 ), 1.5f*f ) );
      g.DrawLine( x, r.y0, x, r.y1 );
   }

   // The other curves first, and only those that do something, so that an
   // untouched channel does not clutter the plot. The edited curve goes on top.
   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
      if ( c != m_channel && !m_instance.p_curves[c].IsIdentity() )
         PlotCurve( g, m_instance.p_curves[c], kChannelColors[c], false/*active*/ );
   PlotCurve( g, Curve(), kChannelColors[m_channel], true/*active*/ );
}

void SatVsLumInterface::PlotCurve( VectorGraphics& g, const satlum::Curve& curve, RGBA color, bool active ) const
{
   const Rect r = PlotRect();
   const float f = float( DisplayPixelRatio() );

   // One sample per pixel column, on a dark halo so that the line reads on
   // both ends of the ramp.
   const int w = r.Width();
   const std::vector<double> samples = curve.Sample( size_t( w ) );
   Array<DPoint> line;
   line.Reserve( size_type( w ) );
   for ( int i = 0; i < w; ++i )
      line.Add( DPoint( r.x0 + i, CurveToControl( 0, samples[size_t( i )] ).y ) );
   // An inactive curve keeps its full color: it is only thinner and has no points.
   const RGBA halo = RGBAColor( 0x00, 0x00, 0x00, active ? 0x90 : 0x60 );
   g.SetPen( Pen( halo, (active ? 4.5f : 3.0f)*f, PenStyle::Solid, PenCap::Round, PenJoin::Round ) );
   g.DrawPolyline( line );
   g.SetPen( Pen( color, (active ? 2.0f : 1.25f)*f, PenStyle::Solid, PenCap::Round, PenJoin::Round ) );
   g.DrawPolyline( line );

   if ( !active )
      return;

   // Control points: the current one is a dark disc in a ring of the curve's color.
   const double radius = kPointRadius*f;
   for ( size_type i = 0; i < curve.Size(); ++i )
   {
      const DPoint c = CurveToControl( curve[i].x, curve[i].y );
      if ( i == m_currentPoint )
      {
         g.SetPen( Pen( color, 2.0f*f ) );
         g.SetBrush( Brush( RGBAColor( 0x30, 0x30, 0x30 ) ) );
      }
      else
      {
         g.SetPen( Pen( RGBAColor( 0x18, 0x18, 0x18 ), 1.25f*f ) );
         g.SetBrush( Brush( color ) );
      }
      g.DrawCircle( c.x, c.y, radius );
   }
}

void SatVsLumInterface::e_Resize( Control& /*sender*/, int /*newWidth*/, int /*newHeight*/, int /*oldWidth*/, int /*oldHeight*/ )
{
   m_background = Bitmap::Null();
}

// ----------------------------------------------------------------------------
// Curve editing with the mouse

void SatVsLumInterface::e_Enter( Control& /*sender*/ )
{
   m_cursorInside = true;
   UpdateInfo();
}

void SatVsLumInterface::e_Leave( Control& /*sender*/ )
{
   m_cursorInside = false;
   UpdateInfo();
}

void SatVsLumInterface::e_MousePress( Control& /*sender*/, const Point& pos, int button, unsigned /*buttons*/, unsigned /*modifiers*/ )
{
   const DPoint c = ControlToCurve( pos );
   m_cursorPos = c;

   if ( button == MouseButton::Left )
   {
      size_type i = FindPoint( pos );
      const bool isNew = i == kNoPoint;
      if ( isNew )
      {
         // A new point is born on the curve, so that a click alone changes
         // (almost) nothing; it is then dragged to where it should be.
         const double x = Range( c.x, 0.0, 1.0 );
         i = Curve().Insert( x, Curve().Evaluate( x ) );
      }
      m_currentPoint = i;
      m_dragging = true;
      m_dragOffset = DPoint( Curve()[i].x - c.x, Curve()[i].y - c.y );
      if ( isNew )
         CurveEdited();
      else
         SelectPoint( i );
   }
   else if ( button == MouseButton::Right )
   {
      const size_type i = FindPoint( pos );
      if ( i != kNoPoint )
      {
         m_dragging = false;
         Curve().Remove( i );
         m_currentPoint = Min( i, size_type( Curve().Size() - 1 ) );
         CurveEdited();
      }
   }
}

void SatVsLumInterface::e_MouseRelease( Control& /*sender*/, const Point& /*pos*/, int button, unsigned /*buttons*/, unsigned /*modifiers*/ )
{
   if ( button == MouseButton::Left )
   {
      m_dragging = false;
      UpdateInfo();
   }
}

void SatVsLumInterface::e_MouseMove( Control& /*sender*/, const Point& pos, unsigned /*buttons*/, unsigned modifiers )
{
   const DPoint c = ControlToCurve( pos );
   m_cursorPos = c;

   if ( m_dragging && m_currentPoint < Curve().Size() )
   {
      const satlum::CurvePoint& p = Curve()[m_currentPoint];
      const double x = (modifiers & KeyModifier::Shift) ? p.x : c.x + m_dragOffset.x;
      // Dragging stays inside the visible axis; larger factors can be typed.
      const double y = Range( c.y + m_dragOffset.y, 0.0, m_range );
      Curve().Move( m_currentPoint, x, y );
      CurveEdited();
   }
   else
      UpdateInfo();
}

// ----------------------------------------------------------------------------
// Other controls

void SatVsLumInterface::e_ValueUpdated( NumericEdit& sender, double value )
{
   if ( m_currentPoint >= Curve().Size() )
      return;
   const satlum::CurvePoint p = Curve()[m_currentPoint];
   if ( sender == GUI->Lum_NumericEdit )
      Curve().Move( m_currentPoint, value, p.y );
   else if ( sender == GUI->Sat_NumericEdit )
      Curve().Move( m_currentPoint, p.x, value );
   else
      return;
   CurveEdited();
}

void SatVsLumInterface::e_Click( Button& sender, bool /*checked*/ )
{
   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
      if ( sender == GUI->Channel_ToolButtons[c] )
      {
         SelectChannel( c );
         return;
      }

   if ( sender == GUI->ClearCurve_ToolButton )
   {
      // Only the curve being edited; the Reset button of the window resets all four.
      Curve().Reset();
      m_currentPoint = 0;
      m_dragging = false;
      CurveEdited();
   }
}

void SatVsLumInterface::e_ItemSelected( ComboBox& sender, int itemIndex )
{
   if ( sender == GUI->Range_ComboBox )
   {
      m_range = double( 2 << Range( itemIndex, 0, 2 ) );
      // FitRange() undoes the change if a point would end up outside.
      UpdateControls();
   }
}

// ----------------------------------------------------------------------------

SatVsLumInterface::GUIData::GUIData( SatVsLumInterface& w )
{
   pcl::Font font = w.Font();
   const int editWidth = font.Width( String( '0', 9 ) );

   //

   Curve_Control.SetScaledMinSize( 620, 260 );
   Curve_Control.SetCursor( StdCursor::Cross );
   Curve_Control.SetToolTip(
      "<p>Saturation as a function of luminance, for all colors (RGB) or for reds, greens or blues only "
      "(R, G, B buttons below). The horizontal axis is the lightness of a pixel "
      "(CIE L*), from black on the left to white on the right. The vertical axis is the factor the "
      "saturation of those pixels is multiplied by; the bright horizontal line is 1 (no change), "
      "the bottom is 0 (gray).</p>"
      "<p><b>Click</b> on the curve to add a control point and <b>drag</b> it; hold <b>Shift</b> to move "
      "it vertically only. <b>Right-click</b> a point to delete it (the two end points are reset to 1 "
      "instead).</p>"
      "<p>While you hold the mouse button on an image, the luminance of the pixel under the cursor "
      "is marked with an orange line.</p>" );
   Curve_Control.OnPaint( (Control::paint_event_handler)&SatVsLumInterface::e_Paint, w );
   Curve_Control.OnResize( (Control::resize_event_handler)&SatVsLumInterface::e_Resize, w );
   Curve_Control.OnEnter( (Control::event_handler)&SatVsLumInterface::e_Enter, w );
   Curve_Control.OnLeave( (Control::event_handler)&SatVsLumInterface::e_Leave, w );
   Curve_Control.OnMousePress( (Control::mouse_button_event_handler)&SatVsLumInterface::e_MousePress, w );
   Curve_Control.OnMouseRelease( (Control::mouse_button_event_handler)&SatVsLumInterface::e_MouseRelease, w );
   Curve_Control.OnMouseMove( (Control::mouse_event_handler)&SatVsLumInterface::e_MouseMove, w );
   Curve_Control.EnableMouseTracking();

   //

   static const char* const channelToolTips[] = {
      "<p>The main curve: saturation of all colors.</p>",
      "<p>Saturation of reds only. Colors between red and another primary (orange, yellow, magenta...) "
      "follow this curve in proportion to how red their hue is.</p>",
      "<p>Saturation of greens only. Colors between green and another primary (yellow, cyan...) "
      "follow this curve in proportion to how green their hue is.</p>",
      "<p>Saturation of blues only. Colors between blue and another primary (cyan, magenta...) "
      "follow this curve in proportion to how blue their hue is.</p>" };
   const int ui24 = w.LogicalPixelsToPhysical( 24 );
   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
   {
      // A color square and a letter, as in CurvesTransformation.
      Channel_ToolButtons[c].SetIcon( w.ScaledResource( kChannelIcons[c] ) );
      Channel_ToolButtons[c].SetText( kChannelNames[c] );
      Channel_ToolButtons[c].SetFixedWidth( ui24 + font.Width( String( kChannelNames[c] ) + 'M' ) );
      Channel_ToolButtons[c].SetFocusStyle( FocusStyle::NoFocus );
      Channel_ToolButtons[c].SetCheckable();
      Channel_ToolButtons[c].SetToolTip( String( channelToolTips[c] ) +
         "<p>The curves of the other channels are drawn thinner, and only if they have been changed.</p>" );
      Channel_ToolButtons[c].OnClick( (pcl::Button::click_event_handler)&SatVsLumInterface::e_Click, w );
   }

   Lum_NumericEdit.label.SetText( "Lum:" );
   Lum_NumericEdit.SetReal();
   Lum_NumericEdit.SetRange( TheSVLCurveXParameters[0]->MinimumValue(), TheSVLCurveXParameters[0]->MaximumValue() );
   Lum_NumericEdit.SetPrecision( 4 );
   Lum_NumericEdit.edit.SetFixedWidth( editWidth );
   Lum_NumericEdit.SetToolTip( "<p>Luminance (CIE L*, 0 to 1) of the selected control point. "
                               "The two end points are fixed at 0 and 1.</p>" );
   Lum_NumericEdit.OnValueUpdated( (NumericEdit::value_event_handler)&SatVsLumInterface::e_ValueUpdated, w );

   Sat_NumericEdit.label.SetText( "Sat:" );
   Sat_NumericEdit.SetReal();
   Sat_NumericEdit.SetRange( TheSVLCurveYParameters[0]->MinimumValue(), TheSVLCurveYParameters[0]->MaximumValue() );
   Sat_NumericEdit.SetPrecision( 3 );
   Sat_NumericEdit.edit.SetFixedWidth( editWidth );
   Sat_NumericEdit.SetToolTip( "<p>Saturation factor of the selected control point: 1 leaves saturation "
                               "unchanged, 0 removes all color, 2 doubles it. Up to 8.</p>" );
   Sat_NumericEdit.OnValueUpdated( (NumericEdit::value_event_handler)&SatVsLumInterface::e_ValueUpdated, w );

   ClearCurve_ToolButton.SetIcon( w.ScaledResource( ":/icons/delete.png" ) );
   ClearCurve_ToolButton.SetScaledFixedSize( 20, 20 );
   ClearCurve_ToolButton.SetToolTip( "<p>Delete all control points of the curve being edited, which makes it "
                                     "flat at 1 again. The curves of the other channels are not touched.</p>" );
   ClearCurve_ToolButton.OnClick( (pcl::Button::click_event_handler)&SatVsLumInterface::e_Click, w );

   const char* rangeToolTip =
      "<p>Top of the vertical axis: the largest saturation factor that can be reached by dragging. "
      "It only changes how the curve is displayed, not the result, and it cannot be made smaller "
      "than the highest control point.</p>";

   Range_Label.SetText( "Range:" );
   Range_Label.SetTextAlignment( TextAlign::Right|TextAlign::VertCenter );
   Range_Label.SetToolTip( rangeToolTip );

   Range_ComboBox.AddItem( "0 - 2" );
   Range_ComboBox.AddItem( "0 - 4" );
   Range_ComboBox.AddItem( "0 - 8" );
   Range_ComboBox.SetToolTip( rangeToolTip );
   Range_ComboBox.OnItemSelected( (ComboBox::item_event_handler)&SatVsLumInterface::e_ItemSelected, w );

   Point_Sizer.SetSpacing( 4 );
   for ( int c = 0; c < SVLChannel::NumberOfChannels; ++c )
      Point_Sizer.Add( Channel_ToolButtons[c] );
   Point_Sizer.AddSpacing( 8 );
   Point_Sizer.Add( Lum_NumericEdit );
   Point_Sizer.AddSpacing( 8 );
   Point_Sizer.Add( Sat_NumericEdit );
   Point_Sizer.AddStretch();
   Point_Sizer.Add( Range_Label );
   Point_Sizer.Add( Range_ComboBox );
   Point_Sizer.AddSpacing( 4 );
   Point_Sizer.Add( ClearCurve_ToolButton );

   //

   Info_Label.SetTextAlignment( TextAlign::Left|TextAlign::VertCenter );

   //

   Global_Sizer.SetMargin( 8 );
   Global_Sizer.SetSpacing( 6 );
   Global_Sizer.Add( Curve_Control, 100 );
   Global_Sizer.Add( Point_Sizer );
   Global_Sizer.Add( Info_Label );

   w.SetSizer( Global_Sizer );

   w.EnsureLayoutUpdated();
   w.AdjustToContents();

   //

   UpdateRealTimePreview_Timer.SetSingleShot();
   UpdateRealTimePreview_Timer.SetInterval( 0.025 );
   UpdateRealTimePreview_Timer.OnTimer( (Timer::timer_event_handler)&SatVsLumInterface::e_Timer, w );
}

} // pcl
