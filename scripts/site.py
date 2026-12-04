#!/usr/bin/env python3
"""Maintains site/: the GitHub Pages site that is both the landing page and
the PixInsight update repository of every module in this repository.

  scripts/site.py build
      Regenerates site/catalog.json and site/media/ from repo.cfg and each
      modules/<Name>/module.cfg. Published releases are kept as they are.
      Run it after editing a module's texts or media.

  scripts/site.py publish <Module> [--notes=FILE] [--xssk-file=PATH]
                          [--package=FILE ...] [--pixinsight=PATH]
      Publishes the signed packages of one module (default:
      modules/<Module>/dist/<Module>-<version>-<platform>.tar.gz, one per
      platform in PLATFORMS), then regenerates and signs site/updates.xri.

  scripts/site.py publish --resign [--xssk-file=PATH]
      Regenerates and signs updates.xri without changing any release.

  scripts/site.py check
      Verifies that catalog.json, the packages and updates.xri agree.
      Run by the Pages workflow before every deployment.

  --no-sign --out=DIR writes an unsigned result into DIR for inspection; an
  unsigned catalogue is never written into site/.

Nothing is committed or pushed. Python 3 standard library only.
"""
import argparse
import datetime
import getpass
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import xml.dom.minidom
from xml.sax.saxutils import escape, quoteattr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SITE = os.path.join(ROOT, "site")
CATALOG = os.path.join(SITE, "catalog.json")
XRI = os.path.join(SITE, "updates.xri")
PIXINSIGHT = "/Applications/PixInsight/PixInsight.app/Contents/MacOS/PixInsight"
PLATFORMS = {
    "macosx-arm64": {"os": "macosx", "arch": "arm64", "ext": "dylib", "label": "macOS, Apple Silicon"},
    "windows-x64": {"os": "windows", "arch": "x64", "ext": "dll", "label": "Windows, x64"},
}


def fail(message):
    sys.exit("\033[0;31m[ERROR]\033[0m " + message)


def info(message):
    print("\033[0;34m[INFO]\033[0m " + message)


def read_cfg(path, into=None):
    cfg = dict(into or {})
    with open(path, encoding="utf-8") as f:
        for line in f:
            m = re.match(r'^([A-Z_]+)="([^"]*)"', line)
            if m:
                cfg[m.group(1)] = m.group(2)
    return cfg


def repo_cfg():
    cfg = read_cfg(os.path.join(ROOT, "repo.cfg"))
    url = cfg.get("REPO_URL", "")
    if not url.startswith("https://"):
        fail("REPO_URL in repo.cfg must be an https:// URL")
    cfg["REPO_URL"] = url.rstrip("/") + "/"
    return cfg


def module_names():
    base = os.path.join(ROOT, "modules")
    return sorted(n for n in os.listdir(base) if os.path.isfile(os.path.join(base, n, "module.cfg")))


def module_cfg(name):
    path = os.path.join(ROOT, "modules", name, "module.cfg")
    if not os.path.isfile(path):
        fail("no such module: %s (expected one of: %s)" % (name, ", ".join(module_names())))
    cfg = read_cfg(path, repo_cfg())
    if cfg.get("MODULE_NAME") != name:
        fail("MODULE_NAME in %s is not %s" % (path, name))
    for p in cfg["PLATFORMS"].split():
        if p not in PLATFORMS:
            fail("%s: unknown platform %s" % (path, p))
    if not re.match(r"^\d+\.\d+\.\d+:\d+\.\d+\.\d+$", cfg["CORE_VERSIONS"]):
        fail("%s: CORE_VERSIONS must be X.Y.Z:X.Y.Z" % path)
    return cfg


def source_version(name):
    path = os.path.join(ROOT, "modules", name, "src", "module", name + "Module.cpp")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    parts = [re.search(r"^#define MODULE_VERSION_%s\s+(\d+)" % k, text, re.M) for k in ("MAJOR", "MINOR", "REVISION")]
    if not all(parts):
        fail("cannot read MODULE_VERSION_* from " + path)
    return ".".join(p.group(1) for p in parts)


def sha1_of(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def load_catalog():
    if not os.path.isfile(CATALOG):
        return {"modules": []}
    with open(CATALOG, encoding="utf-8") as f:
        return json.load(f)


# --- catalogue ---------------------------------------------------------------

def describe_module(name, release, media_out):
    """One catalogue entry from module.cfg; copies the module's media."""
    cfg = module_cfg(name)
    mdir = os.path.join(ROOT, "modules", name)
    source = cfg.get("SOURCE_URL", "").rstrip("/")
    entry = {
        "id": name,
        "name": name,
        "tagline": cfg.get("TAGLINE", ""),
        "summary": cfg.get("SUMMARY", ""),
        "highlights": [h.strip() for h in cfg.get("HIGHLIGHTS", "").split("|") if h.strip()],
        "menu": cfg.get("MENU", ""),
        "platforms": [{"id": p, "label": PLATFORMS[p]["label"]} for p in cfg["PLATFORMS"].split()],
        "coreVersions": cfg["CORE_VERSIONS"],
        "sourceVersion": source_version(name),
        "source": source + "/tree/main/modules/" + name if source else "",
        "docs": source + "/blob/main/modules/" + name + "/" + cfg["DOCS"] if source and cfg.get("DOCS") else "",
        "icon": "", "screenshot": "", "video": "",
        "release": release,
    }
    media = (("icon", os.path.join("rsc", "icons", name + ".svg")),
             ("screenshot", cfg.get("MEDIA_SCREENSHOT", "")),
             ("video", cfg.get("MEDIA_VIDEO", "")))
    for key, rel in media:
        if not rel:
            continue
        src = os.path.join(mdir, rel)
        if not os.path.isfile(src):
            if key == "icon":
                continue
            fail("%s: %s not found" % (name, rel))
        dest_rel = "media/%s/%s%s" % (name, key, os.path.splitext(src)[1].lower())
        dest = os.path.join(media_out, name, os.path.basename(dest_rel))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copyfile(src, dest)
        entry[key] = dest_rel
    return entry


def build_catalog(old, media_out, releases=None):
    """The whole catalogue. Releases come from `releases` (name -> release),
    else from the previous catalogue."""
    cfg = repo_cfg()
    previous = {m["id"]: m.get("release") for m in old.get("modules", [])}
    previous.update(releases or {})
    names = module_names()
    for gone in sorted(set(previous) - set(names)):
        if previous[gone]:
            print("\033[0;33m[WARN]\033[0m %s has a published release but no modules/%s: dropped from the catalogue" % (gone, gone))
    return {
        "repository": {"url": cfg["REPO_URL"], "source": cfg.get("SOURCE_URL", ""), "author": cfg.get("MODULE_AUTHOR", "")},
        "modules": [describe_module(n, previous.get(n), media_out) for n in names],
    }


def write_catalog(catalog, path):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(catalog, f, indent=2, ensure_ascii=False)
        f.write("\n")


# --- updates.xri -------------------------------------------------------------

def xri_text(catalog):
    released = [m for m in catalog["modules"] if m.get("release")]
    if not released:
        return None
    url = catalog["repository"]["url"]
    out = ['<?xml version="1.0" encoding="UTF-8"?>', '<xri version="1.0">', "   <description>",
           "      <p>PixInsight modules by %s: %s. Update repository of %s</p>" % (
               escape(catalog["repository"]["author"]), escape(", ".join(m["name"] for m in released)),
               escape(catalog["repository"]["source"] or url)),
           "   </description>"]
    for m in released:
        r = m["release"]
        out += ["   <metadata id=%s releaseDate=%s>" % (quoteattr(r["metaId"]), quoteattr(r["date"])),
                "      <title>%s</title>" % escape("%s Module Version %s" % (m["name"], r["version"])),
                "      <description>", "         " + r["notesHtml"].strip(), "      </description>",
                "   </metadata>"]
    # One <platform> block per operating system, architecture and core range.
    blocks = {}
    for m in released:
        r = m["release"]
        for p in r["packages"]:
            plat = PLATFORMS[p["platform"]]
            blocks.setdefault((plat["os"], plat["arch"], r["coreVersions"]), []).append((m, r, p, plat))
    for (os_name, arch, core), packages in sorted(blocks.items()):
        out.append("   <platform os=%s arch=%s version=%s>" % (quoteattr(os_name), quoteattr(arch), quoteattr(core)))
        for m, r, p, plat in packages:
            out += ["      <package fileName=%s serverURL=%s sha1=%s type=\"module\" metadata=%s>" % (
                        quoteattr(p["file"]), quoteattr(url), quoteattr(p["sha1"]), quoteattr(r["metaId"])),
                    "         <remove>",
                    "            bin/%s-pxm.%s, bin/%s-pxm.xsgn" % (m["id"], plat["ext"], m["id"]),
                    "         </remove>", "      </package>"]
        out.append("   </platform>")
    out.append("</xri>")
    text = "\n".join(out) + "\n"
    try:
        xml.dom.minidom.parseString(text.encode("utf-8"))
    except Exception as e:  # noqa: BLE001
        fail("generated updates.xri is not well-formed XML (check the release notes): %s" % e)
    return text


def sign_xri(path, xssk, pixinsight):
    if not xssk or not os.path.isfile(xssk):
        fail("signing key not found; pass --xssk-file=PATH (keep it outside the repository) or --no-sign --out=DIR")
    if os.path.commonpath([ROOT, os.path.abspath(xssk)]) == ROOT:
        print("\033[0;33m[WARN]\033[0m the signing key is inside the repository directory; keep it elsewhere")
    if not os.path.isfile(pixinsight):
        fail("PixInsight executable not found: %s (--pixinsight=PATH)" % pixinsight)
    password = os.environ.get("PI_XSSK_PASSWORD")
    if not password:
        if not sys.stdin.isatty():
            fail("run from a terminal: the password is typed interactively")
        password = getpass.getpass("Password for %s: " % os.path.basename(xssk))
    if not password:
        fail("empty password")
    # PixInsight only accepts the password as a command line option, and its
    # exit code is unreliable: success is judged by the signature in the file.
    subprocess.run([pixinsight, "--sign-xml-file=" + path, "--xssk-file=" + xssk,
                    "--xssk-password=" + password, "--no-splash"], check=False)
    for _ in range(60):
        with open(path, encoding="utf-8", errors="replace") as f:
            if "<Signature" in f.read():
                return
        time.sleep(0.5)
    fail("signing did not add a signature to updates.xri (wrong password, or PixInsight still running?)")


# --- packages ----------------------------------------------------------------

def inspect_package(path, name):
    """Returns (version, platform) after checking the archive."""
    base = os.path.basename(path)
    m = re.match(r"^%s-(\d+\.\d+\.\d+)-(.+)\.tar\.gz$" % re.escape(name), base)
    if not m:
        fail("%s: expected %s-<X.Y.Z>-<platform>.tar.gz" % (base, name))
    version, platform = m.groups()
    if platform.endswith("-unsigned"):
        fail("%s is unsigned: PixInsight would refuse it. Sign the module, then package again" % base)
    if platform not in PLATFORMS:
        fail("%s: unknown platform %s" % (base, platform))
    with tarfile.open(path) as tar:
        members = set(n[2:] if n.startswith("./") else n for n in tar.getnames())
    for needed in ("bin/%s-pxm.%s" % (name, PLATFORMS[platform]["ext"]), "bin/%s-pxm.xsgn" % name,
                   "doc/tools/%s/%s.html" % (name, name)):
        if needed not in members:
            fail("%s does not contain %s" % (base, needed))
    # CPD 4.2: packages deploy only to these directories.
    allowed = ("bin/", "rsc/icons/", "rsc/cursors/", "rsc/images/", "src/scripts/", "doc/docs/", "doc/tools/", "doc/scripts/")
    parents = ("bin", "rsc", "src", "doc")
    for n in members:
        if not (n.startswith(allowed) or n.rstrip("/") in parents or (n.rstrip("/") + "/").startswith(allowed)
                or any(a.startswith(n.rstrip("/") + "/") for a in allowed)):
            fail("%s contains %s, outside the directories a package may install to" % (base, n))
    sidecar = path + ".sha1"
    if os.path.isfile(sidecar):
        with open(sidecar) as f:
            if f.read().split()[0] != sha1_of(path):
                fail("%s does not match its .sha1 file: package again" % base)
    return version, platform


def read_notes(path, name, version):
    if not path:
        return "<p>%s %s</p>" % (escape(name), escape(version))
    with open(path, encoding="utf-8") as f:
        html = f.read().strip()
    try:
        xml.dom.minidom.parseString(("<x>%s</x>" % html).encode("utf-8"))
    except Exception as e:  # noqa: BLE001
        fail("%s is not well-formed XHTML (close every tag, write &amp; for &): %s" % (path, e))
    return " ".join(html.split())


# --- commands ----------------------------------------------------------------

def cmd_build(args):
    catalog = build_catalog(load_catalog(), os.path.join(SITE, "media"))
    write_catalog(catalog, CATALOG)
    for m in catalog["modules"]:
        r = m["release"]
        info("%-12s %s" % (m["name"], "released %s (%s)" % (r["version"], r["date"]) if r else "no release published"))
    info("wrote site/catalog.json; preview: python3 -m http.server -d site 8000")


def cmd_publish(args):
    if args.no_sign and not args.out:
        fail("--no-sign needs --out=DIR: an unsigned catalogue must not land in site/")
    if args.out and not args.no_sign:
        fail("--out is for --no-sign; a signed result goes into site/")
    old = load_catalog()
    releases, incoming, name = {}, [], args.module
    if args.resign:
        if name:
            fail("--resign takes no module")
    else:
        if not name:
            fail("which module? scripts/site.py publish <%s>" % "|".join(module_names()))
        cfg = module_cfg(name)
        wanted = cfg["PLATFORMS"].split()
        version = source_version(name)
        paths = args.package or [os.path.join(ROOT, "modules", name, "dist", "%s-%s-%s.tar.gz" % (name, version, p)) for p in wanted]
        packages = []
        for path in paths:
            if not os.path.isfile(path):
                fail("package not found: %s (scripts/sign.sh %s, then scripts/package.sh %s)" % (path, name, name))
            v, platform = inspect_package(path, name)
            packages.append({"platform": platform, "file": os.path.basename(path), "sha1": sha1_of(path),
                             "size": os.path.getsize(path)})
            incoming.append(path)
            if v != version and not args.package:
                fail("%s is version %s but the source says %s" % (path, v, version))
            version = v
        if len(set(os.path.basename(p)[len(name) + 1:].split("-")[0] for p in paths)) != 1:
            fail("the packages mix versions")
        got = sorted(p["platform"] for p in packages)
        if got != sorted(wanted):
            fail("%s is released for %s, but the packages are for %s: every platform is published together"
                 % (name, ", ".join(sorted(wanted)), ", ".join(got)))
        date = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d")
        previous = next((m.get("release") for m in old.get("modules", []) if m["id"] == name), None)
        if previous and previous["version"] == version and [(p["file"], p["sha1"]) for p in previous["packages"]] == \
                [(p["file"], p["sha1"]) for p in packages]:
            date = previous["date"]          # same packages again: the release date does not move
            if not args.notes:
                args.notes_html = previous["notesHtml"]
        releases[name] = {
            "version": version, "date": date, "metaId": "%s-%s-%s" % (date, name.lower(), version),
            "coreVersions": cfg["CORE_VERSIONS"],
            "notesHtml": getattr(args, "notes_html", None) or read_notes(args.notes, name, version),
            "packages": sorted(packages, key=lambda p: p["platform"]),
        }

    # Everything is generated and signed in a staging directory; site/ is
    # touched only after all of it succeeded.
    stage = tempfile.mkdtemp(prefix="pi-site.")
    try:
        catalog = build_catalog(old, os.path.join(stage, "media"), releases)
        text = xri_text(catalog)
        if text is None:
            fail("no module has a release: nothing to sign")
        staged_xri = os.path.join(stage, "updates.xri")
        with open(staged_xri, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        write_catalog(catalog, os.path.join(stage, "catalog.json"))
        for path in incoming:
            shutil.copyfile(path, os.path.join(stage, os.path.basename(path)))
        if not args.no_sign:
            sign_xri(staged_xri, args.xssk_file or os.environ.get("XSSK_FILE"), args.pixinsight)

        dest = os.path.abspath(args.out) if args.no_sign else SITE
        os.makedirs(dest, exist_ok=True)
        keep = set(p["file"] for m in catalog["modules"] if m["release"] for p in m["release"]["packages"])
        if not args.no_sign:
            for f in os.listdir(dest):
                if f.endswith(".tar.gz") and f not in keep:
                    info("removing superseded package " + f)
                    os.remove(os.path.join(dest, f))
                    if os.path.isfile(os.path.join(dest, f + ".sha1")):
                        os.remove(os.path.join(dest, f + ".sha1"))
        for f in os.listdir(stage):
            src = os.path.join(stage, f)
            if os.path.isdir(src):
                shutil.copytree(src, os.path.join(dest, f), dirs_exist_ok=True)
            else:
                shutil.copyfile(src, os.path.join(dest, f))
    finally:
        shutil.rmtree(stage, ignore_errors=True)

    if args.no_sign:
        info("UNSIGNED result in %s (inspection only)" % dest)
        return
    problems = check()
    if problems:
        fail("site/ is inconsistent after publishing:\n  " + "\n  ".join(problems))
    info("site/ updated. Review and publish:")
    print("  git status site/ && git add site/ && git commit -m \"Release %s\" && git push" % (
        "%s %s" % (name, releases[name]["version"]) if name else "catalogue"))


def check():
    """Problems that would leave users with a broken or half-published repository."""
    problems = []
    if not os.path.isfile(CATALOG):
        return ["site/catalog.json is missing (scripts/site.py build)"]
    catalog = load_catalog()
    if catalog.get("repository", {}).get("url") != repo_cfg()["REPO_URL"]:
        problems.append("catalog.json was generated for another REPO_URL: run scripts/site.py publish --resign")
    xri = ""
    if os.path.isfile(XRI):
        with open(XRI, encoding="utf-8", errors="replace") as f:
            xri = f.read()
    released = [m for m in catalog["modules"] if m.get("release")]
    if released and not xri:
        problems.append("modules have releases but site/updates.xri is missing")
    if xri and "<Signature" not in xri:
        problems.append("site/updates.xri is not signed")
    listed = set()
    for m in released:
        for p in m["release"]["packages"]:
            listed.add(p["file"])
            path = os.path.join(SITE, p["file"])
            if not os.path.isfile(path):
                problems.append("package missing from site/: " + p["file"])
            elif sha1_of(path) != p["sha1"]:
                problems.append("sha1 of site/%s differs from catalog.json" % p["file"])
            if xri and ('fileName="%s"' % p["file"] not in xri or 'sha1="%s"' % p["sha1"] not in xri):
                problems.append("updates.xri does not offer %s with the catalogue's sha1" % p["file"])
    for f in sorted(os.listdir(SITE)):
        if f.endswith(".tar.gz") and f not in listed:
            problems.append("site/%s is not in the catalogue" % f)
    for f in re.findall(r'fileName="([^"]+)"', xri):
        if f not in listed:
            problems.append("updates.xri offers %s, which is not in the catalogue" % f)
    for m in catalog["modules"]:
        for key in ("icon", "screenshot", "video"):
            if m.get(key) and not os.path.isfile(os.path.join(SITE, m[key])):
                problems.append("media missing: site/" + m[key])
    return problems


def cmd_check(args):
    problems = check()
    if problems:
        fail("site/ is inconsistent:\n  " + "\n  ".join(problems))
    catalog = load_catalog()
    released = [m for m in catalog["modules"] if m.get("release")]
    if not released:
        print("\033[0;33m[WARN]\033[0m no module has a published release yet: the site has no updates.xri")
    info("site/ is consistent: %d module(s), %d released" % (len(catalog["modules"]), len(released)))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("build").set_defaults(run=cmd_build)
    sub.add_parser("check").set_defaults(run=cmd_check)
    p = sub.add_parser("publish")
    p.add_argument("module", nargs="?")
    p.add_argument("--notes")
    p.add_argument("--package", action="append")
    p.add_argument("--xssk-file")
    p.add_argument("--pixinsight", default=PIXINSIGHT)
    p.add_argument("--resign", action="store_true")
    p.add_argument("--no-sign", action="store_true")
    p.add_argument("--out")
    p.set_defaults(run=cmd_publish)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
