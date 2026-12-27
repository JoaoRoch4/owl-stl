#!/usr/bin/env python3
"""Compiles owl-stl and vkl on their own, into .a files.

The user, 2026-12-22: "Faz um .py pra compilar a owlstl e o vkl". One CMake
build of this repository makes both: vkl (Upper-Level-Vulkan) comes in through
OWL_VKL. Every library lands in libs/<target>-<type>/ (the user, the same day:
"Faz ele deixar o resultado em uma pasta libs"):

  vkl       libvkl.a        Vulkan (owl::vk); never for Android, by design
  vkg       libvkg.a        OpenGL ES 3.2 (owl::gl)
  glesk     libglesk.a      a GLES context and GPU thread, over vkg (owl::glesk)
  core      libowl.a        owl::log, owl::async
  term      libowl-term-print.a
  serial    libowl-serial.a
  fileinfo  libowl-fileinfo.a
  image     libowl-image.a
  exr       libowl-image.a, which then reads and writes EXR
  texture   libowl-texture.a
  model     libowl-model.a  a model in one .owl3 file (owl::model)
  bake      libowl-bake.a   what makes them, with owl-assets and owl-textures
  qt        libowl-qt-core.a, libowl-qt-image.a, libowl-qt-log.a,
            libowl-qt-async.a

A part whose libraries this machine lacks is skipped, saying what is missing
(asked for with --only, it is an error instead). They are looked for in the
system and in a vcpkg_installed folder: --libs, or the newest one among the
builds of the OwlView beside this repository, which has them all.

vkl's source is the Upper-Level-Vulkan beside this repository when it has the
commit this one needs (OWL_VKL_COMMIT), else that commit, cloned by CMake. Its
own dependencies are downloaded, or taken from its deps/ folder (as its own
build.py does, to work offline).

  ./build.py                    this machine, Release
  ./build.py --android          arm64 for the phone's apps, with the NDK
  ./build.py --list             what it would build and what is missing
  ./build.py --only vkl,vkg     some parts
  ./build.py --type debug
  ./build.py --clean            that build's folder from nothing
  ./build.py --dry-run          the commands, without running them

On the phone run it in Termux: from the container, `native python3 build.py`.

The OwlView does not use these files: its configure makes its own, with its
flags (cmake/ownlibs there), since a .a must match the app that links it.
"""
from __future__ import annotations

import argparse
import os
import platform
import re
import shlex
import shutil
import subprocess
import sys
import time
from collections.abc import Iterable, Sequence
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"
PROJECTS = ROOT.parent
"""The folder with every project, where the OwlView and vkl sit beside this."""

TERMUX_PREFIX = Path("/data/data/com.termux/files/usr")
TERMUX_HOME = Path("/data/data/com.termux/files/home")
IN_TERMUX = "com.termux" in os.environ.get("PREFIX", "")
ON_PHONE = IN_TERMUX or TERMUX_PREFIX.exists()
"""The phone, its Fedora container included: few jobs, or Android kills it."""

ANDROID_API = 36
"""The OwlView's minSdk, and the phone's Android for the builds in Termux."""
MIN_QT = (6, 8)
"""src/external/qt's find_package."""
TYPES = {"release": "Release", "debug": "Debug", "relwithdebinfo": "RelWithDebInfo"}

VKL_DEPS = {"VULKAN_HEADERS": "Vulkan-Headers", "VMA": "VulkanMemoryAllocator",
            "VOLK": "volk", "STB": "stb"}
"""vkl's dependencies, by FetchContent's name, and their folders in its deps/."""


@dataclass(frozen=True)
class Part:
    """One thing to build: its switches, targets and what it needs."""

    name: str
    options: tuple[str, ...]
    """The CMake switches that turn it on."""
    targets: tuple[str, ...]
    headers: tuple[tuple[str, str], ...] = ()
    """(library, a header of it), each looked for before the configure."""
    parts: tuple[str, ...] = ()
    """The parts it is built on."""
    android: bool = True
    qt: bool = False
    std_print: bool = False
    """Whether it includes C++23's <print>."""
    programs: tuple[str, ...] = ()
    """Built too, and left in the build's folder: libs/ has libraries only."""


IMAGE_HEADERS = (("libjpeg-turbo", "jpeglib.h"), ("libpng", "png.h"),
                 ("giflib", "gif_lib.h"), ("libwebp", "webp/demux.h"),
                 ("libavif", "avif/avif.h"), ("LibRaw", "libraw/libraw.h"),
                 ("lunasvg", "lunasvg/lunasvg.h"), ("libjxl", "jxl/decode.h"))

PARTS = (
    Part("core", (), ("owl",)),
    Part("vkl", ("OWL_VKL", "OWL_VK"), ("vkl",), parts=("core",), android=False,
         std_print=True),
    Part("vkg", ("OWL_VKL", "OWL_GL"), ("vkg",), (("OpenGL ES 3.2", "GLES3/gl32.h"),),
         parts=("core",)),
    Part("glesk", ("OWL_VKL", "OWL_GL", "OWL_GLESK"), ("glesk",),
         (("EGL", "EGL/egl.h"),), parts=("core", "vkg")),
    Part("serial", ("OWL_SERIAL",), ("owl-serial",),
         (("reflect-cpp", "rfl/msgpack.hpp"), ("msgpack-c", "msgpack.h"))),
    Part("term", ("OWL_TERM",), ("owl-term-print",),
         (("termcolor", "termcolor/termcolor.hpp"),)),
    Part("fileinfo", ("OWL_FILEINFO",), ("owl-fileinfo",),
         (("FFmpeg", "libavformat/avformat.h"), ("TagLib", "taglib/fileref.h"),
          ("Exiv2", "exiv2/exiv2.hpp"))),
    Part("image", ("OWL_IMAGE",), ("owl-image",), IMAGE_HEADERS),
    # The same library, with EXR in it: off in what the OwlView uses.
    Part("exr", ("OWL_IMAGE", "OWL_IMAGE_EXR"), ("owl-image",),
         (("OpenEXR", "OpenEXR/ImfInputFile.h"),), parts=("image",)),
    Part("texture", ("OWL_TEXTURE",), ("owl-texture",), (("libktx", "ktx.h"),),
         parts=("core", "image", "vkg")),
    Part("blend", ("OWL_BLEND",), ("owl-blend",),
         (("zstd", "zstd.h"), ("zlib", "zlib.h"))),
    Part("model", ("OWL_VKL", "OWL_GL", "OWL_MODEL"), ("owl-model",),
         parts=("core", "vkg")),
    Part("bake", ("OWL_BAKE", "OWL_ASSETS"),
         ("owl-bake",), (("reflect-cpp", "rfl.hpp"),),
         parts=("exr", "texture", "blend", "model"), android=False,
         programs=("owl-assets", "owl-textures")),
    Part("sdl", ("OWL_SDL",), ("owl-sdl",), parts=("core",), android=False),
    Part("qt", ("OWL_QT",), ("owl-qt-core", "owl-qt-image", "owl-qt-log",
          "owl-qt-async"), parts=("core",), qt=True),
    Part("ui", ("OWL_QT", "OWL_QT_UI"), ("owl-qt-style", "owl-qt-controls"),
         parts=("core", "qt"), qt=True),
    Part("agent", ("OWL_QT", "OWL_QT_AGENT"), ("owl-qt-agent",),
         parts=("core", "qt"), qt=True),
)
SWITCHES = tuple(dict.fromkeys(option for part in PARTS for option in part.options))


@dataclass(frozen=True)
class Libs:
    """One triplet of a vcpkg_installed folder, and the vcpkg to read it with."""

    installed: Path
    triplet: str
    toolchain: Path


@dataclass(frozen=True)
class Machine:
    """What this machine has for the target."""

    android: bool
    libs: Libs | None
    qt: Path | None
    """Qt's prefix for the target."""
    qt_host: Path | None
    ndk: Path | None

    def include_dirs(self) -> list[Path]:
        """Where a library's header may be."""
        dirs: list[Path] = []
        if self.libs is not None:
            dirs.append(self.libs.installed / self.libs.triplet / "include")
        if self.android:
            if self.ndk is not None:
                dirs += self.ndk.glob("toolchains/llvm/prebuilt/*/sysroot/usr/include")
            return dirs
        prefix = TERMUX_PREFIX if IN_TERMUX else Path("/usr")
        dirs.append(prefix / "include")
        dirs.append(prefix / "include" / f"{platform.machine()}-linux-gnu")
        dirs += [Path(p) / "include"
                 for p in os.environ.get("CMAKE_PREFIX_PATH", "").split(os.pathsep) if p]
        return dirs


def numbers(text: str) -> tuple[int, ...]:
    """A version's numbers, to compare it."""
    return tuple(int(n) for n in re.findall(r"\d+", text))


def newest(paths: Iterable[Path]) -> Path | None:
    """The path with the highest version in its text."""
    return max(paths, key=lambda path: numbers(str(path)), default=None)


def homes() -> list[Path]:
    """This home, and on the phone Termux's."""
    return list(dict.fromkeys([Path.home(), *([TERMUX_HOME] if ON_PHONE else [])]))


def find_ndk() -> Path | None:
    """The NDK the environment names, else the newest of the SDK."""
    for name in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT"):
        if (value := os.environ.get(name)) and Path(value).is_dir():
            return Path(value)
    sdks = [Path(value) for name in ("ANDROID_HOME", "ANDROID_SDK_ROOT")
            if (value := os.environ.get(name))]
    sdks += [home / "android-sdk" for home in homes()]
    return newest(ndk for sdk in sdks for ndk in sdk.glob("ndk/*")
                  if (ndk / "build" / "cmake" / "android.toolchain.cmake").is_file())


def find_qt(android: bool) -> Path | None:
    """Qt for the target: $QT_ROOT_DIR, ~/Qt, /opt/Qt, or the system's."""
    kit = "android_arm64_v8a" if android else "gcc_64"
    found = [prefix for root in [*(home / "Qt" for home in homes()), Path("/opt/Qt")]
             for prefix in root.glob(f"*/{kit}")]
    if (value := os.environ.get("QT_ROOT_DIR")) and ("android" in value) == android:
        found = [Path(value)]
    if IN_TERMUX and not android:
        found = [TERMUX_PREFIX]
    elif not android and not found:
        found = [Path("/usr")]
    return newest(prefix for prefix in found if (qt_version(prefix) or ()) >= MIN_QT)


def qt_version(prefix: Path) -> tuple[int, ...] | None:
    """The version of the Qt in prefix, from its CMake package."""
    for folder in ("lib", "lib64", f"lib/{platform.machine()}-linux-gnu"):
        for name in ("Qt6ConfigVersionImpl.cmake", "Qt6ConfigVersion.cmake"):
            package = prefix / folder / "cmake" / "Qt6" / name
            if package.is_file() and (match := re.search(
                    r'PACKAGE_VERSION "([0-9.]+)"', package.read_text(encoding="utf-8"))):
                return numbers(match.group(1))
    return None


def find_vcpkg() -> Path | None:
    """vcpkg's CMake toolchain."""
    roots = [Path(value)] if (value := os.environ.get("VCPKG_ROOT")) else []
    roots += [home / sub for home in homes() for sub in (".local/share/vcpkg", "vcpkg")]
    for root in roots:
        toolchain = root / "scripts" / "buildsystems" / "vcpkg.cmake"
        if toolchain.is_file():
            return toolchain
    return None


def find_libs(android: bool, given: Path | None) -> Libs | None:
    """The vcpkg_installed folder with the target's libraries."""
    toolchain = find_vcpkg()
    if toolchain is None:
        return None
    if android:
        triplets = ["arm64-android36"]
    elif IN_TERMUX:
        triplets = ["arm64-termux-app", "arm64-termux"]
    else:
        machine = {"x86_64": "x64", "aarch64": "arm64"}.get(platform.machine(), "")
        triplets = [f"{machine}-linux"]
    folders = [given] if given else sorted(
        PROJECTS.glob("OwlView/build/*/vcpkg_installed"),
        key=lambda folder: folder.stat().st_mtime, reverse=True)
    found = [Libs(folder, triplet, toolchain) for folder in folders for triplet in triplets
             if (folder / triplet / "include").is_dir()]
    # The first with everything image needs: a build that stopped halfway
    # leaves a folder with half the ports, and another triplet may be a
    # build's tools only.
    marks = [header for part in PARTS for _, header in part.headers]
    return max(found, key=lambda libs: sum(
        (libs.installed / libs.triplet / "include" / mark).is_file() for mark in marks),
        default=None)


def missing(part: Part, machine: Machine, absent: dict[str, list[str]]) -> list[str]:
    """What keeps this part from being built here."""
    if machine.android and not part.android:
        return ["not for Android (its apps draw with OpenGL ES: vkg)"]
    lacks = [f"part {name}" for name in part.parts if absent.get(name)]
    dirs = machine.include_dirs()
    lacks += [library for library, header in part.headers
              if not any((folder / header).is_file() for folder in dirs)]
    if part.std_print and not has_print():
        lacks.append("a C++ library with <print> (libstdc++ 14 or newer, or libc++)")
    if part.qt and machine.qt is None:
        lacks.append(f"Qt {'.'.join(map(str, MIN_QT))} or newer")
    return lacks


def git(folder: Path, *args: str) -> subprocess.CompletedProcess[str]:
    """git in folder, its output kept."""
    return subprocess.run(["git", "-C", str(folder), *args], check=False,
                          capture_output=True, text=True)


def vkl_source() -> tuple[Path | None, str]:
    """The local vkl to use, or None for the pinned commit; and why."""
    text = (ROOT / "src" / "external" / "vkl" / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"OWL_VKL_COMMIT ([0-9a-f]{40})", text)
    pinned = match.group(1) if match else ""
    local = PROJECTS / "Upper-Level-Vulkan"
    if not (local / "CMakeLists.txt").is_file():
        return None, f"commit {pinned[:7]}, from GitHub"
    if git(local, "merge-base", "--is-ancestor", pinned, "HEAD").returncode != 0:
        return None, f"commit {pinned[:7]}, from GitHub ({local} doesn't have it: git pull there)"
    head = git(local, "rev-parse", "--short", "HEAD").stdout.strip()
    dirty = " with uncommitted changes" if git(local, "status", "--porcelain").stdout else ""
    return local, f"{local} ({head}{dirty})"


def vkl_deps(vkl: Path | None) -> list[str]:
    """The checkouts in the local vkl's deps/; empty is FetchContent's download."""
    flags: list[str] = []
    for name, repository in VKL_DEPS.items():
        folder = vkl / "deps" / repository if vkl is not None else None
        there = folder is not None and folder.is_dir()
        flags.append(f"-DFETCHCONTENT_SOURCE_DIR_{name}={folder if there else ''}")
    return flags


def compiler() -> list[str]:
    """The newest clang: the phone's ~/llvm-*, or a versioned one on PATH."""
    if IN_TERMUX and (llvm := newest(TERMUX_HOME.glob("llvm-*/bin/clang++"))) is not None:
        cxx = str(llvm)
    else:
        names = [os.environ.get("CXX", ""), *(f"clang++-{n}" for n in range(30, 17, -1)),
                 "clang++"]
        cxx = next((path for name in names if name and (path := shutil.which(name))), "")
    if not cxx:
        return []
    cc = re.sub(r"clang\+\+", "clang", re.sub(r"(?<!clan)g\+\+", "gcc", cxx))
    return [f"-DCMAKE_CXX_COMPILER={cxx}", f"-DCMAKE_C_COMPILER={cc}"]


def has_print() -> bool:
    """Whether the compiler finds <print>; true when there is none to ask."""
    cxx = next((flag.partition("=")[2] for flag in compiler()), "")
    if not cxx:
        return True
    return subprocess.run([cxx, "-std=c++23", "-E", "-x", "c++", "-"], check=False,
                          input="#include <print>\n", stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL, text=True).returncode == 0


def toolchain_flags(machine: Machine) -> list[str]:
    """The compiler, the target and where the libraries are."""
    flags: list[str] = []
    target = ""
    if machine.android:
        assert machine.ndk is not None
        qt_toolchain = (machine.qt / "lib/cmake/Qt6/qt.toolchain.cmake"
                        if machine.qt is not None else None)
        target = str(qt_toolchain or machine.ndk / "build/cmake/android.toolchain.cmake")
        flags += ["-DANDROID_ABI=arm64-v8a", f"-DANDROID_PLATFORM=android-{ANDROID_API}",
                  "-DANDROID_STL=c++_shared", f"-DANDROID_NDK_ROOT={machine.ndk}",
                  f"-DANDROID_SDK_ROOT={machine.ndk.parent.parent}"]
        if machine.qt is not None and machine.qt_host is not None:
            flags += [f"-DQT_HOST_PATH={machine.qt_host}",
                      f"-DQT_HOST_PATH_CMAKE_DIR={machine.qt_host}/lib/cmake"]
    else:
        flags += compiler()
        if IN_TERMUX:  # As Termux's own packages: CMake would say Android.
            flags += ["-DCMAKE_SYSTEM_NAME=Linux", "-DCMAKE_SYSTEM_PROCESSOR=aarch64"]
            # Its clang targets API 24, whose headers hide what the phone's libc
            # has (pthread_getname_np): the phone's API, as the vcpkg triplet's
            # (the user, 2026-12-22: "configura para o Android 36, que é o que
            # eu tenho aqui").
            target_flag = f"--target=aarch64-unknown-linux-android{ANDROID_API}"
            flags += [f"-DCMAKE_{language}_FLAGS={target_flag}" for language in ("C", "CXX")]
        if machine.qt is not None and machine.qt != Path("/usr"):
            flags.append(f"-DCMAKE_PREFIX_PATH={machine.qt}")
    if machine.libs is not None:
        flags += [f"-DCMAKE_TOOLCHAIN_FILE={machine.libs.toolchain}",
                  "-DVCPKG_MANIFEST_MODE=OFF",
                  f"-DVCPKG_INSTALLED_DIR={machine.libs.installed}",
                  f"-DVCPKG_TARGET_TRIPLET={machine.libs.triplet}"]
        if target:
            flags.append(f"-DVCPKG_CHAINLOAD_TOOLCHAIN_FILE={target}")
    elif target:
        flags.append(f"-DCMAKE_TOOLCHAIN_FILE={target}")
    if shutil.which("ccache"):
        flags += ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"]
    return flags


def folder_key(machine: Machine) -> str:
    """What a build folder can't change in place: its compiler and toolchain.

    CMake reads a toolchain file only at the first configure, and an updated
    compiler keeps its path, so ninja would go on with the old one's PCH.
    """
    flags = toolchain_flags(machine)
    cxx = next((flag.partition("=")[2] for flag in flags
                if flag.startswith("-DCMAKE_CXX_COMPILER=")), "")
    if machine.ndk is not None:
        cxx = next((str(path) for path in
                    machine.ndk.glob("toolchains/llvm/prebuilt/*/bin/clang++")), "")
    version = ""
    if cxx:  # -v also names the GCC whose C++ library clang uses.
        version = subprocess.run([cxx, "-v"], check=False, capture_output=True,
                                 text=True).stderr
    return "\n".join([*flags, version])


def run(argv: Sequence[str], dry_run: bool) -> None:
    """Runs one command, shown first; a failure ends the script."""
    print(f"$ {shlex.join(argv)}", flush=True)
    if dry_run:
        return
    if shutil.which(argv[0]) is None:
        sys.exit(f"build.py: {argv[0]} is not installed")
    code = subprocess.run(argv, cwd=ROOT, check=False).returncode
    if code != 0:
        sys.exit(f"build.py: {argv[0]} failed ({code}), see above")


def configure_flags(folder: Path, build_type: str, chosen: Sequence[Part],
                    machine: Machine, vkl: Path | None) -> list[str]:
    """The whole configure: every switch each time, so none stays from before."""
    on = {option for part in chosen for option in part.options}
    return ["cmake", "-S", str(ROOT), "-B", str(folder), "-G", "Ninja",
            f"-DCMAKE_BUILD_TYPE={build_type}",
            f"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY={folder / 'lib'}",
            *(f"-D{switch}={'ON' if switch in on else 'OFF'}" for switch in SWITCHES),
            f"-DFETCHCONTENT_SOURCE_DIR_VKL={vkl or ''}",
            *vkl_deps(vkl),
            *toolchain_flags(machine)]


def collect(folder: Path, chosen: Sequence[Part], started: float) -> int:
    """Copies each library to libs/<build>/; 1 when one is not there.

    That folder is this build's alone: a library it no longer makes goes, so
    an old one never passes for new.
    """
    libs = ROOT / "libs" / folder.name
    libs.mkdir(parents=True, exist_ok=True)
    names = [f"lib{target}.a" for part in chosen for target in part.targets]
    for old in libs.glob("*.a"):
        if old.name not in names:
            old.unlink()
    absent = 0
    print(f"\n{libs}")
    for name in names:
        built = folder / "lib" / name
        if built.is_file():
            shutil.copy2(built, libs / name)
            print(f"  {name:22} {built.stat().st_size / 1000:8.0f} KB")
        else:
            print(f"  {name:22} missing", file=sys.stderr)
            absent = 1
    print(f"in {time.monotonic() - started:.0f} s")
    return absent


def main(argv: Sequence[str] | None = None) -> int:
    """Finds what can be built, configures and builds it."""
    parser = argparse.ArgumentParser(
        description="Compiles owl-stl and vkl into .a files (libs/<target>-<type>/).",
        epilog="Parts: " + ", ".join(part.name for part in PARTS))
    parser.add_argument("--android", action="store_true", help="arm64 Android, with the NDK")
    parser.add_argument("--type", choices=sorted(TYPES), default="release")
    parser.add_argument("--only", metavar="PARTS", help="comma-separated parts")
    parser.add_argument("--libs", type=Path, metavar="DIR",
                        help="a vcpkg_installed folder with the libraries")
    parser.add_argument("-j", "--jobs", type=int,
                        default=3 if ON_PHONE else os.cpu_count() or 2)
    parser.add_argument("--clean", action="store_true", help="delete this build's folder first")
    parser.add_argument("--list", action="store_true", help="say what would be built; do nothing")
    parser.add_argument("--dry-run", action="store_true", help="only print the commands")
    args = parser.parse_args(argv)
    android = bool(args.android)
    known = {part.name: part for part in PARTS}
    asked: list[str] = [n for n in str(args.only or "").split(",") if n]
    if unknown := [name for name in asked if name not in known]:
        parser.error(f"no part {', '.join(unknown)}; there are {', '.join(known)}")
    given = Path(args.libs).expanduser().resolve() if args.libs else None
    if given is not None and not given.is_dir():
        parser.error(f"--libs: no folder {given}")

    qt_host = Path(value) if (value := os.environ.get("QT_HOST_PATH")) else find_qt(False)
    machine = Machine(android, find_libs(android, given), find_qt(android), qt_host,
                      find_ndk() if android else None)
    if android and machine.ndk is None:
        print("build.py: no NDK: set ANDROID_NDK_HOME", file=sys.stderr)
        return 1

    absent: dict[str, list[str]] = {}
    for part in PARTS:
        if lacks := missing(part, machine, absent):
            absent[part.name] = lacks
    wanted = set(asked or known)
    for name in list(wanted):  # A part brings the ones it is built on.
        if name not in absent:
            wanted.update(known[name].parts)
    chosen = [part for part in PARTS if part.name in wanted and part.name not in absent]
    libs = machine.libs
    print(f"target     {'Android arm64' if android else platform.machine()}, {args.type}")
    print(f"libraries  {libs.installed / libs.triplet if libs else 'the system'}")
    vkl, about = vkl_source()
    print(f"vkl        {about}")
    for part in PARTS:
        if part.name in wanted:
            print(f"{'skip ' if part.name in absent else 'build'}      {part.name}"
                  + (f": needs {', '.join(absent[part.name])}"
                     if part.name in absent and (part.android or not android)
                     else f": {absent[part.name][0]}" if part.name in absent else ""))
    if args.list:
        return 0
    if refused := [name for name in asked if name in absent]:
        print(f"build.py: can't build {', '.join(refused)} here (above)", file=sys.stderr)
        return 1
    if not chosen:
        print("build.py: nothing to build here", file=sys.stderr)
        return 1

    started = time.monotonic()
    dry_run = bool(args.dry_run)
    folder = BUILD / f"{'android' if android else 'termux' if IN_TERMUX else 'linux'}-{args.type}"
    stamp = folder / "build-py-key.txt"
    key = folder_key(machine)
    stale = not stamp.is_file() or stamp.read_text(encoding="utf-8") != key
    if folder.is_dir() and (args.clean or stale):
        why = "--clean" if args.clean else "the compiler or the libraries changed"
        print(f"$ rm -r {folder}   ({why})")
        if not dry_run:
            shutil.rmtree(folder)
    if not dry_run:
        folder.mkdir(parents=True, exist_ok=True)
        stamp.write_text(key, encoding="utf-8")
    print(flush=True)
    run(configure_flags(folder, TYPES[str(args.type)], chosen, machine, vkl), dry_run)
    run(["cmake", "--build", str(folder), "-j", str(args.jobs), "--target",
         *(target for part in chosen for target in (*part.targets, *part.programs))], dry_run)
    return 0 if dry_run else collect(folder, chosen, started)


if __name__ == "__main__":
    sys.exit(main())
