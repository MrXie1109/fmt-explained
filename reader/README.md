# Bindery Engine 2

Bindery is the reading framework behind the online editions of
**{fmt} Explained**.  Version 2 exists for one main reason: **the browser no
longer runs Paged.js.**

Paged.js 0.5.0 is useful for turning HTML into print-shaped pages, but in a
reader it is fragile: it fragments text in the page itself, can loop or throw
inside `splitFrom` / `childNodes` handling, and can exhaust a tab on a large
book.  Bindery 2 keeps Paged.js as a **build-time layout backend only** and
publishes the result as static pages.  The reader loads finished pages and
never executes Paged.js, so a browser cannot hit Paged.js' layout crashes,
crash loops or whole-book memory blow-ups.

```
reader/
  index.template.html   the static app shell template
  reader.css            screen-only frame and page-stack layout
  reader.js             loading, routing, TOC, history, scaling and scroll-spy
  favicon.svg           browser-tab mark
```

The vendored Paged.js runtime is **not** part of the public release.  It lives
only in the private build pipeline (`book/reader_runtime/paged.polyfill.js`)
and is used inside headless Chrome during capture.  Paged.js stays MIT
licensed; its license text is still at
[`../third_party/PAGEDJS-LICENSE.txt`](../third_party/PAGEDJS-LICENSE.txt).

Each edition directory contains:

```
index.html                  Bindery shell for this edition
book.json                   metadata, outline, anchors, page labels and paths
pages/<chunk>.html          pre-rendered page cards (the reader's payload)
assets/css/pages.css        captured Paged.js geometry + author typography
assets/css/book.css         web-normalised author CSS used for capture
content/<chunk>.html        raw article fragments (kept as source for capture)
```

## Build pipeline

The public repository contains the framework and built pages; the working
book project owns the build scripts.  For one edition:

```bash
python book/build.py                  # Markdown -> chunks + outline; fails on raw ``` fences
python book/render_chunks.py --skip-build  # PDF pipeline (embedded fonts; separate from the reader)
python book/build_reader.py           # measure, capture pages, install static reader, verify
```

`build_reader.py` does the following:

1. Installs a **private capture runtime** (a dynamic Bindery shell plus Paged.js
   0.5.0) into the release tree.  This is the only reader that executes
   Paged.js, and it runs in a dedicated headless Chrome.
2. Measures each chapter through that runtime until chapter starts, page counts
   and anchors are stable.  Web page labels are recomputed for the browser
   layout; the PDF's page numbers are not reused.
3. Captures the finished `#pages` DOM (page cards, running heads, folios, TOC
   page labels, anchors) and the processed CSS for every chapter.  Capture
   aborts the build on a raw Markdown fence, missing expected page chrome, or a
   non-uniform processed stylesheet; a failure never reaches a reader.
4. Writes `pages/<chunk>.html` and `assets/css/pages.css`, installs the
   **static reader** (this directory, no Paged.js), and replaces the shell.
5. Verifies every chapter through the published static reader: page count and
   anchor map must match capture, `window.Paged` must be undefined, no
   `paged.polyfill.js` request may occur, and there must be no console or page
   errors.

Why this is crash-resistant at read time:

- The browser receives static page cards and a stylesheet; the only JavaScript
  is the ~48 KB Bindery reader.  There is no fragmentation, no Paged.js loop,
  no Paged.js internal state, and no full-book layout pass.
- Chapters are independent payloads loaded on demand; navigating never
  reparses the entire book.
- `reader.css` and `pages.css` are separate from the capture step.  Paged.js'
  old author `@media screen`/`@media print` layout leakage cannot affect the
  final screen layout.
- Page numbers on the web are the measured web layout's numbers.  Colophon
  extent remains the PDF extent and says the final PDF is authoritative.

**Scope:** this replaces Paged.js in the published reader.  The build-time
capture and the separate PDF renderer still use Paged.js; they are guarded and
run offline, but Paged.js' core is still a build dependency.  The reader's
crash-prone runtime path is gone; Paged.js has not vanished from the
production toolchain.

### Why Paged.js was slow and fragile

Two published causes were investigated and patched in the vendored build-time
copy:

- **Bounds re-read after every appended node (quadratic).** Since Paged.js
  #171, `renderTo()` appends a whole top-level element before checking
  overflow, and the old code called `getBoundingClientRect()` after every
  layout/append step.  Reading the page bounds forces a reflow of the
  multi-column page, so a large single element became quadratic.  The fix
  reads the bounds once per pass, just before `findBreakToken()` — upstream
  [PR #373](https://github.com/pagedjs/pagedjs/pull/373).  In a controlled
  test with a hard 15 s timeout per case, an 800-row table took 3.69 s with
  the old per-node read and 1.02 s with the fix; 200 / 400 / 800 rows took
  0.256 / 0.458 / 1.023 s (near-linear).
- **Token lookups scanned the whole source document.** `findRef()` checks a
  document's `indexOfRefs` map before falling back to
  `querySelector("[data-ref=…]")`; Paged.js indexed rendered pages but not the
  parsed source.  Every break/end-token lookup therefore cost O(source size),
  making a run O(pages × document size).  `Chunker.flow()` now fills
  `parsed.indexOfRefs` once with the first matching element per ref (the same
  element the querySelector would return), following
  [MDviewer PR #438](https://github.com/Chris0Jeky/MDviewer/pull/438).
- **Text-node guards:** `tagAndCreateOverflowRange` and `indexOfTextNode`
  assumed every previous sibling had a `.dataset`; text nodes do not.  These
  produced the observed `Cannot read properties of undefined (reading
  'splitFrom' / 'ref')` exceptions.  Both checks now guard for text nodes.
- **A real overflow loop after revision:** Chapter 31's revised paragraphs
  could fragment indefinitely in Paged.js 0.5.0 under the PDF fonts.  Keeping
  that chapter's paragraphs whole (`article[data-chapter="ch-31"] p`) fixes
  the loop; the chapter now lays out in about 1.1 s.

**Residual limit (not hidden):** a synthetic stress case with hundreds of
independent top-level `<p>` elements still grows superlinearly in Paged.js
(100→800 paragraphs: ~0.66→10.4 s) even after the fixes above; detaching
finished pages or CSS containment did not remove that slope.  The production
engine avoids relying on one giant Paged.js run: every chapter is captured in
its own headless page (the largest is 34 pages), and all 49 chapters / 520
English web pages were captured and verified in about 20–25 seconds.  This is
linear in the number of bounded chapters, not a proof that Paged.js is linear
for arbitrary input.

## How the static reader works

- `book.json` holds metadata, the outline, chapter order and anchor routing.
  Bindery fetches one `pages/<chunk>.html`; `reader.js` hydrates labels,
  anchors, page numbers and the TOC.
- Pages are stacked **vertically**, centred in the reading column, with a
  small gap and shadow.  They never run side by side.
- The page card is scaled to the reading column (`--reader-zoom`, capped at
  `maxPageScale`, default 1.2).  On phones it fits the viewport width, so the
  document has no horizontal scroll; pinch-zoom remains available for small
  text.
- A persistent contents sidebar is collapsible on desktop and becomes an
  overlay drawer below 980 px.  `ArrowLeft` / `ArrowRight` move between
  chapters.  Deep links (`#ch-01`, `#sec-1-2`) are reloadable; browser history
  works.
- A heading that starts a new page can lose its in-heading anchor `span` in
  Paged.js while keeping `data-id="<anchor>-heading"` on the heading element.
  Bindery exposes the ordinary anchor through that alias.
- The top bar stays fixed while the page stack scrolls normally; a progress
  line and scroll-spy show position in the chapter.

## `book.json`

| field | purpose |
|---|---|
| `framework`, `mode`, `engine` | `Bindery Engine 2.0`, `static` |
| `lang`, `htmlLang` | UI language (`en`/`zh`) and `<html lang>` |
| `title`, `subtitle`, `series`, `edition`, `authors`, `imprint` | metadata/footer |
| `pdf`, `pdfLabel`, `repo`, `license` | outbound links |
| `otherEdition` | `{lang, label, href, title}` language switch |
| `defaultChunk` | chapter opened when no hash is present (`preface`) |
| `totalPages` | printed PDF extent (colophon) |
| `webTotalPages` | measured web extent (diagnostic) |
| `pagesCss` | captured geometry stylesheet |
| `toc` | `[{level, title, anchor, chunk}]` outline |
| `anchorToChunk` | global `anchor -> chunk id` routing table |
| `chunks` | ordered `{id, order, title, anchor, path, pagesPath, kind, start?, pages, pdfPages, anchors, tocPages?}` |
| `runtimePagedJs` | `false` in the published edition |

`kind` is `front` (roman numerals), `body` (arabic) or `none` (unnumbered
cover/back cover).  `start` is the first printed page label of the chunk;
`pages` is the number of pre-rendered pages; `pagesPath` is the HTML file;
`anchors` maps anchor id to a zero-based page index.  `tocPages` on the contents
chunk carries the page-label map for the contents page.

## Limits

- Paged.js is still a build-time dependency (capture and the PDF pipeline).
  The published reader does not run it.
- The page cards are laid out with the capture browser's system fonts.  Page
  numbers are consistent across each edition, but a user whose fonts differ
  substantially from the build machine's may see slightly different text
  density inside the fixed page box; use the PDF for an exact printed layout.
  The CSS stack starts with JetBrains Mono and common metric-compatible
  monospace fallbacks.
- The fixed 176 mm page is scaled on phones.  A reflowable single-column
  phone mode is not part of 1.0; pinch-zoom is available.
- Bindery does not replace browser find or PDF printing; use the PDFs for
  print.
