---
name: research-on-the-web
description: For vkplay Philipp encourages gathering knowledge from the web, but only today's best practices, nothing obsolete
metadata:
  type: feedback
---

For vkplay, look for knowledge and techniques on the web (articles, papers, talks, GitHub code) without asking first, whenever they can improve the engine. **Dig for gold: only the best knowledge of today.**

**Why:** Philipp said on 2026-12-22: "you are free to, and even encouraged, to gather knowledge and techniques from the web that can help us improve the aspects of our 'engine'". On 2026-12-23, after I had started downloading 38 talks from 2012 on: "Don't bother too much on wasting time on researching old and obsolete stuff. We are mostly interested in the best practices that produce the highest possibly quality as efficiently as possible. If some old techniques are still valuable today alright we keep them or consider them but we are digging for gold here. The best possible knowledge to implement."

**How to apply:**
- Newest first (the last two or three years: finished games and engines). Something older only if it is still the standard and nothing newer explains it better; say why. Few excellent sources, not many. Judge a find by what it would do for our picture or our speed.
- Before building a larger technique, let a research agent collect the state of the art with sources; keep results in docs/superpowers/research. Never send project or personal details in requests. See [[may-download-and-install]] and [[use-subagents-in-parallel]].
- Philipp likes slides with speaker notes, and downloads what refuses programs: keep that list in docs/superpowers/research/wanted.md, short, and mention new entries in the reply. Delivered files go into the git-ignored docs-private/library/incoming/. Never search Philipp's own folders for them.
- On 2026-12-23 also: research "as many valuable resources as you can from the web and github implementations. Maybe we can frankenstein together the best parts of each project and technique on the web. In a good way." So read the source code of other renderers, not only articles. The repository is public: take code only from freely licensed projects (MIT, BSD, Apache, CC0), with its origin; from others only the idea.
- **Blocked pages: read them in Philipp's Chrome** (their rule, 2026-12-30, "important running rule": "During researching anything, when you are blocked, use my web browser to get around it. If that still doesn't work compile me a list and I will fetch it manually for you the human old school way."). So: Claude in Chrome, in tabs of my own that I close afterwards; what fails there too goes as a list of links into the reply and into wanted.md. At a robot check: say which page and leave its tab open, Philipp clicks it through ("tell me and I will unblock it"); logins and passwords are theirs too. Research agents only note what was blocked; I read it afterwards. JavaScript there returns at most 1,000 characters a string: hand back a list of pieces.

**Which games to learn from** (Philipp, 2026-12-30): "we do not have to research some niche failed garbage game that no one wanted to play but I want us to learn from the better ones." And before that: "I always feel like you are finished so quickly. Either you are that fast and good or you skim and skip too much but I can't judge".
**How to apply:** choose games that people loved and still play or talk about, and read closely what made them work; no long lists to tick off. A failed game only for one clear lesson. Say at the end how much was read closely and how much only briefly, where the notes are, and what stayed thin, so that they can judge the depth.
