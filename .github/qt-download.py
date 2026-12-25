#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The desktop Qt straight from download.qt.io, no aqt.

The OwlView's .github/qt-download.py (the user, 2026-12-20: "faz o OwlView
parar de usar o AQT"), with only the modules src/external/qt links: the files
of the repository's Updates.xml, each checked against the SHA-1 published
beside it and unpacked with 7-Zip into <dest>/<version>/gcc_64.

    .github/qt-download.py 6.12.1 /opt/Qt
"""

from __future__ import annotations

import argparse
import hashlib
import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path
from xml.etree import ElementTree

REPOSITORY = "https://download.qt.io/online/qtsdkrepository"
# Core and Gui, and the ICU this Qt links; for Owl.Style and Owl.Controls,
# Quick with its controls, Svg, the shaders' compiler and the translations'.
MODULES = ("qtbase", "icu", "qtdeclarative", "qtsvg", "qttools")
ADDONS = ("qtshadertools",)
FOLDER = "gcc_64"
INDEX = "linux_x64/desktop/qt6_{tag}/qt6_{tag}"
PACKAGE = "qt.qt6.{tag}.linux_gcc_64"
ADDON = "qt.qt6.{tag}.addons.{addon}.linux_gcc_64"


def read_url(url: str) -> bytes:
    with urllib.request.urlopen(url, timeout=60) as response:
        return response.read()


def archives(version: str) -> list[str]:
    """The modules' archives' URLs."""
    tag = version.replace(".", "")
    base = f"{REPOSITORY}/{INDEX.format(tag=tag)}"
    wanted = {PACKAGE.format(tag=tag): MODULES}
    wanted.update({ADDON.format(tag=tag, addon=addon): (addon,) for addon in ADDONS})
    updates = ElementTree.fromstring(read_url(f"{base}/Updates.xml"))
    urls: list[str] = []
    for package in updates.findall("PackageUpdate"):
        name = package.findtext("Name") or ""
        if name not in wanted:
            continue
        stamp = package.findtext("Version") or ""
        for archive in (package.findtext("DownloadableArchives") or "").split(","):
            archive = archive.strip()
            if archive.split("-")[0] in wanted[name] and "debug-symbols" not in archive:
                urls.append(f"{base}/{name}/{stamp}{archive}")
    if len(urls) != len(MODULES + ADDONS):
        sys.exit(f"qt-download: Qt {version}: found {urls}, expected {MODULES + ADDONS} in {base}/Updates.xml")
    return urls


def download(url: str, local: Path) -> None:
    """url into local, checked against the SHA-1 Qt publishes beside it."""
    want = read_url(url + ".sha1").decode().split()[0].lower()
    if local.exists() and hashlib.sha1(local.read_bytes()).hexdigest() == want:
        return
    local.parent.mkdir(parents=True, exist_ok=True)
    partial = local.with_name(local.name + ".part")
    digest = hashlib.sha1()
    with urllib.request.urlopen(url, timeout=120) as response, partial.open("wb") as out:
        while chunk := response.read(1 << 20):
            digest.update(chunk)
            out.write(chunk)
    if digest.hexdigest() != want:
        partial.unlink()
        sys.exit(f"qt-download: {url}: SHA-1 {digest.hexdigest()}, expected {want}")
    partial.replace(local)


def seven_zip() -> str:
    for name in ("7z", "7zz", "7za"):
        if found := shutil.which(name):
            return found
    sys.exit("qt-download: no 7-Zip (7z, 7zz or 7za): install 7zip or p7zip-full")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("version", help="Qt's version, e.g. 6.12.1")
    parser.add_argument("dest", type=Path, help="the Qt root (aqt's -O)")
    args = parser.parse_args()

    folder = args.dest / args.version / FOLDER
    cache = args.dest / ".qt-download-cache"
    unpack = seven_zip()
    folder.mkdir(parents=True, exist_ok=True)
    for url in archives(args.version):
        local = cache / url.rsplit("/", 1)[1]
        download(url, local)
        # ICU's archive holds its libraries bare; Qt's own look in lib/.
        into = folder / "lib" if "icu-" in local.name else folder
        subprocess.run([unpack, "x", "-aoa", "-bd", f"-o{into}", str(local)],
                       check=True, stdout=subprocess.DEVNULL)
        print(f"qt-download: {local.name}")
    shutil.rmtree(cache, ignore_errors=True)
    # Qt that can't load its own libraries stops here, not in the configure.
    subprocess.run([folder / "bin" / "qtpaths6", "--qt-version"], check=True)
    print(f"qt-download: Qt {args.version} in {folder}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
