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
| (was medium) | *Alan Wake 2: A Deep Dive into Path Tracing Technology*, Kiya Kandar (Remedy) and Juha Sjöholm (NVIDIA), GDC 2024 | https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1003/ | How a finished game fits path tracing together. It has what we found nowhere: how thousands of moving things get into the ray structures each frame, with times and memory. | Nothing any more: as with the talk below, the film plays with Philipp's login. We read the slides; what was only said is missing. | **read** on 2026-12-23; notes in `docs-private/library/games/`, what it brings us in the plan |
| (was medium) | *RT: Overdrive in Cyberpunk 2077 Ultimate Edition*, GDC 2024 | https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1002/ | The game we measure ourselves against: how long its paths are, what it caches, how it feeds Ray Reconstruction. | Nothing any more: with Philipp's login the film plays. No download, no subtitles, so we read the slides; what was only said is missing. An older talk on the same renderer (Kozlowski 2023) is here too, with times. | **read** on 2026-12-23; notes in `docs-private/library/games/`, what it brings us in the plan, 1.1 |
| low | *Scale Up Ray Tracing in Games with RTX Mega Geometry*, Remedy and NVIDIA, GDC 2025: the slides as PDF, or the recording with transcript | https://www.nvidia.com/en-us/on-demand/session/gdc25-gdc1006/ | Whether clusters or ordinary structures for dense scenes, with a finished game's numbers. Others cite 0.5 ms slower rays through clusters; we would like to read it ourselves before step 7. *Now low: Kubisch 2026 (here) gives the method and numbers.* | As above: NVIDIA Developer Program. | wanted |
| low | The shader, and its licence, of *Evaluating and Sampling Glinty NDFs in Constant Time*, Kemppinen et al., ACM Transactions on Graphics 44-6, 2025 | https://www.shadertoy.com/view/tcdGDl | Wet ground that sparkles and stays calm. | The paper is here, with its times (1.6 to 3.4 ms on an RTX 3090); the shader's page refuses programs. | wanted |
| medium | *Simulating Tropical Weather in 'Far Cry 6'*, GDC 2022: the slides, or the recording | https://www.gdcvault.com/play/1027675/Simulating-Tropical-Weather-in-Far | Wet things that move, puddles, streaks on windshields: what our rain lacks. | GDC Vault, members only. | wanted |
| medium | *Ray Tracing in Snowdrop: Scene Representation*, GDC: the slides, or the recording | https://gdcvault.com/play/1034404 | How a finished open world keeps its ray structures: levels, budgets, what is loaded when. For `2026-12-26-streaming.md`. | GDC Vault, members only. | wanted |
| low | *Real-time Path Tracing of Massive Dynamic Foliage*, ACM, 2026 | https://dl.acm.org/doi/10.1145/3820021 | Memory and times of far woods under rays, and how wrong their stand-ins may be. | The page refuses programs. | wanted |
| low | *Fast Geometry Streaming Guide*, Epic | https://dev.epicgames.com/community/learning/knowledge-base/zqzP/unreal-engine-fast-geometry-streaming-guide | Its budgets per frame, in milliseconds, for a world that loads while one plays. | The page is empty without a browser. | wanted |

## Books, theses and talks (2026-12-23)
Ten agents looked for everything worth having that its makers give away; [library.md](library.md) lists the 382 texts that came of it. Below is what they
could not get. **Nothing here holds us up**: for each there is something free in the library that carries us. Put files into `docs-private/library/incoming/`.

### Free: the sites refuse programs, in a browser it is a click or two
Philipp fetched five of these on 2026-12-23, and they are in the library now, read: Bitterli's thesis, *Ray Tracing Gems* (2019), Persson's two talks, von Bülow's thesis, Epic's talk on open worlds. What they gave us stands in the [plan](../plans/2026-12-23-best-parts.md), 1b and 3.

| | What | Where | What for |
|---|---|---|---|
| 4 | Adobe, *The PBR Guide*, the PDF linked there | https://www.adobe.com/learn/substance-3d-designer/web/the-pbr-guide-part-1 | which texture colours cannot be real: a check for our models |
| 6 | Sanglard, *Game Engine Black Book: DOOM* and *Wolfenstein 3D* | https://fabiensanglard.net/three_books_update | the model for our own book: one engine, explained by one person |
| 9 | Fong and others, *Production Volume Rendering*, course, 2017 | https://dl.acm.org/doi/10.1145/3084873.3084907 | fog and smoke as film renderers do it |
| 10 | Spencer and others, *Physically-Based Glare Effects for Digital Images*, 1995 | https://dl.acm.org/doi/10.1145/218380.218466 | the measured shape of the glow round a lamp, for our bloom |

Later, when their subject comes up: Schröder, thesis on sound by rays (https://publications.rwth-aachen.de/record/50580/files/3875.pdf) and Schissler, the same with few rays
(https://core.ac.uk/download/210601126.pdf); Boulic, a walk from formulas (https://infoscience.epfl.ch/handle/20.500.14299/238911); Multon, survey of walks
(https://inria.hal.science/inria-00527534); Kellomäki, water in games (https://trepo.tuni.fi/handle/10024/115052); Basseville and Nikiforov, how soon a change can be noticed
(https://people.irisa.fr/Michele.Basseville/kniga/kniga.html); Koskela, a filter that fits planes (http://urn.fi/URN:ISBN:978-952-03-1514-6); Ferwerda, eyes in the dark
(https://dl.acm.org/doi/10.1145/237170.237262); ERCO's *Handbook of Lighting Design* (https://download.erco.com/en/media/handbook, wants a free account); the page of free graphics
books that the authors of *Real-Time Rendering* keep (https://www.realtimerendering.com/books.html).

### Large, or only to be looked at
*Visibility Buffer and Deferred Rendering in DOOM: The Dark Ages*, 2025, PowerPoint with 7,000 spoken words that our PDF lacks, 685 MB
(https://static.graphicsprogrammingconference.com/public/2025/talks/visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages/Lazarek-Hammer-visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages.pptx): step 7.
As film only: NVIDIA on how Ray Reconstruction works, Liu, 2024 (https://youtu.be/byJBDDzyFSs); *The Future of Path Tracing*, GDC 2026
(in https://www.youtube.com/playlist?list=PL4FII4B-zM0cfs8pQHOaq6H8fjgIQ5InZ).

*Synthesizing Realistic Clouds for Video Games*, Guerrilla, 2024, PowerPoint, 805 MB (https://www.guerrilla-games.com/read/synthesizing-realistic-clouds-for-video-games), for step 8, when we get there.

### Sold: borrow before buying
| What | ISBN | What for | Verdict |
|---|---|---|---|
| Akenine-Möller, Haines and others, *Real-Time Rendering*, 4th edition, 2018 | 978-1-138-62700-0 | the whole field in one voice; a measure for our book | borrow; it ends before everything we build now |
| Gregory, *Game Engine Architecture*, 4th edition, 2026, two volumes (the 3rd in one will do) | 978-1-041-16260-5 | everything an engine needs round the renderer | borrow, when gameplay begins |
| Ericson, *Real-Time Collision Detection* | 978-1-55860-732-3 | tests between simple shapes; does not age | borrow or used, when physics begins |
| Engel (editor), *GPU Zen 3*, 2024 | 979-8344236797 | said to hold a chapter by the makers of Cyberpunk 2077's light, and 22 others | the only one worth money now, and only if the contents in the shop confirm it |
| Bridson, *Fluid Simulation for Computer Graphics*, 2nd edition, 2015 | 978-1-482-23283-7 | water and fire that really flow | borrow, when step 6 simulates |
