// Theme, search and keys. Everything else on the pages works without this.
(function () {
  "use strict";
  var root = document.documentElement;

  // ---- Light and dark ----
  var button = document.getElementById("theme");
  var system = matchMedia("(prefers-color-scheme: dark)");
  function dark() {
    return root.dataset.theme ? root.dataset.theme === "dark" : system.matches;
  }
  function label() {
    button.textContent = dark() ? "Light" : "Dark";
    button.setAttribute("aria-label", dark() ? "Use light colours" : "Use dark colours");
  }
  button.addEventListener("click", function () {
    root.dataset.theme = dark() ? "light" : "dark";
    // Remember only a choice that differs from the system's.
    try {
      if (dark() === system.matches) { localStorage.removeItem("book-theme"); delete root.dataset.theme; }
      else localStorage.setItem("book-theme", root.dataset.theme);
    } catch (e) { /* private window: the choice lasts for this page */ }
    label();
  });
  system.addEventListener("change", label);
  label();

  // ---- A link to folded code or answers opens the fold; printing opens all ----
  function reveal() {
    var target = location.hash && document.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (target && target.classList.contains("folded")) target.querySelector("details").open = true;
    if (target && target.tagName === "DETAILS") target.open = true;
  }
  addEventListener("hashchange", reveal);
  reveal();
  addEventListener("beforeprint", function () {
    document.querySelectorAll("main details").forEach(function (d) { d.open = true; });
  });
  var here = document.querySelector('.side > details a[aria-current="page"]');
  if (here && here.offsetTop > innerHeight - 160) here.scrollIntoView({ block: "center" });

  // ---- Search ----
  // The index is a script, because pages opened from disk may not fetch files.
  var dialog = document.getElementById("search");
  var input = document.getElementById("search-text");
  var state = document.getElementById("search-state");
  var results = document.getElementById("search-results");
  var rows = null;

  function fold(text) {          // one character stays one character
    return text.toLowerCase().replace(/[‘’]/g, "'").replace(/[“”]/g, '"').replace(/\u00a0/g, " ");
  }
  function load() {
    if (rows) return;
    var script = document.createElement("script");
    script.src = "assets/search-index.js";
    script.onload = function () {
      rows = window.BOOK_INDEX.map(function (r) {
        return { url: r[0], chapter: r[1], heading: r[2], text: r[3], code: r[4],
                 inChapter: fold(r[1]), inHeading: fold(r[2]), inText: fold(r[3]) };
      });
      search();
    };
    script.onerror = function () { state.textContent = "The search index is missing. Build the book again."; };
    document.head.appendChild(script);
  }
  function count(text, word) {
    var n = 0, at = -1;
    while (n < 8 && (at = text.indexOf(word, at + 1)) >= 0) n++;
    return n;
  }
  function score(row, words) {
    var total = 0;
    for (var i = 0; i < words.length; i++) {
      var word = words[i];
      var s = (row.inHeading.indexOf(word) >= 0 ? 12 : 0) + count(row.inText, word);
      if (row.inChapter.indexOf(word) >= 0) s += row.heading ? 4 : 30;
      if (!s) return 0;
      total += s;
    }
    if (words.length > 1 && row.inText.indexOf(words.join(" ")) >= 0) total += 20;
    return row.code ? total / 3 : total;
  }
  function marked(parent, text, words) {
    var folded = fold(text), at = 0;
    while (at < text.length) {
      var next = -1, length = 0;
      words.forEach(function (w) {
        var p = folded.indexOf(w, at);
        if (p >= 0 && (next < 0 || p < next)) { next = p; length = w.length; }
      });
      if (next < 0) break;
      parent.append(text.slice(at, next));
      var mark = document.createElement("mark");
      mark.textContent = text.slice(next, next + length);
      parent.append(mark);
      at = next + length;
    }
    parent.append(text.slice(at));
  }
  function search() {
    if (!rows) { state.textContent = "Loading"; return; }
    var words = fold(input.value).split(/\s+/).filter(Boolean);
    results.textContent = "";
    if (!words.length) { state.textContent = "All words must occur in the same section."; return; }
    var found = rows.map(function (r) { return { row: r, score: score(r, words) }; })
      .filter(function (f) { return f.score > 0; })
      .sort(function (a, b) { return b.score - a.score; });
    state.textContent = found.length === 0 ? "Nothing found. Try fewer or shorter words." :
      found.length === 1 ? "1 section" : found.length + " sections" + (found.length > 30 ? ", the best 30 shown" : "");
    found.slice(0, 30).forEach(function (f) {
      var row = f.row, item = document.createElement("li"), link = document.createElement("a");
      link.href = row.url;
      var title = document.createElement("strong");
      title.textContent = row.chapter;
      link.append(title);
      if (row.heading) {
        var part = document.createElement(row.code ? "code" : "span");
        part.textContent = row.heading;
        link.append(" ", part);
      }
      var first = Math.min.apply(null, words.map(function (w) {
        var p = row.inText.indexOf(w); return p < 0 ? Infinity : p;
      }));
      if (first === Infinity) first = 0;
      var from = first < 60 ? 0 : row.text.indexOf(" ", first - 60) + 1;
      if (from > first) from = first;
      var line = document.createElement("span");
      line.className = row.code ? "snippet mono" : "snippet";
      marked(line, (from ? "… " : "") + row.text.slice(from, from + 180), words);
      link.append(line);
      item.append(link);
      results.append(item);
    });
  }
  function open() {
    load();
    if (!dialog.open) dialog.showModal();
    input.select();
    search();
  }
  document.getElementById("search-open").addEventListener("click", open);
  input.addEventListener("input", search);
  dialog.addEventListener("click", function (e) {
    if (e.target === dialog || e.target.closest("a")) dialog.close();
  });
  dialog.addEventListener("keydown", function (e) {
    var links = Array.prototype.slice.call(results.querySelectorAll("a"));
    var at = links.indexOf(document.activeElement);
    if (e.key === "Enter" && document.activeElement === input) {
      e.preventDefault();
      if (links[0]) links[0].click();
    } else if (e.key === "ArrowDown" && links.length) {
      e.preventDefault();
      links[Math.min(at + 1, links.length - 1)].focus();
    } else if (e.key === "ArrowUp" && at >= 0) {
      e.preventDefault();
      (at ? links[at - 1] : input).focus();
    }
  });

  // ---- Keys ----
  document.addEventListener("keydown", function (e) {
    if (e.ctrlKey || e.metaKey || e.altKey || dialog.open) return;
    if (e.target.closest("input, textarea, select")) return;
    if (e.key === "/") { e.preventDefault(); open(); return; }
    if (e.key === "c") { location.href = "index.html#contents"; return; }
    // Inside a listing or table the arrows scroll it sideways.
    if (e.target.closest("pre, .table, .formula, .math")) return;
    var way = e.key === "ArrowLeft" ? "prev" : e.key === "ArrowRight" ? "next" : null;
    var link = way && document.querySelector('.turn a[rel="' + way + '"]');
    if (link) location.href = link.href;
  });
})();
