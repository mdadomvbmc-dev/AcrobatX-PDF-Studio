# Building AcrobatX PDF Studio

## The recommended path: GitHub Actions (no local tools required)

You do **not** need Visual Studio, VS Code, Python, Node.js, or Qt on your own computer.
Everything is built automatically by GitHub.

1. Put this repository in your GitHub account.
2. Open the repository page → **Actions** tab → enable workflows if asked.
3. Select **Windows Build** in the left workflow list.
4. Press **Run workflow** → **Run workflow** (defaults build both x64 and x86).
5. Wait 25–45 minutes. The run must show a green checkmark.
6. Scroll to the **Artifacts** section of the run page and download:
   - `AcrobatX-PDF-Studio-x64` — portable folder incl. `AcrobatX-PDF-Studio-Setup.exe` and `AcrobatX-PDF-Studio-Portable.zip`
   - `AcrobatX-PDF-Studio-x86` — 32-bit fallback
7. Unzip the artifact, run the `Setup.exe` to install, or copy the portable folder anywhere and run `AcrobatXPDFStudio.exe`.

See `docs/user-guide-bn.md` for the same steps written in Bengali.

## What the workflow does, exactly

Per architecture (x64 and x86 jobs on `windows-latest`, plus a Linux compile-check job):

1. Installs **Qt 5.12.12** (`win64_mingw73` / `win32_mingw73`) and **MinGW-w64 GCC 7.3.0** via `aqtinstall==3.1.18` (pinned) from the official Qt mirrors.
2. Downloads **MuPDF 1.24.11** source from `https://mupdf.com/downloads/archive/` and verifies it against the pinned SHA-256 `191227b96775f6705ef7d9551187511932b519273b34535a331491cf7d98163f`.
3. Builds MuPDF statically (`shared=no`, no X11/GLUT/Leptonica/Tesseract) with MSYS2 make.
4. Configures CMake with the **MinGW Makefiles** generator and compiles the application.
5. Runs the unit tests offscreen (`ctest -C Release`, `QT_QPA_PLATFORM=offscreen`).
6. Runs `windeployqt --no-translations --no-angle --no-opengl-sw --no-system-d3d-compiler` and stages `AcrobatXPDFStudio.exe` + required DLLs + `portable.ini`.
7. Builds the portable ZIP (`Compress-Archive`) and the installer (`Inno Setup 6.2.2`, `installer/acrobatx.iss`).
8. Uploads everything as workflow artifacts.

## Reproducing the build locally (optional, not required)

Requirements: Windows 7 SP1+ x64, CMake ≥ 3.16, MSYS2/MinGW-w64 GCC 7.3 or newer with `make`,
Qt 5.12.x (mingw73 build), MuPDF 1.24.11 static libs.

```bat
:: Generate the icon assets (one-time; requires Python 3.8+ and Pillow)
pip install Pillow
python tools\generate_icons.py

:: Build MuPDF (from the mupdf-1.24.11-source directory)
set PATH=C:\msys64\usr\bin;C:\msys64\mingw64\bin;%PATH%
make shared=no HAVE_X11=no HAVE_GLUT=no HAVE_LEPTONICA=no HAVE_TESSERACT=no libs

:: Configure and build AcrobatX
mkdir build && cd build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_PREFIX_PATH=C:\Qt\5.12.12\mingw73_64 ^
    -DMUPDF_ROOT=C:\path\to\mupdf-1.24.11-source
mingw32-make -j4
mingw32-make test
```

On Windows, MuPDF's build produces `build/release/libmupdf.a` and `build/release/libmupdf-third.a`
which the CMake script links directly; `MUPDF_ROOT` must point at the MuPDF source tree
(the script looks in `<root>/lib` first, then `<root>/build/release`).

## CI notes and honest limitations

- The Linux job (`linux-check`) proves the non-Windows-specific code compiles and the unit tests pass.
- A green Windows workflow proves **compilation, linking, deployment, and packaging** succeeded on
  a Windows Server runner. It does **not** prove the binaries run on Windows 7 SP1 — see
  `docs/windows7-compatibility.md` and `docs/manual-test-checklist.md` for what must be verified by hand.
- The workflow is written against the versions listed above but has not been executed on GitHub
  runners yet; the first real run may need small adjustments (typical causes: aqt mirror hiccups
  or runner image changes). Any failure is visible in the Actions log and fixable by commit.
