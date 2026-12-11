# Developer workflow

Use the extracted application folder as the repository root if hosting it in Git.
The included workflow does not publish files, create releases or use repository
secrets. Store real game/custom-content fixtures outside the repository.

## Setup and build

Use Python 3.12 and a virtual environment. Install the pinned development tools:

```text
python -m pip install -r requirements-dev.txt
python source/build.py
python source/verify_binary.py TheSims1CatalogCurator.exe
```

`--zig /absolute/path/to/zig` or `ZIG` can select an existing Zig 0.14.1 installation.
The build/test helpers share ABI/warning/library settings in `source/toolchain.py`.
No application or game executable is a build input. Dependencies listed in the
requirements file are developer tools, not app runtime requirements.

## Formatting and static checks

```text
python source/quality.py
python source/quality.py --fix
python source/quality.py --tidy
```

The default only checks. `--fix` runs clang-format 19.1.7 over C++ sources/headers and
Ruff over Python sources. Include order is preserved. The style does not insert
braces or intentionally change behavior. Long literal/raw help strings can exceed
the line limit without being compressed executable logic.

`--tidy` adds LLVM analyzer core/C++ checks for ownership, folder preparation,
read-only, selection and geometry test translation units, including their portable
headers. Warnings fail the command. This initial scope is explicit; it does not
analyze every Win32 path or constitute a security audit. The pinned clang-tidy
package is installed on Linux. Tool path overrides are available in `--help`.

## Tests

```text
python source/run_tests.py --sanitize
python source/run_windows_tests.py --zig /path/to/zig
```

The first command uses the native C++ compiler. On Windows omit `--sanitize`; use
`--zig /path/to/zig.exe` to select the pinned native driver. The second command
cross-compiles every Windows smoke source and clearly labels it not executed.
For actual Windows execution:

```text
python source/run_windows_tests.py --run
```

This compiles the complete suite and executes the self-contained tests for
resource/viewer isolation, folder-wide attributes, native attribute handling,
backup management and content inventory. The runner reports all compilations
and runs each compiled self-contained test even if another test fails. Tests use
fresh Temp files, in-memory samples and disposable windows;
they do not use a real game, preferences, backup vault or Recycle Bin. Tests that
require external fixtures are compiled and explicitly listed as not executed.

The portable runner accepts optional fixture paths for pixel/container preservation,
presets, interactions, GUID repairs and walls/floors. Use `--help` and the recorded
command in VALIDATION.md. Do not bundle user/custom-content/game assets to satisfy
CI. Compare hashes and every unrelated resource when testing file edits.

## Continuous integration

The included GitHub workflow runs formatting, Python checks, scoped clang-tidy and
portable sanitizer tests on Ubuntu. Windows builds/verifies the app, runs native
portable tests and executes the self-contained integration tests. Action
dependencies use verified full commit SHAs; token permissions are read-only and
checkout does not persist credentials.

The workflow must be installed in a repository to run. Packaging it is not evidence
of a successful hosted run. External-fixture integration, interactive dialogs,
Windows 11 DPI/font behavior, actual Recycle Bin operations, Legacy gameplay and
Defender/SmartScreen remain separate checks.

## Change and release discipline

1. Keep portable models/policies independent of native UI. Consult ARCHITECTURE.md.
2. State ownership, units, inputs and failure/commit behavior at nontrivial module
   boundaries. Explain invariants and reasons rather than narrating each line.
3. Keep patches focused. Use meaningful regression tests for behavior/ownership
   changes; do not mirror the implementation with tests that cannot catch a defect.
4. Update the public version in `version.h`/`app.rc` and numeric manifest version,
   then run binary verification. Update current documentation and CHANGELOG.md.
5. Record what was actually run, including omissions. An unsigned cross-build is
   not a Windows/antivirus certification.
6. Rebuild from an independent source copy, compare executable bytes and regenerate
   SOURCE_SHA256SUMS.txt for release. Include formatter/analyzer/CI configuration
   in the source archive; include no fixtures, developer binaries or credentials.

Run the hosted portable and native Windows jobs on the candidate branch before
tagging and publishing. Use the exact commit that passed both jobs.

After validation, `python source/package_release.py` verifies the PE metadata,
regenerates the manifest and creates/verifies deterministic Preview/Source ZIPs.
It refuses to overwrite an existing release and includes the committed CI/style
configuration. Store outputs outside the application source tree.
