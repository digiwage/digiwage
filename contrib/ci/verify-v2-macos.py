#!/usr/bin/env python3
"""Validate the native macOS package and its relocated runtime dependencies."""

import argparse
import configparser
import os
from pathlib import Path
import plistlib
import re
import subprocess
from tempfile import TemporaryDirectory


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


def verify_signature(path, *options):
    signing("--verify", "--strict", *options, str(path))
    details = subprocess.run(("codesign", "--display", "--verbose=2", str(path)),
                             capture_output=True, text=True, check=True)
    if "Signature=adhoc" not in details.stderr.splitlines():
        raise ValueError(f"Expected an ad-hoc signature: {path}")


def check_binary(binary, app, architecture, sign, executable_search_dirs=()):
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
    search_dirs.extend(executable_search_dirs)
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


def run_cli(binary, env, expected_exit, *args):
    command = subprocess.run((str(binary), *args), env=env, stdin=subprocess.DEVNULL,
                             capture_output=True, text=True, timeout=60)
    if command.returncode != expected_exit:
        raise ValueError(f"{binary.name} {args}: expected exit {expected_exit}, "
                         f"got {command.returncode}: {command.stdout!r} {command.stderr!r}")
    return command


def check_version(command, banner, version):
    first_line, _, _ = command.stdout.partition("\n")
    if not re.fullmatch(rf"{re.escape(banner)} version {re.escape(version)} \(.+\)(?: \(64-bit\))?",
                        first_line):
        raise ValueError(f"Unexpected version output: {command.stdout!r} {command.stderr!r}")
    print(f"{first_line} (exit {command.returncode})")


def verify_transaction_utility(binary, env, version):
    # Legacy help prints the version and usage, then exits with EXIT_FAILURE.
    help_result = run_cli(binary, env, 1, "-help")
    check_version(help_result, "DIGIWAGE Core digiwage-tx utility", version)
    if "digiwage-tx [options] -create [commands]" not in help_result.stdout or help_result.stderr:
        raise ValueError(f"Unexpected digiwage-tx help: {help_result.stdout!r} {help_result.stderr!r}")

    # One unsigned input, one OP_TRUE output of 1.25 WAGE, lock time 42.
    prevout = "0123456789abcdef" * 4
    expected = ("0100000001" + "efcdab8967452301" * 4 +
                "0700000000ffffffff01405973070000000001512a000000")
    created = run_cli(binary, env, 0, "-regtest", "-create", "nversion=1",
                      f"in={prevout}:7", "outscript=1.25:1", "locktime=42")
    if created.stdout != expected + "\n" or created.stderr:
        raise ValueError(f"Unexpected transaction fixture: {created.stdout!r} {created.stderr!r}")
    print(f"digiwage-tx offline fixture (exit 0): {expected}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("architecture", choices=("x86_64", "arm64"))
    parser.add_argument("version")
    parser.add_argument("--commit", required=True)
    parser.add_argument("--sign", action="store_true")
    args = parser.parse_args()
    root = args.root.resolve()
    expected_build = {
        "commit": args.commit,
        "architecture": args.architecture,
        "version": args.version,
        "minimum_macos": "13.0",
        "signing": "ad-hoc",
        "notarized": "false",
    }
    build_lines = (root / "MACOS_BUILD.txt").read_text().splitlines()
    if (not re.fullmatch(r"[0-9a-f]{40}", args.commit) or
            (root / "SOURCE_COMMIT.txt").read_text() != args.commit + "\n" or
            sorted(build_lines) != sorted(f"{key}={value}" for key, value in expected_build.items())):
        raise ValueError("Unexpected package build provenance")
    print(f"Package source: {args.commit}; version: {args.version}")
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

    resources = app / "Contents/Resources"
    qt_conf = configparser.ConfigParser()
    with (resources / "qt.conf").open() as file:
        qt_conf.read_file(file)
    if (qt_conf["Paths"].get("Plugins") != "PlugIns" or
            qt_conf["Paths"].get("Translations") != "Resources/translations" or
            not any((resources / "translations").glob("qt_*.qm"))):
        raise ValueError("Unexpected bundled Qt plugin or translation configuration")

    root_rpath = "@executable_path/../Frameworks"
    if args.sign and root_rpath not in load_paths(main_binary):
        subprocess.run(("install_name_tool", "-add_rpath", root_rpath, str(main_binary)), check=True)
    check_binary(main_binary, app, args.architecture, args.sign)
    if root_rpath not in load_paths(main_binary):
        raise ValueError("Missing app framework runtime search path")
    executable_search_dirs = [
        main_binary.parent / path.partition("/")[2] for path in load_paths(main_binary)
    ]
    found = []
    for path in sorted(app.rglob("*")):
        if path.is_symlink():
            if not inside(path, app):
                raise ValueError(f"Symlink escapes app: {path}")
            continue
        if path.is_file() and "Mach-O" in output("file", "-b", str(path)):
            if path != main_binary:
                check_binary(path, app, args.architecture, args.sign, executable_search_dirs)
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
    verify_signature(app, "--deep")
    with TemporaryDirectory(prefix="digiwage-verify-") as home:
        # Exclude inherited Qt/dyld overrides when testing package relocation.
        env = {key: val for key, val in os.environ.items()
               if not key.startswith(("QT_", "DYLD_"))}
        env.update(HOME=home, CFFIXED_USER_HOME=home, LC_ALL="C")
        for name, banner in (("digiwaged", "DIGIWAGE Core Daemon"),
                             ("digiwage-cli", "DIGIWAGE Core RPC client"),
                             ("digiwage-tx", None)):
            binary = root / "bin" / name
            check_binary(binary, None, args.architecture, False)
            verify_signature(binary)
            if banner:
                check_version(run_cli(binary, env, 1, "-version"), banner, args.version)
            else:
                verify_transaction_utility(binary, env, args.version)
        qt = run_cli(main_binary, {**env, "QT_QPA_PLATFORM": "cocoa"}, 1, "-lang=en", "-version")
        check_version(qt, "DIGIWAGE Core", args.version)


if __name__ == "__main__":
    main()
