macOS Build Instructions and Notes
====================================
The commands in this guide should be executed in a Terminal application.
The built-in one is located in `/Applications/Utilities/Terminal.app`.

Native V2 build and release
---------------------------

The V2 GitHub Actions build uses native Intel and Apple Silicon macOS 15
runners. It targets macOS 13 or later and uses the SDK supplied by the
selected Apple toolchain. Use a current full Xcode installation for the
source Qt build and packaging. GitHub Actions provisions Python 3.11 separately
from Homebrew and uses existing GNU build tools where possible. Homebrew
is used only for missing build tools.

From the repository root, select the target for your Mac and use the same
entry points as the workflow:

```bash
case "$(uname -m)" in
  x86_64) export TARGET=macos-x86_64 HOST=x86_64-apple-darwin ;;
  arm64) export TARGET=macos-arm64 HOST=aarch64-apple-darwin ;;
  *) exit 1 ;;
esac
export RUNNER_TEMP="$(mktemp -d)"
export GITHUB_OUTPUT="$RUNNER_TEMP/build-output"
export GITHUB_PATH="$RUNNER_TEMP/build-path"
export GITHUB_ENV="$RUNNER_TEMP/build-env"
# Install/select native Python 3.11 on PATH before running this script.
bash contrib/ci/build-v2-macos.sh toolchain
while IFS= read -r tool_path; do export PATH="$tool_path:$PATH"; done < <(test ! -f "$GITHUB_PATH" || cat "$GITHUB_PATH")
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
export MACOSX_DEPLOYMENT_TARGET=13.0
for step in depends configure; do
  bash contrib/ci/build-v2-macos.sh "$step" || exit
done
make -j3
bash contrib/ci/build-v2-macos.sh package
bash contrib/ci/test-v2-macos.sh "$RUNNER_TEMP"/v2-macos-package/digiwage-*
QT_QPA_PLATFORM=cocoa make -k -j2 check
bash contrib/ci/build-v2-macos.sh functional
bash contrib/ci/build-v2-macos.sh source
```

The build verifies source hashes for Qt 5.15.19, Boost 1.85.0, OpenSSL
3.5.10 and GMP 6.3.0. The macOS build links Berkeley DB 4.8.30 to retain the
existing wallet database format. The test harness uses Python 3.11 for its legacy asyncore interface and a
test-only dynamic image of the pinned libcrypto. The transaction signing implementation
and bundled secp256k1 sources are shared with other platforms.

Each native build produces a DMG and tarball named
`digiwage-VERSION-ARCH-apple-darwin`, where `ARCH` is `x86_64` or
`arm64`. Both contain DigiWage-Qt.app, the three command-line tools,
license notices, and source provenance. The Qt frameworks and Cocoa
plugin are inside the application bundle. The artifact gate checks
native architecture, relocated libraries, metadata, signatures, package
integrity, isolated regtest startup and the complete regression suite.

These bundles use ad-hoc signing. Developer ID signing and Apple
notarization require a separate authorized signing process. The draft
release workflow identifies the signing status in its release notes.

Historical macOS build notes
----------------------------

The instructions below describe the older local and Gitian build paths.
They are retained for reference.

Preparation
-----------
Install the macOS command line tools:

`xcode-select --install`

When the popup appears, click `Install`.

Then install [Homebrew](https://brew.sh).

Dependencies
----------------------

    brew install autoconf automake berkeley-db4 libtool boost miniupnpc openssl pkg-config protobuf python3 qt5 zmq libevent qrencode gmp

See [dependencies.md](dependencies.md) for a complete overview.

If you want to build the disk image with `make deploy` (.dmg / optional), you need RSVG:

    brew install librsvg

Berkeley DB
-----------
It is recommended to use Berkeley DB 4.8. If you have to build it yourself,
you can use [the installation script included in contrib/](/contrib/install_db4.sh)
like so:

```shell
./contrib/install_db4.sh .
```

from the root of the repository.

**Note**: You only need Berkeley DB if the wallet is enabled (see [*Disable-wallet mode*](/doc/build-osx.md#disable-wallet-mode)).

Build DIGIWAGE Core
------------------------

1. Clone the DIGIWAGE Core source code:

        git clone https://github.com/digiwage-project/digiwage
        cd digiwage

2.  Make the Homebrew OpenSSL headers visible to the configure script  (do ```brew info openssl``` to find out why this is necessary, or if you use Homebrew with installation folders different from the default).

        export LDFLAGS+=-L/usr/local/opt/openssl/lib
        export CPPFLAGS+=-I/usr/local/opt/openssl/include

3.  Build DIGIWAGE Core:

        ./autogen.sh
        ./configure
        make

4.  It is recommended to build and run the unit tests:

        make check

5.  You can also create a .dmg that contains the .app bundle (optional):

        make deploy

Disable-wallet mode
--------------------
**Note:** This functionality is not yet completely implemented, and compilation using the below option will currently fail.

When the intention is to run only a P2P node without a wallet, DIGIWAGE Core may be compiled in
disable-wallet mode with:

    ./configure --disable-wallet

In this case there is no dependency on Berkeley DB 4.8.

Running
-------

DIGIWAGE Core is now available at `./src/digiwaged`

Before running, you may create an empty configuration file:

    mkdir -p "/Users/${USER}/Library/Application Support/DIGIWAGE"

    touch "/Users/${USER}/Library/Application Support/DIGIWAGE/digiwage.conf"

    chmod 600 "/Users/${USER}/Library/Application Support/DIGIWAGE/digiwage.conf"

The first time you run digiwaged, it will start downloading the blockchain. This process could take many hours, or even days on slower than average systems.

You can monitor the download process by looking at the debug.log file:

    tail -f $HOME/Library/Application\ Support/DIGIWAGE/debug.log

Other commands:
-------

    ./src/digiwaged -daemon # Starts the digiwage daemon.
    ./src/digiwage-cli --help # Outputs a list of command-line options.
    ./src/digiwage-cli help # Outputs a list of RPC commands when the daemon is running.

Notes
-----

* Tested on OS X 10.10 Yosemite through macOS 10.13 High Sierra on 64-bit Intel processors only.

* Building with downloaded Qt binaries is not officially supported. See the notes in [#7714](https://github.com/bitcoin/bitcoin/issues/7714)

Deterministic macOS DMG Notes
-----------------------------

Working macOS DMGs are created in Linux by combining a recent clang,
the Apple binutils (ld, ar, etc) and DMG authoring tools.

Apple uses clang extensively for development and has upstreamed the necessary
functionality so that a vanilla clang can take advantage. It supports the use
of -F, -target, -mmacosx-version-min, and --sysroot, which are all necessary
when building for macOS.

Apple's version of binutils (called cctools) contains lots of functionality
missing in the FSF's binutils. In addition to extra linker options for
frameworks and sysroots, several other tools are needed as well such as
install_name_tool, lipo, and nmedit. These do not build under linux, so they
have been patched to do so. The work here was used as a starting point:
[mingwandroid/toolchain4](https://github.com/mingwandroid/toolchain4).

In order to build a working toolchain, the following source packages are needed
from Apple: cctools, dyld, and ld64.

These tools inject timestamps by default, which produce non-deterministic
binaries. The ZERO_AR_DATE environment variable is used to disable that.

This version of cctools has been patched to use the current version of clang's
headers and its libLTO.so rather than those from llvmgcc, as it was
originally done in toolchain4.

To complicate things further, all builds must target an Apple SDK. These SDKs
are free to download, but not redistributable.
To obtain it, register for a developer account, then download the [Xcode 7.3.1 dmg](https://developer.apple.com/devcenter/download.action?path=/Developer_Tools/Xcode_7.3.1/Xcode_7.3.1.dmg).

This file is several gigabytes in size, but only a single directory inside is
needed:
```
Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX10.11.sdk
```

Unfortunately, the usual linux tools (7zip, hpmount, loopback mount) are incapable of opening this file.
To create a tarball suitable for Gitian input, there are two options:

Using macOS, you can mount the dmg, and then create it with:
```
  $ hdiutil attach Xcode_7.3.1.dmg
  $ tar -C /Volumes/Xcode/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/ -czf MacOSX10.11.sdk.tar.gz MacOSX10.11.sdk
```

Alternatively, you can use 7zip and SleuthKit to extract the files one by one.
The script contrib/macdeploy/extract-osx-sdk.sh automates this. First ensure
the dmg file is in the current directory, and then run the script. You may wish
to delete the intermediate 5.hfs file and MacOSX10.11.sdk (the directory) when
you've confirmed the extraction succeeded.

```bash
apt-get install p7zip-full sleuthkit
contrib/macdeploy/extract-osx-sdk.sh
rm -rf 5.hfs MacOSX10.11.sdk
```

The Gitian descriptors build 2 sets of files: Linux tools, then Apple binaries
which are created using these tools. The build process has been designed to
avoid including the SDK's files in Gitian's outputs. All interim tarballs are
fully deterministic and may be freely redistributed.

genisoimage is used to create the initial DMG. It is not deterministic as-is,
so it has been patched. A system genisoimage will work fine, but it will not
be deterministic because the file-order will change between invocations.
The patch can be seen here:  [theuni/osx-cross-depends](https://raw.githubusercontent.com/theuni/osx-cross-depends/master/patches/cdrtools/genisoimage.diff).
No effort was made to fix this cleanly, so it likely leaks memory badly. But
it's only used for a single invocation, so that's no real concern.

genisoimage cannot compress DMGs, so afterwards, the 'dmg' tool from the
libdmg-hfsplus project is used to compress it. There are several bugs in this
tool and its maintainer has seemingly abandoned the project. It has been forked
and is available (with fixes) here: [theuni/libdmg-hfsplus](https://github.com/theuni/libdmg-hfsplus).

The 'dmg' tool has the ability to create DMGs from scratch as well, but this
functionality is broken. Only the compression feature is currently used.
Ideally, the creation could be fixed and genisoimage would no longer be necessary.

Background images and other features can be added to DMG files by inserting a
.DS_Store before creation. This is generated by the script
contrib/macdeploy/custom_dsstore.py.

As of OS X 10.9 Mavericks, using an Apple-blessed key to sign binaries is a
requirement in order to satisfy the new Gatekeeper requirements. Because this
private key cannot be shared, we'll have to be a bit creative in order for the
build process to remain somewhat deterministic. Here's how it works:

- Builders use Gitian to create an unsigned release. This outputs an unsigned
  dmg which users may choose to bless and run. It also outputs an unsigned app
  structure in the form of a tarball, which also contains all of the tools
  that have been previously (deterministically) built in order to create a
  final dmg.
- The Apple keyholder uses this unsigned app to create a detached signature,
  using the script that is also included there. Detached signatures are available from this [repository](https://github.com/bitcoin-core/bitcoin-detached-sigs).
- Builders feed the unsigned app + detached signature back into Gitian. It
  uses the pre-built tools to recombine the pieces into a deterministic dmg.

