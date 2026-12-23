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
| (was medium) | *RT: Overdrive in Cyberpunk 2077 Ultimate Edition*, GDC 2024 | https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1002/ | The game we measure ourselves against: how long its paths are, what it caches, how it feeds Ray Reconstruction. | Nothing any more: with Philipp's login the film plays. No download, no subtitles, so we read the slides; what was only said is missing. An older talk on the same renderer (Kozlowski 2023) is here too, with times. | **read** on 2026-12-23; notes in `docs-private/library/games/`, what it brings us in the plan, 1.1 |
| low | *Scale Up Ray Tracing in Games with RTX Mega Geometry*, Remedy and NVIDIA, GDC 2025: the slides as PDF, or the recording with transcript | https://www.nvidia.com/en-us/on-demand/session/gdc25-gdc1006/ | Whether clusters or ordinary structures for dense scenes, with a finished game's numbers. Others cite 0.5 ms slower rays through clusters; we would like to read it ourselves before step 7. *Now low: Kubisch 2026 (here) gives the method and numbers.* | As above: NVIDIA Developer Program. | wanted |
| low | The talk on hair in Vulkan by Jiho Choi (NVIDIA), Vulkanised 2026: slides or recording | (Khronos' pages on Vulkanised 2026) | Hair under rays on cards that have no hardware for strands, such as ours. Not before step 9. | The page checks for robots. | wanted |
| low | The shader, and its licence, of *Evaluating and Sampling Glinty NDFs in Constant Time*, Kemppinen et al., ACM Transactions on Graphics 44-6, 2025 | https://www.shadertoy.com/view/tcdGDl | Wet ground that sparkles and stays calm. | The paper is here, with its times (1.6 to 3.4 ms on an RTX 3090); the shader's page refuses programs. | wanted |
| medium | *Simulating Tropical Weather in 'Far Cry 6'*, GDC 2022: the slides, or the recording | https://www.gdcvault.com/play/1027675/Simulating-Tropical-Weather-in-Far | Wet things that move, puddles, streaks on windshields: what our rain lacks. | GDC Vault, members only. | wanted |

## Books, theses and talks (2026-12-23)
Ten agents looked for everything worth having that its makers give away; [library.md](library.md) lists the 382 texts that came of it. Below is what they
could not get. **Nothing here holds us up**: for each there is something free in the library that carries us. Put files into `docs-private/library/incoming/`.

### Free: the sites refuse programs, in a browser it is a click or two
| | What | Where | What for |
|---|---|---|---|
| 1 | Benedikt Bitterli, *Correlations and Reuse for Fast and Accurate Physically Based Light Transport*, thesis, 2022 | https://digitalcommons.dartmouth.edu/dissertations/77 | samples shared between pixels, by the first author of ReSTIR: why light swims |
| 2 | Haines, Akenine-Möller (editors), *Ray Tracing Gems*, 2019, the first volume | https://link.springer.com/book/10.1007/978-1-4842-4427-2 | many short recipes; our book cites its ch. 32 |
| 3 | Persson, *Low-Level Thinking in High-Level Shading Languages*, 2013, and *Low-Level Shader Optimization*, 2014 | https://www.humus.name/Articles/Persson_LowLevelThinking.pdf and https://www.humus.name/Articles/Persson_LowlevelShaderOptimization.pdf | what a line of shader code costs; a chapter of the book |
| 4 | Adobe, *The PBR Guide*, the PDF linked there | https://www.adobe.com/learn/substance-3d-designer/web/the-pbr-guide-part-1 | which texture colours cannot be real: a check for our models |
| 5 | Vulkanised 2026, slides; first of all Giessen, *Frames in Flight Demystified* | https://vulkan.org/events/vulkanised-2026 | the mistake `--late` looks for; the hair talk of the table above is there too |
| 6 | Sanglard, *Game Engine Black Book: DOOM* and *Wolfenstein 3D* | https://fabiensanglard.net/three_books_update | the model for our own book: one engine, explained by one person |
| 7 | Netzel, Costa, *Ray Tracing Open Worlds in Unreal Engine 5*, 2022, 156 MB | https://advances.realtimerendering.com/s2022/SIGGRAPH2022-Advances-RayTracingOpenWorlds-NetzelCosta.pptx | step 7: a streamed world in the ray structures |
| 8 | von Bülow, thesis on the memory behaviour of ray tracing on GPUs, 2024 | https://tuprints.ulb.tu-darmstadt.de/id/eprint/27476 | our path pass waits for memory most of the time |
| 9 | Fong and others, *Production Volume Rendering*, course, 2017 | https://dl.acm.org/doi/10.1145/3084873.3084907 | fog and smoke as film renderers do it |
| 10 | Spencer and others, *Physically-Based Glare Effects for Digital Images*, 1995 | https://dl.acm.org/doi/10.1145/218380.218466 | the measured shape of the glow round a lamp, for our bloom |

Later, when their subject comes up: Schröder, thesis on sound by rays (https://publications.rwth-aachen.de/record/50580/files/3875.pdf) and Schissler, the same with few rays
(https://core.ac.uk/download/210601126.pdf); Boulic, a walk from formulas (https://infoscience.epfl.ch/handle/20.500.14299/238911); Multon, survey of walks
(https://inria.hal.science/inria-00527534); Kellomäki, water in games (https://trepo.tuni.fi/handle/10024/115052); Basseville and Nikiforov, how soon a change can be noticed
(https://people.irisa.fr/Michele.Basseville/kniga/kniga.html); Koskela, a filter that fits planes (http://urn.fi/URN:ISBN:978-952-03-1514-6); Ferwerda, eyes in the dark
(https://dl.acm.org/doi/10.1145/237170.237262); ERCO's *Handbook of Lighting Design* (https://download.erco.com/en/media/handbook, wants a free account); the page of free graphics
books that the authors of *Real-Time Rendering* keep (https://www.realtimerendering.com/books.html).

### Sold: borrow before buying
| What | ISBN | What for | Verdict |
|---|---|---|---|
| Akenine-Möller, Haines and others, *Real-Time Rendering*, 4th edition, 2018 | 978-1-138-62700-0 | the whole field in one voice; a measure for our book | borrow; it ends before everything we build now |
| Gregory, *Game Engine Architecture*, 4th edition, 2026, two volumes (the 3rd in one will do) | 978-1-041-16260-5 | everything an engine needs round the renderer | borrow, when gameplay begins |
| Ericson, *Real-Time Collision Detection* | 978-1-55860-732-3 | tests between simple shapes; does not age | borrow or used, when physics begins |
| Engel (editor), *GPU Zen 3*, 2024 | 979-8344236797 | said to hold a chapter by the makers of Cyberpunk 2077's light, and 22 others | the only one worth money now, and only if the contents in the shop confirm it |
| Bridson, *Fluid Simulation for Computer Graphics*, 2nd edition, 2015 | 978-1-482-23283-7 | water and fire that really flow | borrow, when step 6 simulates |
