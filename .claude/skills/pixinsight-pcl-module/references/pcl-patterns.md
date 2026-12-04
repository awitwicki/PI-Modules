# PCL patterns

Working code for the basics is in `templates/module/src/module/` and in the
modules under `modules/`. PCL style: 3-space indent, `p_` instance members, `e_` event handlers, `The<Name>Parameter` globals,
`Foo_Control` GUI members.

## Parameters

| Meta class | Instance member | Extra |
| --- | --- | --- |
| `MetaFloat`, `MetaDouble` | `float`, `double` | range, precision |
| `MetaInt32`, `MetaUInt16`, ... | `int32`, `uint16` | range |
| `MetaBoolean` | `pcl_bool` | |
| `MetaEnumeration` | `pcl_enum` | element ids and values |
| `MetaString` | `String` | `AllocateParameter`, `ParameterLength` |
| `MetaTable` + column parameters | array of rows | same, per table |

```cpp
class XMode : public MetaEnumeration
{
public:
   enum { Soft, Hard, NumberOfItems, Default = Soft };
   XMode( MetaProcess* P ) : MetaEnumeration( P ) {}
   IsoString Id() const override { return "mode"; }
   size_type NumberOfElements() const override { return NumberOfItems; }
   IsoString ElementId( size_type i ) const override { return i == Hard ? "Hard" : "Soft"; }
   int ElementValue( size_type i ) const override { return int( i ); }
   size_type DefaultValueIndex() const override { return Default; }
};
```

Strings are variable length:

```cpp
void* LockParameter( const MetaParameter* p, size_type )
{
   if ( p == TheXViewIdParameter )
      return p_viewId.Begin();
   return nullptr;
}

bool AllocateParameter( size_type n, const MetaParameter* p, size_type )
{
   if ( p != TheXViewIdParameter )
      return false;
   p_viewId.Clear();
   if ( n > 0 )
      p_viewId.SetLength( n );
   return true;
}

size_type ParameterLength( const MetaParameter* p, size_type ) const
{
   return (p == TheXViewIdParameter) ? p_viewId.Length() : 0;
}
```

Tables allocate rows in `AllocateParameter` and return the address of
`p_rows[tableRow].field` from `LockParameter`. Rows can arrive in any order and
with any values from scripts, so normalize before use. Cross-value constraints
go in `ValidateParameter`.

## Execution

- `CanExecuteOn` explains refusals in `whyNot`. `UndoMode` returns what is
  modified (`UndoFlag::PixelData`).
- `ExecuteOn`: `AutoViewLock`, `view.Image()` (an `ImageVariant`), dispatch on
  sample type (see `TemplateGainEngine` or its renamed version in the instance
  source), `StandardStatus` for progress, `Console().EnableAbort()`.
- Threads: `Thread::OptimalThreadLoads` + `AbstractImage::RunThreads` respects
  the user's parallelism settings. Do not create unmanaged `std::thread` pools
  without passing `Thread::NumberOfThreads()`.
- Errors: `throw Error( "message" )`. Abort: `ProcessAborted`.
- Global process (no target view): `CanExecuteOn` returns false, override
  `CanExecuteGlobal` and `ExecuteGlobal`; the interface returns
  `InterfaceFeature::DefaultGlobal`.

Another view as input, and a new image window as output:

```cpp
View v = View::ViewById( IsoString( p_viewId ) );
if ( v.IsNull() )
   throw Error( "No such view: " + p_viewId );

ImageWindow w( 100, 100, 1/*channels*/, 32/*bits*/, true/*float*/, false/*color*/, true/*history*/, "result" );
if ( w.IsNull() )
   throw Error( "Unable to create image window" );
{
   View main = w.MainView();
   AutoViewLock lock( main );
   ImageVariant image = main.Image();
   image.CopyImage( v.Image() );
}
w.Show();
```

## Interface

- Build controls in `GUIData`, created lazily in `Launch`. `ImportProcess` must
  refresh every control.
- Use `SetScaled...`/`LogicalPixelsToPhysical` for sizes: displays are high DPI.
- Custom drawing: a `Control` with `OnPaint`, drawing with `Graphics` or
  `VectorGraphics`. Use `BoundsRect()` for its own coordinates.
- Sections: `SectionBar` + `Control` containing a sizer.
- View pickers: `ViewList` (`GetMainViews`, `OnViewSelected`).
- Preferences: `Settings::Write( "Key", value )` / `Settings::Read` are scoped
  to the module. Do not write PixInsight's settings files (CPD 4.4).

## Real-time preview

The template computes synchronously in `GenerateRealTimePreview`. For slower
work, run it in a `Thread` subclass owning copies of the preview image and
instance:

1. In `GenerateRealTimePreview`: start the thread; while `IsActive()`, call
   `ProcessEvents()`; if `!IsRealTimePreviewActive()`, `Abort()`, `Wait()`,
   delete it and return false. If it was aborted by a parameter change, restart
   it; otherwise `Assign` its result to the image and return true.
2. On a parameter change: `Abort()` the running thread and start a short
   single-shot `Timer` that calls `RealTimePreview::Update()` once the thread
   has finished.
3. The worker checks `IsAborted()` every few thousand pixels.

See `PCL/src/modules/processes/IntensityTransformations/` (ColorSaturation).

## Dynamic tools (paint or click on the image)

Interface: `IsDynamicInterface()` returns true, `Features()` returns
`InterfaceFeature::DefaultDynamic`; handle `DynamicMousePress/Move/Release`,
draw overlays in `DynamicPaint`, limit invalidation with
`RequiresDynamicUpdate`, commit in `Execute()`, discard in `Cancel()`. Claim the
target with `View::AddToDynamicTargets()` and release it on both paths. Make
the committed instance carry everything needed to reproduce the result from an
icon or script. Reference: `CloneStamp` and `Geometry/DynamicCrop*` in
`PCL/src/modules/processes/`.

## Scripting

Process and parameter ids are the JavaScript API:

```js
var P = new TemplateGain;
P.amount = 2;
P.executeOn( ImageWindow.activeWindow.currentView );
```
