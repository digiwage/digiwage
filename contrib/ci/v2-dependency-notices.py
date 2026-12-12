#!/usr/bin/env python3
"""Copy dependency notices from the source archives verified by depends."""

import hashlib
from pathlib import Path, PurePosixPath
import shutil
import sys
import tarfile


def collect_notices(sources, package, additional_sources=()):
    checksum_file = package / "DEPENDENCY_SHA256SUMS.txt"
    with checksum_file.open("w", encoding="utf-8") as checksums:
        for archive in sorted(archive for directory in (sources, *additional_sources) for archive in directory.glob("*.tar.*")):
            digest = hashlib.sha256()
            with archive.open("rb") as source:
                for block in iter(lambda: source.read(1024 * 1024), b""):
                    digest.update(block)
            checksums.write(f"{digest.hexdigest()}  {archive.name}\n")

            with tarfile.open(archive) as source:
                for member in source:
                    path = PurePosixPath(member.name)
                    if not member.isfile() or path.is_absolute() or ".." in path.parts:
                        continue
                    # Most projects keep notices at their root. FreeType and
                    # Qt also keep notices in documentation and vendor trees.
                    name = path.name.upper()
                    notice = name.startswith(("LICENSE", "COPYING", "COPYRIGHT"))
                    notice |= name in ("FTL.TXT", "GPLV2.TXT", "LGPLV3.TXT")
                    notice |= archive.name.startswith("zlib-") and name == "README"
                    if not notice or member.size > 1024 * 1024:
                        continue
                    output = package / "licenses" / archive.name / path
                    output.parent.mkdir(parents=True, exist_ok=True)
                    with source.extractfile(member) as license_file, output.open("wb") as target:
                        shutil.copyfileobj(license_file, target)

    for dependency in ("boost_", "db-", "openssl-", "qtbase-", "qtcharts-"):
        if not any((package / "licenses").glob(f"{dependency}*")):
            raise RuntimeError(f"Missing license notices for {dependency}")


if __name__ == "__main__":
    collect_notices(Path(sys.argv[1]), Path(sys.argv[2]), tuple(map(Path, sys.argv[3:])))
