# Coordinate systems and handedness

If matrices are the verbs of graphics, coordinate systems are the dialects the verbs are spoken in. Two engines can both be using "the perspective matrix" and produce different output because they disagree on which axis points up, which way the Z-axis points "out of the screen", and where on the screen $y = 0$ lives. This chapter is the dialect map: which conventions exist, why they exist, where this project lives, and how to convert between them.

## ELI5

Imagine four people from four different countries describing how to get to the supermarket from your front door. Person A says "go 100 meters east, then 50 meters north". Person B says "go 100 meters right, then 50 meters forward — and by the way, 'north' for me means *down*, because I'm reading off a map I'm holding flat in front of me". Person C uses left/right based on which way *they're* facing, not you. Person D measures distance in stadia.

Everyone is correct. Everyone agrees on the supermarket's location. But you cannot just copy-paste Person B's directions and follow Person A's interpretation of "north" — you'll end up somewhere wrong, in a flipped, mirrored, or shifted way.

Coordinate systems in graphics are exactly this. Same physical space, same camera, same triangle — but if you mix an OpenGL projection matrix with a Vulkan-expected NDC, the triangle ends up upside-down on screen, or at the wrong depth, or culled when it shouldn't be. The math doesn't break; the dialects mismatch. This chapter is the dictionary.

## Handedness: right-handed vs left-handed

A 3D coordinate system is **right-handed** if you can point your right hand's thumb along the positive X-axis, your index finger along the positive Y-axis, and your middle finger along the positive Z-axis. If you have to use your *left* hand to make that gesture, the system is **left-handed**.

Equivalently: right-handed means $\hat{i} \times \hat{j} = \hat{k}$ (X cross Y gives Z). Left-handed means $\hat{i} \times \hat{j} = -\hat{k}$ (X cross Y gives the *negative* Z).

```mermaid
flowchart LR
    subgraph RH["Right-handed (i × j = k)"]
        RHi["+X right"]
        RHj["+Y up"]
        RHk["+Z toward viewer<br/>(out of screen)"]
    end
    subgraph LH["Left-handed (i × j = −k)"]
        LHi["+X right"]
        LHj["+Y up"]
        LHk["+Z away from viewer<br/>(into screen)"]
    end
```

There is no "correct" choice. It's a convention; you live with whichever one your tools picked. The practical consequences:

- **Rotation matrices** have sign flips. A right-handed rotation about the Y-axis is "X tilts toward $-Z$"; a left-handed rotation about the Y-axis is "X tilts toward $+Z$". The $\pm\sin\theta$ entries swap places.
- **Cross-product winding** flips. A counter-clockwise triangle in right-handed coords is clockwise in left-handed coords if you also flip Z.
- **Cameras "look down" a different sign of Z.** In a typical right-handed setup, the camera looks down the **negative** Z-axis (so that things in front of the camera have negative Z in view space). In a typical left-handed setup, the camera looks down the **positive** Z-axis.

The graphics ecosystem is split:

- **Right-handed**: OpenGL world/view (long-standing convention), GLM by default, most CAD tools, most physics middleware (Bullet, PhysX in default mode).
- **Left-handed**: DirectX historically, Unreal Engine world space (Y-up, left-handed), Unity world space (Y-up, left-handed).

Vulkan does not mandate a world-space handedness — it only fixes the *normalized device coordinate* (NDC) conventions, discussed below. You can build a Vulkan renderer in either handedness as long as your matrices map your chosen world space into the NDC Vulkan expects.

## Normalized device coordinates (NDC)

After the projection matrix runs and the perspective divide happens (see [perspective-derivation.md](perspective-derivation.md)), every vertex sits in **clip space**, then **NDC** after the divide. NDC is a fixed box: every visible point lies in some standard range, and the GPU rasterizes from there. The *shape* of that box is API-specific.

### OpenGL NDC

OpenGL's NDC is a symmetric cube:

$$
x \in [-1, 1], \quad y \in [-1, 1], \quad z \in [-1, 1]
$$

with $+Y$ **up** on screen and $+X$ **right**. The depth value $-1$ is the near plane; $+1$ is the far plane. This is the convention `glm::perspective` produces *by default* — without `GLM_FORCE_DEPTH_ZERO_TO_ONE`, you get OpenGL-style $z \in [-1, 1]$.

### Vulkan NDC

Vulkan's NDC differs in **two ways**:

$$
x \in [-1, 1], \quad y \in [-1, 1], \quad z \in [0, 1]
$$

with $+Y$ **down** on screen and $+X$ **right**. The depth range is $[0, 1]$, not $[-1, 1]$.

Two practical consequences:

1. The depth-range difference. The perspective matrix entries that map view-space $z$ to NDC $z$ change. This is exactly what `GLM_FORCE_DEPTH_ZERO_TO_ONE` toggles in GLM. The math is derived from scratch in [perspective-derivation.md](perspective-derivation.md).

2. The Y-axis flip. If you use a GLM-style "Y-up" right-handed world and an unmodified projection matrix that's been told the Y axis is up, your triangle renders *upside down* on a Vulkan surface unless you compensate. The simplest fix is to negate the $(1,1)$ entry of the projection matrix — call it the **Y-flip** — which inverts the Y component of every projected vertex before NDC.

```cpp
glm::mat4 proj = glm::perspective(fov, aspect, near, far);
proj[1][1] *= -1.0f;
/// GLM stores column-major: proj[col][row]. We're flipping the
/// element at column 1, row 1, which is the entry that gets
/// multiplied with v.y. After this, +Y in world maps to -Y in NDC,
/// which is "up" on a Vulkan-image-coordinate surface.
```

This single line is in essentially every Vulkan tutorial that uses GLM. We derive *why* `proj[1][1] *= -1` does what it does in [perspective-derivation.md](perspective-derivation.md).

### Why Vulkan's Y is down

Vulkan's NDC matches **image-space coordinates**: in image storage, pixel $(0, 0)$ is the top-left corner and pixel rows index *downward* from there. This is the same as how `.png`/`.bmp` files are laid out, how compositors index framebuffers, and how mouse-cursor coordinates work on most window systems. By aligning NDC with image-space, Vulkan reduces the number of axis flips needed when sampling textures, blitting buffers, or interpreting render-target memory.

OpenGL's $+Y$-up NDC is the historical math convention (Y-up matches Cartesian math papers from the 1800s) but it requires a *flip* between framebuffer memory and "what shows on the screen", which is hidden in the driver. Vulkan exposes that flip rather than hiding it.

### DirectX NDC

DirectX 11/12 use:

$$
x \in [-1, 1], \quad y \in [-1, 1], \quad z \in [0, 1]
$$

with $+Y$ **up** on screen, and (by default) a **left-handed** convention. The depth range matches Vulkan; the Y direction matches OpenGL; the handedness is opposite to OpenGL. Different mix of conventions; just another dialect.

## Y-up vs Z-up world space

NDC is fixed by the API; *world* space is a choice. Two common conventions:

- **Y-up.** $+Y$ is "up" in the world, $+X$ is "right", $\pm Z$ is "forward" or "backward". Standard in graphics-engine world space: Unity, Unreal, most game engines, GLM defaults, most asset-pipeline tools (glTF specifies $+Y$-up).
- **Z-up.** $+Z$ is "up" in the world, $+Y$ is "forward" (or sometimes $+X$ is forward, $+Y$ is left). Standard in CAD (AutoCAD, SolidWorks, Fusion 360), in robotics (ROS uses Z-up by default), in geographic-information systems, in Blender's world coordinates, and traditionally in physics-engine "world" frames.

The Y-up convention comes from screen-space being a natural extension of 2D graphics: $+Y$ on screen is "up" (in OpenGL), so $+Y$ in the world being "up" lines up nicely with the projection. The Z-up convention comes from engineering and from how humans naturally describe a flat ground plane: the "up" direction is normal to the floor, and if the floor is the $XY$ plane, then $Z$ is up.

Neither is more correct. Most game engines use Y-up because the projection / camera math has slightly fewer mental gymnastics. Most CAD / engineering / Blender users use Z-up because the ground is the X-Y plane and "elevation" naturally means $z$.

### This project: Z-up world, Vulkan NDC

We use a **Z-up world** with a **Vulkan NDC** target. The reasons:

- A car-combat game has a flat ground plane (the arena). "Up" being $+Z$ keeps the ground at $z = 0$ and makes elevation queries (jumping, car-flip detection) read naturally as a $z$ component.
- The cars' "forward" is $+Y$ (or $-Y$ for "reverse"), "right" is $+X$, and "up" is $+Z$. Matches the engineering convention for vehicles.
- Vulkan NDC is non-negotiable (we picked the API).

The conversion happens inside the view matrix: the camera's `lookAt` is built with a "up" vector of $(0, 0, 1)$ rather than $(0, 1, 0)$, and the resulting view matrix rotates Z-up world coordinates into the camera's Y-down (post-Y-flip) clip space. The CPU does the conversion once per frame via the view + projection matrices; the vertex shader is none the wiser.

## Converting between conventions

Three operations cover essentially every conversion you'll do:

### Axis negation

To convert from Y-up to Z-up while keeping right-handedness, negate one of the swapped axes. Example: $(x, y, z)_\text{Y-up} \to (x, -z, y)_\text{Z-up}$. The matrix form is

$$
\begin{pmatrix} 1 & 0 & 0 \\ 0 & 0 & -1 \\ 0 & 1 & 0 \end{pmatrix}
$$

Check: $\hat{i} \to \hat{i}$ (X unchanged), $\hat{j}_\text{Y-up} = (0, 1, 0) \to (0, 0, 1) = \hat{k}_\text{Z-up}$ (old Y becomes new Z), $\hat{k}_\text{Y-up} = (0, 0, 1) \to (0, -1, 0)$ (old Z becomes new $-Y$). Right-handedness preserved because the determinant is $+1$.

### Axis swap

Pure swap of two axes (no negation) *flips handedness* — the determinant is $-1$. Example: swap Y and Z, getting $(x, z, y)$. This converts between OpenGL-style and DirectX-style world spaces.

### Winding-order flip

If a conversion includes a single axis negation or a single swap (any operation with determinant $-1$), then triangles that wound counter-clockwise in the source coords wind clockwise in the destination — and your **backface culling** test will be backward. The fix is to either reverse the index buffer for every triangle (expensive) or to flip the pipeline's `frontFace` from `VK_FRONT_FACE_COUNTER_CLOCKWISE` to `VK_FRONT_FACE_CLOCKWISE` (free; one Vulkan pipeline-state flag).

In this project, our combination of "Z-up right-handed world" + "Vulkan NDC with $-1$ Y-flip" works out: the Y-flip is a single negation (determinant $-1$), which would flip winding, but it's applied *after* perspective transformation, on the projected coordinates — at which point the rasterizer is reading `VK_FRONT_FACE_*`, not winding from the buffer. So we set `frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE` (the usual default) and the math works out. *That detail is worth verifying empirically the first time you draw a back-cull-sensitive mesh, in case any other sign flip is hiding.*

## A quick reference table

| Convention | NDC X | NDC Y | NDC Z | Default world Y-up? |
|---|---|---|---|---|
| OpenGL | $[-1, 1]$ | $[-1, 1]$ (up) | $[-1, 1]$ | yes |
| Vulkan | $[-1, 1]$ | $[-1, 1]$ (down!) | $[0, 1]$ | n/a (free) |
| DirectX | $[-1, 1]$ | $[-1, 1]$ (up) | $[0, 1]$ | yes |
| **This project** | $[-1, 1]$ | $[-1, 1]$ (down, post-flip) | $[0, 1]$ | **Z-up** |

## A debugging checklist

When a triangle renders wrong (upside down, mirrored, behind the camera, depth-test culled when it shouldn't be), suspect coordinate-system mismatch. Walk this list:

1. **Y-flip applied?** `proj[1][1] *= -1.0f` is the line. Missing it means everything renders upside-down.
2. **Depth range matches API?** `GLM_FORCE_DEPTH_ZERO_TO_ONE` must be `#define`d before including GLM, or you'll get OpenGL's $[-1, 1]$ depth and Vulkan's depth-test (default `VK_COMPARE_OP_LESS`) will silently reject most fragments.
3. **Camera looking the right way?** `lookAt` builds a view matrix that puts the camera at the origin looking down $-Z$ in view space (right-handed). Make sure your `target` is genuinely in front of `eye`.
4. **Backface winding correct?** If half your mesh is invisible, try toggling `frontFace` between CW and CCW; if the visible half swaps, you've got a winding mismatch.
5. **Up vector correct?** In a Z-up world, the camera up is $(0, 0, 1)$, not $(0, 1, 0)$. Mixing these gives a wildly tilted camera.

Most "my triangle is missing" or "the world is upside-down" bugs in a first Vulkan renderer come from exactly one item on this list.

## Cross-references

- [Vectors](vectors.md), [Matrices and transformations](matrices-and-transformations.md) — prerequisites.
- [Homogeneous coordinates](homogeneous-coordinates.md) — next chapter, where the perspective divide enters.
- [Perspective derivation](perspective-derivation.md) — where the Vulkan depth and Y-flip details are derived from scratch.
- [View matrix](view-matrix.md) — uses the world's "up" convention.

## Current context

_As of 2026-05-25. Status: **stable reference**._

`GLM_FORCE_DEPTH_ZERO_TO_ONE` is set in the build (CLAUDE.md: tech-stack section), so GLM's `glm::perspective` already produces $z \in [0, 1]$. The renderer applies the Y-flip wherever the perspective matrix is constructed. World space is intended to be Z-up; as of Phase 3.4 only a triangle is rendered and the convention has not yet visibly mattered, but Phase 3.5+ (depth buffer, cube, free-look camera) will exercise it.
