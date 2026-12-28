/* Bindery Engine (static reader).
 *
 * Chapters are paginated ahead of time by the Bindery build engine, using
 * Paged.js only as a controlled, per-chapter layout backend.  The reader
 * loads finished page cards from `pages/`; it never executes Paged.js, never
 * fragments content in the browser and therefore cannot hit Paged.js' layout
 * crashes, reflow loops or whole-book memory blow-ups.
 *
 * Bindery itself owns chapter loading and history, the contents drawer,
 * vertical + centred page presentation, responsive page scaling, running
 * heads, folios, TOC page labels and anchor navigation.
 */
(function () {
  "use strict";

  var UI = {
    en: {
      brand: "{fmt} Explained",
      cover: "Cover",
      contents: "Contents",
      colophon: "Colophon",
      backCover: "Back cover",
      page: "p.",
      loadingKicker: "Typesetting",
      loadingNote: "Loading the pages prepared for this chapter.",
      opening: "Opening the book",
      preparing: "Preparing the pages…",
      prev: "Previous",
      next: "Next",
      prevChapter: "Previous chapter",
      nextChapter: "Next chapter",
      downloadPdf: "Download PDF",
      showContents: "Show contents",
      hideContents: "Hide contents",
      sidebarKicker: "Read the book",
      footerNote: "Pages are pre-paginated for the screen; page numbers may differ from the PDF.",
      errorKicker: "READER ERROR",
      errorTitle: "This chapter could not be typeset.",
      errorBody: "The pre-rendered pages for this chapter could not be loaded. You can try again, or read the downloaded PDF instead.",
      retry: "Try again",
      notFound: "That location was not found. Opening the start of the book.",
      bootError: "The reader could not open this book.",
      bootErrorBody: "The book configuration could not be loaded. Check your connection, then try again, or read the PDF edition."
    },
    zh: {
      brand: "{fmt} Explained",
      cover: "封面",
      contents: "目录",
      colophon: "版本记录",
      backCover: "封底",
      page: "第",
      pageSuffix: "页",
      loadingKicker: "正在排版",
      loadingNote: "正在载入这一章已排好的页面。",
      opening: "正在打开这本书",
      preparing: "正在排版…",
      prev: "上一章",
      next: "下一章",
      prevChapter: "上一章",
      nextChapter: "下一章",
      downloadPdf: "下载 PDF",
      showContents: "展开目录",
      hideContents: "收起目录",
      sidebarKicker: "开始阅读",
      footerNote: "页面为屏幕预排版；页码可能与 PDF 不同。",
      errorKicker: "阅读器错误",
      errorTitle: "这一章排版失败。",
      errorBody: "这一章预排好的页面未能载入。你可以重试，或改为阅读下载的 PDF。",
      retry: "重试",
      notFound: "没有找到这个位置，已回到书的开头。",
      bootError: "阅读器无法打开这本书。",
      bootErrorBody: "书籍配置加载失败。请检查网络后重试，或直接阅读 PDF 版本。"
    }
  };

  var state = {
    config: null,
    ui: null,
    chunks: [],
    byId: new Map(),
    anchorToChunk: new Map(),
    currentId: null,
    currentTarget: null,
    currentChunk: null,
    ready: false,
    busy: false,
    pending: null,
    pumpPromise: null,
    info: null,
    pageEls: [],
    naturalWidth: 0,
    sidebarBuilt: false,
    cache: new Map(),
    lastHref: "",
    activeAnchor: null,
    outlineAnchors: [],
    scrollQueued: false,
    errorRetry: null,
    toastTimer: null,
    currentSections: [],
    loadToken: 0,
    suppressSpyUntil: 0
  };

  var els = {};
  var THEME_MAX_SCALE = 1.2;

  function $(id) {
    return document.getElementById(id);
  }

  function qsa(sel, root) {
    return Array.prototype.slice.call((root || document).querySelectorAll(sel));
  }

  function clamp(n, lo, hi) {
    return Math.max(lo, Math.min(hi, n));
  }

  function escapeHtml(value) {
    return String(value == null ? "" : value)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function cssEscape(value) {
    if (window.CSS && typeof window.CSS.escape === "function") return window.CSS.escape(value);
    return String(value).replace(/["\\]/g, "\\$&");
  }

  function roman(n) {
    var map = [
      [1000, "m"], [900, "cm"], [500, "d"], [400, "cd"],
      [100, "c"], [90, "xc"], [50, "l"], [40, "xl"],
      [10, "x"], [9, "ix"], [5, "v"], [4, "iv"], [1, "i"]
    ];
    var out = "";
    for (var i = 0; i < map.length; i++) {
      while (n >= map[i][0]) {
        out += map[i][1];
        n -= map[i][0];
      }
    }
    return out;
  }

  function nextFrame() {
    return new Promise(function (resolve) {
      if (typeof window.requestAnimationFrame === "function") {
        window.requestAnimationFrame(function () { resolve(); });
      } else {
        window.setTimeout(resolve, 16);
      }
    });
  }

  function twoFrames() {
    return nextFrame().then(function () { return nextFrame(); });
  }

  function decodeHash() {
    var raw = window.location.hash.replace(/^#/, "");
    if (!raw) return "";
    try {
      return decodeURIComponent(raw);
    } catch (err) {
      return raw;
    }
  }

  function topbarHeight() {
    return els.topbar ? els.topbar.getBoundingClientRect().height : 58;
  }

  function isMobile() {
    return window.matchMedia("(max-width: 980px)").matches;
  }

  function prefKey() {
    return "bindery:nav";
  }

  function readNavPref() {
    try {
      return window.localStorage.getItem(prefKey());
    } catch (err) {
      return null;
    }
  }

  function saveNavPref(value) {
    try {
      window.localStorage.setItem(prefKey(), value);
    } catch (err) {
      /* private mode, storage blocked, etc. */
    }
  }

  function showToast(message) {
    if (!els.toast) return;
    els.toast.textContent = message;
    els.toast.hidden = false;
    window.clearTimeout(state.toastTimer);
    state.toastTimer = window.setTimeout(function () {
      els.toast.hidden = true;
    }, 4200);
  }

  function collectError(err, context) {
    var message = String((err && err.stack) || err || "Unknown error");
    if (!window.__bookErrors) window.__bookErrors = [];
    window.__bookErrors.push((context ? context + ": " : "") + message);
    if (window.console && console.error) console.error("[Bindery]", context || "error", err);
  }

  function cacheElements() {
    els.app = $("app");
    els.topbar = document.querySelector(".topbar");
    els.chapterCrumb = $("chapterCrumb");
    els.pageStatus = $("pageStatus");
    els.prevBtn = $("prevBtn");
    els.nextBtn = $("nextBtn");
    els.pdfLink = $("pdfLink");
    els.langLink = $("langLink");
    els.progressBar = $("progressBar");
    els.sidebar = $("sidebar");
    els.sidebarInner = $("sidebarInner");
    els.scrim = $("scrim");
    els.navToggle = $("navToggle");
    els.main = $("main");
    els.loading = $("loading");
    els.loadingKicker = $("loadingKicker");
    els.loadingTitle = $("loadingTitle");
    els.loadingNote = $("loadingNote");
    els.errorPanel = $("errorPanel");
    els.errorTitle = $("errorTitle");
    els.errorBody = $("errorBody");
    els.errorDetail = $("errorDetail");
    els.errorPdf = $("errorPdf");
    els.retryBtn = $("retryBtn");
    els.pages = $("pages");
    els.chapterPager = $("chapterPager");
    els.toast = $("toast");
  }

  /* ------------------------------------------------------------------------
   * Configuration and outline
   * ---------------------------------------------------------------------- */

  function canonicalHashFor(chunk) {
    return chunk.anchor || chunk.id;
  }

  function canonicalHashForDest(dest) {
    if (!dest) return "";
    if (dest.anchor) return dest.anchor;
    var chunk = state.byId.get(dest.chunk);
    return chunk ? canonicalHashFor(chunk) : dest.chunk;
  }

  function resolveTarget(input) {
    if (input && typeof input === "object") {
      if (input.chunk && state.byId.has(input.chunk)) {
        return { chunk: input.chunk, anchor: input.anchor || null };
      }
      if (input.anchor) input = input.anchor;
      else if (input.chunk) input = input.chunk;
      else input = "";
    }
    var key = String(input == null ? "" : input).replace(/^#/, "");
    if (!key) {
      var fallback = state.config.defaultChunk || (state.chunks[0] && state.chunks[0].id);
      return fallback ? { chunk: fallback, anchor: null } : null;
    }
    if (state.anchorToChunk.has(key)) {
      return { chunk: state.anchorToChunk.get(key), anchor: key };
    }
    if (state.byId.has(key)) return { chunk: key, anchor: null };
    return null;
  }

  function sameTarget(a, b) {
    if (!a || !b) return false;
    return a.chunk === b.chunk && (a.anchor || null) === (b.anchor || null);
  }

  function initConfig(config) {
    state.config = config;
    state.ui = UI[config.lang === "zh" || config.htmlLang === "zh-CN" ? "zh" : "en"] || UI.en;
    state.chunks = Array.isArray(config.chunks) ? config.chunks.slice() : [];
    state.byId = new Map();
    state.anchorToChunk = new Map();
    state.chunks.forEach(function (chunk, index) {
      chunk.index = index;
      state.byId.set(chunk.id, chunk);
    });
    var incomingAnchors = config.anchorToChunk || {};
    Object.keys(incomingAnchors).forEach(function (anchor) {
      if (state.byId.has(incomingAnchors[anchor])) {
        state.anchorToChunk.set(anchor, incomingAnchors[anchor]);
      }
    });
    state.chunks.forEach(function (chunk) {
      if (chunk.anchor) state.anchorToChunk.set(chunk.anchor, chunk.id);
      if (chunk.anchors) {
        Object.keys(chunk.anchors).forEach(function (anchor) {
          if (!state.anchorToChunk.has(anchor)) state.anchorToChunk.set(anchor, chunk.id);
        });
      }
    });
    state.totalPages = Number(config.totalPages) || 0;
    state.lastHref = window.location.href;
    if (config.maxPageScale) THEME_MAX_SCALE = Number(config.maxPageScale) || THEME_MAX_SCALE;
    if (config.theme && config.theme.maxPageScale) THEME_MAX_SCALE = Number(config.theme.maxPageScale) || THEME_MAX_SCALE;
  }

  function splitTitle(title) {
    var s = String(title || "");
    var parts = s.split(/\s+·\s+/);
    if (parts.length > 1) {
      return { kicker: parts.shift(), title: parts.join(" · ") };
    }
    return { kicker: "", title: s };
  }

  function fillStaticChrome() {
    var cfg = state.config;
    var ui = state.ui;
    if (els.pdfLink) {
      els.pdfLink.href = cfg.pdf || "#";
      els.pdfLink.title = ui.downloadPdf;
      els.pdfLink.textContent = "PDF";
    }
    if (els.langLink) {
      var other = cfg.otherEdition || {};
      els.langLink.href = other.href || "../";
      els.langLink.textContent = other.label || (cfg.lang === "zh" ? "English" : "中文版");
      els.langLink.title = other.title || "";
    }
    if (els.errorPdf && cfg.pdf) els.errorPdf.href = cfg.pdf;
    if (els.navToggle) {
      els.navToggle.setAttribute("aria-label", ui.hideContents);
    }
  }

  function initToggleLabels() {
    var ui = state.ui;
    if (els.navToggle) els.navToggle.setAttribute("aria-label", ui.hideContents);
    if (els.prevBtn) els.prevBtn.setAttribute("aria-label", ui.prevChapter);
    if (els.nextBtn) els.nextBtn.setAttribute("aria-label", ui.nextChapter);
    if (els.retryBtn) els.retryBtn.textContent = ui.retry;
    if (els.loadingKicker) els.loadingKicker.textContent = ui.opening;
    if (els.loadingTitle) els.loadingTitle.textContent = ui.preparing;
    if (els.loadingNote) els.loadingNote.textContent = ui.loadingNote;
    if (els.errorTitle) els.errorTitle.textContent = ui.errorTitle;
    if (els.errorBody) els.errorBody.textContent = ui.errorBody;
  }

  /* ------------------------------------------------------------------------
   * Sidebar
   * ---------------------------------------------------------------------- */

  function buildSidebar() {
    var cfg = state.config;
    var ui = state.ui;
    var toc = Array.isArray(cfg.toc) ? cfg.toc : [];
    var root = els.sidebarInner;

    var groups = [];
    var currentGroup = null;
    var currentChapter = null;
    toc.forEach(function (entry) {
      if (entry.level === 1) {
        currentChapter = null;
        var partish = entry.anchor === "part-1" || entry.anchor === "part-2" ||
          entry.anchor === "part-3" || entry.anchor === "appendices";
        currentGroup = {
          kind: partish ? "part" : "doc",
          entry: entry,
          chapters: []
        };
        groups.push(currentGroup);
      } else if (entry.level === 2) {
        var pieces = splitTitle(entry.title);
        currentChapter = {
          entry: entry,
          kicker: pieces.kicker,
          title: pieces.title,
          sections: []
        };
        if (!currentGroup) {
          currentGroup = { kind: "part", entry: null, chapters: [] };
          groups.push(currentGroup);
        }
        currentGroup.chapters.push(currentChapter);
      } else if (entry.level === 3) {
        if (currentChapter) currentChapter.sections.push(entry);
      }
    });

    var out = [];
    out.push('<div class="sidebar-head">');
    out.push('<div class="sidebar-kicker">' + escapeHtml(cfg.series || ui.sidebarKicker) + "</div>");
    out.push('<div class="sidebar-title">' + escapeHtml(cfg.title || ui.brand) + "</div>");
    if (cfg.subtitle) out.push('<div class="sidebar-sub">' + escapeHtml(cfg.subtitle) + "</div>");
    out.push("</div>");

    out.push('<nav class="sidebar-nav" aria-label="' + escapeHtml(ui.contents) + '">');
    out.push('<div class="nav-quick">');
    out.push('<a href="#prelim" data-chunk="prelim" data-nav-kind="quick">' + escapeHtml(ui.cover) + "</a>");
    out.push('<a href="#toc" data-chunk="toc" data-nav-kind="quick">' + escapeHtml(ui.contents) + "</a>");
    out.push("</div>");

    groups.forEach(function (group) {
      var entry = group.entry;
      if (group.kind === "doc" && entry) {
        var dpieces = splitTitle(entry.title);
        out.push('<div class="nav-group nav-group-doc">');
        out.push('<a class="nav-doc-link" href="#' + escapeHtml(entry.anchor) + '" data-chunk="' + escapeHtml(entry.chunk) + '" data-anchor="' + escapeHtml(entry.anchor) + '" data-nav-kind="doc">');
        if (dpieces.kicker) out.push('<span class="nav-part-kicker">' + escapeHtml(dpieces.kicker) + "</span>");
        out.push('<span class="nav-part-title">' + escapeHtml(dpieces.title) + "</span></a></div>");
        return;
      }
      out.push('<section class="nav-group nav-group-part" data-group="' + escapeHtml((entry && entry.anchor) || "") + '">');
      if (entry) {
        var ppieces = splitTitle(entry.title);
        out.push('<div class="nav-part-head"><a class="nav-part-link" href="#' + escapeHtml(entry.anchor) + '" data-chunk="' + escapeHtml(entry.chunk) + '" data-anchor="' + escapeHtml(entry.anchor) + '" data-nav-kind="part">');
        if (ppieces.kicker) out.push('<span class="nav-part-kicker">' + escapeHtml(ppieces.kicker) + "</span>");
        out.push('<span class="nav-part-title">' + escapeHtml(ppieces.title) + "</span></a></div>");
      }
      group.chapters.forEach(function (chapter) {
        var e = chapter.entry;
        out.push('<details class="nav-chapter" data-chunk="' + escapeHtml(e.chunk) + '">');
        out.push('<summary>');
        out.push('<a class="nav-chapter-link" href="#' + escapeHtml(e.anchor) + '" data-chunk="' + escapeHtml(e.chunk) + '" data-anchor="' + escapeHtml(e.anchor) + '" data-nav-kind="chapter">');
        if (chapter.kicker) out.push('<span class="nav-chapter-kicker">' + escapeHtml(chapter.kicker) + "</span>");
        out.push('<span class="nav-chapter-title">' + escapeHtml(chapter.title) + "</span></a>");
        out.push('<span class="nav-chevron" aria-hidden="true"></span>');
        out.push("</summary>");
        if (chapter.sections.length) {
          out.push('<ul class="nav-sections">');
          chapter.sections.forEach(function (section) {
            out.push('<li><a class="nav-section-link" href="#' + escapeHtml(section.anchor) + '" data-chunk="' + escapeHtml(section.chunk) + '" data-anchor="' + escapeHtml(section.anchor) + '">' + escapeHtml(section.title) + "</a></li>");
          });
          out.push("</ul>");
        }
        out.push("</details>");
      });
      out.push("</section>");
    });
    out.push("</nav>");

    var other = cfg.otherEdition || {};
    out.push('<div class="sidebar-foot">');
    out.push('<div class="foot-links">');
    if (cfg.pdf) out.push('<a href="' + escapeHtml(cfg.pdf) + '" target="_blank" rel="noopener">' + escapeHtml(cfg.pdfLabel || "PDF") + " ↗</a>");
    if (other.href) out.push('<a href="' + escapeHtml(other.href) + '">' + escapeHtml(other.label || "Other edition") + " ↗</a>");
    if (cfg.repo) out.push('<a href="' + escapeHtml(cfg.repo) + '" target="_blank" rel="noopener">Source ↗</a>');
    out.push('<a href="#colophon" data-chunk="colophon" data-nav-kind="quick">' + escapeHtml(ui.colophon) + "</a>");
    out.push("</div>");
    out.push('<div class="foot-note">' + escapeHtml(ui.footerNote) + "</div>");
    out.push('<div class="foot-meta">CC BY-NC-SA 4.0 · Bindery Engine</div>');
    out.push("</div>");

    root.innerHTML = out.join("");
    state.sidebarBuilt = true;
    state.currentSections = [];
    buildSectionIndex();
  }

  function buildSectionIndex() {
    if (!state.currentChunk) {
      state.currentSections = [];
      return;
    }
    var cid = state.currentChunk.id;
    state.currentSections = (state.config.toc || []).filter(function (entry) {
      return entry.chunk === cid && entry.level === 3;
    });
  }

  function revealInSidebar(link) {
    if (!link || !els.sidebar || isMobile()) return;
    var rect = link.getBoundingClientRect();
    var srect = els.sidebar.getBoundingClientRect();
    var head = 64;
    var foot = 88;
    var top = srect.top + head;
    var bottom = srect.bottom - foot;
    if (rect.top < top) {
      els.sidebar.scrollTop -= top - rect.top + 18;
    } else if (rect.bottom > bottom) {
      els.sidebar.scrollTop += rect.bottom - bottom + 18;
    }
  }

  function clearCurrentSection() {
    if (!els.sidebar) return;
    qsa(".nav-section-link.is-current", els.sidebar).forEach(function (el) {
      el.classList.remove("is-current");
      el.removeAttribute("aria-current");
    });
    state.activeAnchor = null;
  }

  function setCurrentSection(anchor) {
    if (state.activeAnchor === anchor) return;
    state.activeAnchor = anchor;
    if (!els.sidebar) return;
    qsa(".nav-section-link.is-current", els.sidebar).forEach(function (el) {
      el.classList.remove("is-current");
      el.removeAttribute("aria-current");
    });
    if (!anchor) return;
    var link = els.sidebar.querySelector('.nav-section-link[data-anchor="' + cssEscape(anchor) + '"]');
    if (!link) return;
    link.classList.add("is-current");
    link.setAttribute("aria-current", "location");
    var details = link.closest("details");
    if (details) details.open = true;
  }

  function setActiveNav(chunkId, anchor, opts) {
    opts = opts || {};
    if (!els.sidebar) return;
    qsa(".is-active", els.sidebar).forEach(function (el) { el.classList.remove("is-active"); });
    qsa('[aria-current="page"]', els.sidebar).forEach(function (el) { el.removeAttribute("aria-current"); });

    var link = els.sidebar.querySelector('.nav-chapter-link[data-chunk="' + cssEscape(chunkId) + '"]');
    if (link) {
      var details = link.closest("details");
      qsa("details.nav-chapter", els.sidebar).forEach(function (d) {
        d.open = d === details;
      });
      if (details) details.open = true;
      var group = link.closest(".nav-group");
      if (group) group.classList.add("is-active");
    } else {
      link = els.sidebar.querySelector('.nav-part-link[data-chunk="' + cssEscape(chunkId) + '"]') ||
        els.sidebar.querySelector('.nav-doc-link[data-chunk="' + cssEscape(chunkId) + '"]') ||
        els.sidebar.querySelector('.nav-quick [data-chunk="' + cssEscape(chunkId) + '"]') ||
        els.sidebar.querySelector('.sidebar-foot [data-chunk="' + cssEscape(chunkId) + '"]');
      if (link) {
        var grp = link.closest(".nav-group");
        if (grp) grp.classList.add("is-active");
        if (link.classList.contains("nav-part-link")) {
          qsa("details.nav-chapter", els.sidebar).forEach(function (d) { d.open = false; });
        }
      }
    }
    if (link) {
      if (link.classList.contains("nav-quick") || link.closest(".sidebar-foot")) link.classList.add("is-active");
      else if (!link.closest(".sidebar-foot")) link.classList.add("is-active");
      link.setAttribute("aria-current", "page");
    }
    if (anchor) setCurrentSection(anchor);
    else clearCurrentSection();
    if (opts.reveal && link) {
      window.requestAnimationFrame(function () { revealInSidebar(link); });
    }
  }

  /* ------------------------------------------------------------------------
   * Navigation state (drawer on mobile, collapsible on desktop)
   * ---------------------------------------------------------------------- */

  function syncNavButton() {
    if (!els.navToggle) return;
    var mobile = isMobile();
    var open = mobile
      ? document.body.classList.contains("nav-open")
      : !document.body.classList.contains("nav-closed");
    els.navToggle.setAttribute("aria-expanded", String(open));
    if (state.ui) els.navToggle.setAttribute("aria-label", open ? state.ui.hideContents : state.ui.showContents);
    if (els.scrim) {
      var showScrim = mobile && open;
      els.scrim.hidden = !showScrim;
      els.scrim.setAttribute("aria-hidden", showScrim ? "false" : "true");
    }
  }

  function initNavState() {
    document.body.classList.remove("nav-open");
    document.body.classList.remove("nav-closed");
    if (!isMobile() && readNavPref() === "closed") document.body.classList.add("nav-closed");
    syncNavButton();
  }

  function handleBreakpointChange() {
    document.body.classList.remove("nav-open");
    document.body.classList.remove("nav-closed");
    initNavState();
  }

  function toggleNav() {
    if (isMobile()) {
      document.body.classList.toggle("nav-open");
    } else {
      var wasClosed = document.body.classList.contains("nav-closed");
      document.body.classList.toggle("nav-closed");
      saveNavPref(wasClosed ? "open" : "closed");
    }
    syncNavButton();
  }

  function closeMobileNav() {
    if (isMobile() && document.body.classList.contains("nav-open")) {
      document.body.classList.remove("nav-open");
      syncNavButton();
    }
  }

  /* ------------------------------------------------------------------------
   * Chapter content and pagination
   * ---------------------------------------------------------------------- */

  function clearPagedState() {
    /* The pages are already typeset.  Only the previous chapter's DOM is
       removed; the static geometry stylesheet is a link and stays untouched. */
    if (els.pages) els.pages.replaceChildren();
    state.pageEls = [];
    state.info = null;
    state.naturalWidth = 0;
    state.activeAnchor = null;
    state.currentSections = [];
  }

  async function fetchChunk(chunk) {
    var url = chunk.pagesPath || chunk.path;
    if (state.cache.has(chunk.id)) return state.cache.get(chunk.id);
    var res = await fetch(url, { credentials: "same-origin" });
    if (!res.ok) throw new Error("Could not load " + url + " (HTTP " + res.status + ")");
    var text = await res.text();
    state.cache.set(chunk.id, text);
    return text;
  }

  function prefetchChunk(chunkId) {
    var chunk = state.byId.get(chunkId);
    if (!chunk || state.cache.has(chunkId)) return;
    fetchChunk(chunk).catch(function () { /* best effort */ });
  }

  function prefetchNeighbors(chunk) {
    var run = function () {
      var next = state.chunks[chunk.index + 1];
      var prev = state.chunks[chunk.index - 1];
      if (next) prefetchChunk(next.id);
      if (prev) prefetchChunk(prev.id);
    };
    if (typeof window.requestIdleCallback === "function") {
      window.requestIdleCallback(run, { timeout: 1200 });
    } else {
      window.setTimeout(run, 250);
    }
  }

  /* The chapter arrives as finished page cards (produced and checked at build
     time).  Hydration only collects labels, anchors and reading metadata; no
     pagination, font measurement or Paged.js code runs in the reader. */
  function hydratePages(chunk) {
    var pages = qsa(".pagedjs_page", els.pages);
    if (!pages.length) throw new Error("No pre-rendered pages for chapter " + chunk.id + ".");

    var kind = chunk.kind || "none";
    var start = chunk.start == null ? 1 : Number(chunk.start);
    var labels = pages.map(function (page, index) {
      var label = page.getAttribute("data-logical-page");
      if (label) return label;
      if (kind === "front") return roman(start + index);
      if (kind === "body") return String(start + index);
      return "";
    });
    var total = state.config.totalPages || chunk.totalPages || pages.length;
    qsa(".colophon-pages", els.pages).forEach(function (el) { el.textContent = String(total); });
    if (chunk.tocPages) {
      qsa('a.toc-page[href^="#"]', els.pages).forEach(function (a) {
        var id = a.getAttribute("href").slice(1);
        a.textContent = chunk.tocPages[id] || "";
      });
    }

    pages.forEach(function (page, index) {
      page.dataset.pageNumber = String(index + 1);
      if (!page.id) page.id = "page-" + (index + 1);
      var label = labels[index];
      page.setAttribute("aria-label", label
        ? (state.ui.page === "第" ? "第 " + label + " 页" : "Page " + label)
        : "Page " + (index + 1));
    });

    var anchors = {};
    pages.forEach(function (page, index) {
      qsa("[id]", page).forEach(function (el) {
        if (el.id && el.id.indexOf("page-") !== 0 && !(el.id in anchors)) anchors[el.id] = index;
      });
      qsa("[data-id]", page).forEach(function (el) {
        var id = el.getAttribute("data-id");
        if (id && !(id in anchors)) anchors[id] = index;
      });
    });
    /* Paged.js 0.5.0 sometimes drops the in-heading anchor span at a page
       boundary but keeps data-id="<anchor>-heading" on the heading element.
       Expose the usual anchor id through that alias. */
    Object.keys(anchors).forEach(function (id) {
      if (id.length > 8 && id.slice(-8) === "-heading") {
        var base = id.slice(0, -8);
        if (!(base in anchors)) anchors[base] = anchors[id];
      }
    });

    state.pageEls = pages;
    qsa('a[href^="http"]', els.pages).forEach(function (a) {
      a.setAttribute("target", "_blank");
      a.setAttribute("rel", "noopener noreferrer");
    });
    state.naturalWidth = pages[0].getBoundingClientRect().width || 665;
    if (!state.naturalWidth) state.naturalWidth = 665;
    state.info = {
      pages: pages.length,
      removedBlankPages: 0,
      labels: labels,
      engine: "bindery-static-2",
      chunk: {
        id: chunk.id,
        kind: kind,
        start: start,
        title: chunk.title,
        anchor: chunk.anchor || chunk.id
      },
      anchors: anchors,
      errors: (window.__bookErrors || []).slice(),
      generatedAt: new Date().toISOString()
    };
    window.__bookInfo = state.info;
    window.__bookPaged = {
      engine: "bindery-static-2",
      total: pages.length,
      pages: pages.length
    };
    return state.info;
  }

  function beginLoading(chunk, dest) {
    state.ready = false;
    state.currentId = chunk.id;
    state.currentChunk = chunk;
    state.currentTarget = dest || { chunk: chunk.id, anchor: null };
    document.documentElement.dataset.readerState = "loading";
    document.documentElement.dataset.bookPaged = "false";
    clearPagedState();
    els.pages.style.setProperty("--reader-zoom", "1");
    els.loading.hidden = false;
    els.errorPanel.hidden = true;
    els.errorDetail.hidden = true;
    els.loadingKicker.textContent = state.ui.loadingKicker;
    els.loadingTitle.textContent = chunk.title;
    els.loadingNote.textContent = state.ui.loadingNote;
    els.main.setAttribute("aria-busy", "true");
    els.pages.setAttribute("aria-busy", "true");
    els.pageStatus.textContent = "";
    els.progressBar.style.width = "0%";
    updateChrome(chunk);
    els.chapterPager.hidden = true;
    els.chapterPager.replaceChildren();
    window.scrollTo({ top: 0, left: 0, behavior: "auto" });
  }

  function showError(err) {
    state.ready = false;
    document.documentElement.dataset.readerState = "error";
    els.loading.hidden = true;
    els.errorPanel.hidden = false;
    els.errorTitle.textContent = state.ui.errorTitle;
    els.errorBody.textContent = state.ui.errorBody;
    els.errorDetail.hidden = false;
    els.errorDetail.textContent = String((err && err.message) || err || "Unknown error");
    els.main.setAttribute("aria-busy", "false");
    els.pages.setAttribute("aria-busy", "false");
  }

  function updateChrome(chunk) {
    var cfg = state.config;
    var ui = state.ui;
    document.title = chunk.title + " — " + cfg.title;
    if (els.chapterCrumb) els.chapterCrumb.textContent = chunk.title;
    var prev = state.chunks[chunk.index - 1] || null;
    var next = state.chunks[chunk.index + 1] || null;
    if (els.prevBtn) {
      els.prevBtn.disabled = !prev;
      els.prevBtn.setAttribute("aria-label", prev ? ui.prevChapter + ": " + prev.title : ui.prevChapter);
      els.prevBtn.title = prev ? ui.prev + ": " + prev.title + " (←)" : ui.prevChapter;
    }
    if (els.nextBtn) {
      els.nextBtn.disabled = !next;
      els.nextBtn.setAttribute("aria-label", next ? ui.nextChapter + ": " + next.title : ui.nextChapter);
      els.nextBtn.title = next ? ui.next + ": " + next.title + " (→)" : ui.nextChapter;
    }
    renderPager(prev, next);
  }

  function renderPager(prev, next) {
    if (!els.chapterPager) return;
    if (!prev && !next) {
      els.chapterPager.hidden = true;
      els.chapterPager.replaceChildren();
      return;
    }
    var ui = state.ui;
    function anchorFor(chunk) {
      return "#" + canonicalHashFor(chunk);
    }
    var html = "";
    if (prev) {
      html += '<a class="pager-card pager-prev" href="' + escapeHtml(anchorFor(prev)) + '">' +
        '<span class="pager-kicker">← ' + escapeHtml(ui.prev) + "</span>" +
        '<span class="pager-title">' + escapeHtml(prev.title) + "</span></a>";
    } else {
      html += '<span class="pager-card pager-prev pager-empty" aria-hidden="true"></span>';
    }
    if (next) {
      html += '<a class="pager-card pager-next" href="' + escapeHtml(anchorFor(next)) + '">' +
        '<span class="pager-kicker">' + escapeHtml(ui.next) + " →</span>" +
        '<span class="pager-title">' + escapeHtml(next.title) + "</span></a>";
    } else {
      html += '<span class="pager-card pager-next pager-empty" aria-hidden="true"></span>';
    }
    html += '<div class="pager-foot"><a href="#toc">↑ ' + escapeHtml(ui.contents) + "</a></div>";
    els.chapterPager.innerHTML = html;
    els.chapterPager.hidden = false;
  }

  function applyScale() {
    if (!state.ready || !state.pageEls.length || !els.pages) return;
    var stage = els.pages;
    var natural = state.naturalWidth;
    if (!natural) return;
    var cs = window.getComputedStyle(stage);
    var pl = parseFloat(cs.paddingLeft) || 0;
    var pr = parseFloat(cs.paddingRight) || 0;
    var avail = Math.max(1, stage.clientWidth - pl - pr);
    var scale = clamp(avail / natural, 0.24, THEME_MAX_SCALE);
    stage.style.setProperty("--reader-zoom", scale.toFixed(4));
  }

  async function loadChunk(dest) {
    var chunk = state.byId.get(dest.chunk);
    if (!chunk) throw new Error("Unknown chapter: " + dest.chunk);
    var token = ++state.loadToken;
    beginLoading(chunk, dest);
    try {
      var html = await fetchChunk(chunk);
      if (token !== state.loadToken) return null;
      /* Pre-rendered page cards: no Paged.js runtime, no layout loop and no
         in-browser fragmentation.  This is the crash-resistant reading path. */
      els.pages.innerHTML = html;
      if (token !== state.loadToken) return null;
      hydratePages(chunk);
      buildSectionIndex();
      state.ready = true;
      document.documentElement.dataset.readerState = "ready";
      document.documentElement.dataset.bookPaged = "true";
      els.loading.hidden = true;
      els.errorPanel.hidden = true;
      els.errorDetail.hidden = true;
      els.main.setAttribute("aria-busy", "false");
      els.pages.setAttribute("aria-busy", "false");
      els.pages.setAttribute("data-chapter", chunk.id);
      updateChrome(chunk);
      setActiveNav(chunk.id, dest.anchor || null, { reveal: true });
      applyScale();
      await twoFrames();
      if (token !== state.loadToken) return null;
      scrollToDest(dest, { smooth: false });
      updateScrollUI(true);
      prefetchNeighbors(chunk);
      window.dispatchEvent(new CustomEvent("bindery:ready", {
        detail: { chunk: chunk.id, anchor: dest.anchor || null, pages: state.info.pages }
      }));
      return state.info;
    } catch (err) {
      if (token !== state.loadToken) return null;
      collectError(err, "chapter " + chunk.id);
      showError(err);
      return null;
    }
  }

  function pump() {
    if (state.pumpPromise) return state.pumpPromise;
    state.busy = true;
    state.pumpPromise = (async function () {
      try {
        while (state.pending) {
          var dest = state.pending;
          state.pending = null;
          await loadChunk(dest);
        }
      } finally {
        state.busy = false;
        state.pumpPromise = null;
      }
    })();
    return state.pumpPromise;
  }

  function updateHistory(dest, mode) {
    if (!mode) return;
    var hash = canonicalHashForDest(dest);
    if (!hash) return;
    var target = "#" + hash;
    if (window.location.hash === target) {
      state.lastHref = window.location.href;
      return;
    }
    var fn = mode === "replace" ? "replaceState" : "pushState";
    try {
      window.history[fn]({ chunk: dest.chunk, anchor: dest.anchor || null }, "", target);
      state.lastHref = window.location.href;
    } catch (err) {
      /* file:// or restricted history; the reader still works */
    }
  }

  function open(target, opts) {
    opts = opts || {};
    if (opts.history === "push" || opts.history === "replace") {
      /* Update URL immediately so the address bar and history reflect intent. */
      var pre = resolveTarget(target);
      if (pre) updateHistory(pre, opts.history);
    }
    var dest = resolveTarget(target);
    if (!dest) {
      showToast(state.ui.notFound);
      var fallback = resolveTarget(null);
      if (!fallback) return Promise.resolve(null);
      updateHistory(fallback, "replace");
      state.pending = fallback;
      return pump().then(function () { return state.info; });
    }
    if (state.ready && !state.busy && state.currentId === dest.chunk) {
      state.currentTarget = dest;
      setActiveNav(dest.chunk, dest.anchor || null, { reveal: false });
      scrollToDest(dest, { smooth: false });
      updateScrollUI(true);
      if (isMobile()) closeMobileNav();
      return Promise.resolve(state.info);
    }
    if (state.pending && sameTarget(state.pending, dest)) {
      return pump().then(function () { return state.info; });
    }
    state.pending = dest;
    if (isMobile()) closeMobileNav();
    return pump().then(function () { return state.info; });
  }

  function sourceIsCurrent(dest) {
    return !!(state.ready && state.currentId === dest.chunk);
  }

  function handleLocationChange() {
    if (window.location.href === state.lastHref) return;
    state.lastHref = window.location.href;
    var hash = decodeHash();
    var dest = resolveTarget(hash || null);
    if (!dest) {
      showToast(state.ui.notFound);
      open(null, { history: "replace" });
      return;
    }
    open(dest, { history: null });
  }

  /* ------------------------------------------------------------------------
   * Anchors and scrolling
   * ---------------------------------------------------------------------- */

  function topbarProbe() {
    return topbarHeight() + Math.min(105, Math.max(58, window.innerHeight * 0.17));
  }

  function anchorElement(anchor) {
    if (!anchor || !els.pages) return null;
    var el = document.getElementById(anchor);
    if (el && els.pages.contains(el)) return el;
    el = els.pages.querySelector('[data-id="' + cssEscape(anchor) + '"]');
    if (el) return el;
    var heading = anchor + "-heading";
    el = document.getElementById(heading);
    if (el && els.pages.contains(el)) return el;
    return els.pages.querySelector('[data-id="' + cssEscape(heading) + '"]');
  }

  function locateAnchor(anchor) {
    if (!anchor || !els.pages) return null;
    var target = anchorElement(anchor);
    if (!target && state.info && state.info.anchors && state.info.anchors[anchor] != null) {
      target = state.pageEls[state.info.anchors[anchor]] || null;
    }
    if (!target) return null;
    var page = target.closest ? target.closest(".pagedjs_page") : null;
    return { target: target, page: page || target };
  }

  function scrollToDest(dest, opts) {
    opts = opts || {};
    state.suppressSpyUntil = window.performance ? window.performance.now() + 320 : Date.now() + 320;
    if (!dest || !dest.anchor) {
      window.scrollTo({ top: 0, left: 0, behavior: "auto" });
      clearCurrentSection();
      return;
    }
    var found = locateAnchor(dest.anchor);
    if (!found) {
      window.scrollTo({ top: 0, left: 0, behavior: "auto" });
      clearCurrentSection();
      return;
    }
    /* Align the whole page, not the heading: page margins, running heads and
       the page card must stay visible.  The target section is highlighted
       explicitly and scroll-spy resumes on the next user scroll. */
    var page = found.page;
    var rect = page.getBoundingClientRect();
    var y = rect.top + window.scrollY - topbarHeight() - 18;
    window.scrollTo({ top: Math.max(0, y), left: 0, behavior: "auto" });
    setCurrentSection(dest.anchor);
  }

  function scrollToAnchor(anchor) {
    var dest = { chunk: state.currentId, anchor: anchor || null };
    scrollToDest(dest, { smooth: false });
    setCurrentSection(anchor || null);
  }

  function pageAtViewport() {
    if (!state.pageEls.length) return null;
    var probe = topbarProbe();
    var first = state.pageEls[0].getBoundingClientRect();
    if (probe < first.top) return { index: 0, page: state.pageEls[0] };
    for (var i = 0; i < state.pageEls.length; i++) {
      var rect = state.pageEls[i].getBoundingClientRect();
      if (rect.top <= probe && rect.bottom > probe) return { index: i, page: state.pageEls[i] };
    }
    var last = state.pageEls[state.pageEls.length - 1];
    return { index: state.pageEls.length - 1, page: last };
  }

  function computeCurrentAnchor() {
    if (!state.currentSections.length || !els.pages) return null;
    var probe = topbarProbe() + 18;
    var current = null;
    for (var i = 0; i < state.currentSections.length; i++) {
      var entry = state.currentSections[i];
      var el = anchorElement(entry.anchor);
      if (!el) continue;
      var rect = el.getBoundingClientRect();
      if (rect.top <= probe) current = entry.anchor;
      else break;
    }
    return current;
  }

  function updateScrollUI(force) {
    if (!state.ready || !state.pageEls.length) return;
    var max = document.documentElement.scrollHeight - window.innerHeight;
    var y = clamp(window.scrollY, 0, Math.max(1, max));
    var pct = max > 0 ? (y / max) * 100 : 0;
    if (els.progressBar) els.progressBar.style.width = pct.toFixed(2) + "%";

    var at = pageAtViewport();
    if (at && els.pageStatus) {
      var label = at.page.getAttribute("data-logical-page") || "";
      if (label) {
        els.pageStatus.textContent = state.ui.page === "第"
          ? "第 " + label + " 页"
          : "p. " + label;
      } else if (state.currentChunk) {
        if (state.currentChunk.id === "prelim") els.pageStatus.textContent = state.ui.cover;
        else if (state.currentChunk.id === "backcover") els.pageStatus.textContent = state.ui.backCover;
        else els.pageStatus.textContent = "";
      }
    }
    var anchor = (window.performance && window.performance.now() < state.suppressSpyUntil)
      ? state.activeAnchor
      : computeCurrentAnchor();
    if (force || anchor !== state.activeAnchor) setCurrentSection(anchor);
  }

  function queueScrollUI() {
    if (state.scrollQueued) return;
    state.scrollQueued = true;
    window.requestAnimationFrame(function () {
      state.scrollQueued = false;
      updateScrollUI(false);
    });
  }

  /* ------------------------------------------------------------------------
   * Event wiring
   * ---------------------------------------------------------------------- */

  function handleInternalLink(href) {
    if (!href) return null;
    if (href.charAt(0) === "#") return href.slice(1) || "";
    var m = href.match(/(?:^|\/)([A-Za-z0-9_-]+)\.html#(.+)$/);
    if (m) return m[2];
    return null;
  }

  function bindEvents() {
    document.addEventListener("click", function (ev) {
      var a = ev.target.closest ? ev.target.closest("a[href]") : null;
      if (!a || !els.app || !els.app.contains(a)) return;
      var href = a.getAttribute("href") || "";
      if (a.id === "pdfLink" || a.id === "errorPdf" || a.id === "langLink" || a.classList.contains("brand")) return;
      var hash = handleInternalLink(href);
      if (hash === null) return;
      ev.preventDefault();
      if (!hash) return;
      open(hash, { history: "push" });
    });

    window.addEventListener("popstate", handleLocationChange);
    window.addEventListener("hashchange", handleLocationChange);

    if (els.prevBtn) {
      els.prevBtn.addEventListener("click", function () {
        if (els.prevBtn.disabled || !state.currentChunk) return;
        var prev = state.chunks[state.currentChunk.index - 1];
        if (prev) open(canonicalHashFor(prev), { history: "push" });
      });
    }
    if (els.nextBtn) {
      els.nextBtn.addEventListener("click", function () {
        if (els.nextBtn.disabled || !state.currentChunk) return;
        var next = state.chunks[state.currentChunk.index + 1];
        if (next) open(canonicalHashFor(next), { history: "push" });
      });
    }
    if (els.retryBtn) {
      els.retryBtn.addEventListener("click", function () {
        open(state.currentTarget || state.currentId || null, { history: null });
      });
    }
    if (els.navToggle) els.navToggle.addEventListener("click", toggleNav);
    if (els.scrim) els.scrim.addEventListener("click", closeMobileNav);

    document.addEventListener("keydown", function (ev) {
      if (ev.key === "Escape") {
        if (isMobile() && document.body.classList.contains("nav-open")) {
          closeMobileNav();
          return;
        }
      }
      if (ev.defaultPrevented || ev.altKey || ev.ctrlKey || ev.metaKey || ev.shiftKey) return;
      if (ev.key !== "ArrowLeft" && ev.key !== "ArrowRight") return;
      var target = ev.target;
      if (target && target.closest && target.closest("input, textarea, select, button, a, summary, [contenteditable='true']")) return;
      if (!state.ready || !state.currentChunk) return;
      var step = ev.key === "ArrowLeft" ? -1 : 1;
      var next = state.chunks[state.currentChunk.index + step];
      if (!next) return;
      ev.preventDefault();
      open(canonicalHashFor(next), { history: "push" });
    });

    document.addEventListener("pointerover", function (ev) {
      var a = ev.target.closest ? ev.target.closest("a[data-chunk]") : null;
      if (!a) return;
      var cid = a.getAttribute("data-chunk");
      if (cid) prefetchChunk(cid);
    });
    document.addEventListener("focusin", function (ev) {
      var a = ev.target.closest ? ev.target.closest("a[data-chunk]") : null;
      if (!a) return;
      var cid = a.getAttribute("data-chunk");
      if (cid) prefetchChunk(cid);
    });

    window.addEventListener("scroll", queueScrollUI, { passive: true });
    window.addEventListener("resize", function () {
      applyScale();
      queueScrollUI();
    });
    if (window.matchMedia) {
      var mq = window.matchMedia("(max-width: 980px)");
      if (mq.addEventListener) mq.addEventListener("change", handleBreakpointChange);
      else if (mq.addListener) mq.addListener(handleBreakpointChange);
    }
    if (window.ResizeObserver) {
      var ro = new window.ResizeObserver(function () {
        if (!state.ready) return;
        applyScale();
        queueScrollUI();
      });
      ro.observe(els.pages);
    }
  }

  function setupErrorMapping() {
    window.__bookErrors = window.__bookErrors || [];
    window.addEventListener("error", function (e) {
      window.__bookErrors.push(String((e && (e.message || e.error)) || e));
    });
    window.addEventListener("unhandledrejection", function (e) {
      window.__bookErrors.push("rejection: " + String(e && e.reason));
    });
  }

  function showBootError(err) {
    setupErrorMapping();
    cacheElements();
    if (els.loading) els.loading.hidden = true;
    if (els.errorPanel) els.errorPanel.hidden = false;
    if (els.errorTitle) els.errorTitle.textContent = (state.ui && state.ui.bootError) || "The reader could not open this book.";
    if (els.errorBody) els.errorBody.textContent = (state.ui && state.ui.bootErrorBody) || "The book configuration could not be loaded.";
    if (els.errorDetail) {
      els.errorDetail.hidden = false;
      els.errorDetail.textContent = String((err && err.message) || err || "Unknown error");
    }
    if (els.retryBtn) {
      els.retryBtn.textContent = "Retry";
      els.retryBtn.addEventListener("click", function () { window.location.reload(); });
    }
    document.documentElement.dataset.readerState = "error";
    collectError(err, "boot");
  }

  async function boot() {
    setupErrorMapping();
    cacheElements();
    try {
      var res = await fetch("book.json", { cache: "no-store" });
      if (!res.ok) throw new Error("book.json: HTTP " + res.status);
      var config = await res.json();
      initConfig(config);
      initToggleLabels();
      fillStaticChrome();
      buildSidebar();
      initNavState();
      bindEvents();
      window.Bindery = {
        version: "2.0.0",
        open: function (target, opts) {
          return open(target == null ? (decodeHash() || null) : target, Object.assign({ history: null }, opts || {}));
        },
        info: function () { return state.info; },
        chunks: function () { return state.chunks.map(function (c) { return c.id; }); }
      };
      var hash = decodeHash();
      var initial = resolveTarget(hash || null);
      if (!initial) {
        showToast(state.ui.notFound);
        initial = resolveTarget(null);
        updateHistory(initial, "replace");
      } else if (!hash) {
        updateHistory(initial, "replace");
      }
      state.lastHref = window.location.href;
      state.pending = initial;
      await pump();
      window.dispatchEvent(new CustomEvent("bindery:boot"));
    } catch (err) {
      showBootError(err);
    }
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", boot);
  } else {
    boot();
  }
})();
