# Geometry primer

Graphics is geometry first, code second. Every line of renderer code in this project — the perspective matrix in the uniform buffer, the `lookAt` for the camera, the cross product in the lighting shader, the AABB you'll write for hit detection in Phase 6 — is a literal translation of a geometric idea into floating-point arithmetic. If the geometric idea is fuzzy, the code reads as numerology. If the geometric idea is sharp, the code reads as obvious.

This primer is the **dense math layer** sitting between the C++/Vulkan primers and the substep chapters that derive specific matrices. Where the C++ primer teaches the language and the Vulkan primer teaches the API, this primer teaches the *substrate*: vectors, dot/cross products, matrices as transformations, coordinate systems, homogeneous coordinates, the perspective and view matrices, quaternions, collision primitives, and frustum culling.

## Why a separate primer?

The substep chapters in Phase 3 (uniform buffers, depth, free-look camera) call `glm::perspective`, `glm::lookAt`, `glm::rotate`, and assemble a model–view–projection matrix that the vertex shader applies to each vertex. They link to the official GLM docs and to vulkan-tutorial.com derivations. **None of that explains where the matrices come from.** This primer does. After reading it you should be able to:

- Multiply a 4×4 matrix by a 4-vector by hand on paper and predict what `gl_Position = mvp * vec4(pos, 1.0)` produces in the shader.
- Derive the 3×3 rotation matrix for an arbitrary axis from $\sin$ and $\cos$ of the angle.
- Write out the perspective-projection matrix from scratch, including the Vulkan-vs-OpenGL depth-range and Y-flip differences, without copy-pasting from a textbook.
- Build a `lookAt` matrix from `(eye, center, up)` by reasoning about basis vectors and inverse transforms, not by memorizing a recipe.
- Test whether a ray hits a sphere, an AABB, or a triangle, knowing exactly which quadratic / interval / barycentric identity you're using.
- Extract the six planes of a view frustum from a projection matrix and use them to cull objects before the GPU sees them.

## A warning on style

This section is **dense on math by design**. The default in graphics-programming books is to wave hands at the derivation and present "the formula" — the perspective matrix appears as if from the ceiling, with a footnote pointing at a textbook. That is not what we do here. Every standard matrix in this primer is derived from first principles, with the algebra spelled out. Display equations are heavy. Mermaid diagrams accompany every spatial idea. The goal is that you can put this primer down, get a piece of paper, and reconstruct any of these matrices from the definitions alone.

If you find the math density punishing on a first read, the recommendation is: skim each chapter once for the diagrams and the ELI5, then come back later when a Phase 3+ substep makes you go "wait, why is the matrix shaped like that?" The primer is also a reference, not just a sequential read.

## ELI5

Imagine you've been handed a giant, beautifully-illustrated cookbook for a cuisine you don't know. Every recipe says things like "fold the *roux* into the *mirepoix*, deglaze with *beurre blanc*" — and you've never met any of those words. You can follow the steps mechanically and the food will probably come out edible, but you will not understand *why* the recipe works or how to fix it when it goes wrong.

Geometry is the vocabulary of graphics. **Vectors** are the ingredients. **Matrices** are the techniques (fold, dice, sauté — each one transforms ingredients into a slightly different form). **Coordinate systems** are the kitchens (American, French, Japanese — same physics, different units and conventions). **Perspective projection** is the plating: how you arrange the finished dish on a flat plate so it *looks* three-dimensional under restaurant lighting. **Quaternions** are an unusual whisk that mixes ingredients in three rotational directions without tangling them — the alternative whisk (Euler angles) gets stuck at certain angles. **Collision tests** are the food-safety checks: did the meat reach 165°F, did two ingredients meant to stay separate touch.

By the end of this primer, when a Phase 3 substep says "we build the MVP matrix as $M_\text{model} \cdot M_\text{view} \cdot M_\text{proj}$ and the shader multiplies it onto each vertex", you'll read that the way a chef reads a recipe — every word a thing you can taste in your head, not a magic incantation.

## Reading order

```mermaid
flowchart TD
    Start([New to graphics math]) --> Vec[1. Vectors]
    Vec --> DotCross[2. Dot &<br/>cross products]
    DotCross --> Mat[3. Matrices &<br/>transformations]
    Mat --> Coords[4. Coordinate<br/>systems &<br/>handedness]
    Coords --> Homog[5. Homogeneous<br/>coordinates]
    Homog --> Persp[6. Perspective<br/>derivation]
    Persp --> View[7. View matrix]
    View --> Quat[8. Quaternions]
    Quat --> RayColl[9. Ray / AABB /<br/>sphere collision]
    RayColl --> Frustum[10. View frustum<br/>& culling]
    Frustum --> Done([Ready for Phase 3+<br/>substep matrix derivations])
```

The chain is not negotiable for chapters 1–6: each depends on the previous. Chapters 7–10 can be read in any order once 1–6 are internalized — view matrix and quaternions belong to camera work, ray/AABB and frustum to spatial-test work, and they're usefully independent.

## Chapters

1. [Vectors](vectors.md) — ordered tuples, magnitude, normalization, the standard basis. The unit-of-account for every other chapter.
2. [Dot and cross products](dot-and-cross-products.md) — the two scalar/vector products that do 90% of the work in shaders. Algebraic *and* geometric forms, with the bridge derived.
3. [Matrices and transformations](matrices-and-transformations.md) — matrices as linear maps. Rotation, scale, shear derived from basis vectors. Inverse identities for the cheap cases.
4. [Coordinate systems and handedness](coordinate-systems-and-handedness.md) — right-handed vs left-handed, OpenGL vs Vulkan vs DirectX NDC, Y-up vs Z-up. Where this project lives and how to convert.
5. [Homogeneous coordinates](homogeneous-coordinates.md) — the $w$ trick. Why translation is *not* a linear map in $\mathbb{R}^3$ and how the 4×4 promotion fixes that.
6. [Perspective derivation](perspective-derivation.md) — **the** chapter. Similar triangles to a 4×4 projection matrix, with both OpenGL and Vulkan depth-mappings derived, plus the Y-flip.
7. [View matrix](view-matrix.md) — `lookAt` as the inverse of the camera's world transform, derived from the orthonormal basis it builds.
8. [Quaternions](quaternions.md) — gimbal lock as the failure that motivates them; Hamilton multiplication; quaternion → matrix; slerp.
9. [Ray / AABB / sphere collision](ray-aabb-sphere-collision.md) — ray-sphere quadratic, ray-AABB slab method, Möller–Trumbore for ray-triangle. The math used in every hit-detection routine.
10. [View frustum and culling](view-frustum-and-culling.md) — extract the 6 planes from any projection matrix; reject objects per-plane; why this is the cheapest perf win in a 3D renderer.

## Notation used throughout

- **Lower-case bold letters** denote vectors: $\vec{v}$, $\vec{p}$, $\vec{n}$. We treat vectors as column vectors by default.
- **Upper-case letters** denote matrices: $M$, $R$, $T$, $P$. When the context is geometric, $M_\text{model}$, $M_\text{view}$, $M_\text{proj}$.
- **Hat letters** denote unit vectors: $\hat{n}$, $\hat{i}$, $\hat{j}$, $\hat{k}$.
- **Scalars** are italic lower-case: $a$, $b$, $\theta$, $t$.
- $|\vec{v}|$ is the magnitude of $\vec{v}$. $\vec{v} \cdot \vec{w}$ is the dot product. $\vec{v} \times \vec{w}$ is the cross product.
- Right-handed coordinate systems unless explicitly otherwise.

## Cross-references

- [Conventions](../conventions.md) — comment, patch, and naming rules used in any code blocks here.
- [Phase 3 — 3D primitives + camera](../phase-3-3d-primitives-and-camera/index.md) — where these matrices first appear in the renderer.
- [C++ primer](../cpp-primer/index.md), [Vulkan primer](../vulkan-primer/index.md) — sibling primers.

## Current context

_As of 2026-05-25. Status: **stable reference**._

This primer is a *reference layer*, not a substep tracker. Its content does not change as Phase 3 substeps complete — the math of perspective projection and quaternion slerp is the same in 2026 as it was in 1960. What changes is which chapters the live codebase is currently exercising. As of today:

- Chapters 1–5 (vectors, dot/cross, matrices, coordinate systems, homogeneous coords) are used everywhere in `src/render/renderer.cpp` and the vertex shader.
- Chapters 6–7 (perspective derivation, view matrix) are exercised by the model/view/projection uniform buffer set up in Substep 3.4 (`glm::perspective`, `glm::lookAt`).
- Chapter 8 (quaternions) is not yet exercised — the free-look camera in 3.7 will be the first user.
- Chapters 9–10 (collision, frustum culling) are not yet exercised — Phase 5 (broad-phase culling) and Phase 6 (hit detection) bring them in.

Treat each chapter as "always available"; pull it off the shelf when a substep makes you ask "why this matrix?" or "why this test?".
