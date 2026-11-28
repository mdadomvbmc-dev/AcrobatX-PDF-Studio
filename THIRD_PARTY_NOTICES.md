# Third-Party Notices

AcrobatX PDF Studio uses the following open-source components. All are
redistributed in compliance with their licenses; none require payment,
accounts, or online activation.

## MuPDF 1.24.11

- Author: Artifex Software, Inc. — https://mupdf.com
- License: **GNU Affero General Public License v3.0** (AGPL-3.0)
- Usage: PDF parsing, rendering, text extraction, search, annotation, and
  document editing. Statically linked into `AcrobatX.exe`.
- Source: https://mupdf.com/downloads/archive/mupdf-1.24.11-source.tar.gz
  (SHA-256: `191227b96775f6705ef7d9551187511932b519273b34535a331491cf7d98163f`)
- MuPDF bundles and internally uses (under their own permissive licenses,
  all included in its source tree): FreeType (FTL/GPLv2 option), HarfBuzz
  (MIT-like), libjpeg (IJG), jbig2dec (AGPL-3.0), lcms2 (MIT), OpenJPEG
  (BSD-2), zlib (zlib license).
- Because this application links MuPDF, the combined work is distributed
  under AGPL-3.0. The complete corresponding source of this application is
  provided in this repository.

## Qt 5.12.12 (LTS)

- Author: The Qt Company Ltd. — https://www.qt.io
- License: **GNU Lesser General Public License v3.0** (LGPL-3.0) for the
  open-source release; used unmodified as dynamically linked libraries.
- Modules used: QtCore, QtGui, QtWidgets, QtPrintSupport.
- Users may replace the bundled Qt libraries (LGPL requirement); the
  portable ZIP and installer keep the DLLs separate from `AcrobatX.exe` to
  allow this.
- Source: https://download.qt.io/archive/qt/5.12/5.12.12/

## MinGW-w64 GCC 7.3.0 (build toolchain)

- License: GPL-3.0 with runtime exception. The toolchain is used only to
  compile the binaries and is not itself distributed inside the packages.

## Inno Setup 6.x (installer generation)

- Author: Jordan Russell — https://jrsoftware.org/isinfo.php
- License: Inno Setup License (free, redistributable). The tool builds the
  installer EXE; no Inno Setup code is bundled inside the application.

## Fonts and icons

- Application logo and all icons are original artwork created for this
  project and distributed under the same AGPL-3.0 license as the project.
- No third-party fonts are bundled; the application uses the Windows system
  font (Segoe UI on Windows Vista and later).

## Trademarks

- "Acrobat", "Adobe", and the Adobe logo are trademarks of Adobe Inc.
  AcrobatX PDF Studio is an independent project with original branding and
  is not affiliated with, endorsed by, or derived from Adobe software.
- "Qt" is a trademark of The Qt Company Ltd.
