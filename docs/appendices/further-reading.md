# Further reading

Books, sites, and source repositories worth keeping a tab open for. Each entry says *why* it's worth reading **for this project specifically** — none of these are abstract recommendations.

## ELI5

A curated list beats Googling because every entry below has been pre-filtered through "does this *actually* help with the kind of work this project is doing". The Vulkan / C++ / netcode worlds all have a long tail of resources that are correct but mistargeted — DirectX-flavored Vulkan blog posts, C++ articles about template metaprogramming you will not need for a year, netcode treatises aimed at MMOs rather than 4v4 vehicle shooters. The list below skips those.

Use it as a "I am about to learn X for the first time, where do I start?" lookup. Each entry leads with *why this resource, for this project, at this phase* — so you can decide in one sentence whether to open the tab. The sections (Vulkan, C++, Game-dev, Netcode, Vehicle physics, Dev environment, Docs tooling) line up with the parts of the build that need outside material; everything else stays in the rest of the book.

---

## Vulkan

### Vulkan Programming Guide — Graham Sellers
The Khronos-blessed "Red Book" for Vulkan. The example code is dated (pre-1.3, written before designated initializers became standard practice) but the conceptual explanations of pipelines, render passes, synchronization, and memory are some of the clearest in print. Read it as a *companion* to the spec, not as a code reference — copy the ideas, not the snippets.

### Vulkan Cookbook — Pawel Lapinski
Recipe-style: "how do I create a swapchain that handles resize", "how do I do MSAA". Most recipes match real bring-up patterns this project hits or will hit (swapchain recreation in substep 2.10, MSAA at the template milestone, descriptor management in Phase 3.4). When you're stuck on "what's the *normal* shape of this", check here.

### API Without Secrets: Introduction to Vulkan — Pawel Lapinski (free, online)
Lapinski's free online series at <https://www.intel.com/content/www/us/en/developer/articles/training/api-without-secrets-introduction-to-vulkan-preface.html>. Walks the full bring-up in essay form with diagrams. The "Part 4: Vertex Attributes" and "Part 6: Descriptor Sets and Push Constants" pieces are especially relevant for Phase 3 substeps that are coming up.

### Sascha Willems's Vulkan samples — <https://github.com/SaschaWillems/Vulkan>
The reference body of Vulkan code on the internet. Dozens of self-contained samples (deferred shading, compute, ray tracing, glTF, MSAA, dynamic rendering, ...). When you reach a Phase 3+ feature, the fastest "is my approach normal?" check is to find the matching sample and skim the differences. Build it locally — the framework is small.

---

## C++

### Effective Modern C++ — Scott Meyers
The standard reference for "okay but how am I supposed to *use* C++11/14". Items 1–8 (type deduction, `auto`) and items 23–30 (move semantics, perfect forwarding) are the ones you'll consult most as a Python dev coming up to speed. Skip the items on `std::weak_ptr` intricacies for now.

### cppreference — <https://en.cppreference.com/>
The de facto C++ language and standard-library reference. Faster and more accurate than the official ISO PDFs. Pin `<vector>`, `<array>`, `<filesystem>`, `<algorithm>`, and `<chrono>` to your bookmarks — you'll hit them all during the project.

### Compiler Explorer — <https://godbolt.org/>
Paste a snippet, see the generated assembly across GCC / Clang / MSVC at every optimization level. Two uses in this project: (1) confirming that `std::array` / `std::vector` boil down to what you expected, and (2) confirming a Vulkan struct's designated-initializer construction actually compiles down to a flat stack write. Also good for "does this template specialization actually get inlined" questions.

---

## Game development

### Game Programming Patterns — Robert Nystrom (free, online)
Free at <https://gameprogrammingpatterns.com/>. The chapters on **Game Loop**, **Update Method**, **Component**, **Object Pool**, and **Service Locator** are directly applicable to Phases 5–7 (cars, weapons, lobby) — they describe shapes the project will naturally grow into. Short, well-written, and language-agnostic.

### Game Engine Architecture — Jason Gregory
The big-picture "how does a full engine fit together" book, written by a Naughty Dog engine lead. Read the **runtime architecture overview**, the **resource manager** chapter (relevant when Phase 4 asset loading lands), and the **gameplay foundation systems** chapter (relevant for Phase 6's match/round flow). The rendering chapters are a useful conceptual complement to the Vulkan-specific material here.

### Real-Time Rendering — Akenine-Möller, Haines, Hoffman, Pesce, Iwanicki, Hillaire
The canonical real-time graphics textbook. You won't read it cover to cover; treat it as a reference for **rasterization theory, shading models, anti-aliasing, and culling techniques** when Phase 3+ raises questions the Vulkan API alone can't answer. The chapter on "Anti-aliasing" pairs well with the MSAA `// TODO(template):` work.

---

## Netcode

### gafferongames.com — Glenn Fiedler (free, online)
The single most important free netcode resource on the internet. Required reading before Phase 8. In rough order:

1. **"What every programmer needs to know about game networking"** — overview, sets vocabulary.
2. **"Networked Physics"** series — the gold standard treatment of how to ship vehicle physics across a network. This is *exactly* what this template needs.
3. **"Snapshot Interpolation"** and **"State Synchronization"** — the two dominant replication architectures.
4. **"Reliability and Flow Control"** — what you build on top of raw UDP.

### Source Multiplayer Networking — Valve developer wiki
<https://developer.valvesoftware.com/wiki/Source_Multiplayer_Networking>. The original "lag compensation explained" write-up — concise, with diagrams. Reread before implementing hitscan in Phase 6 and lag-compensated hits in Phase 8.

### Yojimbo — <https://github.com/networkprotocol/yojimbo>
Glenn Fiedler's reference netcode library (C++). Even if you end up writing your own transport, reading Yojimbo's source teaches you *what the layers of a netcode library look like* — packet framing, encryption, connection state machine, reliability layer. Consult during Phase 8 transport-choice deliberations.

---

## Vehicle physics

### Car Physics for Games — Marco Monster
The classic short paper (Google the title; the original PDF is widely mirrored). Covers the simplified-but-believable longitudinal+lateral force model that almost every arcade-leaning racing game starts from. Plenty to drive a fun vulkan-template car off of without pulling in a full physics engine. Relevant for Phase 5's vehicle-physics decision.

### The Physics of Racing series — Brian Beckman
A more rigorous treatment of tire forces, weight transfer, slip angles, and cornering dynamics, originally a 1990s mailing-list series. Use it after Marco Monster if you want your handling to feel *grounded* rather than purely arcadey — particularly relevant if combat is going to involve drift / handbrake mechanics.

---

## i3 / dev environment

### i3 user's guide — <https://i3wm.org/docs/userguide.html>
The complete official manual for i3. Worth skimming end-to-end once; the **bindings**, **modes**, and **window layout** sections in particular will improve any tiling-WM workflow you already have. The `for_window` rules section is where the per-app sizing tweaks live.

### AstroNvim documentation — <https://docs.astronvim.com/>
The user-facing manual for the AstroNvim distribution this project's editor setup is built on. Reach for it when adding a language server, tweaking keymaps, or onboarding a new plugin via `astrocommunity`.

---

## MkDocs / docs tooling

### Material for MkDocs — <https://squidfunk.github.io/mkdocs-material/>
The docs theme this book is rendered with. The **"Reference"** section documents every `!!! note` admonition, code-block annotation, content tab, and navigation feature available. Consult when you want to add a sidebar callout, a tabbed code example, or a search-tuning option to a chapter.

## Current context

_As of 2026-05-24._

Coverage:
- Curated list is stable and covers the present working surface: C++20, Vulkan, SDL2, GLM, CMake/Ninja, glslc, and the editor/tooling stack.
- Phase-specific entries (glTF/asset tooling for Phase 4, vehicle-physics libraries — Bullet/Jolt — for Phase 5, netcode references — ENet/GameNetworkingSockets, Glenn Fiedler's articles — for Phase 8, audio libs like SDL_mixer/miniaudio for Phase 9) will be added when those phases begin.

Notes:
- Prefer primary sources (official docs, spec, canonical articles) over tutorials; tutorials age faster than the underlying APIs.
