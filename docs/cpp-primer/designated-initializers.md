# Designated initializers

A small C++20 feature with outsized impact on how Vulkan code reads. Once you internalize it, the wall of `VkXxxCreateInfo{ .sType = ..., .field = ..., ... }` patterns becomes natural.

## What it is

Designated initializers let you initialize an aggregate (struct/class with public data members, no user-defined constructor, etc.) by *naming* the fields you set:

```cpp
struct Point { float x; float y; float z; };

Point p{ .x = 1.0f, .y = 2.0f, .z = 3.0f };
                  /// like Python kwargs, but it's actually creating a struct.
```

Without designated initializers, you'd have to write:

```cpp
Point p{1.0f, 2.0f, 3.0f};  // positional - order matches member declaration order
```

The positional form works, but for any struct with more than three fields it becomes unreadable. Vulkan's `VkSwapchainCreateInfoKHR` has 15 fields; positional initialization is a non-starter.

## ELI5

Imagine ordering a custom sandwich from a deli. The old, positional way of ordering is:

> "I'll take a white-bread, turkey, swiss, no-tomato, extra-mayo, no-mustard, toasted, cut-in-half sandwich."

You have to say *every* option in *exactly* the right order. If you forget one or get the order wrong, the sandwich-maker is confused. If they add a new option next month (lettuce style), the whole order template shifts and everyone's old orders break.

The new way — designated initializers — is more like filling out an order form with named checkboxes:

> "Bread: white. Meat: turkey. Cheese: swiss. Mayo: extra. Toasted: yes."

You only mention what matters to you. Everything else gets the deli's defaults (no mustard, no tomato, regular slice). The order is self-documenting; somebody reading it later instantly knows what you actually wanted versus what was implied. And if the deli adds a new option, your old orders still work — they just take the default for the new field.

C++20's designated initializers are the order-form style for filling in struct fields by name. Vulkan structs typically have 8 to 20 fields, most of which are *almost always* their default. Writing them positionally would be unreadable; writing them by name keeps just the interesting bits visible.

```mermaid
flowchart LR
    subgraph positional[Positional - old style]
        P1[Field 1 value]
        P2[Field 2 value]
        P3[Field 3 value]
        P4[...]
        PN[Field N value]
        P1 --> P2 --> P3 --> P4 --> PN
        Note1[Every field<br/>required, in order]
    end
    subgraph designated[Designated - C++20]
        D1[.sType = ...]
        D3[.size = ...]
        D5[.usage = ...]
        Note2[Skip what you<br/>don't care about,<br/>name what you set]
    end
```

## Rules

1. Fields must appear in **declaration order** (this differs from C99's version of the feature, which is order-independent).
2. You can **skip** fields — they get default-initialized (zero for fundamental types, default-constructor for class types).
3. Mixing designated and positional is **not allowed**.

So this is fine:

```cpp
Point p{ .x = 1.0f, .z = 3.0f };  // y defaults to 0.0f
```

But this is not:

```cpp
Point p{ .x = 1.0f, 2.0f };  // ERROR: can't mix
Point p{ .y = 2.0f, .x = 1.0f };  // ERROR: out of declaration order
```

## Why Vulkan loves this

Vulkan structs have a lot of fields, most of which are usually default-valued. Without designated initializers, you'd write:

```cpp
VkBufferCreateInfo info;
info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
info.pNext = nullptr;
info.flags = 0;
info.size = 1024;
info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
info.queueFamilyIndexCount = 0;
info.pQueueFamilyIndices = nullptr;
```

With them, you write:

```cpp
VkBufferCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = 1024,
    .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
};
/// pNext = nullptr (default)
/// flags = 0 (default)
/// queueFamilyIndexCount = 0 (default)
/// pQueueFamilyIndices = nullptr (default)
```

Half the code, and every line is meaningful — nothing said for the sake of "I had to specify all fields."

## The `sType` convention

Every Vulkan `*CreateInfo` (and many other) struct has an `sType` field. It's how Vulkan implements runtime extension polymorphism: the same memory layout can mean different things depending on the value of `sType`, and the `pNext` pointer points to a chain of further structs each with their own `sType`.

You always set `sType` first because:

1. It's the first member declaration in every Vulkan struct.
2. It's mandatory — Vulkan won't accept a struct with `sType = 0`.
3. Reading it first as you write the struct makes the type identification visible.

So the canonical project style is:

```cpp
VkFooCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_FOO_CREATE_INFO,  // always first
    .field1 = ...,
    .field2 = ...,
    // skip whatever defaults are fine
    .fieldN = ...,
};
```

## What gets defaulted

When you skip a field with designated initializers, it gets **value-initialized**, which means:

| Field type | Default value |
|---|---|
| Fundamental (`int`, `float`, `uint32_t`, ...) | `0` |
| Pointer (`T*`) | `nullptr` |
| `enum` | `0` (whatever that maps to) |
| `bool` | `false` |
| Aggregate struct | Recursively value-initialized |
| Class with default constructor | Default-constructed |
| Class without a default constructor | Error — you must initialize |

For Vulkan, every flags field is `0` (no flags), every count field is `0`, every pointer field is `nullptr`. This matches Vulkan's "all defaults are off / none / null" convention almost perfectly.

## Nested designated initializers

You can designate inside nested structs:

```cpp
VkImageViewCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
    .image = swapchain_images_[i],
    .viewType = VK_IMAGE_VIEW_TYPE_2D,
    .format = swapchain_format_,
    .components = {
        .r = VK_COMPONENT_SWIZZLE_IDENTITY,
        .g = VK_COMPONENT_SWIZZLE_IDENTITY,
        .b = VK_COMPONENT_SWIZZLE_IDENTITY,
        .a = VK_COMPONENT_SWIZZLE_IDENTITY,
    },
    .subresourceRange = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel = 0,
        .levelCount = 1,
        .baseArrayLayer = 0,
        .layerCount = 1,
    },
};
```

`components` and `subresourceRange` are themselves Vulkan structs (`VkComponentMapping` and `VkImageSubresourceRange`). They get their own designated-init block. Indentation usually makes the nesting clear.

## Compile-time errors you'll see

If you typo a field name:

```cpp
VkBufferCreateInfo info{
    .stype = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,  /// lowercase typo
    .size = 1024,
};
```

g++ output:

```
error: 'VkBufferCreateInfo' has no non-static data member named 'stype'
```

Fast and unambiguous. This is one of the major reasons designated initializers beat positional + comments — the compiler catches typos at the field name.

If you list fields out of order:

```cpp
VkBufferCreateInfo info{
    .size = 1024,
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,  /// after .size - out of order
};
```

g++ output:

```
sorry, unimplemented: non-trivial designated initializers not supported
```

or

```
error: designator order for field 'VkBufferCreateInfo::sType' does not match
       declaration order in 'VkBufferCreateInfo'
```

(The exact error varies by compiler version.) Fix: reorder to match the struct's declaration order, with `sType` first.

## `-Wno-missing-field-initializers`

In `CMakeLists.txt` you'll see:

```cmake
target_compile_options(vk_template PRIVATE
  -Wall -Wextra -Wpedantic -Wno-missing-field-initializers
)
```

The `-Wno-missing-field-initializers` opt-out exists *because* we use designated initializers heavily. With `-Wall -Wextra`, the compiler would otherwise warn every time we skip a field — but with designated initializers, skipping fields is the whole point. The flag turns that one warning off while leaving the rest of the strict warnings on.

## Comparison to Python `dataclass`

```python
from dataclasses import dataclass

@dataclass
class Point:
    x: float = 0.0
    y: float = 0.0
    z: float = 0.0

p = Point(x=1.0, z=3.0)  # y defaults to 0.0
```

is almost exactly:

```cpp
struct Point { float x = 0.0f; float y = 0.0f; float z = 0.0f; };
Point p{ .x = 1.0f, .z = 3.0f };
```

The only real difference: in Python, you can pass keyword args in any order. In C++ designated initializers, declaration order must be preserved. That's the C++ tradeoff for keeping aggregate layout predictable.

## Common pitfalls

* **`sType` mismatch.** Setting `.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO` on a `VkImageCreateInfo` — the compiler can't catch this (the enum values are all the same `int` type). Vulkan validation layers will catch it at runtime; the message will tell you "expected VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO." Always start from the type and let your IDE / muscle memory pick the matching sType.
* **Forgetting `sType` entirely.** It zero-defaults, which Vulkan interprets as "uninitialized struct" → validation error. Always include it.
* **Order-of-declaration changes.** If a newer Vulkan SDK reorders fields in a struct (rare but happens), your designated init will fail to compile — that's good, it's a heads-up that the API moved. Re-read the struct, fix the order.
* **`pNext` chains in unfamiliar order.** Some extensions require `pNext` to chain to a follow-on struct. Designated init handles this fine; you just need to remember the chain is *linked-list*, not a flat field — set `.pNext = &nextStruct`.

## Cross-references

* [Conventions — Vulkan struct convention](../conventions.md#vulkan-struct-convention)
* [Vulkan primer — Handles and lifetimes](../vulkan-primer/handles-and-lifetimes.md) — why `sType` exists.
* [Substep 2.1 — Instance and validation](../phase-2-vulkan-bringup/2.1-instance-and-validation.md) — first encounter with `VkApplicationInfo` and `VkInstanceCreateInfo`.

## Exercises

1. Write `VkSemaphoreCreateInfo` as a designated initializer. What's the bare minimum you need to specify?
2. Find a Vulkan struct with a non-trivial nested struct (`VkImageViewCreateInfo` is a good one). Write it with all defaults skipped — what's the minimal field set required for a 2D image view of a color image?
3. Add `#define VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO 999` before including vulkan.h and see what breaks. (Don't actually do this — but trace what would happen at runtime.)

## Current context

_As of 2026-05-24._

Where this shows up in the live codebase — essentially every `VkSomethingCreateInfo` in `renderer.cpp` is written this way. A few representative sites:

- `src/render/renderer.cpp:443-457` — `VkApplicationInfo` + `VkInstanceCreateInfo` in `create_instance()`. Minimal, sType-first style.
- `src/render/renderer.cpp:569-583` — `VkSwapchainCreateInfoKHR` in `create_swapchain()` — 12+ fields, the case where positional initialization would be unreadable.
- `src/render/renderer.cpp:615-635` — `VkImageViewCreateInfo` in `create_image_views()`, including the nested `.components = {...}` and `.subresourceRange = {...}` blocks (this is the exact example used in the "Nested designated initializers" section).
- `src/render/renderer.cpp:725-803` — `create_graphics_pipeline()` is a dense run of designated-init structs: `VkPipelineVertexInputStateCreateInfo`, `VkPipelineInputAssemblyStateCreateInfo`, `VkPipelineViewportStateCreateInfo`, `VkPipelineRasterizationStateCreateInfo`, `VkPipelineMultisampleStateCreateInfo`, `VkPipelineColorBlendStateCreateInfo`, `VkPipelineDynamicStateCreateInfo`, `VkPipelineLayoutCreateInfo`, `VkGraphicsPipelineCreateInfo` — all in one function.
- `src/render/renderer.cpp:32-51` — non-Vulkan use: the project's own `Vertex::binding_description()` and `Vertex::attribute_descriptions()` return designated-init `VkVertexInputBindingDescription` / `VkVertexInputAttributeDescription` values.

Notes:
- Every struct in the file starts with `.sType = VK_STRUCTURE_TYPE_*` as field one, matching the project convention. Two-stage structs (e.g. `VkSwapchainCreateInfoKHR` in `create_swapchain` at lines 585-592) start designated and then assign extra fields with `info.field = ...` when the value isn't known until after a branch — that's allowed and the codebase uses it.
