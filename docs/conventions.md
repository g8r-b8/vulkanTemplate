# Conventions

These conventions are project-wide — they apply to the code you write, the chat transcripts you read, this book, and the daily logs. They are duplicated from `CLAUDE.md` and the project memory files; this page is the canonical short reference.

## Comment convention: `//` vs `///`

Comments in code blocks throughout this book follow a two-tier system:

| Prefix | Meaning | Lives in source? |
|---|---|---|
| `// comment` | Real comment. Stays in the source file forever. Use sparingly — only when the *why* is non-obvious. | Yes |
| `/// comment` | Pedagogical annotation. C++/Vulkan idiom explanation, Python ↔ C++ analogy, "why we picked this option". | **No.** Read-only commentary, never typed into source. |

When you read a chapter, expect heavy `///` on the first appearance of any new C++ or Vulkan idiom and very few once a concept is fluent. When you copy code into your editor, drop every `///` line.

### Example

```cpp
VkInstanceCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    /// ^^^ designated initializer syntax (C++20). Like Python kwargs but
    ///     for aggregates. Members not listed get zero-initialized.
    .pApplicationInfo = &app,
    .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
    /// ^^^ Vulkan loves uint32_t for counts. .size() returns size_t, so we
    ///     cast explicitly to silence -Wconversion.
    .ppEnabledExtensionNames = extensions.data(),
};

// Pass nullptr for the allocator argument — we never customize allocation.
if (vkCreateInstance(&info, nullptr, &instance_) != VK_SUCCESS) {
  throw std::runtime_error("vkCreateInstance failed");
}
```

The `///` lines are only in the chapter. The `//` line is real and stays.

## Patch / diff convention

For mid-file edits — where you're inserting a few lines into an existing function, not rewriting the whole thing — chapters use this format:

```text
  pick_physical_device();
+ create_logical_device();
  std::fprintf(stderr, "Vulkan setup ok so far.\n");
```

Reading the patch:

* Lines with **no prefix** (two-space indent only) are *anchors* — they already exist in the file. They locate the patch; do not retype them.
* Lines prefixed with **`+ `** are *new* — type the content **after the `+ `** into the file. The `+ ` itself is patch syntax, not part of the file.
* Lines prefixed with **`- `** are *deletions* — find the line and delete it.

The patch always shows 1–3 lines of unchanged context above and below the change so you can locate it unambiguously. The `+`/`-` combines with `//`/`///`:

```text
  vkCreateInstance(&info, nullptr, &instance_);
+ setup_debug_messenger(); // wire up validation-layer callbacks
+ /// Order: after instance creation, before any other vk* call —
+ /// we want validation messages from the very first surface query.
  create_surface();
```

Here you type the comment `// wire up validation-layer callbacks` and the function call line; you do **not** type the `///` lines.

## Daily-log convention

One file per working day, named `daily/YYYYMMDD.daily.md`. The format is loose, but the standard sections are:

* **Phase / substep status** — what completed, what's in progress.
* **Bugs caught** — anything that surprised you (typos during type-up, validation errors, segfaults, ordering issues). These feed directly into "Common pitfalls" sections of this book.
* **Project meta** — convention changes, tooling adjustments, planning notes.
* **Open items going into next session** — handoff to your next-day self.

When starting a session, read the most recent daily file first. When ending a session, append (or create) today's.

## Header file convention

Project headers use `.hpp` extension (C++) and follow `#pragma once`. They live alongside their `.cpp` in the same directory under `src/` (so `src/render/renderer.hpp` next to `src/render/renderer.cpp`). The `include/` directory is reserved for headers that need to be *public* across translation units far from their owner — for the moment that's empty.

## Naming conventions

* Types (classes, structs, enums): `PascalCase`. Example: `Renderer`, `Vertex`, `QueueFamilyIndices`.
* Free functions and methods: `snake_case`. Example: `create_instance()`, `find_memory_type()`.
* Member variables: `snake_case_` with trailing underscore. Example: `device_`, `swapchain_extent_`.
* Constants: `kCamelCase`. Example: `kMaxFramesInFlight`, `kTriangleVertices`.
* Namespaces: `lowercase`. Example: `vkt`.

These mirror what's actually in the codebase as of Phase 2; pre-existing source is the source of truth if anything drifts.

## C++ idiom cheatsheet

* Default to `nullptr` over `NULL` over `0` for pointers.
* Default to `static_cast<T>(x)` over `(T)x` for casts.
* Pass non-trivial structs by `const T&`, return by value (RVO / move).
* `std::vector<T>` for owned dynamic arrays; `std::array<T, N>` for fixed-size; raw `T*` only when interfacing with C APIs (and even then, often `vec.data()`).
* Prefer `auto` for iterator types and obvious initialisations; spell out the type for API-boundary clarity (e.g. don't `auto info = ...` for `VkBufferCreateInfo`).

## Vulkan struct convention

When you see a `VkSomethingCreateInfo`, the conventional construction is C++20 designated initializers with `.sType` first:

```cpp
VkBufferCreateInfo buf_info{
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = size,
    .usage = usage,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
};
```

* `sType` is mandatory. Vulkan uses it for runtime struct-type identification and extension chaining via `pNext`.
* Fields not listed get zero-initialized — that's how we say "use default" without spelling out every member.
* `pNext` defaults to `nullptr`. You'll only set it once we start chaining extension structs (Phase 3+ for some things, Phase 4+ for others).

That's the full convention set. The rest of the book assumes you've internalized these.
