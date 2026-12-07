---
name: pixinsight-pcl-module
description: Use when working in the PI-Modules repository on PixInsight PCL modules - creating a new module, adding processes, parameters, interfaces, real-time previews or image processing code, neural network (ONNX) inference, fixing PCL compile, link or module-install errors, signing, packaging, releasing to the GitHub Pages update repository (updates.xri), editing the landing page, or checking a design against the Certified PixInsight Developer (CPD) rules.
---

# PixInsight PCL modules in this repository

A module is a shared library (`<Name>-pxm.dylib` / `.dll`) that PixInsight
loads into its own process. It registers processes (and their parameters) and
interfaces (dialogs) from `InstallPixInsightModule`.

This repository holds every module as a subfolder, builds them with one shared
toolchain, and publishes them from `site/`: a GitHub Pages site that is both
the landing page and the update repository PixInsight reads.

## Check the CPD rules first

Signed releases are bound by the Certified PixInsight Developer rules, and
they change. **Before designing or changing anything that touches the network,
files outside the image, external programs, installation, updates, licensing,
telemetry, UI text or naming, and before every release:**

1. Fetch https://pixinsight.com/security/cpd-rules/ (WebFetch or a web-fetch
   agent). Do not answer from memory or from the snapshot alone.
2. Compare its version line with the snapshot in
   [references/cpd-rules.md](references/cpd-rules.md). If it differs, tell the
   user what changed and update the snapshot.
3. If the page cannot be fetched, say so and mark the compliance check as done
   against the dated snapshot only.
4. Cite rule numbers. If a request breaks a rule, say which one and propose a
   compliant design before writing code.

## Where to look

| Task | Read |
| --- | --- |
| Build, PCL version, compiler flags, CI, build errors | [references/build.md](references/build.md) |
| Parameters, instance, threads, GUI, preview, dynamic and global processes | [references/pcl-patterns.md](references/pcl-patterns.md) |
| Signing, install errors, packages, releasing, the site and `updates.xri`, documentation page, README, screenshots | [references/release.md](references/release.md) |
| Neural network inference (ONNX Runtime), model files, reference tests | [references/onnx.md](references/onnx.md) |
| Rules for signed code | [references/cpd-rules.md](references/cpd-rules.md) |

PCL headers in `PCL/include/pcl/` are the API reference, and the modules in
`PCL/src/modules/processes/` are the examples (CloneStamp: dynamic tool,
Sandbox: every parameter type). Read the header before calling an API you have
not seen compile here. In this repository: `modules/Repatch` is a dynamic
(brush) interface with a table parameter and undo tiles; `modules/SatVsLum` is
a curve editor with a real-time preview and a readout.

## Layout

| Path | Contents |
| --- | --- |
| `repo.cfg` | shared settings: author, repository URL, core versions, platforms, pinned PCL commit |
| `modules/<Name>/` | one module: `module.cfg`, `CMakeLists.txt`, `src/`, `tests/`, `rsc/`, `doc/`, `README.md` |
| `modules/<Name>/module.cfg` | name, platforms, core versions (override `repo.cfg`), texts and media for the site |
| `modules/<Name>/src/core/` | algorithm: pure C++20, **no PCL includes** (enforced by a test) |
| `modules/<Name>/src/module/` | PCL adapter: `<Name>Module`, `Process`, `Parameters`, `Instance`, `Interface` |
| `modules/<Name>/rsc/icons/<Name>.svg` | process icon, embedded at configure time (`#include <ModuleConfig.h>`, `kModuleIconSVG`) |
| `modules/<Name>/doc/tools/<Name>/` | documentation page opened by *Browse Documentation* |
| `modules/<Name>/images/` | screenshots and videos for the README and the site (`MEDIA_*` in `module.cfg`) |
| `templates/module/` | `TemplateGain`, the module `scripts/new_module.sh` copies |
| `cmake/PixInsightModule.cmake` | the build of every module: `pi_setup`, `pi_add_core`, `pi_add_module`, `pi_use_onnx` |
| `shared/nn/` | `OrtSession` (ONNX Runtime C API wrapper) and `ImageOps` (resize, pad, median/MAD, blur) |
| `scripts/` | `new_module.sh`, `sign.sh`, `package.sh`, `release.sh`, `site.py`, `check_hygiene.sh`, PCL scripts |
| `site/` | GitHub Pages: `index.html`, `assets/`, `catalog.json` and `media/` (generated), signed `updates.xri` and packages |
| `PCL/`, `third_party/`, `modules/*/{build,bin,dist}/` | generated, ignored by git |

## Workflow

1. New module: `scripts/new_module.sh <Name>` (`--onnx` for inference). Check
   the name against CPD 7.4 first. Edit `module.cfg`: `TAGLINE`, `SUMMARY`,
   `HIGHLIGHTS`, `MENU`.
2. Algorithm in `src/core/` with a failing test first.
3. Expose it: parameter class, register it in the process constructor, instance
   member + constructor + `Assign` + `LockParameter`, interface control +
   `UpdateControls`, documentation page. Missing any one of these is the usual
   bug.
4. `./build.sh <Name>` (`.\build.ps1 -Module <Name>` on Windows).
   `--no-module` for core and tests only; `--all` for every module.
5. Signing and installing need the user's key and password: ask the user to run
   `scripts/sign.sh <Name>` themselves. A successful build and load check does
   not show that the module works inside PixInsight; say what was not tried
   there.
6. Changing shared files (`cmake/`, `shared/`, `scripts/`, `repo.cfg`) affects
   every module: rebuild with `./build.sh --all templates/module`.
7. After editing a module's texts or media: `scripts/site.py build`, then
   preview with `python3 -m http.server -d site 8000`.

## Common mistakes

| Mistake | Consequence |
| --- | --- |
| Member not copied in `Assign` | icons, history and preview silently lose the value |
| No default in the instance constructor | random parameter values |
| Renaming a released parameter or process id | users' scripts, icons and projects break |
| `ExecuteOn` without `AutoViewLock` | races and crashes |
| `bool` member behind `MetaBoolean` | must be `pcl_bool` |
| GUI calls from a worker thread | crashes; only the main thread touches the GUI |
| `std::exception` escaping from the core | catch it and rethrow as `pcl::Error` |
| Compiler flags that differ from PCL's | ABI mismatch, load failures or crashes: use `pi_add_module`, do not hand-roll the target |
| PCL newer than the installed core | "Unsupported API version" at install |
| Editing `site/updates.xri` or a package by hand | the signature or sha1 no longer matches and PixInsight rejects the repository |
| Changing a documentation page without a new release | users keep the old page: it ships only inside the package |
| Publishing one platform of a module | `site.py publish` refuses: every platform in `PLATFORMS` goes out together |

## Keep the repository clean

Never commit keys (`.xssk`), passwords, loose `.xsgn` files, absolute home
paths, or personal names and emails the user has not asked to publish. Do not
read key or password files. Run `scripts/check_hygiene.sh` and read
`git status` and the diff before every commit. Do not commit PCL sources, ONNX
Runtime headers or model weights: they are fetched, and have their own
licenses. The only binaries in git are the signed packages in `site/`.
