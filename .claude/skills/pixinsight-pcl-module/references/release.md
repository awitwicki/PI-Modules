# Signing, installing, releasing

Re-check the CPD rules online before a release ([cpd-rules.md](cpd-rules.md)).

## Keys

`.xssk` signing keys live **outside the repository**. Never commit, copy, print
or read them or their passwords, and never put them in CI. A suspected
compromise must be reported to Pleiades Astrophoto within 72 hours (CPD 3.2).
Signing is interactive, so the user runs it.

## Local install

```bash
./build.sh <Module>
scripts/sign.sh <Module> --xssk-file=/path/to/key.xssk     # PixInsight closed
scripts/install_docs.sh <Module>                           # optional, development only (sudo)
```

Windows: `scripts\sign.ps1 -Module <Module> -XsskFile C:\path\key.xssk`.

PixInsight: **Process > Modules > Install Modules...**, choose
`modules/<Module>/bin/<platform>/<arch>`, Search, Install. Afterwards,
rebuild, re-sign and restart PixInsight.

`Unknown code signing identity`: the core does not know the key. For a local
(non-CPD) identity, once per machine: **Edit > Local Signing Identity...**,
select the `.xssk`, enter its password, tick *Make the local signing identity
persistent*. Local identities work only on machines that registered them;
public distribution needs a CPD identity.

PixInsight run from the command line returns unreliable exit codes (notably on
Windows); judge signing by the file it should have produced.

## How publishing works

`site/` is deployed to GitHub Pages by `.github/workflows/pages.yml` on every
push to `main` that touches it. It contains:

| File | Written by | Purpose |
| --- | --- | --- |
| `index.html`, `assets/` | hand | the landing page; renders modules from `catalog.json` |
| `catalog.json`, `media/` | `scripts/site.py` | texts from each `module.cfg`, media, and each module's current release |
| `updates.xri` | `scripts/site.py publish`, then signed | what PixInsight reads; one file for all modules |
| `<Module>-<version>-<platform>.tar.gz` | `scripts/package.sh` | signed packages, next to `updates.xri` |

`catalog.json` is the record of what is released. `updates.xri` is always
regenerated from it, never edited or parsed (the signed file is not
well-formed XML). `site.py publish` generates and signs in a temporary
directory and touches `site/` only when everything succeeded; `site.py check`
(also run by the Pages workflow) refuses a tree whose catalogue, packages and
`updates.xri` disagree. An unsigned `updates.xri` never goes into `site/`.

## Release one module

1. Bump `MODULE_VERSION_*` and `MODULE_RELEASE_*` in
   `modules/<Module>/src/module/<Module>Module.cpp`; update the documentation
   page and `CORE_VERSIONS` if needed. Commit, push, wait for CI.
2. Download the artifacts `<Module>-module-<platform>-<sha>` of that commit
   from the run's page on GitHub into `~/Downloads`.
3. The user runs (one password prompt; PixInsight closed):

   ```bash
   scripts/release.sh <Module> --xssk-file=/path/to/key.xssk --notes=notes.html
   ```

   It signs each binary, packages them, publishes into `site/` and signs
   `updates.xri`. `--local` uses the binaries already in `bin/` instead of CI
   artifacts (a module built for this Mac only).
4. Review `git status site/`, commit, push, tag `<Module>-v<version>`. Pages
   deploys; in PixInsight, *Check for Updates* must offer the new version.

The steps by hand: `scripts/sign.sh <Module> ...`, `scripts/package.sh
<Module>`, `scripts/site.py publish <Module> --xssk-file=... [--notes=FILE]`.
`scripts/site.py publish <Module> --no-sign --out=/tmp/x` shows the result
without a key.

Other cases:

- Texts or media changed, no new release: `scripts/site.py build`.
- `REPO_URL` changed, or the catalogue must be signed again:
  `scripts/site.py publish --resign --xssk-file=...`.
- A new module's first release needs a documentation page
  (`doc/tools/<Name>/<Name>.html`): `package.sh` refuses without it.

Users add the URL (with trailing `/`) in **Resources > Updates > Manage
Repositories**, then *Check for Updates*. A product must not add it for them
(CPD 4.4). `version` ranges in `updates.xri` take `X.Y.Z` only. Packages are
served next to `updates.xri` rather than behind redirects (no evidence that
PixInsight's downloader follows them), which is why they are committed to
`site/` instead of attached to GitHub releases.

One-time GitHub setup: **Settings > Pages > Source: GitHub Actions**.

## Documentation page

*Browse Documentation* opens `doc/tools/<ProcessId>/<ProcessId>.html` under the
installation. The pages here are hand-written in the PixInsight Documentation
Compiler's output style (copy constructs from
`<PixInsight>/doc/tools/Crop/Crop.html`, or from
`modules/Repatch/doc/tools/Repatch/Repatch.html` for a long page with
subsections and references). `xmllint --html --noout <page>` must print
nothing. The page reaches users only through the signed package: no install
scripts, no `sudo` (CPD 4.1, 4.3). It must describe network connections,
external programs and storage locations (CPD 6.1) and carry the PCL
acknowledgment (CPD 7.3); `package.sh` adds the PCL license of the checkout
as `PCL-LICENSE.txt`, so keep that checkout the one the module was built from.

## The landing page

`site/index.html` with `site/assets/site.css` and `site.js`: plain files, no
build step, no requests to other sites (no CDN fonts, analytics or embeds;
keep it that way). Module sections come from `catalog.json`, so a new module
appears after `scripts/site.py build` without touching the HTML. Keep the
statements in the footer true: no endorsement claims (CPD 7.1), no advertising
beyond plain product information (CPD 6.4).

## Third-party code

Check each license, ship the notices, and include libraries in the signed
package. Never download executable code at run time (CPD 5.2).
