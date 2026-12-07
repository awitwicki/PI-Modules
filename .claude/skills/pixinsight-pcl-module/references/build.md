# Building

## Requirements

| | macOS | Windows |
| --- | --- | --- |
| CPU | Apple Silicon | x64 with AVX2 |
| Compiler | Xcode Command Line Tools | Visual Studio 2022 with *MSVC v143 x64/x86 build tools* and a Windows SDK |
| Other | CMake 3.20+, git | CMake 3.20+, git |

No Intel macOS or Linux target is set up.

```bash
./build.sh <Module>... | --all [--pcl-path=DIR] [--no-module] [--debug] [--clean]
.\build.ps1 -Module <Module> [-PclPath DIR] [-NoModule] [-DebugBuild] [-Clean]
./build.sh templates/module               # a path works wherever a name does
modules/Repatch/build/repatch_tests stroke_    # cases whose name starts with a prefix
```

The first run fetches PCL into `./PCL` (one checkout for every module) and
builds its static libraries (`PCL`, `lz4`, `zstd`, `zlib`, `RFC6234`, `lcms`),
which takes some minutes. Later runs reuse them. `PCLDIR` or `--pcl-path`
selects another checkout. Each module builds into its own
`modules/<Name>/build/` and puts the module in
`modules/<Name>/bin/<platform>/<arch>/`.

## How the build is put together

- A module's `CMakeLists.txt` calls `project(<Name>)`, includes
  `cmake/PixInsightModule.cmake`, and uses:
  - `pi_setup()`: C++20, `BUILD_MODULE` option (ON when a PCL location is
    known), reads `MODULE_NAME` and `MODULE_AUTHOR` from `repo.cfg` and
    `module.cfg`, `enable_testing()`.
  - `pi_add_core(<lib> SOURCES ... INCLUDE_DIRS ... [OPTIONS ...])`: static
    library with strict floating point, position independent.
  - `pi_plain_cxx(<targets>)`: MSVC settings for tests and tools.
  - `pi_add_no_pcl_test(<dir>)`: the ctest that fails on a PCL include.
  - `pi_add_module(SOURCES ... [LIBS ...] [INCLUDE_DIRS ...])`: the
    `<Name>-pxm` target with PCL's flags, the generated `ModuleConfig.h`
    (author, icon), ad-hoc code signature and the copy to `bin/`.
- Two ways to get the core into the module. Repatch passes the core sources in
  `SOURCES`: they are compiled a second time with PCL's flags, which include
  fast math (do not rely on `std::isnan` there). SatVsLum passes `LIBS
  satlum_core`: one strict build for tests and module, which is what a module
  needs when its results must match a reference bit for bit.
- macOS: PCL's makefiles hard-code Xcode.app's SDK path, so
  `scripts/build_pcl.sh` builds patched copies using `xcrun --show-sdk-path`.
  The dylib is ad-hoc signed with `codesign` (required by Apple Silicon).
- Windows: PCL's git tree has no `PCL.vcxproj` for the main library, so
  `scripts/build_pcl.ps1` falls back to `scripts/pcl/CMakeLists.txt`. The
  module uses `/EHa`, `/fp:fast`, `/arch:AVX2` and the DLL runtime.
- `build.sh` ends by checking the architecture, the exported
  `InstallPixInsightModule`, that the module depends on system libraries only
  (plus PixInsight's ONNX Runtime for `ONNX="yes"`), and that `dlopen`
  resolves every symbol.

## Continuous integration

`.github/workflows/build.yml` builds the modules in `modules/` that a push or
pull request changed, each on the platforms in its `PLATFORMS`, and uploads
the unsigned modules as `<Module>-module-<platform>-<sha>`. A module is built
when something changed in its own folder (other than `*.md`) or in the shared
files (`cmake/`, `shared/`, `scripts/`, `repo.cfg`, `build.sh`, `build.ps1`,
the workflow itself); a manual run (Actions > build > Run workflow) builds
all. So a commit has artifacts only for the modules it touched: release a
module from the commit that changed it, or let `release.sh` fall back to its
earlier build. Runs on `main` are not cancelled by a newer push. The template is not built in CI: after
changing it or the shared build files, run `./build.sh templates/module`
locally. Modules with `ONNX="yes"` are
skipped: they need the ONNX Runtime library of an installed PixInsight.
The Windows scripts cannot be run on a Mac,
so after changing `build.ps1`, `scripts/*.ps1` or the MSVC branch of
`cmake/PixInsightModule.cmake`, the Windows CI job is the only check.

## PCL version and core compatibility

A module needs a core whose API version is at least `PCL_API_Version`
(`PCL/include/pcl/api/APIInterface.h`) of the PCL it was built with. The pin in
`repo.cfg` is PCL 2.11.0 (PixInsight 1.9.5 build 1706, API `0x0188`), which
1.9.6 also loads.

To change it: set `PCL_SHA`, delete `PCL/`, run `./build.sh --all --clean`,
check `CORE_VERSIONS` in `repo.cfg` and every `module.cfg`, and **read
`PCL/LICENSE` of the new commit and tell the user what changed**. The license
differs between releases: the pinned commit has version 2.0.1; PCL published
version 3.0 on 2026-11-25, which restricts use of PCL to PixInsight modules
and scripts and adds conditions on shipping the license text. Both forbid
using PCL source to train machine learning systems or build datasets: do not
copy PCL code into this repository or into datasets.

## Errors

| Message | Cause and fix |
| --- | --- |
| `Missing .../libPCL-pxi.a` | run `scripts/build_pcl.sh` |
| `project(X) and MODULE_NAME="Y" in module.cfg differ` | keep the directory, `project()` and `MODULE_NAME` identical |
| `unknown type name 'pcl_bool'` | include `<pcl/MetaParameter.h>` |
| "cannot bind to ... unrelated type" for your interface | an earlier error left a type incomplete; fix the first error |
| ctest reports "Not Run" | `build/` was configured elsewhere; `--clean` |
| `the module depends on ...` | a dynamic library slipped in; link it statically or drop it |
| `bad interpreter` / `\r` on Windows | script checked out with CRLF; `.gitattributes` pins LF |
| `cl.exe` not found | add component `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` |
