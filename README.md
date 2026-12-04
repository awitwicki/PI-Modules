# PixInsight modules

Process modules for [PixInsight](https://pixinsight.com/), developed in one
repository and installed from one address.

| Module | What it does | Platforms |
| --- | --- | --- |
| [Repatch](modules/Repatch/) | Content-aware fill: paint over a defect and it is filled with matching sky | macOS (Apple Silicon), Windows x64 |
| [SatVsLum](modules/SatVsLum/) | Saturation as a function of lightness, drawn as a curve | macOS (Apple Silicon), Windows x64; not released yet |

## Install

In PixInsight open **Resources > Updates > Manage Repositories**, add

```
https://awitwicki.github.io/PI-Modules/
```

then run **Resources > Updates > Check for Updates** and restart PixInsight.
The [site](https://awitwicki.github.io/PI-Modules/) shows what is currently
published. Requires PixInsight 1.9.6.

The modules make no network connections, launch no external programs and
store no files outside the PixInsight installation, unless a module's
documentation says otherwise.

## Repository layout

```
modules/<Name>/     one module each: sources, tests, icon, documentation page, module.cfg
templates/module/   the module that scripts/new_module.sh copies
cmake/              the build shared by every module
shared/nn/          ONNX Runtime session wrapper and image operations for inference modules
scripts/            new module, PCL, sign, package, release, site
site/               GitHub Pages: landing page + PixInsight update repository (updates.xri, packages)
repo.cfg            author, repository URL, PixInsight versions, pinned PCL commit
.claude/skills/     pixinsight-pcl-module: the development guide, written for Claude Code and readable by people
```

## Build

Needs CMake, git and the Xcode Command Line Tools (macOS, Apple Silicon) or
Visual Studio 2022 (Windows x64). The first build downloads PCL, which has
its own [license](https://gitlab.com/pixinsight/PCL/-/blob/master/LICENSE).

```bash
./build.sh Repatch              # or --all; Windows: .\build.ps1 -Module Repatch
./build.sh Repatch --no-module  # algorithm and tests only: no PCL, takes seconds
scripts/new_module.sh MyTool    # start a new module from the template
```

A built module is not installable until it is signed with a PixInsight
developer key:

```bash
scripts/sign.sh Repatch --xssk-file=/path/outside/this/repo/key.xssk
```

Then in PixInsight: **Process > Modules > Install Modules**, directory
`modules/Repatch/bin/macosx/arm64`.

## Release

```bash
scripts/release.sh Repatch --xssk-file=/path/to/key.xssk --notes=notes.html
git add site/ && git commit -m "Release Repatch X.Y.Z" && git push
```

`release.sh` takes the modules CI built for the current commit, signs and
packages them, and updates `site/` with a signed `updates.xri`. The push
deploys `site/` to GitHub Pages. One-time setup on GitHub: **Settings >
Pages > Source: GitHub Actions**.

Details, for every step: [build](.claude/skills/pixinsight-pcl-module/references/build.md),
[release](.claude/skills/pixinsight-pcl-module/references/release.md),
[PCL patterns](.claude/skills/pixinsight-pcl-module/references/pcl-patterns.md),
[neural networks (ONNX)](.claude/skills/pixinsight-pcl-module/references/onnx.md).

Signing keys, passwords and personal data never belong in this repository:
run `scripts/check_hygiene.sh` before a commit. Signed releases follow the
[Certified PixInsight Developer rules](https://pixinsight.com/security/cpd-rules/).

## License

Not yet chosen by the author. Until a `LICENSE` file is added, all rights are
reserved. PCL itself is distributed under the PixInsight Class Library
License.

This product is based on software from the PixInsight project, developed by
Pleiades Astrophoto and its contributors (https://pixinsight.com/). PixInsight
is a trademark of Pleiades Astrophoto S.L.; this repository is not affiliated
with or endorsed by Pleiades Astrophoto.
