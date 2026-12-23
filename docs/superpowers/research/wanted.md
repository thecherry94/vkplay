# Wanted: sources we could not get ourselves

Philipp offered on 2026-12-22 to download what Claude cannot reach. Only
what would really help belongs here, with what we expect to learn from it,
and only after an honest try: the publisher, the authors' own pages, arXiv,
the conference's site, a talk or code that says the same.

How to deliver: put the file into `docs-private/` at the top of the project.
Git ignores that folder, because the repository is public and most of these
files may not be passed on.

| Priority | What (title, authors, year) | Link | Why it matters to us | What stopped us | Status |
|---|---|---|---|---|---|
| (was high) | *Speeding Up Path Tracing via ORCA (Online Radiance Cache Acceleration)*, Jon Greenberg (EA SEED), SIGGRAPH 2026, Advances in Real-Time Rendering: the slides (436 MB) | https://advances.realtimerendering.com/s2026/content/ORCA%20Siggraph%20r3.4_%20Advances.pptx (linked from https://advances.realtimerendering.com/s2026/index.html) | A store of light in the scene that needs no history, so it does not lag behind moving lights and objects. We want its data layout and times before we build ours, which is planned soon. | Nothing any more: a plain download worked on 2026-12-23. | **here**, in `docs-private/` on the home PC; what it brings us is in `best-parts-light.md`, part 5 |
| medium | *Alan Wake 2: A Deep Dive into Path Tracing Technology*, Kiya Kandar (Remedy) and Juha Sjöholm (NVIDIA), GDC 2024: the slides as PDF, or the recording with transcript | https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1003/ | How a finished game fits path tracing together. We hope for what we found nowhere: how characters and their acceleration structures are updated each frame, with times. The description promises the implementation, not these numbers. | The page shows only the description; the talk is listed under the NVIDIA Developer Program, which probably wants a (free) account. No slides found elsewhere. | wanted |
| medium | *RT: Overdrive in Cyberpunk 2077 Ultimate Edition*, GDC 2024: the slides as PDF, or the recording with transcript | https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1002/ | The game we measure ourselves against: how long its paths are, what it caches, how it feeds Ray Reconstruction. Contents unseen, so this is a hope. | As above: NVIDIA Developer Program; no slides found elsewhere. | wanted |
| medium | *Scale Up Ray Tracing in Games with RTX Mega Geometry*, Remedy and NVIDIA, GDC 2025: the slides as PDF, or the recording with transcript | https://www.nvidia.com/en-us/on-demand/session/gdc25-gdc1006/ | Whether clusters or ordinary structures for dense scenes, with a finished game's numbers. Others cite 0.5 ms slower rays through clusters; we would like to read it ourselves before step 7. | As above: NVIDIA Developer Program. | wanted |
| low | The talk on hair in Vulkan by Jiho Choi (NVIDIA), Vulkanised 2026: slides or recording | (Khronos' pages on Vulkanised 2026) | Hair under rays on cards that have no hardware for strands, such as ours. Not before step 9. | The page checks for robots. | wanted |
| low | The shader, and its licence, of *Evaluating and Sampling Glinty NDFs in Constant Time*, Kemppinen et al., ACM Transactions on Graphics 44-6, 2025 | https://research.adobe.com/publication/glinty/ | Wet ground that sparkles and stays calm. | The page promises a shader; we found neither it nor its times. | wanted |
| medium | *Simulating Tropical Weather in 'Far Cry 6'*, GDC 2022: the slides, or the recording | https://www.gdcvault.com/play/1027675/Simulating-Tropical-Weather-in-Far | Wet things that move, puddles, streaks on windshields: what our rain lacks. | GDC Vault, members only. | wanted |
