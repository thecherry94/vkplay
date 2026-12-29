---
name: watch-the-memory
description: heavy measurements one at a time and with a memory limit; on 2026-12-29 three at once froze Philipp's PC
metadata:
  type: feedback
---

On 2026-12-29 at 01:31 the home PC (32 GB) ran out of memory and froze; Philipp had to restart it. Cause: Claude ran three `tools/space/hulls.py` at once beside a film on the card and Philipp's browser. The kernel's log showed a failed allocation and swapping, no hardware fault.

**Why:** Philipp uses this computer at the same time; a freeze costs them their work and their trust.
**How to apply:** before running something new several times at once, run it once and look at its peak memory. Look at `free -g` first. Cap what may grow: `systemd-run --user --scope -q -p MemoryMax=12G -p MemorySwapMax=0 <command>`, containers with `VKPLAY_OPTIONS="--memory 8g"`. "Run things in parallel" never goes before this. See [[home-pc-hardware-fault]] for freezes that were not ours.
