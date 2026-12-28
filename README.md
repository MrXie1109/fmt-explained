# {fmt} Explained

**English** · [简体中文](README.zh-CN.md)

**From Template Metaprogramming to a Modern C++ Formatting Engine**

A source-level guide to **{fmt} 12.2.1**: start with the C++ foundations behind formatting, follow the library's implementation from the inside, then build a compact C++20 formatting library from scratch.

## The book

*{fmt} Explained* is a complete reading book, not a reference manual. It is built around one question: what has to be true — in the type system, in the parser, in the argument store, and in the writers — for `fmt::format("{}", value)` to be both convenient and fast? The book answers it in three connected parts, then leaves you with a working implementation you wrote yourself.

- **32 chapters and 7 appendices**, about 1,700 lines of original implementation code, and full source walkthroughs pinned to {fmt} 12.2.1 (commit `208219daff58f2a7438f6931cc2ddc358acf33ef`). The author's writing assistant is DeepSeek; the edition is published under the Open Reading Project.
- **For working C++ programmers** who want to understand a production library rather than just use it. The foundations are reviewed along the way, so you can read straight through; the three reading paths are laid out in *How to Read*.
- **Not an official {fmt} publication.** It is an independent reading and teaching text; {fmt} itself is MIT-licensed and remains the work of Victor Zverovich and its contributors.

## Two editions

Both editions are complete and independently typeset. The English edition was translated from the Chinese manuscript and then reviewed separately.

| Edition | Online reading | PDF |
|---|---|---|
| English | [Read online](https://mrxie1109.github.io/fmt-explained/en/) | [PDF — 476 pages](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-en.pdf) |
| 中文版 | [在线阅读](https://mrxie1109.github.io/fmt-explained/zh/) | [PDF — 362 页](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-zh.pdf) |

PDFs are distributed as assets of GitHub Release **[`1e`](https://github.com/MrXie1109/fmt-explained/releases/tag/1e)** and are not stored in the Git tree. Font binaries are release assets as well; license texts live under `third_party/`. There are no binaries in the repository.

## What is inside

| | |
|---|---|
| **Part I — Foundations: Templates, Types, and Compile Time** (Chapters 1–8) | The tools every library reader needs: value categories, forwarding, parameter packs, type traits, `constexpr`, compile-time strings, parsing at compile time, and type erasure. |
| **Part II — Inside {fmt}: Reading the Source** (Chapters 9–20) | A guided read of {fmt} 12.2.1: the format-string language, argument model, compile-time checks, runtime dispatch, integer and float writers, formatter protocol, ranges and tuples, chrono/color/printf adapters, and compiled formats. |
| **Part III — Build Your Own: A Small {fmt} from Scratch** (Chapters 21–32) | A 1,710-line `mini::fmt`: parser, type-erased argument store, writers, custom formatters, compile-time checking, named and dynamic arguments, containers and tuples, and compile-time plans — with tests and a comparison with {fmt}. |
| **Appendices A–G** | Lab environment and reproduction, format-specifier reference, API reference, selected exercise answers, glossary, source map and further reading, and the complete `mini::fmt` source. |

## Read, build, verify

- **Read online** — both editions are available through GitHub Pages. The online reader presents pre-paginated pages vertically with a contents sidebar, chapter navigation and reloadable deep links. Chapters are pre-rendered at build time; the browser loads static pages and never runs Paged.js, so its layout crashes and memory blow-ups are not part of the reading experience. Web page numbers are measured for the web layout and may differ from the PDF's. The reader's design is documented in [`reader/README.md`](reader/README.md).
- **Download the PDF** — the PDFs embed the book's typefaces and are the authoritative print layout.
- **Build the code** — [`mini-fmt/include/mini/fmt.hpp`](mini-fmt/include/mini/fmt.hpp) is the single header explained in Part III and reproduced in Appendix G. The tests live in [`mini-fmt/tests/`](mini-fmt/tests):
  - 64 standalone unit checks,
  - 91 differential checks against {fmt} 12.2.1,
  - 5 compile-fail cases.
  Run them with `CXX=g++ bash mini-fmt/run_tests.sh`. The differential test needs a clone of upstream fmt at `../reference/fmt/include` relative to `mini-fmt/`; that checkout is not bundled here. Supported features, limits and build notes are in [`mini-fmt/README.md`](mini-fmt/README.md).

## Editorial review

The Chinese manuscript was read by two independent reviewers — one for language and expression, one for technical accuracy against the source and compile probes — and both checked the revised text again in a second round. The English edition had its own independent round-1 cross-review: one reviewer for language, fidelity and house style, another for technical accuracy and structure. A third pass reconciled the reports and applied the revisions before publication. The reports are production records and are not part of the public release.

**Build environment.** Windows 11 (x86-64), GCC 15.2.0 (MinGW-w64), Python 3.14.10, Chrome/Chromium 159.0.8154.113 via Playwright 1.66.1, Paged.js 0.5.0 (build-time layout only), PyMuPDF 2.2, and {fmt} 12.2.1 (commit `208219d`). The full table is in the Guide's “Hands-on environment”.

## Repository

This repository is the public edition: the two finished books' online reading editions (in [`en/`](en/) and [`zh/`](zh/)), the [`mini-fmt/`](mini-fmt/) source and tests, the reading framework in [`reader/`](reader/README.md), and the license notices. It intentionally does not contain the upstream {fmt} checkout, internal review reports, exploratory probes, build caches, QA screenshots or the working scripts used during production.

Original text, illustrations, layout, original code and the Bindery reading framework are licensed under **Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0)** — see [`LICENSE`](LICENSE). You may copy, redistribute, adapt and build on the material for noncommercial purposes with attribution; commercial use is not permitted, and adaptations must use the same license. Third-party components keep their own licenses: the fonts are under SIL OFL 1.1, Paged.js is under MIT, and short quotations from {fmt} remain under {fmt}'s MIT license; see [`third_party/`](third_party) and [`NOTICE.md`](NOTICE.md).

*First Edition · December 2026 · Open Reading Project.*
