// the visible grid: twelve columns, fine crosses where lines meet, ticks at the edge
const col = n => 112 + n * (2336 + 32) / 12;
function grid(rows, cols = [0, 3, 6, 9, 12]) {
  let s = '';
  const xs = cols.map(c => c == 12 ? 2448 : col(c));
  for (const x of xs) s += `<line x1="${x}" x2="${x}" y1="0" y2="1440" stroke="rgba(241,240,236,.06)"/>`;
  for (const x of xs) for (const y of rows) s += `<path d="M${x - 9} ${y}h18M${x} ${y - 9}v18" stroke="rgba(241,240,236,.45)" stroke-width="1.5"/>`;
  document.write(`<svg width="2560" height="1440" style="left:0;top:0">${s}</svg>`);
}
