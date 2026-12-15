# DigiWage Core v3.0.1 — release acceptance and redistribution

Product version 3.0.1; internal version 25.1.0 (250100). Mainnet activation 3,580,000 and testnet activation 1,000 unchanged. Preserve v3.0.0 draft, tag and artifacts.

This workflow stages distributions, source and relinking materials; it does not create or publish a GitHub release. All staged assets must be independently verified, retained and approved before any release write.

## Linux runtime

The GUI includes the XCB platform plugin and needs an X11 display (or XWayland). A headless verification environment may use Xvfb. Qt is statically linked, but the executable has system shared-library requirements. Ubuntu 22.04 evidence identifies libfontconfig1, libfreetype6, libxcb1, libxcb-icccm4, libxcb-image0, libxcb-keysyms1, libxcb-render-util0, libxcb-util1, libxcb-render0, libxcb-shm0, libxcb-xfixes0, libxcb-randr0, libxcb-shape0, libxcb-sync1, libxcb-xkb1, libxcb-xinerama0, libxkbcommon0, libxkbcommon-x11-0 and their transitive dependencies. The final per-target ELF evidence, not this preliminary list, is authoritative. Use supported patched distribution packages; do not assume the depends archive versions are the runtime versions.

## Release gates

- Native Linux x86_64, Linux ARM64, Windows x86_64, macOS Intel and macOS ARM64 execution, package architecture and checksums; verify version/help, bounded startup/shutdown, and HTTPS. Cross-built executables are not native-runtime accepted merely by compiling.
- All required/discovered unit suites and five functional activation/WRC20 tests; verify exact final source identity.
- GUI HTTPS positive and negative controlled TLS tests, actual GitHub endpoint check on approved network, certificate trust and response limits. The controlled harness substitutes only the endpoint in a private test copy; it is not a test of the public endpoint or final GUI binary.
- Exact source snapshot, all 30 hash-pinned upstream dependency archives, recursive submodule revisions, patches, configuration and build scripts; final corresponding-source archive must be assembled and verified against immutable build SHA.
- Per-target relinking objects, static libraries, exact verbose link commands and toolchain records. Validate actual final relinking against modified libraries and document prerequisites; prior Linux marker demonstration is not final compliance. Preserve LGPL/GPL rights including modification/reverse engineering for relinking; review Berkeley DB Sleepycat, GMP, QRencode and all linked dependency obligations. No legal clearance is implied.
- Security applicability review: authenticated 16 QtBase and two SVG backports are inherited; CVE-2025-14575 requires empty-path guard before linked TLS is enabled; CVE-2026-131915 and remaining Qt, embedded and system-library advisories remain review items. Review CVE-2026-116337 specifically in enabled HTTP path. Qt WebEngine/WebSockets are not assumed present; verify final linked inventory. No vulnerability-free claim.
- Historical V2 mainnet data replay and V3 upgrade compatibility using isolated copies, genesis/anchor and activation assertions. No live node, wallet, signing or broadcast.
- Final asset manifest includes seven binary packages, source, five target redistribution/relink sets and checksums/provenance; use separate files under 2 GiB each or explicitly documented verified split archives. Do not mix v3.0.0 assets.
- Official release draft creation and public publication are separate explicit authorisations.

## Production recovery after run 48568885838

- The original run's artifacts remain attributed to dcbe5d238cb9ef62aea19f7c1edbdd4e8b85a0ca, not this correction. All retained evidence is preserved.
- Product version is sourced from DIGIWAGE_RELEASE_VERSION independently of Git metadata. Compatibility version and activation heights are unchanged.
- Windows SQLite targets the existing Core Windows API baseline, 0x0601; this is not an operating-system support declaration.
- The macOS libpng edit is tracked in the Qt recipe instead of altering the checkout during CI. Package before upload; independently retry uploads on transient failures.
- Re-run final platform builds from one approved immutable corrected source revision. Prior test passes are historical evidence, not substituted for final acceptance. No tag replacement or publication is authorised by this change.
