# SatVsLum

A PixInsight process module that changes color saturation as a
function of luminance with a curve. It does in one step what otherwise takes a luminance mask plus
ColorSaturation or CurvesTransformation: mute the color noise of the
background, boost the mid-tones, protect the bright star cores.

<p align="center">
  <img src="images/screenshot.jpg" width="800" alt="The SatVsLum curve editor next to its real-time preview of a nebula">
</p>

<p align="center">
  <img src="images/dialog.png" width="658" alt="The SatVsLum process window with the default flat curve">
</p>

It is one of the modules of the [PI-Modules repository](../../README.md).

## Using it

**Process > IntensityTransformations > SatVsLum**

- The horizontal axis is the lightness of a pixel (CIE L\* in the image's RGB
  working space), black on the left, white on the right. The vertical axis is
  the factor the saturation is multiplied by: the bright line is 1 (no
  change), the bottom is 0 (gray).
- **Click** on the curve to add a control point and **drag** it; hold
  **Shift** to move it vertically only. **Right-click** a point to delete it.
  The two end points stay at Lum 0 and 1 and can only move vertically.
- **RGB / R / G / B** choose the curve being edited: the main one (all
  colors) or the one for reds, greens or blues. The other curves are drawn
  thinner in their own color, and only if they have been changed.
- **Lum** / **Sat** show the selected point and accept typed values (Sat up to
  8). **Range** sets the top of the vertical axis (2, 4 or 8).
- Turn on the **Real-Time Preview** (the round button in the bottom bar) to
  see the result while you drag.
- Press and hold the mouse on an image: an orange line marks the luminance of
  the pixel under the cursor, so you can see where on the curve it sits.
- Apply to the active view with the square button, or drag the triangle onto
  an image. Masks work as with any other process.

The curve is meant for stretched (non-linear) color images: in a linear
image nearly everything sits at the far left of the luminance axis.

### What it computes

For every pixel: RGB -> HSV plus CIE L\* (PixInsight's HSVL space),
`S' = clamp(S x curve(L*), 0, 1)`, and back to RGB with the same hue, value
and lightness - the same saturation as in ColorSaturation, but driven by
lightness instead of hue. Pixels where the curve is 1 are not touched at all.
With the R, G and B curves the factor becomes
`main(L*) x (wR x red(L*) + wG x green(L*) + wB x blue(L*))`, where the
weights depend on the hue of the pixel: 1 at the primary, falling linearly to
0 at the two other primaries, always adding up to 1. A pure red pixel follows
the red curve only; a yellow one follows red and green half and half. Hue is
never changed.

Each curve is a monotone cubic through the control points: smooth, and it
never overshoots them.

### Scripting

```js
var P = new SatVsLum;
P.curve = [ // x = luminance, y = saturation factor
   [0.00, 0.2],
   [0.25, 1.0],
   [0.55, 1.6],
   [1.00, 1.0]
];
P.curveR = [[0, 1], [0.5, 1.4], [1, 1]];   // also curveG, curveB; optional
P.executeOn( ImageWindow.activeWindow.currentView );
```

Rows may come in any order; a curve without points at x = 0 and x = 1 is
extended with the value of its nearest point.

## Building

From the repository root:

```bash
./build.sh SatVsLum              # core + tests + module, with load checks
./build.sh SatVsLum --no-module  # curve core and its tests only (no PCL needed)
scripts/sign.sh SatVsLum --xssk-file=/path/outside/repo/key.xssk
```

The module ends up in `modules/SatVsLum/bin/macosx/arm64/SatVsLum-pxm.dylib`.
In PixInsight: **Process > Modules > Install Modules...**, select that
directory, Search, Install. On Windows: `.\build.ps1 -Module SatVsLum`; the module
is `modules\SatVsLum\bin\windows\x64\SatVsLum-pxm.dll`.

## Layout

```
src/core/satlum/   the curve (control points, monotone cubic): pure C++20, no PCL
src/module/        the PixInsight adapter: parameters, process, instance, interface
tests/             curve tests (run by ctest, with the no-PCL-in-core guard)
rsc/icons/         process icon (SVG, embedded at build time)
doc/tools/SatVsLum the in-app documentation page
```

SatVsLum makes no network connections, launches no external programs and
stores no files outside the PixInsight installation.

The full reference, with tips and troubleshooting, is the in-app page opened
by *Browse Documentation* (`doc/tools/SatVsLum/SatVsLum.html`).

## License

Not yet chosen by the author. Until a `LICENSE` file is added, all rights are
reserved. PCL itself is distributed under the PixInsight Class Library
License.

This product is based on software from the PixInsight project, developed by
Pleiades Astrophoto and its contributors (https://pixinsight.com/).
PCL is Copyright (c) 2003-2026 Pleiades Astrophoto S.L. All Rights Reserved; the
full PCL license text is reproduced in the module's documentation page
(`doc/tools/SatVsLum/SatVsLum.html`, section 7), which ships in every package.
