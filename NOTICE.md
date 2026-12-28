# Third-party notices

The CC BY-NC-SA 4.0 license at the repository root covers the original work in this release: the book text (Chinese and English), original illustrations and layout, and the original `mini::fmt` source. It does not relicense third-party material.

- **{fmt} 12.2.1** — https://github.com/fmtlib/fmt — MIT License. The book quotes short sections of its source for commentary and teaching; the upstream repository itself is not included. A copy of its license is at `third_party/FMT-LICENSE.txt`.
- **Paged.js 0.5.0** — https://pagedjs.org / https://github.com/pagedjs/pagedjs — MIT License. Paged.js is used at build time by the Bindery Engine to pre-paginate chapters (and by the separate PDF pipeline); the published HTML reader loads pre-rendered pages and does not include or execute Paged.js. License text: `third_party/PAGEDJS-LICENSE.txt`.
- **Bindery** — the reading framework in `reader/` (app shell, screen layout, navigation, routing and the static-page engine) is original work for this edition and is covered by the repository's CC BY-NC-SA 4.0 license. It uses Paged.js only as a build-time layout backend; see `reader/README.md`.
- **LXGW WenKai Mono** — https://github.com/lxgw/LxgwWenKai — SIL Open Font License 1.1. License text: `third_party/OFL-LXGWWenKai.txt`.
- **JetBrains Mono** — https://www.jetbrains.com/lp/mono/ — SIL Open Font License 1.1. License text: `third_party/OFL-JetBrainsMono.txt`.

Font binaries are distributed as assets of GitHub Release `1e`, not stored in the Git tree. Embedded font subsets in the PDF editions remain subject to the upstream font licenses. The online editions use system monospace fallback fonts and their licenses are not redistributed here; the font license texts remain under `third_party/` and each edition's `assets/fonts/`.
