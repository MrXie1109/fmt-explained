# {fmt} Explained

A source-level guide to **{fmt} 12.2.1** (commit `208219daff58f2a7438f6931cc2ddc358acf33ef`), in Chinese and English. The book starts with the C++ foundations behind formatting, reads the {fmt} implementation, and then builds a roughly 1,700-line C++20 `mini::fmt` from scratch.

| Edition | PDF | Online reading |
|---|---|---|
| 中文版 | [PDF — release 1e](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-zh.pdf) — 360 pages | [Read online · GitHub Pages](https://mrxie1109.github.io/fmt-explained/zh/) |
| English | [PDF — release 1e](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-en.pdf) — 474 pages | [Read online · GitHub Pages](https://mrxie1109.github.io/fmt-explained/en/) |

PDF files are distributed as assets of GitHub Release **`1e`**; they are not stored in the Git tree. The font binaries used by the PDF editions and offered for download are release assets of `1e` as well; their license texts remain under `assets/fonts/` and `third_party/`. The repository itself contains no binaries.

Read online via **GitHub Pages**: [中文版](https://mrxie1109.github.io/fmt-explained/zh/) · [English](https://mrxie1109.github.io/fmt-explained/en/) · [landing page](https://mrxie1109.github.io/fmt-explained/).

## The online reader: Bindery

The online editions are presented by **Bindery Engine 2**, our reading framework in [`reader/`](reader/README.md), built around [Paged.js](https://pagedjs.org/) 0.5.0. It exists to remove the crash-prone parts of Paged.js from the reading experience: chapters are pre-paginated in a guarded, off-line build step, and the browser loads **finished static pages**. The published reader never loads or executes Paged.js, so Paged.js' fragmentation crashes, loops and whole-book memory blow-ups cannot happen while reading. (Paged.js remains a build-time layout backend and is also used by the separate PDF pipeline; see `reader/README.md` for the exact boundary.)

Bindery owns the reading experience around those pages:

- the persistent contents sidebar, collapsible on desktop and a drawer on small screens;
- one chapter at a time, loaded without a full page reload, with previous/next navigation and reliable deep links (`#ch-01`, `#sec-1-2`, …);
- **vertically stacked, centred pages** with a page shadow — never a horizontal row of pages — and pages scaled to fit the reading column or phone width without horizontal scrolling;
- running heads, folios, TOC page numbers filled from the web pagination, a progress line and scroll-spy section highlighting.

The old "separate chunk HTML page per chapter" reader has been removed. The browser does no pagination at all: each chapter is one small pre-rendered page payload, fetched on demand, which keeps memory use bounded and makes opening a chapter fast.

The online editions use system monospace fallback fonts rather than downloading the large font binaries. Because fallback fonts reflow differently from the PDF's embedded fonts, **the web edition's page numbers are measured and recalculated for the web** at build time; they are its own consistent page numbers and may differ from the PDF's. The PDF remains the authoritative print edition. See [`reader/README.md`](reader/README.md) for the framework design, crash guardrails and `book.json` schema.

## Source code

- [`mini-fmt/include/mini/fmt.hpp`](mini-fmt/include/mini/fmt.hpp) — the complete single-header implementation explained in Part III and reproduced in Appendix G.
- [`mini-fmt/README.md`](mini-fmt/README.md) — supported features, limits and build instructions.
- [`mini-fmt/tests/`](mini-fmt/tests) — unit, differential, compile-fail and benchmark sources.
- [`mini-fmt/run_tests.sh`](mini-fmt/run_tests.sh) — builds and runs the tests. The differential test expects a clone of upstream fmt at `../reference/fmt/include` relative to the `mini-fmt` directory; that third-party checkout is not bundled here.
- [`reader/`](reader/README.md) — Bindery, the reading framework used by the online editions.
- [`en/`](en/) and [`zh/`](zh/) — generated online editions (content fragments, `book.json`, page CSS and app shell).

## Editorial review

The Chinese manuscript went through two independent review rounds — language and technical — with the reviewers checking the revisions again in a second round. The English edition was then independently cross-reviewed in two passes: one on language, translation fidelity and house style, one on technical accuracy, code, references and structure. A third pass reconciled those reports and applied the revisions; the result was rebuilt and checked again before publication. The reports are production material and are not part of this public release.

## License

Original text, illustrations, layout, original code and the Bindery reading framework in this repository are licensed under **Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0)**. See [`LICENSE`](LICENSE). You may copy, redistribute, adapt and build on the material for noncommercial purposes with attribution; commercial use is not permitted, and adaptations must be shared under the same license.

Third-party components keep their own licenses: the fonts are under SIL OFL 1.1, Paged.js is under MIT, and short quotations from {fmt} remain under {fmt}'s MIT license. See [`third_party/`](third_party) and [`NOTICE.md`](NOTICE.md) for details.

## Scope of this public release

The release contains the two finished books (online reading editions in this repository; their PDF editions as release assets), the `mini::fmt` source, and the Bindery reader framework. It intentionally does **not** contain the upstream {fmt} checkout, internal review reports, exploratory probes, build caches, QA screenshots or the working scripts used during production. Those were working material for the edition, not part of the book offered here.

中文说明：此仓库只发布两版成书（在线阅读版在本仓库，PDF 在 Release 资源中）、`mini::fmt` 源码以及 Bindery 阅读框架；上游 {fmt} 仓库、内部审校记录、探针、构建缓存和 QA 截图均未上传。原创内容与 Bindery 框架以 **CC BY-NC-SA 4.0** 授权（非商业性使用、署名、相同方式共享），第三方字体、Paged.js 与 {fmt} 引文保留各自原有许可。
