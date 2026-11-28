# Performance & Memory Design (4 GB RAM target)

All figures below are **engineering design values** (defaults chosen for a 4 GB machine), not
measurements from the user's hardware. Measuring on the real machine is part of the manual test
checklist; the measurement procedure is at the end of this document.

## Memory budget (defaults, user-configurable)

| Consumer | Default budget | Where configured |
|---|---|---|
| Rendered-page image cache (LRU) | 128 MB | Settings → "Page cache (MB)" |
| Thumbnail cache (LRU) | 48 MB | Settings → "Thumbnail cache (MB)" |
| MuPDF object store | 256 MB | `Document` constructor (`fz_new_context` store size) |
| Print rendering DPI cap | 300 DPI | Hard cap in `PrintService` |
| Render worker threads | 2 (pages) + 1 (thumbnails) | Fixed; bounded, no queue explosion |

Worst-case non-UI memory with defaults ≈ 432 MB + the few images actually on screen — comfortable
inside a 4 GB machine running Win7 (~1–1.5 GB used by the OS itself).

## Techniques in use

1. **Lazy page rendering.** Opening a document loads only document structure (page count, sizes,
   outline, metadata). Pages are rasterized on demand: the visible page(s), plus immediate
   neighbours in continuous mode; thumbnails render only for list items within ±2 rows of the
   visible area. Nothing else is rasterized — a 2,000-page PDF never gets 2,000 images in memory.
2. **Background work off the UI thread.** Page rendering and thumbnail rendering run on
   `QThreadPool` workers with per-thread MuPDF contexts (thread-safe via `fz_locks` backed by
   QMutex). Results are posted to the view with `Qt::QueuedConnection` and a `QPointer` guard, so
   the UI stays responsive and stale results are dropped when the view dies.
3. **LRU eviction.** Both caches are strict least-recently-used, budget-capped: when adding an
   image exceeds the budget, oldest entries are evicted until it fits. Zooming/panning re-uses
   cache hits; scrolling away frees memory automatically.
4. **Static linking of MuPDF.** No extra DLL, no extra per-page allocation layers.
5. **Bounded document mutation.** Page operations (merge/split/extract/save) stream through MuPDF's
   grafting API instead of copying images into RAM.
6. **Fast startup path.** No splash, no preloading of documents or network/telemetry; a blank
   window appears immediately and each file opens in its own tab when parsed.
7. **No expensive visual effects.** Raster painting, no GL shaders in the workspace, no animations.

## Honest performance expectations (estimates, to be verified on the target machine)

- Cold start to interactive window: expected well under 2 s on a spinning-disk Win7 machine
  (binary + ~15 MB of Qt DLLs to load).
- First page of a typical text PDF: expected < 300 ms after open (MuPDF text render at 100% zoom).
- Large-document behaviour: opening time scales with file size and page count of the *structure*,
  not rasterization; scrolling may show a brief placeholder for not-yet-rendered pages rather than
  blocking the UI.

## How to measure on the target machine

1. Task Manager → **Performance** tab → note "Available" memory before starting.
2. Launch the app, open your largest PDF, scroll through 50 pages, then note memory used by
   `AcrobatXPDFStudio.exe` in the **Processes** tab. Compare against the budget table above.
3. Time (phone stopwatch) cold start to first window, and open-to-first-page for a large PDF.
4. Record results in `docs/manual-test-checklist.md` §7.
