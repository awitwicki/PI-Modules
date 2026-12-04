# Neural network inference in a module (ONNX)

Distilled from NNBackground, an experiment that ran the GraXpert background
extraction weights inside a PixInsight module. That module is not in this
repository (see "Why NNBackground was not published"), but its inference
code is: `shared/nn/`, `cmake/onnx.cmake`, `scripts/fetch_ort_headers.sh`.

What was verified there, on macOS arm64 with PixInsight 1.9.6: the module
loads, creates a session with the ONNX Runtime library bundled with
PixInsight, and its output matched a Python reference to better than 1e-3.
Windows, GPU execution providers and any other PixInsight version were not
tried.

## Start

```bash
scripts/new_module.sh <Name> --onnx
./build.sh <Name>
```

`--onnx` adds `ONNX="yes"` and `PLATFORMS="macosx-arm64"` to `module.cfg` and
`pi_use_onnx()` to `CMakeLists.txt`. `build.sh` then runs
`scripts/fetch_ort_headers.sh`, and its checks allow exactly one non-system
dependency, `@rpath/libonnxruntime.X.Y.Z.dylib`. CI skips such modules: there
is no PixInsight on a hosted runner.

## How the runtime is found

No copy of ONNX Runtime is downloaded, built or shipped.

- **Library**: `<PixInsight>/bin/libonnxruntime.X.Y.Z.dylib` (1.25.1 in
  PixInsight 1.9.6; CPU execution provider). PCL has no public inference API;
  PixInsight's own MachineLearning module links this library directly.
- **Headers**: `scripts/fetch_ort_headers.sh` reads the version from that file
  name and downloads the headers of exactly that version into
  `third_party/onnxruntime` (ignored by git): from the GitHub release archive,
  else from Microsoft's NuGet package of the same version. `SOURCE` records
  which.
- **Module**: links `@rpath/libonnxruntime.X.Y.Z.dylib` with the single rpath
  `@executable_path/../../../bin`, which from
  `PixInsight.app/Contents/MacOS/PixInsight` is `<PixInsight>/bin` wherever
  the module is installed. `build.sh` proves it by loading the module from a
  stand-in executable laid out like `PixInsight.app`.
- **Tools and tests**: link `pi_nn` too, with
  `BUILD_RPATH "${PIXINSIGHT_BIN}"`, so that their numbers are the module's
  numbers.

The version is in the file name, so **a module built for one PixInsight
release stops loading when a later release bundles another ONNX Runtime**.
Pin `CORE_VERSIONS` to the exact core tested, rebuild and re-release for each
new core, and say so in the documentation page.

## shared/nn

```cpp
#include <nn/OrtSession.h>   // ortw::OrtSessionWrapper, ortw::TensorInfo
#include <nn/ImageOps.h>     // nnops::ResizeBilinear, PadEdge, Crop, Median, ChannelMAD, GaussianBlur...
```

`OrtSession.cpp` is the only file that sees ONNX Runtime headers; nothing
throws, every call returns `false` and fills an error string.

```cpp
ortw::OrtSessionWrapper session;
std::string error;
if ( ortw::OrtSessionWrapper::RuntimeVersion().empty() )
   /* PixInsight's library is older than the headers: ask for a rebuild */;
if ( !session.Load( modelPathUtf8, 0 /* threads: 0 = runtime's choice */, error ) )
   /* report error */;
// session.Inputs() / Outputs(): name, type, shape (-1 = dynamic). Print them
// to the console and check them against what the pipeline expects.
std::vector<float> out;
std::vector<int64_t> outShape;
if ( !session.Run( session.Inputs()[0].name, in.data(), { 1, 256, 256, 3 }, 0, out, outShape, error ) )
   /* report error */;
```

`Run` takes one float32 input tensor and returns one float32 output. A model
with several inputs or other tensor types needs the wrapper extended; keep
the C API (`onnxruntime_c_api.h`) and the no-exceptions contract.

`ImageOps` works on row-major interleaved float32 (H x W x C) and reproduces
OpenCV and NumPy conventions (`cv2.resize INTER_LINEAR`, `np.pad edge`,
`np.median`, `cv2.GaussianBlur` with `BORDER_REFLECT_101`), so that a
pipeline ported from Python can be compared number for number.

`pi_nn` is compiled without fast math and without FMA contraction. Put the
pipeline in a `pi_add_core` library and link it with `LIBS`, not `SOURCES`
(see build.md), or the module's fast math will break the comparison.

## Structure that worked

```
src/core/<ns>/   the pipeline on raw float buffers: pre-process, session.Run, post-process. No PCL.
src/module/      thin PCL adapter
tools/           a CLI that runs the core on raw float32 files
tests/           a Python reference and a comparison script
```

- **Adapter**: `AutoViewLock`, then copy the nominal channels of the
  `ImageVariant` into an interleaved float32 buffer (`P::FromSample` per
  pixel traits, dispatching on `IsFloatSample()` and `BitsPerSample()`), run
  the core, write back with `P::ToSample`. Alpha channels untouched;
  `UndoMode` returns `UndoFlag::PixelData`. `CanExecuteOn` rejects complex
  images and channel counts the model cannot take. Catch nothing silently:
  turn the core's error string into `throw Error( ... )`.
- **Console**: print the runtime version, the model's inputs and outputs and
  the inference time. It is the only diagnostic a user can send back.
- **One session per execution** is simple and was fast enough; a session
  cached across executions needs care with model path changes and threads.
- **Degenerate input** has to be defined, not inherited from the reference:
  a constant channel (MAD = 0) made the Python code return NaN; the core fed
  zeros and returned the median instead. Write these decisions down.
- **Reference test**: a call-for-call Python transcription of the original
  algorithm, with the same `onnxruntime` version as PixInsight's in a local
  `tests/.venv` (ignored by git), run on generated images; the comparison
  prints the maximum and mean absolute difference after every stage and fails
  above a threshold. Comparing stage by stage is what locates a wrong resize
  convention in minutes. This is a development tool: nothing of it ships.

## Model files

- Never commit weights (`*.onnx` is ignored) and never copy them into the
  PixInsight installation.
- A model is data, so it may be downloaded (CPD 4.6): to a documented location
  outside the installation, over HTTPS, with an integrity check. NNBackground
  pinned a SHA-256 and the byte size, kept the partial file for resuming and
  deleted it on a mismatch, and stored the license text next to the weights.
- For a published module the download has to be something the product does
  for the user and documents (6.1), or the weights go in the signed package.
  NNBackground's `fetch_model.sh`, run in a terminal, was fine for an
  experiment and is not a user flow.
- A model path parameter travels with process icons, projects and scripts, so
  it can come from somebody else. NNBackground warned in the console whenever
  the path was not the default one and kept such strings `<raw>`.
- Check the license of the weights before anything else. It decides whether
  the module can be distributed at all.

## Why NNBackground was not published

The author's decision: it does not fit the CPD rules. The points below are a
reading of the rule snapshot in [cpd-rules.md](cpd-rules.md), not a ruling.
Before designing the next inference module, fetch the live rules, and where a
point is open ask Pleiades Astrophoto in writing (5.6).

| Point | Rules | What to do differently |
| --- | --- | --- |
| Weights were third-party (GraXpert, CC BY-NC-SA 4.0), fetched from an unofficial mirror because the original source is not public | 7.3, 4.6 | use weights you may redistribute, from a source you control or the rights holder publishes |
| The model had to be installed by a shell script outside PixInsight | 4.6, 6.1 | download inside the module with consent, checksum and documentation, or ship the weights in the package |
| The tool reproduced another product's processing | 7.4, 5.5 | an own model, an own name, no imitation of another application |
| A free model path makes the module run whatever file it is given | 5.4 | a fixed, checksummed model set; an arbitrary-model runner needs PTeam's written view |
| It linked a library that belongs to the core, by exact version | not a numbered rule; a compatibility risk the developer answers for (3.4) | pin `CORE_VERSIONS`, re-release per core, or ask whether a supported interface exists |

None of this is about the inference code itself, which is why it was kept.
