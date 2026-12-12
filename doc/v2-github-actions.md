# DigiWage Core V2 builds and releases

The V2 build workflow runs on pushes to `master`, pull requests targeting
`master`, and manual dispatches on `master`. The checked-out source declares
version 2.0.1 in `configure.ac`. Pull request artifacts represent the GitHub
merge revision under test. The release workflow accepts only builds from
`master` in `digiwage/digiwage`.

| Target | Toolchain | Download and verification |
| --- | --- | --- |
| Linux x86_64 | Ubuntu 22.04 x86_64, GCC 10 | `.tar.gz`, ELF architecture and runtime dependency checks, unit, Qt, utility and default functional tests, XCB wallet smoke test |
| Linux ARM64 | Ubuntu 22.04 ARM64, GCC 10 | Native `.tar.gz` with the same Linux checks |
| Windows x86_64 | Ubuntu 22.04, MinGW-w64 POSIX; Windows Server 2022 for execution | `.zip` with portable PE32+ binaries and an unsigned NSIS installer, native Core, Qt and utility tests, installer and regtest wallet RPC smoke test |
| macOS Intel | Historical Darwin cross-toolchain | Unavailable on this matrix. Gitian expects Apple's macOS 10.11 SDK from Xcode 7.3.1 and the legacy cctools/Clang 3.7.1 chain. A verified SDK and a tested hosted toolchain are required to enable this target. |
| macOS Apple Silicon | V2 has no Darwin ARM64 depends target | Unsupported. The pinned Qt and Darwin recipes predate Apple Silicon, and the V2 OpenSSL recipe has only an x86_64 Darwin target. |

Windows uses the native test executable, Qt test executable, and Python
utility tests. Both Linux architectures run the harness's default
functional suite. The V2 harness skips Windows unless invoked with
`--force`.

## Packages

Download the platform artifact named `digiwage-v2-<target>` from the successful
workflow run. It contains a versioned archive and `SHA256SUMS.txt`. Verify the
archive from the directory containing both files with `sha256sum -c
SHA256SUMS.txt` on Linux. On Windows, compare the hash printed by
`Get-FileHash -Algorithm SHA256 <archive>` with the manifest.

The archive includes `digiwage-qt`, `digiwaged`, `digiwage-cli` and
`digiwage-tx`, with `.exe` suffixes on Windows. `SOURCE_COMMIT.txt` records
the full Git commit. `BUILD_INFO.txt` links to the GitHub Actions run.
The root `COPYING`, `licenses/`, and `DEPENDENCY_SHA256SUMS.txt` contain
licensing notices and identify the dependency source archives. The Windows
installer comes from the V2 `make deploy` target. On Linux use an Ubuntu
22.04 or compatible userspace with the X11/XCB, font and D-Bus runtime
libraries. See `BINARY_FORMAT.txt` for the linked libraries.

The V2 recipes use static Qt 5.9.7, OpenSSL 1.0.1k and Berkeley DB 4.8.30.NC.
Berkeley DB 4.8 is required for wallet compatibility. Boost, OpenSSL and zlib
sources use the upstream archive locations with their original recipe hashes.
The V2 Gitian descriptors document the historical Bionic builds, GCC 8
Linux cross-compilers, MinGW build and Mac SDK. The workflow uses Ubuntu 22.04
GCC 10 for the older recipes and runs Linux ARM64 natively.

## Draft and publish a V2 release

1. Use a successful push or manual V2 build from the current `master` commit.
   Confirm that all three verified wallet artifacts are available.
2. On the Actions tab choose **Draft DigiWage Core V2 release**, select
   `master`, enter the build run ID, and select the authorization checkbox.
   The workflow verifies the run, repository, commit, artifact digests and
   package checksums before creating a new prerelease draft.
3. Review the draft under Releases. Review the legacy dependency exposure
   and the static Qt distribution terms, including any corresponding source
   or relinking material required for the distribution. Add the approved
   material to the draft before using **Publish release**. The workflow
   supplies notices and source identification.
4. Keep the generated tag `digiwage-v2.0.1-<short-commit>`, the pinned source
   commit and the prerelease setting. Publish the draft when approved.
   An interrupted draft upload can be repaired by a maintainer in the draft
   using the verified artifacts and checksum manifest from the same run.

GitHub creates the tag when the draft is published. The workflow checks for
existing tags and releases and never edits an existing release. GitHub Actions
artifacts are retained for 30 days.

- [OpenSSL 1.0.1 security advisories](https://www.openssl-library.org/news/vulnerabilities-1.0.1/index.html)
- [Qt open-source licensing obligations](https://www.qt.io/development/open-source-lgpl-obligations)

## Candidate builds and corresponding source

Artifacts whose names start with `digiwage-v2-candidate-` are for CI diagnosis.
They remain available when tests fail, and the release workflow accepts only
the verified platform artifact names from a successful run. Windows runtime
checks and native tests consume the same build candidate independently.

The workflow restores exact dependency caches keyed by platform, installed
toolchain and tracked dependency recipes. Only the master branch saves a
cache. The depends build checks the stored package and source hashes.

The corresponding-source archive contains the exact Core revision, build
recipes and patches, original dependency archives and notices. Its checksum
is included with the three binary package checksums in a release draft.
The source archive can rebuild with the recipes under `core/depends/`.
Publication remains subject to review of the complete licensing terms and
the legacy dependencies.

## V2 test recovery

The Linux jobs in run 48952725151 failed in the same areas.

| Evidence | Cause and recovery |
| --- | --- |
| Base58 and key fixtures | Legacy address and WIF prefixes. Re-encode the original payloads with the V2 prefixes and preserve the existing signature vectors. |
| Checkpoint, budget and subsidy assertions | Legacy heights and amounts. Exercise V2 checkpoints and subsidy boundaries. Test the budget at explicit heights to avoid adding one to the disabled activation sentinel. |
| Signature-hash vectors | The import in `64de87ef0d` changed two numeric hash types while retaining their original digests. Restore the original inputs. |
| DoS, multisig and P2SH crashes, plus RPC, script and transaction fixture errors | Each affected fixture opens a mock wallet environment and registers validation callbacks. The second fixture can encounter callbacks retaining the previous wallet. Clear the fixture-owned callbacks before destroying the wallet, propagate unexpected shutdowns as test failures, and clean up partial setup. The next hosted run verifies the diagnosis. |
| Functional cache | The shared PoS cache called the removed `mintzerocoin` RPC. Generate the PoS cache with ordinary wallet outputs. Exercise conflicting wallet spends across a PoS reorg and verify that the current node rejects Zerocoin submissions. |
| Qt payment tests | Both Linux jobs passed after renewal of the expired certificates in `b0dacecdbe`. |

### Production finding requiring separate review

`RegisterValidationInterface` and `UnregisterValidationInterface` in
`src/validationinterface.cpp` use differently typed Boost.Bind expressions.
Individual disconnect compares callable types, so a listener can remain
registered after the unregister call. This warrants separate ownership and
lifetime review, including the ZMQ shutdown path. The test fixture owns all
its callbacks and clears them through the existing bulk API. Production code
changes require separate approval.
