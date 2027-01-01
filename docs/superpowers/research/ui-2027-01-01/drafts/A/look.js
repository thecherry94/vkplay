// the family of emblems: 48 by 48, lines of 2, no fill
const gear=(n,r0,r1,w)=>{let p='';for(let i=0;i<n;i++){const a=i*2*Math.PI/n,q=(r,d)=>{const t=a+d;return (24+r*Math.sin(t)).toFixed(1)+' '+(24-r*Math.cos(t)).toFixed(1)};
  p+=(i?'L':'M')+q(r0,-w*1.35)+'L'+q(r1,-w)+'L'+q(r1,w)+'L'+q(r0,w*1.35)}return p+'Z'};
const flake=()=>{let p='';for(let i=0;i<6;i++){const a=i*Math.PI/3,s=Math.sin(a),c=Math.cos(a),q=(x,y)=>(24+x*c+y*s).toFixed(1)+' '+(24+x*s-y*c).toFixed(1);
  p+='M24 24L'+q(0,20)+'M'+q(-6,18)+'L'+q(0,12)+'L'+q(6,18)}return p};
const E={
 ore:'M9 35L5 22L16 9L31 6L43 18L40 34L26 43ZM16 9L22 23L5 22M22 23L43 18M22 23L26 43',
 ice:flake(),
 plates:'M24 7L43 16L24 25L5 16ZM5 24L24 33L43 24M5 32L24 41L43 32',
 fuel:'M24 5C31 15 37 22 37 30A13 13 0 0 1 11 30C11 22 17 15 24 5ZM17 30A7 7 0 0 0 24 37',
 food:'M24 44V12M24 12C20 9 20 5 24 2C28 5 28 9 24 12M24 21C17 21 13 17 13 11C19 11 24 15 24 21C24 15 29 11 35 11C35 17 31 21 24 21M24 32C17 32 13 28 13 22C19 22 24 26 24 32C24 26 29 22 35 22C35 28 31 32 24 32',
 parts:gear(8,15.5,21,.17)+'M24 17A7 7 0 1 0 24.01 17Z',
 kestrel:'M24 4L26.5 11C33 11 41 9 47 5C45 12 41 16 36 18C34 21 31 23 28 24L27 32L31 44L24 40L17 44L21 32L20 24C17 23 14 21 12 18C7 16 3 12 1 5C7 9 15 11 21.5 11ZM28 24C25.500 25 22.500 25 20 24M12 18L18 17M36 18L30 17',
 up:'M24 10L40 38H8Z',
 laser:'M4 18H22V30H4ZM22 21H30V27H22ZM34 24H45M9 18V13H17V18',
 gun:'M4 17H20V31H4ZM20 20H44V28H20M28 20V28M34 20V28M8 31V37H16V31',
 missile:'M6 20H32L43 24L32 28H6ZM6 20L2 14H12L16 20M6 28L2 34H12L16 28M26 20V28',
 engine:'M8 14H24L38 9V39L24 34H8ZM24 14V34M30 12V36M8 20H24M8 28H24',
 shield:'M24 5L41 11V24C41 34 33 40 24 44C15 40 7 34 7 24V11ZM24 13V36M14 22H34',
 tank:'M12 10H36L40 16V32L36 38H12L8 32V16ZM8 20H40M8 28H40M20 10V5H28V10',
 hold:'M24 5L42 14V34L24 43L6 34V14ZM6 14L24 23L42 14M24 23V43',
 scatter:'M4 17H18V31H4ZM18 20L30 16M18 24H32M18 28L30 32M37 12H43M39 24H45M37 36H43',
 flare:'M24 20V4M24 28V44M20 24H4M28 24H44M21 21L11 11M27 21L37 11M21 27L11 37M27 27L37 37',
};
const em=(n,s=56,c='')=>`<svg class="em ${c}" viewBox="0 0 48 48" style="width:${s}px;height:${s}px;stroke-width:${Math.max(1.6,2*48/s).toFixed(2)}"><path d="${E[n]}"/></svg>`;
const put=(id,h)=>document.getElementById(id).innerHTML=h;
document.querySelectorAll('[data-em]').forEach(e=>e.innerHTML=em(e.dataset.em,+(e.dataset.s||56)));
