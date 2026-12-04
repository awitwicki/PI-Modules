// Landing page logic: copy button, sky chart, module list from catalog.json.
// No dependencies and no requests to other sites.
(function () {
  "use strict";

  // ---- copy the repository address --------------------------------------
  var input = document.getElementById("repo-url");
  var button = document.getElementById("copy-url");
  var timer;
  function confirmCopy(ok) {
    button.textContent = ok ? button.dataset.done : "Press Ctrl+C or Cmd+C";
    button.classList.toggle("done", ok);
    clearTimeout(timer);
    timer = setTimeout(function () {
      button.textContent = button.dataset.idle;
      button.classList.remove("done");
    }, 2500);
  }
  button.addEventListener("click", function () {
    input.focus();
    input.select();
    if (navigator.clipboard && window.isSecureContext) {
      navigator.clipboard.writeText(input.value).then(function () { confirmCopy(true); }, function () { confirmCopy(legacyCopy()); });
    } else {
      confirmCopy(legacyCopy());
    }
  });
  function legacyCopy() {
    try { return document.execCommand("copy"); } catch (e) { return false; }
  }
  input.addEventListener("focus", function () { input.select(); });

  // ---- sky chart ---------------------------------------------------------
  // A plotted star field with a coordinate grid, the same on every visit:
  // the generator is seeded, like the tools on this page.
  var canvas = document.querySelector(".chart");
  function drawChart() {
    var box = canvas.getBoundingClientRect();
    var dpr = Math.min(window.devicePixelRatio || 1, 2);
    var w = Math.max(1, Math.round(box.width)), h = Math.max(1, Math.round(box.height));
    canvas.width = w * dpr; canvas.height = h * dpr;
    var c = canvas.getContext("2d");
    c.scale(dpr, dpr);
    var seed = 20261204;
    function rnd() { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 4294967296; }

    // grid: lines of right ascension converge slightly, declination arcs bend
    c.strokeStyle = "rgba(111, 208, 200, 0.13)";
    c.lineWidth = 1;
    var step = 150, x, y;
    for (x = -step; x < w + step * 2; x += step) {
      c.beginPath(); c.moveTo(x, 0); c.lineTo(x - (x - w * 0.5) * 0.18 - 60, h); c.stroke();
    }
    for (y = step * 0.4; y < h + step; y += step) {
      c.beginPath(); c.moveTo(0, y);
      c.quadraticCurveTo(w * 0.5, y + 46, w, y);
      c.stroke();
    }

    // stars: many faint, few bright; kept out of the text column on wide screens
    var count = Math.round(w * h / 2600);
    for (var i = 0; i < count; i++) {
      var sx = rnd() * w, sy = rnd() * h, m = Math.pow(rnd(), 7);
      var density = w > 800 ? 0.25 + 0.75 * Math.min(1, Math.max(0, (sx / w - 0.35) / 0.3)) : 0.45;
      if (rnd() > density) { continue; }
      var r = 0.45 + m * 3.4;
      c.fillStyle = "rgba(237, 230, 214," + (0.28 + m * 0.72) + ")";
      c.beginPath(); c.arc(sx, sy, r, 0, 6.2832); c.fill();
      if (m > 0.55) {           // bright stars get the plotted cross
        c.strokeStyle = "rgba(232, 180, 74, 0.75)";
        c.beginPath();
        c.moveTo(sx - r * 3.2, sy); c.lineTo(sx - r * 1.6, sy); c.moveTo(sx + r * 1.6, sy); c.lineTo(sx + r * 3.2, sy);
        c.moveTo(sx, sy - r * 3.2); c.lineTo(sx, sy - r * 1.6); c.moveTo(sx, sy + r * 1.6); c.lineTo(sx, sy + r * 3.2);
        c.stroke();
      }
    }
  }
  if (canvas && canvas.getContext) {
    drawChart();
    var resizeTimer;
    window.addEventListener("resize", function () { clearTimeout(resizeTimer); resizeTimer = setTimeout(drawChart, 150); });
  }

  // ---- modules -----------------------------------------------------------
  var list = document.getElementById("module-list");
  var status = document.getElementById("repo-status");
  var MONTHS = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];

  function el(tag, attrs, children) {
    var node = document.createElement(tag), k;
    for (k in attrs || {}) {
      if (k === "text") { node.textContent = attrs[k]; } else if (k === "class") { node.className = attrs[k]; } else { node.setAttribute(k, attrs[k]); }
    }
    (children || []).forEach(function (child) { if (child) { node.appendChild(child); } });
    return node;
  }
  function formatDate(d) {            // "20261121" -> "21 November 2026"
    return parseInt(d.slice(6, 8), 10) + " " + MONTHS[parseInt(d.slice(4, 6), 10) - 1] + " " + d.slice(0, 4);
  }
  function formatSize(bytes) { return Math.round(bytes / 1024) + " KB"; }
  function fact(dl, term, value) {
    dl.appendChild(el("dt", { text: term }));
    dl.appendChild(typeof value === "string" ? el("dd", { text: value }) : value);
  }
  function coreRange(range) {
    var parts = range.split(":");
    return parts[0] === parts[1] ? "PixInsight " + parts[0] : "PixInsight " + parts[0] + " to " + parts[1];
  }
  function notes(html) {              // release notes as plain paragraphs
    var doc = new DOMParser().parseFromString("<div>" + html + "</div>", "text/html");
    var blocks = doc.body.querySelectorAll("p, li");
    var out = el("details", { class: "notes" }, [el("summary", { text: "Release notes" })]);
    (blocks.length ? Array.prototype.slice.call(blocks) : [doc.body]).forEach(function (b) {
      if (b.textContent.trim()) { out.appendChild(el("p", { text: b.textContent.trim() })); }
    });
    return out;
  }

  function renderModule(m) {
    var r = m.release;
    var hasMedia = Boolean(m.video || m.screenshot);
    var head = el("div", { class: "module-head" }, [
      m.icon ? el("img", { src: m.icon, alt: "", width: "56", height: "56" }) : null,
      el("div", {}, [el("h3", { text: m.name }), el("p", { class: "tagline", text: m.tagline })])
    ]);

    var facts = el("dl", { class: "facts" });
    if (r) {
      fact(facts, "Version", r.version + ", released " + formatDate(r.date));
      var downloads = el("ul", { class: "downloads" });
      r.packages.forEach(function (p) {
        var label = (m.platforms.filter(function (x) { return x.id === p.platform; })[0] || { label: p.platform }).label;
        downloads.appendChild(el("li", {}, [
          el("a", { href: p.file, text: label }),
          document.createTextNode(" (" + formatSize(p.size) + ")"),
          el("span", { class: "sha", text: "SHA-1 " + p.sha1 })
        ]));
      });
      fact(facts, "Requires", coreRange(r.coreVersions));
      fact(facts, "Packages", el("dd", {}, [downloads]));
    } else {
      fact(facts, "Version", el("dd", { class: "pending", text: "Not released yet. Version " + m.sourceVersion + " can be built from the source." }));
      fact(facts, "Platforms", m.platforms.map(function (p) { return p.label; }).join("; "));
    }
    if (m.menu) { fact(facts, "In PixInsight", el("dd", {}, [el("span", { class: "menu", text: m.menu })])); }

    var links = el("p", { class: "links" }, [
      m.docs ? el("a", { href: m.docs, text: "Read the guide" }) : null,
      m.source ? el("a", { href: m.source, text: "Browse the source" }) : null
    ]);
    var text = el("div", { class: "module-text" }, [
      head,
      el("div", {}, [el("p", { class: "summary", text: m.summary })]),
      el("ul", { class: "highlights" }, m.highlights.map(function (h) { return el("li", { text: h }); })),
      facts
    ]);
    text.appendChild(links);
    if (r && r.notesHtml) { text.appendChild(notes(r.notesHtml)); }

    var media = null;
    if (hasMedia) {
      media = el("div", { class: "media" });
      if (m.video) {
        var video = el("video", { controls: "", preload: "metadata", playsinline: "", src: m.video });
        video.muted = true;
        media.appendChild(el("figure", {}, [video, el("figcaption", { text: m.name + " in PixInsight" })]));
      }
      if (m.screenshot) {
        media.appendChild(el("figure", {}, [el("img", { class: "shot", src: m.screenshot, alt: "The " + m.name + " process window", loading: "lazy" })]));
      }
    }
    return el("article", { class: "module" + (hasMedia ? " has-media" : ""), id: m.id.toLowerCase() }, [text, media]);
  }

  fetch("catalog.json", { cache: "no-cache" })
    .then(function (response) { if (!response.ok) { throw new Error(response.status); } return response.json(); })
    .then(function (catalog) {
      list.textContent = "";
      // released modules first
      catalog.modules.slice().sort(function (a, b) { return Boolean(b.release) - Boolean(a.release); })
        .forEach(function (m) { list.appendChild(renderModule(m)); });
      if (!catalog.modules.some(function (m) { return m.release; })) {
        status.className = "address-note pending";
        status.textContent = "No release is published at this address yet, so PixInsight will find nothing here for now.";
      }
    })
    .catch(function () {
      list.textContent = "";
      list.appendChild(el("p", { class: "load-error" }, [
        document.createTextNode("The module list did not load. Reload the page, or read about the modules in the "),
        el("a", { href: "https://github.com/awitwicki/PI-Modules/tree/main/modules", text: "source repository" }),
        document.createTextNode(".")
      ]));
    });
})();
