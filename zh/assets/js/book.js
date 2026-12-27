/* Runtime helpers for the browser edition.
 *
 * Full-document mode (book/dist/index.html for source inspection) and chunked
 * mode (book/build/chunks/*.html used for the PDF) share the same post-layout
 * enhancement: prune Paged.js empty wrapper pages, fill TOC page numbers, and
 * add page headers and folios. Chunked mode receives its page start and TOC
 * map from window.__BOOK_CHUNK__.
 */
(function () {
  "use strict";

  var enhanced = false;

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

  function addChrome(page, label, leftText, running) {
    page.setAttribute("data-logical-page", label);

    var chrome = document.createElement("div");
    chrome.className = "page-chrome";
    chrome.setAttribute("aria-hidden", "true");
    var left = document.createElement("span");
    left.className = "ph-left";
    left.textContent = leftText;
    var right = document.createElement("span");
    right.className = "ph-right";
    right.textContent = running;
    chrome.appendChild(left);
    chrome.appendChild(right);
    page.appendChild(chrome);

    var folio = document.createElement("div");
    folio.className = "page-folio";
    folio.setAttribute("aria-hidden", "true");
    folio.textContent = label;
    page.appendChild(folio);
  }

  function enhance() {
    if (enhanced) return;
    var pages = Array.prototype.slice.call(document.querySelectorAll(".pagedjs_page"));
    if (!pages.length) return;
    enhanced = true;

    /* Paged.js 0.5 sometimes leaves empty wrapper pages behind when a
       full-page named page starts immediately after another named page.
       Those wrappers contain no readable or visual content; the actual page
       is emitted after them in full. Drop only truly empty pages. */
    var removedBlank = 0;
    pages = pages.filter(function (page) {
      var content = page.querySelector(".pagedjs_page_content");
      var text = content ? content.innerText.replace(/\u200b/g, "").trim() : "";
      var visual = content
        ? content.querySelector("img, svg, canvas, video, iframe, hr")
        : null;
      if (!text && !visual) {
        page.remove();
        removedBlank += 1;
        return false;
      }
      return true;
    });
    pages.forEach(function (page, i) {
      page.dataset.pageNumber = String(i + 1);
      page.id = "page-" + (i + 1);
      page.setAttribute("aria-label", "第 " + (i + 1) + " 页");
    });

    var chunk = window.__BOOK_CHUNK__ || null;
    if (chunk) {
      var labels = pages.map(function (_page, i) {
        if (chunk.kind === "front") return roman((chunk.start || 1) + i);
        if (chunk.kind === "body") return String((chunk.start || 1) + i);
        return "";
      });
      var total = (chunk.totalPages === undefined || chunk.totalPages === null)
        ? pages.length : chunk.totalPages;
      document.querySelectorAll(".colophon-pages").forEach(function (el) {
        el.textContent = String(total);
      });
      document.querySelectorAll('a.toc-page[href^="#"]').forEach(function (a) {
        var id = a.getAttribute("href").slice(1);
        a.textContent = chunk.tocPages && chunk.tocPages[id] ? chunk.tocPages[id] : "";
      });

      var runningChunk = "";
      pages.forEach(function (page, i) {
        var titleEl = page.querySelector(
          ".chapter-title .title-text, .front-title .title-text, .toc-title .title-text"
        );
        if (titleEl) runningChunk = titleEl.textContent.replace(/\s+/g, " ").trim();
        if (!labels[i]) return;
        page.setAttribute("data-logical-page", labels[i]);
        if (page.querySelector(".part-opener")) return;
        if (page.querySelector(".colophon")) return;
        if (page.querySelector(".backcover")) return;
        addChrome(
          page, labels[i],
          chunk.kind === "front" ? "{fmt} EXPLAINED  /  FRONT MATTER" : "{fmt} EXPLAINED",
          runningChunk
        );
      });

      document.documentElement.dataset.bookPaged = "true";
      window.__bookInfo = {
        pages: pages.length,
        removedBlankPages: removedBlank,
        labels: labels,
        chunk: chunk,
        title: document.title,
        generatedAt: new Date().toISOString()
      };
      return;
    }

    /* Legacy full-document mode. */
    document.querySelectorAll(".colophon-pages").forEach(function (el) {
      el.textContent = String(pages.length);
    });
    var anchors = Object.create(null);
    pages.forEach(function (page, i) {
      page.querySelectorAll("[id]").forEach(function (el) {
        if (anchors[el.id] === undefined) anchors[el.id] = i;
      });
    });

    var part1Index = anchors["part-1"];
    if (part1Index === undefined) part1Index = pages.length;
    var frontStart = anchors["preface"];
    if (frontStart === undefined) {
      frontStart = pages.findIndex(function (p) {
        return p.classList.contains("pagedjs_front_page");
      });
    }
    if (frontStart < 0) frontStart = 0;
    var backStart = pages.findIndex(function (p) {
      return !!p.querySelector(".backcover");
    });
    if (backStart < 0) backStart = pages.length;

    function labelFor(i) {
      if (i >= frontStart && i < part1Index) return roman(i - frontStart + 1);
      if (i >= part1Index && i < backStart) return String(i - part1Index + 1);
      return "";
    }

    document.querySelectorAll('a.toc-page[href^="#"]').forEach(function (a) {
      var id = a.getAttribute("href").slice(1);
      var idx = anchors[id];
      if (idx !== undefined) a.textContent = labelFor(idx);
    });

    var running = "";
    pages.forEach(function (page, i) {
      var titleEl = page.querySelector(
        ".chapter-title .title-text, .front-title .title-text, .toc-title .title-text"
      );
      if (titleEl) running = titleEl.textContent.replace(/\s+/g, " ").trim();
      if (i < frontStart) return;
      if (i >= backStart) return;
      if (page.querySelector(".part-opener")) return;
      if (page.querySelector(".colophon")) return;
      var label = labelFor(i);
      if (!label) return;
      addChrome(page, label,
        i < part1Index ? "{fmt} EXPLAINED  /  FRONT MATTER" : "{fmt} EXPLAINED", running);
    });

    document.documentElement.dataset.bookPaged = "true";
    window.__bookInfo = {
      pages: pages.length,
      removedBlankPages: removedBlank,
      frontStart: frontStart,
      part1Index: part1Index,
      backStart: backStart,
      title: document.title,
      generatedAt: new Date().toISOString()
    };
  }

  window.__bookEnhance = enhance;

  if (document.documentElement.dataset.paged === "done") {
    enhance();
  } else {
    var observer = new MutationObserver(function () {
      if (document.documentElement.dataset.paged === "done") {
        observer.disconnect();
        enhance();
      }
    });
    observer.observe(document.documentElement, {
      attributes: true,
      attributeFilter: ["data-paged"]
    });
  }
})();
