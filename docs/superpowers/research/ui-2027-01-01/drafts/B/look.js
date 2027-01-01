// what all three screens share: signs, scales, dials
const NS = "http://www.w3.org/2000/svg";
const SIGNS = {  // 48 x 48, lines of 2.6
  ore: '<path d="M6 31 14 14 27 7 41 17 43 33 32 42 13 41z"/><path d="M14 14l9 11 18-8M23 25l-3 16M23 25l20 8M6 31l17-6"/>',
  ice: '<path d="M24 4 34 14v20L24 44 14 34V14z"/><path d="M24 4v40M14 14l20 20M34 14 14 34"/><path d="M5 20v9M43 20v9"/>',
  plates: '<path d="M4 17 27 8l17 7-23 9z"/><path d="M4 25l17 8 23-10M4 33l17 8 23-10"/><path d="M4 17v16M44 15v16M21 24v17"/>',
  fuel: '<path d="M14 11h20v31H14zM19 11V5h10v6"/><path d="M24 18c5 6 6 8 6 11a6 6 0 0 1-12 0c0-3 1-5 6-11z"/><path d="M9 17v19M39 17v19"/>',
  food: '<path d="M24 44V16"/><path d="M24 17c-4-4-4-8 0-13 4 5 4 9 0 13zM24 27c-7 0-10-3-10-9 7 0 10 3 10 9zM24 27c7 0 10-3 10-9-7 0-10 3-10 9zM24 38c-7 0-10-3-10-9 7 0 10 3 10 9zM24 38c7 0 10-3 10-9-7 0-10 3-10 9z"/>',
  parts: '<path d="M20.5 4h7l1.2 5.3 4 1.7 4.7-2.9 4.9 5-2.9 4.6 1.7 4L46 22.900v6.200l-4.900 1.200-1.700 4 2.900 4.700-4.900 4.900-4.700-2.900-4 1.700L27.500 46h-7l-1.200-5.300-4-1.700-4.700 2.900-4.900-4.900 2.900-4.700-1.700-4L2 27.100v-6.200l4.900-1.200 1.700-4-2.900-4.700 4.900-4.900 4.700 2.900 4-1.700z" transform="translate(1.500 1) scale(.94)"/><circle cx="24" cy="24.500" r="8"/><circle cx="24" cy="24.500" r="2"/>',
  habitat: '<circle cx="24" cy="24" r="20"/><circle cx="24" cy="24" r="14"/><circle cx="24" cy="24" r="4.500"/><path d="M24 10v9.500M24 28.500V38M10 24h9.500M28.500 24H38"/>',
  farm: '<path d="M4 37a20 20 0 0 1 40 0z"/><path d="M24 37V23M24 29c-5 0-8-2-8-7 5 0 8 2 8 7zM24 26c5 0 8-2 8-7-5 0-8 2-8 7z"/><path d="M4 42h40"/>',
  watch: '<path d="M10 42h28M13 42l3-20h16l3 20M12 22V7h6v6h3V7h6v6h3V7h6v15z"/><path d="M24 29v6"/>',
  credits: '<path d="M24 4 41 14v20L24 44 7 34V14z"/><path d="M30 18a8 8 0 1 0 0 12"/>',
  hold: '<path d="M5 14 24 5l19 9v20l-19 9-19-9z"/><path d="M5 14l19 9 19-9M24 23v20"/>',
  kestrel: '<path d="M3 15c9-1 15 2 21 10 6-8 12-11 21-10-3 8-9 13-16 14l-5 14-5-14C12 28 6 23 3 15z"/><path d="M24 25v8"/>',
  raider: '<path d="M8 12c5-5 27-5 32 0l-2 14-6 5v8H16v-8l-6-5z"/><path d="M15 19l6 3-5 3zM33 19l-6 3 5 3zM24 27v4M20 39v-5M28 39v-5"/>',
  flare: '<path d="M24 44V26M24 4v8M10 9l6 7M38 9l-6 7M5 23h9M43 23h-9"/><circle cx="24" cy="23" r="4"/>',
  lasers: '<path d="M3 17h17l6 4v6l-6 4H3zM9 17v14M31 24h14M31 17l9-5M31 31l9 5"/>',
  gun: '<path d="M4 18h19v13H4zM23 21h21M23 28h15M9 31v9M17 31v9M9 18v-6h8v6"/>',
  missile: '<path d="M8 20h24c6 0 9 2 12 4-3 2-6 4-12 4H8zM8 20l-4-8h8l6 8M8 28l-4 8h8l6-8M30 20v8"/>',
  engine: '<path d="M6 14h16l8 5v10l-8 5H6zM30 19l8-4v18l-8-4M12 14v20M42 18v12M46 21v6"/>',
  shield: '<path d="M24 4l17 6v13c0 10-7 17-17 21C14 40 7 33 7 23V10z"/><path d="M24 13v20M14 22h20"/>',
  tank: '<path d="M12 10h24c5 0 8 6 8 14s-3 14-8 14H12C7 38 4 32 4 24s3-14 8-14zM18 10v28M30 10v28"/>',
};
const E = (tag, set = {}, into = null) => { const e = document.createElementNS(NS, tag); for (const k in set) e.setAttribute(k, set[k]); if (into) into.appendChild(e); return e; };
const sign = (name, size = 52, width = 2.6) => `<svg class="ico" width="${size}" height="${size}" viewBox="0 0 48 48" style="stroke-width:${width}">${SIGNS[name]}</svg>`;
document.querySelectorAll("[data-sign]").forEach(e => { e.innerHTML = sign(e.dataset.sign, +(e.dataset.size || 52), +(e.dataset.width || 2.6)) + e.innerHTML; });
// a straight scale: n parts, every m-th stroke longer, the first `share` of it lit
function scale(into, { w, h = 18, n = 40, m = 5, share = 0, lit = "#FFC26B", dark = "rgba(255,196,118,.34)", up = true, mark = true }) {
  const s = E("svg", { width: w, height: h + 14 }, into);
  for (let i = 0; i <= n; i++) {
    const x = Math.round(i / n * w) + .5, long = i % m == 0, on = i / n <= share + 1e-6, l = long ? h : h * .55;
    E("line", { x1: x, x2: x, y1: 14 + (up ? h - l : 0), y2: 14 + (up ? h : l), stroke: on ? lit : dark, "stroke-width": long ? 3 : 2 }, s);
  }
  if (mark) { const x = share * w; E("path", { d: `M${x - 8} 0h16l-8 11z`, fill: lit }, s); }
  return s;
}
const polar = (x, y, r, a) => [x + r * Math.sin(a * Math.PI / 180), y - r * Math.cos(a * Math.PI / 180)];
const arc = (x, y, r, a, b) => { const p = polar(x, y, r, a), q = polar(x, y, r, b); return `M${p[0].toFixed(2)} ${p[1].toFixed(2)}A${r} ${r} 0 ${Math.abs(b - a) > 180 ? 1 : 0} ${b > a ? 1 : 0} ${q[0].toFixed(2)} ${q[1].toFixed(2)}`; };

// lays an element of w x h onto four corners of the picture (upper left, upper right, lower right, lower left)
function onto(e, w, h, c) {
  const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = c, sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3, dx1 = x1 - x2, dx2 = x3 - x2, dy1 = y1 - y2, dy2 = y3 - y2, z = dx1 * dy2 - dx2 * dy1;
  const g = (sx * dy2 - dx2 * sy) / z, q = (dx1 * sy - sx * dy1) / z, a = x1 - x0 + g * x1, b = x3 - x0 + q * x3, d = y1 - y0 + g * y1, f = y3 - y0 + q * y3;
  Object.assign(e.style, { position: "absolute", left: 0, top: 0, width: w + "px", height: h + "px", transformOrigin: "0 0", transform: `matrix3d(${[a / w, d / w, 0, g / w, b / h, f / h, 0, q / h, 0, 0, 1, 0, x0, y0, 0, 1].join(",")})` });
}
