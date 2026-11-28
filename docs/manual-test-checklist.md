# Manual Test Checklist — AcrobatX PDF Studio

CI (GitHub Actions) verifies compilation, linking, unit tests, and packaging only. The items below
must be checked **by hand on a real Windows 7 SP1 64-bit machine with 4 GB RAM**. GitHub-hosted
runners cannot test Windows 7 runtime behaviour.

How to use: run the applicable section, mark ✅/❌/N-A, and note issues. A ❌ in §1 blocks the
"Windows 7 compatible" claim; anything else is a normal bug report.

## 1. Windows 7 SP1 x64 runtime compatibility (BLOCKING)

| # | Test | Result | Notes |
|---|---|---|---|
| 1.1 | Portable edition: extract ZIP, run `AcrobatXPDFStudio.exe` — window opens, no missing-DLL error | | |
| 1.2 | Installed edition: run `Setup.exe`, complete wizard, launch from Start Menu | | |
| 1.3 | App launches in under ~5 s on the target machine | | |
| 1.4 | x86 build launches on the machine (regression fallback test) | | |
| 1.5 | KB2670838 (Platform Update) status confirmed via Windows Update history | | |

## 2. Opening & reading

| # | Test | Result | Notes |
|---|---|---|---|
| 2.1 | Open a small PDF (double-click in app, File→Open, drag onto window, command line) | | |
| 2.2 | Open 3 PDFs — separate tabs in ONE window, switching works | | |
| 2.2b | With the app already open, double-click another PDF in Explorer — it must open as a new tab in the existing window, not a second window | | |
| 2.3 | Page navigation: toolbar prev/next, page box, thumbnails, outline, Home/End | | |
| 2.4 | Zoom 25%→6400%: toolbar buttons, percentage box, Ctrl+wheel | | |
| 2.5 | Fit Page / Fit Width behave at small and large windows | | |
| 2.6 | Rotate CW and CCW; rotation survives page change | | |
| 2.7 | Single / Continuous / Two-page view modes switch correctly | | |
| 2.8 | Full-screen / presentation mode enter and exit (Esc) | | |

## 3. Text, search, bookmarks

| # | Test | Result | Notes |
|---|---|---|---|
| 3.1 | Select text with mouse; Copy (Ctrl+C) pastes correctly into Notepad | | |
| 3.2 | Find: search term, next/previous, matches highlighted in page | | |
| 3.3 | Find across pages: search-results dock lists pages, click navigates | | |
| 3.4 | Outline (bookmarks panel) entries navigate to pages | | |
| 3.5 | Password-protected PDF prompts for password and opens | | |

## 4. Document management

| # | Test | Result | Notes |
|---|---|---|---|
| 4.1 | Merge two PDFs → result contains all pages | | |
| 4.2 | Split → output parts open and page counts correct | | |
| 4.3 | Extract pages (e.g. 2–4) → new PDF has exactly those pages | | |
| 4.4 | Rotate + save a copy → rotation persists after reopening | | |
| 4.5 | Export a page to PNG and JPEG — images look correct | | |
| 4.6 | Images → PDF produces a valid PDF of the chosen images | | |
| 4.7 | Highlight / underline / strikethrough on selected text; sticky note on click | | |
| 4.8 | Save / Save As write valid files readable in another PDF viewer | | |
| 4.9 | Document properties dialog shows real metadata | | |

## 5. Printing & system integration

| # | Test | Result | Notes |
|---|---|---|---|
| 5.1 | Print preview renders the current document | | |
| 5.2 | Print to a real or PDF printer succeeds | | |
| 5.3 | Recent documents menu updates and reopens files | | |
| 5.4 | Window position/size restored after restart | | |
| 5.5 | Settings (theme, zoom, view mode, caches) persist after restart | | |
| 5.6 | Light and dark themes apply immediately | | |
| 5.7 | Installer "PDF association" task (unchecked by default): checking it registers Open-with entry; default change confirmed via Windows dialog | | |
| 5.8 | Uninstaller removes app and cleans the association keys it created | | |

## 6. Portable edition

| # | Test | Result | Notes |
|---|---|---|---|
| 6.1 | Run from a USB stick or `C:\Temp` — no admin rights, no installer | | |
| 6.2 | Settings saved next to the exe (INI beside the binary), not in registry | | |
| 6.3 | No internet connection needed for any function | | |

## 7. Performance & memory (record numbers)

| # | Measurement | Value | Notes |
|---|---|---|---|
| 7.1 | Cold start → first window (seconds) | | |
| 7.2 | Open → first page of largest PDF (seconds) | | |
| 7.3 | `AcrobatXPDFStudio.exe` memory after scrolling 50 pages of a large PDF (MB) | | |
| 7.4 | Scrolling stays responsive while pages render | | |
| 7.5 | Scrolling 100 more pages: memory stays roughly stable (LRU working) | | |

## 8. Regressions / known gaps to re-check after updates

- Text selection is rectangle-based (not glyph-line-walking) — verify it is still acceptable.
- Two-page mode is page-pair only (no continuous two-up).
- Annotation set: highlight/underline/strikeout/squiggly/sticky note only (no shapes, no free text).
- No page-reorder UI (use extract to achieve reordering).
- Single-instance forwarding uses a per-user named pipe; if a stale instance hangs, a new
  launch may open its own window (no data loss).
