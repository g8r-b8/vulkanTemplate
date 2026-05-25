# Vulkan Template — Vulkan Learning Reference

A textbook-grade, offline-readable companion to the Vulkan Template game project.

This site exists so you can step away from any live chat assistant and still have a complete reference for the C++20 + SDL2 + Vulkan 1.3 stack the project is built on, organised by the same phase/substep structure as `ROADMAP.md`.

!!! note "Who this is for"
    A working Python developer, learning C++ and Vulkan hands-on for the first time. The book leans heavily on Python ↔ C++ analogies in the early chapters and fades them as concepts become routine. Read top-to-bottom on a first pass; later, dip in by substep when you need to refresh one.

## How the book is structured

| Section | Purpose |
|---|---|
| **Conventions** | Comment conventions (`//` vs `///`), patch/diff format, daily-log format. |
| **C++ primer** | The handful of C++ idioms you need before reading Vulkan code. |
| **Vulkan primer** | The mental model — instances, devices, queues, handles, validation. |
| **Phases 0–3** | What's been built. Each substep is a self-contained study session keyed to actual code in `src/render/renderer.cpp`. |
| **Template extraction** | The natural cut between "generic Vulkan plumbing" and "game-specific code". |
| **Phases 4–10** | Forward-looking. The canonical approach you'll likely take; not yet implemented. |
| **Appendices** | Glossary, spec references, further reading. |

## Per-substep chapter shape

Each substep chapter follows the same skeleton:

1. **What we're building** — the artifact or behavior produced.
2. **Why it exists / where it sits in Vulkan** — the API-worldview context.
3. **Core types and calls** — every `VkStruct` and `vkFunction` that appears.
4. **The canonical code** — annotated, heavy on `///` annotations for first appearances of any idiom.
5. **Common pitfalls** — pulled from real bugs in the daily logs where applicable.
6. **Cross-references** — back- and forward-pointers to related chapters.
7. **Exercises** *(optional)* — short prompts to deepen understanding.

## Phases 0–3.2 are real

Everything in Phase 0 through Substep 3.2 is implemented in the codebase as of 2026-05-24. Those chapters describe the actual code you've written and pull pitfall stories from the daily logs (the framebuffer leak, the cross-frame semaphore reuse fix, the missing `clearValueCount`, the sync-objects typo). Treat them as the official record.

Phases 3.3 onward (3.3–3.8, 4–10) haven't been built yet. Those chapters describe the canonical Vulkan/SDL2 approach you'll likely take, and the decisions you'll likely face. When something is forward-looking, the chapter says so explicitly.

## Reading the code conventions

Throughout the book, code blocks use these markers:

```cpp
// Real comment - if you see this in a code block, type it into the file.
/// Pedagogical annotation - explanatory commentary that lives only on this page.
                              ///<-- never appears in real source.
```

For mid-file edits, the patch convention from the live-coding sessions applies:

```text
  pick_physical_device();
+ create_logical_device();
  std::fprintf(stderr, "Vulkan setup ok so far.\n");
```

Unchanged lines (no prefix) are *anchors* — they're already in the file, do not retype them. Lines prefixed with `+ ` are new — type the content after the `+ `, but not the `+ ` itself. See [Conventions](conventions.md) for the full rules.

## Running this site locally

This is a [MkDocs](https://www.mkdocs.org/) site using the [Material](https://squidfunk.github.io/mkdocs-material/) theme. The `mkdocs.yml` file lives in `docs/` rather than the project root so that the docs are entirely self-contained.

### One-time setup

```bash
# From the project root:
python -m venv .venv-docs
source .venv-docs/bin/activate
pip install -r docs/requirements-docs.txt
```

### Serve the site

```bash
source .venv-docs/bin/activate
mkdocs serve -f docs/mkdocs.yml
```

Then point a browser at `http://127.0.0.1:8000/`. MkDocs watches for file changes and live-reloads.

### Build a static site

```bash
mkdocs build -f docs/mkdocs.yml
```

The output lands in `docs/site/`. That directory is excluded from the docs sources automatically and can be served from any static-file host.

!!! tip "Reading without MkDocs"
    Every chapter is plain Markdown. If you don't want to spin up a server, just open any `.md` file under `docs/` in your editor — they're written to be readable as raw Markdown too. The MkDocs layer is for navigation, search, and code highlighting; not for the prose to make sense.

## Where to start

* If you're brand new to C++ or coming from Python: read [Conventions](conventions.md), then the [C++ primer](cpp-primer/index.md) start-to-finish (about 30 minutes).
* If you're new to Vulkan: read the [Vulkan primer](vulkan-primer/index.md) before opening any Phase 2 substep.
* If you're already comfortable with both: jump to [Phase 0](phase-0-foundation/index.md) and read forward. The phase indexes give an at-a-glance picture; you don't need to read every substep linearly.

## Where to fix things

* If a code block here drifts from `src/render/renderer.cpp`, **the code is the source of truth.** Edit the doc.
* If a substep description disagrees with `ROADMAP.md`, **ROADMAP is the source of truth.** Edit the doc.
* If a daily log has a bug story this book missed in a "Common pitfalls" list, please add it.

Happy bug-hunting.
