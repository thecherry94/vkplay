---
name: nvidia-updater-pile-up
description: "Every vkplay start with DLSS leaves nvngx_update.exe processes that can hang and fill the laptop's memory; symptoms are a lost GPU device or 'compiler is out of heap space'"
metadata:
  type: project
---

On 2026-12-23, after about 500 test starts, roughly 5000 `nvngx_update.exe` (started by NVIDIA's driver, ten per
vkplay start) held 138 GB of the 182 GB the laptop can commit. A GPU test ended with VK_ERROR_DEVICE_LOST and the
compiler with "out of heap space". Neither was a fault in our code.

**Why:** the driver starts the updater whenever a program asks the NGX library anything; no switch for it is known
(NVIDIA forum topic 312497, unanswered). Since then vkplay asks only when DLSS is really wanted.

**How to apply:** when a GPU run or a build fails strangely, look at free memory and at the number of these processes
before suspecting the code. Let the script that starts GPU runs wait until memory is free. End only the updaters
that match our own runs, by process id.
