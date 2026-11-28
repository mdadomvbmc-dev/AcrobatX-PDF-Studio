# AcrobatX PDF Studio

A fast, lightweight, professional PDF reader and document manager for Windows,
designed for older hardware (Windows 7 SP1, 4 GB RAM) and built entirely from
free, open-source components.

- **Native C++17 desktop application** (no web view, no Electron, no browser)
- **Qt 5.12.12 LTS** — the long-term-support release with verified Windows 7 support
- **MuPDF 1.24.11** (statically linked) — small, fast, high-fidelity PDF rendering
- **Zero telemetry, zero accounts, zero internet requirement**

## Feature overview

- Open one or many PDFs in a tabbed interface; recent documents list
- Single-page, continuous-scroll, and two-page viewing modes
- Zoom from 25 % to 6400 %, fit page, fit width, Ctrl+wheel zoom
- Page rotation (view + saved rotation), full-screen and presentation mode
- Text selection and copy, in-document search with results panel and highlighting
- Bookmarks / document outline panel, page thumbnails panel
- Document properties, printing with print preview
- Password-protected PDF support
- Merge PDFs, split PDFs, extract pages, delete pages, rotate pages in file
- Export pages to PNG/JPEG, convert images to PDF
- Text annotations: highlight, underline, strikethrough, sticky notes
- Light / dark / system theme, persistent settings
- Double-click and drag-and-drop opening, optional default PDF association

## Downloading and building

You do **not** need to install any development tools. The complete Windows
build (installer EXE + portable ZIP, x64 and x86) is produced automatically by
GitHub Actions. See **[docs/BUILDING.md](docs/BUILDING.md)** for the
step-by-step instructions (also available in Bengali in
**[docs/user-guide-bn.md](docs/user-guide-bn.md)**).

Artifacts produced by every successful run of the *Windows Build* workflow:

| Artifact | Contents |
| --- | --- |
| `AcrobatX-x64` | `AcrobatX-PDF-Studio-Setup-x64.exe` + `AcrobatX-PDF-Studio-Portable-x64.zip` |
| `AcrobatX-x86` | `AcrobatX-PDF-Studio-Setup-x86.exe` + `AcrobatX-PDF-Studio-Portable-x86.zip` |

## Platform requirements

- Minimum: Windows 7 SP1 (x64 or x86), 2 GB RAM, ~80 MB disk space
- Recommended: Windows 7 SP1 64-bit, 4 GB RAM
- Windows 8 / 8.1 / 10 / 11 are fully supported
- Windows 7 requires SP1 and the standard platform updates; see
  [docs/windows7-compatibility.md](docs/windows7-compatibility.md)

## Project layout

```
CMakeLists.txt          Build definition (CMake + Qt 5 + MuPDF)
installer/acrobatx.iss  Inno Setup installer script
resources/              Icons (original artwork), themes, Windows .rc
src/app                 Application bootstrap and theming
src/settings            Persistent settings
src/utilities           Layout math, portable paths (unit tested)
src/pdf                 MuPDF engine wrapper (rendering, search, edit, save)
src/ui                  Main window, PDF canvas, panels, dialogs
src/printing            Printing with preview
src/file_association    Current-user PDF file association (Windows)
tests/                  Qt Test unit tests
.github/workflows/      Windows x64 + x86 build pipeline, Linux test job
```

## Memory design (4 GB machines)

- Pages render lazily, only when visible; a two-thread background pool keeps
  the UI responsive
- Rendered page cache is an LRU with a configurable budget (default 128 MB);
  thumbnails use a separate 48 MB budget
- MuPDF's object store is capped at 256 MB; static MuPDF linking keeps the
  runtime footprint small (no external DLL beyond the Qt runtime)

Details and measurement guidance: [docs/performance.md](docs/performance.md).

## License

AcrobatX PDF Studio is licensed under the **GNU Affero General Public License
v3.0** (see [LICENSE](LICENSE)), which is required because it links against
MuPDF (AGPL). All third-party components and their licenses are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). No Adobe code, trademarks,
or proprietary assets are used.
