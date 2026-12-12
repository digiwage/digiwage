#!/usr/bin/env python3
"""Validate the native macOS package and its relocated runtime dependencies."""

import argparse
import os
from pathlib import Path
import plistlib
import re
import subprocess


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def signing(*args):
    subprocess.run(("codesign", *args), check=True)


def load_paths(binary):
    commands = output("otool", "-l", str(binary))
    return re.findall(r"\bcmd LC_RPATH\s+cmdsize \d+\s+path (.+?) \(offset", commands)


def inside(path, root):
    try:
        path.resolve().relative_to(root)
        return True
    except ValueError:
        return False


def check_binary(binary, app, architecture, sign):
    if output("lipo", "-archs", str(binary)) != architecture:
        raise ValueError(f"Unexpected architecture for {binary}")
    commands = output("otool", "-l", str(binary))
    minimums = re.findall(r"(?:\bminos|\bcmd LC_VERSION_MIN_MACOSX\s+cmdsize \d+\s+version) ([0-9.]+)", commands)
    if not minimums or any(tuple(map(int, value.split("."))) > (13, 0, 0) for value in minimums):
        raise ValueError(f"Unsupported minimum macOS for {binary}: {minimums}")
    if app:
        for path in load_paths(binary):
            if sign and not path.startswith(("@executable_path/", "@loader_path/")):
                subprocess.run(("install_name_tool", "-delete_rpath", path, str(binary)), check=True)
    paths = load_paths(binary)
    if not app and paths:
        raise ValueError(f"Unexpected CLI runtime search path for {binary}: {paths}")
    dependencies = [
        line.strip().split(" (compatibility version", 1)[0]
        for line in output("otool", "-L", str(binary)).splitlines()[1:]
    ]
    # otool -L includes LC_ID_DYLIB as its first entry for dylibs. That
    # identifier is not a load dependency; distinguish it using LC_ID_DYLIB,
    # never by ignoring arbitrary bare names in the dependency list.
    ids = re.findall(r"\bcmd LC_ID_DYLIB\s+cmdsize \d+\s+name (.+?) \(offset", commands)
    if ids:
        if len(ids) != 1 or not dependencies or dependencies[0] != ids[0]:
            raise ValueError(f"Inconsistent dylib install identifier: {binary}")
        install_id = dependencies.pop(0)
        # Qt plugins are loaded by filename. A bare identifier matching the
        # bundled plugin itself is not an external library dependency.
        if not (app and inside(binary, app / "Contents/PlugIns") and install_id == binary.name):
            if not app or not install_id.startswith(("@rpath/", "@loader_path/", "@executable_path/")):
                raise ValueError(f"Unexpected dylib install identifier: {binary}: {install_id}")
            # Preserve the existing relocatability check for other IDs.
            dependencies.insert(0, install_id)
    executable_dir = app / "Contents/MacOS" if app else binary.parent
    folders = {"@executable_path": executable_dir, "@loader_path": binary.parent}

    def expand(path):
        token, _, relative = path.partition("/")
        if token not in folders:
            raise ValueError(f"Unexpected load path for {binary}: {path}")
        return folders[token] / relative

    search_dirs = []
    for path in paths:
        folder = expand(path)
        if not inside(folder, app):
            raise ValueError(f"Runtime search path escapes the app: {path}")
        search_dirs.append(folder)
    if app:
        search_dirs.append(app / "Contents/Frameworks")
    for dependency in dependencies:
        if dependency.startswith(("/usr/lib/", "/System/Library/")):
            continue
        if not app:
            raise ValueError(f"Unexpected CLI dependency for {binary}: {dependency}")
        if dependency.startswith("@rpath/"):
            entries = [folder / dependency[len("@rpath/"):] for folder in search_dirs]
        else:
            entries = [expand(dependency)]
        if not any(inside(entry, app) and entry.is_file() for entry in entries):
            raise ValueError(f"Bundled dependency cannot be resolved: {binary}: {dependency}")
    print(f"{binary}: {architecture}")
    for dependency in dependencies:
        print(f"  {dependency}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("architecture", choices=("x86_64", "arm64"))
    parser.add_argument("version")
    parser.add_argument("--sign", action="store_true")
    args = parser.parse_args()
    root = args.root.resolve()
    app = root / "DigiWage-Qt.app"
    main_binary = app / "Contents/MacOS/DIGIWAGE-Qt"
    with (app / "Contents/Info.plist").open("rb") as file:
        metadata = plistlib.load(file)
    if (metadata["CFBundleExecutable"] != main_binary.name or
            metadata["CFBundleShortVersionString"] != args.version or
            metadata["CFBundleVersion"] != args.version or
            metadata["CFBundleIdentifier"] != "io.digiwage.DIGIWAGE-Qt" or
            metadata["LSMinimumSystemVersion"] != "13.0" or
            metadata["LSArchitecturePriority"] != [args.architecture]):
        raise ValueError("Unexpected app metadata")
    if not (app / "Contents/PlugIns/platforms/libqcocoa.dylib").is_file():
        raise ValueError("Missing native Cocoa platform plugin")

    root_rpath = "@executable_path/../Frameworks"
    if args.sign and root_rpath not in load_paths(main_binary):
        subprocess.run(("install_name_tool", "-add_rpath", root_rpath, str(main_binary)), check=True)
    found = []
    for path in sorted(app.rglob("*")):
        if path.is_symlink():
            if not inside(path, app):
                raise ValueError(f"Symlink escapes app: {path}")
            continue
        if path.is_file() and "Mach-O" in output("file", "-b", str(path)):
            check_binary(path, app, args.architecture, args.sign)
            found.append(path)
    if main_binary not in found:
        raise ValueError("Missing app executable")
    if args.sign:
        for path in found:
            if path != main_binary and not any(part.endswith(".framework") for part in path.parts):
                signing("--force", "--sign", "-", str(path))
        for framework in sorted(app.rglob("*.framework"), key=lambda path: -len(path.parts)):
            signing("--force", "--sign", "-", str(framework))
        signing("--force", "--sign", "-", str(app))
    signing("--verify", "--deep", "--strict", str(app))
    for name in ("digiwaged", "digiwage-cli", "digiwage-tx"):
        binary = root / "bin" / name
        check_binary(binary, None, args.architecture, False)
        signing("--verify", "--strict", str(binary))
        command = subprocess.run((str(binary), "-version"), env={**os.environ, "HOME": str(root)},
                                 capture_output=True, text=True)
        if command.returncode not in (0, 1) or not re.search(
                rf"version\s+v?{re.escape(args.version)}(?:[.\s+-]|$)", command.stdout):
            raise ValueError(f"Unexpected version output: {name}: {command.stdout} {command.stderr}")
        print(command.stdout.splitlines()[0])


if __name__ == "__main__":
    main()
