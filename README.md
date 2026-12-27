# {fmt} Explained

A source-level guide to **{fmt} 12.2.1** (commit `208219daff58f2a7438f6931cc2ddc358acf33ef`), in Chinese and English. The book starts with the C++ foundations behind formatting, reads the {fmt} implementation, and then builds a roughly 1,700-line C++20 `mini::fmt` from scratch.

| Edition | PDF | Chunked HTML reading entry |
|---|---|---|
| 中文版 | [PDF — release 1e](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-zh.pdf) — 360 pages | [Read online · GitHub Pages](https://mrxie1109.github.io/fmt-explained/zh/) |
| English | [PDF — release 1e](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-en.pdf) — 467 pages | [Read online · GitHub Pages](https://mrxie1109.github.io/fmt-explained/en/) |

PDF files are distributed as assets of GitHub Release **`1e`**; they are not stored in the Git tree. The font binaries used by the PDF editions and offered for download are release assets of `1e` as well; their license texts remain under `assets/fonts/` and `third_party/`. The Pages HTML editions deliberately use the system monospace fallback instead of downloading these large fonts, so Paged.js can start immediately. The repository itself contains no binaries.

Read online via **GitHub Pages**: [中文版](https://mrxie1109.github.io/fmt-explained/zh/) · [English](https://mrxie1109.github.io/fmt-explained/en/) · [landing page](https://mrxie1109.github.io/fmt-explained/). The HTML editions are split into independently paginated chapters; opening the whole book as a single Paged.js document is what causes Chromium to run out of memory.

## Source code

- [`mini-fmt/include/mini/fmt.hpp`](mini-fmt/include/mini/fmt.hpp) — the complete single-header implementation explained in Part III and reproduced in Appendix G.
- [`mini-fmt/README.md`](mini-fmt/README.md) — supported features, limits and build instructions.
- [`mini-fmt/tests/`](mini-fmt/tests) — unit, differential, compile-fail and benchmark sources.
- [`mini-fmt/run_tests.sh`](mini-fmt/run_tests.sh) — builds and runs the tests. The differential test expects a clone of upstream fmt at `../reference/fmt/include` relative to the `mini-fmt` directory; that third-party checkout is not bundled here.

## License

Original text, illustrations, layout and original code in this repository are licensed under **Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0)**. See [`LICENSE`](LICENSE). You may copy, redistribute, adapt and build on the material for noncommercial purposes with attribution; commercial use is not permitted, and adaptations must be shared under the same license.

Third-party components keep their own licenses: the embedded fonts are under SIL OFL 1.1, Paged.js is under MIT, and short quotations from {fmt} remain under {fmt}'s MIT license. See [`third_party/`](third_party) for those license texts.

## Scope of this public release

The release contains the two finished books (HTML reading editions in this repository; their PDF editions as release assets) and the `mini::fmt` source. It intentionally does **not** contain the upstream {fmt} checkout, internal review reports, exploratory probes, build caches, QA screenshots or the working scripts used during production. Those were working material for the edition, not part of the book offered here.

中文说明：此仓库只发布两版成书与 `mini::fmt` 源码；上游 {fmt} 仓库、内部审校记录、探针、构建缓存和 QA 截图均未上传。原创内容以 **CC BY-NC-SA 4.0** 授权（非商业性使用、署名、相同方式共享），第三方字体、Paged.js 与 {fmt} 引文保留各自原有许可。
