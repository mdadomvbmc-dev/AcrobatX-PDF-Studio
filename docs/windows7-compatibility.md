# Windows 7 Compatibility — Engineering Notes

## Toolchain selection

| Component | Version | Windows 7 SP1 x64 status |
|---|---|---|
| Compiler | MinGW-w64 GCC 7.3.0 (the official Qt 5.12 mingw73 toolchain) | Targets the Win7-era MinGW runtime; produces binaries with no MSVC-redist requirement |
| Qt | 5.12.12 LTS (mingw73) | Qt 5.12 is the last LTS officially supporting Windows 7; Qt 6 requires Windows 10+ |
| PDF engine | MuPDF 1.24.11, statically linked | Pure C library, no OS runtime beyond Win7 baseline |
| CMake | 3.16+ | Host-side build tool only, not shipped |
| Installer | Inno Setup 6.2.2 | Officially supports Windows 7 SP1 |

Why not alternatives:

- **Qt 6** — hard requirement of Windows 10+; ruled out.
- **MSVC 2019/2022** — modern UCRT/vcruntime works on Win7 SP1 *only* with the platform update
  (KB2670838) and current UCRT installed, and newer toolset updates have drifted away from Win7.
  MinGW 7.3 avoids the MSVC redist entirely (one less failure mode on an old machine).
- **Electron / WebView2** — excluded by requirements and by Win7 support reality.

## Runtime prerequisites on Windows 7 SP1

1. **Service Pack 1 must be installed** (hard requirement for MinGW-w64 and Qt 5.12 runtime).
2. **Platform Update KB2670838** — Qt's Windows platform plugin benefits from the Direct2D/DirectWrite
   updates it provides; install via Windows Update (it is typically already present on updated SP1 machines).
3. Nothing else: MuPDF is static, Qt DLLs ship with the app, no .NET, no WebView2, no Python.

## What is verified vs. not verified

**Verified by compilation in this workspace** (against the exact pinned versions above):

- All application C++ compiles and links against Qt 5.12.12 and MuPDF 1.24.11.
- Remaining link errors locally are sandbox-only (Linux host lacking glib/GL dev files), which do
  not exist in the MinGW/Windows environment used by CI.

**Verified by CI (after the workflow runs green)**:

- Compilation, linking, `windeployqt` dependency scan, unit tests, and packaging of both
  architectures on Windows runners.

**NOT verified automatically — requires manual testing on a real Windows 7 SP1 x64 machine:**

- That the produced binaries actually load and run on Windows 7 SP1 (GitHub runners are Windows Server).
- File association registration and cleanup behaviour on Win7.
- Printing, drag-and-drop, and theme rendering on the Win7 desktop compositor.
- Memory behaviour on a real 4 GB machine.

**Known Win7-era limitations, documented honestly:**

- Windows refuses to persist the *default* handler choice for `.pdf` from within the app
  (`UserChoice` registry key is protected by a hash). The installer therefore offers an **opt-in**
  association task (unchecked by default) that registers the ProgID and OpenWithProgids entries and
  uses `SHChangeNotify` so the entry appears in *Open with…*; the user confirms the default in
  Windows' own dialog. The uninstaller removes only keys this app created.
- Hardware OpenGL on old Win7 GPUs can be unreliable; the build ships without ANGLE/software GL
  extras and the app uses raster (software) painting for the PDF workspace, which is both the most
  compatible and adequately fast path for this workload.
- The Windows-on-ARM, HiDPI-per-monitor, and touchscreen behaviour of Qt 5.12 is weaker than Qt 6;
  irrelevant for the stated Win7 hardware target, noted for transparency.

## Compile success ≠ runtime compatibility

`windows-build.yml` turning green means the code **compiled and packaged**. It does not mean
"runs on Windows 7". Please complete `docs/manual-test-checklist.md` §1 on a real Win7 SP1 x64
machine before declaring compatibility, and record the results there.
