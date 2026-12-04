# Repatch developer guide

The module builds on **macOS arm64** (clang) and **Windows x64** (MSVC). The
two platforms share every line of the algorithm and the PCL adapter; they
differ only in build tooling, which is why most scripts come in a `.sh` and a
`.ps1` flavour. There is no Intel macOS or Linux target.

## Layout, build, signing, releases

Repatch is one of the modules of the PI-Modules repository and uses its shared
build and release tooling. Those are documented once, for every module, in the
repository's `pixinsight-pcl-module` skill
(`.claude/skills/pixinsight-pcl-module/references/`): `build.md` (PCL,
compiler flags, CI), `release.md` (signing, packages, the update repository).
From the repository root:

```bash
./build.sh Repatch                # PCL (once), core, tests, CLI, module, load check
./build.sh Repatch --no-module    # core, tests and CLI only: no PCL, takes seconds
.\build.ps1 -Module Repatch       # Windows
scripts/sign.sh Repatch --xssk-file=/path/outside/repo/key.xssk
scripts/release.sh Repatch --xssk-file=... --notes=notes.html
```

What is specific to Repatch, all under `modules/Repatch/`:

```
CMakeLists.txt        repatch_core, repatch-cli, repatch_tests, Repatch-pxm (via cmake/PixInsightModule.cmake)
module.cfg            platforms, core versions, texts for the site
src/core/repatch/     the algorithm: pure C++20, no PCL (enforced by a test)
src/module/           the PixInsight adapter (PCL): parameters, process, instance, interface
src/cli/              repatch-cli + a minimal FITS reader/writer
tests/                unit tests (tiny in-repo harness, driven by ctest)
rsc/icons/            process icon (SVG, embedded at build time through ModuleConfig.h)
doc/tools/Repatch/    the in-app documentation page (ready-made HTML + images, no compile step)
docs/                 user guide, this guide, algorithm notes
```

The core is deliberately **not** compiled with fast math for the tests and the
CLI (`-O3` without `-ffast-math` on clang, `/fp:precise` on MSVC): the
determinism tests depend on it. The module compiles the core sources a second
time with PCL's flags, fast math included, and the NaN/Inf guards use
bit-pattern checks so they survive it.

## Command-line harness

`repatch-cli` runs the core on FITS files without PixInsight, which is how the
algorithm is debugged and regression-checked:

```bash
modules/Repatch/build/repatch-cli --synth 256 256 in.fits mask.fits     # synthesize a test pair
modules/Repatch/build/repatch-cli in.fits mask.fits out.fits --patch 11 --ring 40 --seed 1
```

On Windows the binary is `build/Release/repatch-cli.exe`, since the Visual
Studio generator is multi-configuration.

`--threads` is the lever for checking the determinism contract: the output must
be byte-identical whatever it is set to.

```bash
for t in 1 2 4 8 16; do modules/Repatch/build/repatch-cli in.fits mask.fits out-$t.fits --seed 42 --threads $t; done
shasum -a 256 out-*.fits   # all hashes must match
```

## Tool documentation

The *Browse Documentation* button of the dialog is PCL's default
`MetaProcess::BrowseDocumentation()`, which opens
`<PixInsight>/doc/tools/<ProcessId>/<ProcessId>.html` and shows "Tool
documentation not available" when that file is missing.

The page lives in the repository ready to install, at
`doc/tools/Repatch/Repatch.html` with its `images/` folder, so the tree
mirrors the PixInsight installation root and a release package is simply
`bin/` + `doc/`. It is **hand-written in the output format of PixInsight's
Documentation Compiler** (`PIToolDoc` class): same `<head>` (relative links to
`../../pidoc/css/*.css` and `../../pidoc/scripts/pidoc-utility.js`, which
every PixInsight installation with the reference documentation has), same
skeleton — `#brief`, `#categories`, `#keywords`, a static numbered `#toc`,
`div.pidoc_section > h3.pidoc_sectionTitle + p.pidoc_sectionToggleButton +
div#<Name>`, `div.pidoc_subsection > h4.pidoc_subsectionTitle`, `dl.pidoc_list`
for parameters, `ol/ul.pidoc_list` with `li.pidoc_spaced_list_item`,
`sup > a.pidoc_referenceTooltip` citations, `#__references__`,
`#__related_tools__`, `#copyright`, `#footer`. Copy a compiled page such as
`<PixInsight>/doc/tools/Crop/Crop.html` when you need a construct that is not
used yet (figures, tables, notes). No `.pidoc` source and no compile step
exist by design: the page is a build input, not a build output, so CI can
package it as is.

When editing, keep it valid: `xmllint --html --noout doc/tools/Repatch/Repatch.html`
must print nothing, every `href="#…"` must have a matching `id`, and the
content must stay in step with `docs/user-guide.md` and the interface (every
control of every section bar, including the brush-mode special cases —
Feather ignored, Sample ring 0 = `max(32, 3 × radius)`).

Local install for testing (developer machines only): `scripts/install_docs.sh Repatch` (repository root) copies
`doc/tools/Repatch/` into `<PixInsight>/doc/tools/` (with `sudo`, since that
tree is owned by root) and verifies the copy. Reopen the Repatch dialog and
press *Browse Documentation*. This script is a development convenience, not
part of the product: it is never included in release packages, and users must
not be told to run it. CPD rules 4.1 and 4.3 forbid products from writing to
the PixInsight installation or requesting elevated privileges; users receive
the page only through the signed update package.

Note for scripts in general: the Documentation Compiler is a
PJSR script; in this environment neither `PixInsight -n -r=<script>` (new
instance) nor `PixInsight -x=<script>` (IPC to the running instance) executed
scripts at all, so there is no headless PJSR step anywhere in the build.

## Core API

`src/core/repatch/FillBackend.h` is the only header consumers need:

```cpp
repatch::FillRequest req;
req.image = { width, height, channels /*1 or 3*/, { plane0, plane1, plane2 } };
req.mask = holeBytes;             // width*height, nonzero = fill
req.params.patchSize = 11;        // see FillParams for all fields
repatch::PatchBackend backend;
repatch::FillResult r = backend.Fill( req, []( float fraction, const char* stage ) { return true; } );
```

- Planes are separate contiguous `float` buffers (PixInsight allocates channels
  separately, so the module passes them without copying).
- `Fill` never throws; errors and aborts come back in `FillResult`. On error
  or abort the caller's image is untouched (the core works on a copy and
  writes back only the synthesized region).
- `ThresholdMask` is exported so the CLI and the module threshold identically.
- `PatchBackend::EnableDebugCapture()` exposes the final level-0 NNF and masks
  (`Debug()`); the tests use it to prove that no source patch overlaps the hole
  and that the sampling constraints hold.

Internals (one responsibility per file): `Mask` (bbox, dilation, Euclidean
distance transform, valid-source map), `Pyramid` (binomial downsampling,
conservative mask downsampling, level count), `Stretch` (median/MAD
auto-stretch), `Diffusion` (red-black SOR Laplace fill), `PatchMatch` (`Level`,
`Nnf`, distance, propagation/random search pass, vote, upsampling),
`PatchBackend` (orchestration), `Parallel` (band-parallel `std::thread`
runner), `Random` (PCG32).

## Determinism and threading rules

The core promises byte-identical output for a given seed regardless of thread
count. Keep these invariants when changing it:

- Work is split into row bands of `kBandHeight = 16` rows whose layout depends
  on the row count and the pass parity only (`Parallel.h`).
- PatchMatch propagation never reads across a band boundary within a pass;
  odd passes shift the band grid by 8 rows so information still crosses.
- Every random stream is a `Pcg32` seeded by `HashSeed(seed, level, pass, band)`
  (or row), consumed sequentially inside its band/row.
- Vote, distance transforms, pyramid filters and diffusion (red-black
  ordering) are per-row independent with fixed summation order; reductions
  go through per-row buffers, never through shared accumulators.
- The core is compiled without `-ffast-math` for the tests. The module build
  uses PCL's `-ffast-math` for performance; the core's NaN/Inf guards use a
  bit-pattern check (`IsFiniteSample`) specifically so they aren't affected
  by `-ffinite-math-only`, but floating-point results can otherwise differ
  from the CLI build beyond just the last bit, since PatchMatch's argmin
  comparisons can be sensitive to small numerical differences.

The module honours PixInsight's global parallelism setting via
`Thread::NumberOfThreads()` and passes the count to `FillParams::threads`.

## The PCL adapter

`RepatchInstance::ExecuteOn`:
1. locks the view, rejects complex images and the (disabled) Neural mode;
2. for mask-image mode, `BuildHoleMask` looks up the mask view by id, converts
   it to float, crops it to the preview rectangle when the target is a preview
   and the mask has the main image's size, and thresholds with
   `repatch::ThresholdMask`. For brush mode the hole comes from the stroke
   machinery described in "## The brush (dynamic interface)"; the core is not
   aware of the source difference, only the `FillRequest` mask it receives;
3. 32-bit float images are processed in place; other sample types are
   converted to a temporary `pcl::Image` and back;
4. runs `PatchBackend` with a progress callback that drives a
   `StatusMonitor`, pumps events and honours the console abort button
   (abort → `ProcessAborted`, image untouched).

Parameters follow the Sandbox/CloneStamp pattern (`RepatchParameters.*`,
`LockParameter`, `AllocateParameter`, `ParameterLength`); even patch sizes are
rounded up in `ValidateParameter`. The interface is a plain `SectionBar`
layout; the `ViewList` lists main views only.

## The brush (dynamic interface)

`RepatchInterface` is a dynamic PCL interface (`Features() =
InterfaceFeature::DefaultDynamic`, `IsDynamicInterface() = true`). The flow
mirrors CloneStamp:

- The first left click on a view makes it the **session target**
  (`SelectTarget`: `View::AddToDynamicTargets()`, snapshot of the instance
  into `m_session`, and `randomSeed == 0` frozen to a concrete seed).
- Dragging collects a dense path (`AppendPathPoint`, one point per
  `radius/3` px); `DynamicPaint` draws the cursor circle and the swept band;
  `RequiresDynamicUpdate`/`UpdateImageRect` keep the overlay invalidations
  small.
- On release, `CommitStroke` copies the stroke's ROI (`CopyTile`), calls
  `RepatchInstance::FillStroke` (the same function the replay path uses),
  copies the result (`after` tile), pushes a `SessionStroke`, and
  `RegenerateImageRect`s the view. Undo/redo paste `before`/`after` tiles.
- **✔** (`Execute`) pastes every `before` tile back (the view holds the
  original again), builds an instance from `m_session` with the strokes table
  (`ExportStrokes`), sets `isInterfaceInstance`, and `LaunchOn`s the window.
  `RepatchInstance::ExecuteOn` sees the flag and only calls
  `RepatchInterface::RestoreView()`, which pastes the `after` tiles — nothing
  is recomputed, and the history record carries the full parameter set.
- From an icon or a script (`isInterfaceInstance == false`) `ExecuteOn`
  replays the strokes in order with `DeriveStrokeSeed(seed, k)`; because the
  live path used the same `FillStroke`, ROI rule (`StrokeRoi`) and seeds, the
  pixels are identical.

Core side: `Stroke.h` holds the profile (`BrushProfile`), rasterization
(`RasterizeStroke` → hole mask + weight map), the ROI rule, seeds and
`FillStroke`; `FillRequest::weight` is the per-pixel compositing weight used
by `PatchBackend` when writing back (`out = a·fill + (1−a)·orig`).

## Adding the Neural backend (Phase 2)

1. Implement `class NeuralBackend : public repatch::FillBackend` in
   `src/core` (or a separate library if it needs ONNX Runtime; keep the core
   PCL-free and keep the ONNX dependency out of the tests target).
2. In `RepatchInstance::ExecuteOn`, choose the backend from `p_mode` instead
   of throwing for `Neural`.
3. Enable `Neural_RadioButton` in the interface and add the model-specific
   parameters as new `Meta*` classes.
4. Link the runtime in the `Repatch-pxm` target only.

## Tests

`modules/Repatch/build/repatch_tests <prefix>` runs the cases whose names start with the
prefix (`mask_`, `parallel_`, `random_`, `pyramid_`, `stretch_`, `diffusion_`,
`patchmatch_`, `backend_`, `fits_`, `stroke_`); `ctest` runs each group plus the
`no_pcl_deps` guard. Add a `TEST_CASE( group_what_it_checks )` to the matching
`tests/test_*.cpp`; new groups need an `add_test` line in `CMakeLists.txt`.

## Conventions

- `src/module`: PCL style — 3-space indent, `p_` instance members, `e_` event
  handlers, `The<Name>Parameter` globals, `Foo_Control` GUI members.
- `src/core`: plain modern C++20, no exceptions across the public API, no
  PCL includes (a ctest case greps for them).
- No third-party code is vendored.
