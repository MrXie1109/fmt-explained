# {fmt} Explained

[English](README.md) · **简体中文**

**从模板元编程到现代 C++ 格式化引擎**

一本从源码层面读懂 **{fmt} 12.2.1** 的书：先磨亮格式化背后的 C++ 基础，再沿着库的实现读进去，最后从零写出一个紧凑的 C++20 格式化库。

## 这本书讲什么

《{fmt} Explained》是一本供通读的书，不是参考手册。它围绕一个问题展开：要让 `fmt::format("{}", value)` 既好用又足够快，类型系统、解析器、参数存储和 writer 各自需要满足什么条件？全书用三个相互衔接的部分回答这个问题，最后留下一个由你亲手写成的可用实现。

- **32 章正文、7 个附录**，约 1,700 行原创实现代码；对 {fmt} 12.2.1（commit `208219daff58f2a7438f6931cc2ddc358acf33ef`）的源码逐段对照阅读。本书由 DeepSeek 写作助手撰写，以开放阅读计划（Open Reading Project）名义出版。
- **写给愿意深读的 C++ 程序员**：想弄懂一个生产级库为什么这样设计，而不只是会用它的读者。书中随讲随补所需的基础，可以从头读到尾；三条阅读路径见《阅读指南》。
- **不是 {fmt} 官方出版物**。它是一份独立的源码阅读与教学文本；{fmt} 本身以 MIT 许可发布，版权属于 Victor Zverovich 及其贡献者。

## 两个版本

中英文两版都是完整的成书，独立排版；英文版由中文书稿翻译而来，并单独做了审校。

| 版本 | 在线阅读 | PDF |
|---|---|---|
| English | [Read online](https://mrxie1109.github.io/fmt-explained/en/) | [PDF — 476 页](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-en.pdf) |
| 中文版 | [在线阅读](https://mrxie1109.github.io/fmt-explained/zh/) | [PDF — 362 页](https://github.com/MrXie1109/fmt-explained/releases/download/1e/fmt-explained-zh.pdf) |

PDF 作为 GitHub Release **[`1e`](https://github.com/MrXie1109/fmt-explained/releases/tag/1e)** 的资源发布，不放进 Git 仓库；字体等二进制文件同样放在 Release 中，许可文本在 `third_party/`。

## 书里有什么

| | |
|---|---|
| **第一部分 · 铺垫：模板、类型与编译期**（第 1–8 章） | 读库之前要先磨亮的工具：值类别、转发、参数包、类型特征、`constexpr`、编译期字符串、编译期解析与类型擦除。 |
| **第二部分 · 正篇：解析 {fmt}**（第 9–20 章） | 有引导地读 {fmt} 12.2.1：格式串语言、参数模型、编译期检查、运行期分派、整数与浮点 writer、formatter 协议、范围与元组、chrono/color/printf 适配，以及编译期计划。 |
| **第三部分 · 造物：写一个低配版 {fmt}**（第 21–32 章） | 1,710 行的 `mini::fmt`：解析器、类型擦除参数仓库、writer、自定义 formatter、编译期检查、命名与动态参数、容器与元组、编译期计划——附测试，并与 {fmt} 逐项比较。 |
| **附录 A–G** | 实验环境与复现、格式说明符速查、API 速查、思考题选答、术语表、源码坐标与延伸阅读，以及 `mini::fmt` 完整源码。 |

## 读法、构建与验证

- **在线阅读** —— 两版都通过 GitHub Pages 提供。在线阅读器按章预先排版，页面纵向排列，带目录侧栏、章节导航和可重新打开的锚点链接。章节在构建期预渲染，浏览器直接加载静态页面，不运行 Paged.js，因此它的排版崩溃与内存问题不会发生在阅读过程中。网页页码按屏幕排版重新测量，可能与 PDF 不同；阅读器设计见 [`reader/README.md`](reader/README.md)。
- **下载 PDF** —— PDF 内嵌本书使用的字体，是最终的印刷版面。
- **构建代码** —— [`mini-fmt/include/mini/fmt.hpp`](mini-fmt/include/mini/fmt.hpp) 是第三部分讲解、并在附录 G 全文收录的单头文件实现。测试在 [`mini-fmt/tests/`](mini-fmt/tests)：
  - 64 项独立单元检查；
  - 91 项与 {fmt} 12.2.1 对照的差分检查；
  - 5 个应当编译失败的用例。
  运行方式：`CXX=g++ bash mini-fmt/run_tests.sh`。差分测试需要把上游 fmt 放在 `mini-fmt/` 相对的 `../reference/fmt/include`；本仓库不附带这份上游检出。支持范围、限制和构建说明见 [`mini-fmt/README.md`](mini-fmt/README.md)。

## 审校

中文书稿由两位独立审校者分别从语言表达和技术准确度（对照源码与编译探针）通读；修订后，两位又做了第二轮复查。英文版另有两轮独立的交叉审核：一位负责语言、忠实度与文体，一位负责技术准确度与结构；第三位修订者汇总两份报告、完成修订后付印。审校记录属于生产过程文件，不在公开发布中。

**构建环境。** Windows 11（x86-64）、GCC 15.2.0（MinGW-w64）、Python 3.14.10、Chrome/Chromium 159.0.8154.113（通过 Playwright 1.66.1 调用）、Paged.js 0.5.0（仅用于构建期排版）、PyMuPDF 2.2，以及 {fmt} 12.2.1（commit `208219d`）。完整环境表见《阅读指南》的“实验环境”。

## 仓库说明

本仓库是公开版本：两版成书的在线阅读版（[`en/`](en/)、[`zh/`](zh/)）、[`mini-fmt/`](mini-fmt/) 源码与测试、[`reader/`](reader/README.md) 阅读框架以及许可声明。它有意不包含上游 {fmt} 检出、内部审校记录、探索性探针、构建缓存、QA 截图和生产脚本。

原创正文、插图、版式、原创代码与 Bindery 阅读框架以 **知识共享 署名—非商业性使用—相同方式共享 4.0 国际（CC BY-NC-SA 4.0）** 许可发布，详见 [`LICENSE`](LICENSE)。你可以为非商业目的复制、分发、改编并署名，但不能用于商业用途，改编作品须以相同许可共享。第三方组件保留各自许可：字体为 SIL OFL 1.1，Paged.js 为 MIT，{fmt} 的简短引用仍归 {fmt} 的 MIT 许可；详见 [`third_party/`](third_party) 与 [`NOTICE.md`](NOTICE.md)。

*第一版 · 2026 年 12 月 · 开放阅读计划（Open Reading Project）*
