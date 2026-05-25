# Vectors

A vector is the simplest object in graphics that isn't a number. Everything downstream — matrices, transformations, projections, collisions — is built out of vectors. If you internalize one chapter in this primer, this is the one.

## ELI5

Picture a treasure map. You're standing on the X marked "you are here". The map tells you: *walk 3 paces east and 4 paces north*. That instruction is a vector. It has a **direction** (northeast-ish) and a **magnitude** (5 paces, by Pythagoras: $\sqrt{3^2 + 4^2}$).

Now picture the X itself: a specific spot on the island. That is *also* representable as a vector — measured from the corner of the map, the X might be at $(7, 2)$. Same data structure, different *interpretation*. One is "where I am"; the other is "where to go next". Graphics code does this all day: the same three floats `(1.0, 2.0, 3.0)` might be the position of a vertex, the direction a camera is facing, or the surface normal of a triangle, depending on which line of code reads them. Context decides; the math doesn't care.

## Definition

A vector in $\mathbb{R}^n$ is an ordered tuple of $n$ real numbers, called its **components**. In graphics we almost exclusively use $\mathbb{R}^2$ and $\mathbb{R}^3$ (and $\mathbb{R}^4$ once we get to [homogeneous coordinates](homogeneous-coordinates.md)). We write a 3-vector as a column:

$$
\vec{v} = \begin{pmatrix} v_x \\ v_y \\ v_z \end{pmatrix}
$$

The **column-vector convention** is not an arbitrary choice — it controls the side of the matrix that vectors get multiplied onto. We'll always treat a vector as a column, so a matrix-vector product is $M \vec{v}$ (matrix on the left). GLM, OpenGL, and Vulkan all follow this convention. DirectX historically used row vectors and right-multiplied them ($\vec{v} M$). The arithmetic is mirror-image; the matrices are transposed relative to each other. We are consistently column-vector throughout this book.

## Two interpretations: points and directions

The same tuple of components $(v_x, v_y, v_z)$ can mean two distinct geometric things:

1. **A point in space.** "The camera is at $(0, 0, 5)$." The vector's components are *coordinates* measured from the origin.
2. **A direction with a magnitude.** "The light points in direction $(0, -1, 0)$." The vector's components describe a displacement, an arrow, with no fixed anchor.

These behave *differently under transformations*. Translating a point moves it; translating a direction does nothing — a direction has no position to move. We'll come back to this in [homogeneous coordinates](homogeneous-coordinates.md), where the 4th component $w$ encodes which interpretation applies ($w=1$ for points, $w=0$ for directions).

```mermaid
flowchart LR
    subgraph Point["Point: 'where'"]
        P["(3, 4)<br/>= the X on the map"]
    end
    subgraph Direction["Direction: 'which way + how far'"]
        D["(3, 4)<br/>= 'walk 3 east, 4 north'"]
    end
```

## Addition and subtraction — the parallelogram rule

Two vectors of the same dimension add component-wise:

$$
\vec{a} + \vec{b} = \begin{pmatrix} a_x \\ a_y \\ a_z \end{pmatrix} + \begin{pmatrix} b_x \\ b_y \\ b_z \end{pmatrix} = \begin{pmatrix} a_x + b_x \\ a_y + b_y \\ a_z + b_z \end{pmatrix}
$$

Geometrically: place $\vec{b}$'s tail at $\vec{a}$'s head, and $\vec{a} + \vec{b}$ is the arrow from the origin to $\vec{b}$'s new head. Equivalently, draw both vectors from the origin and complete the parallelogram; the diagonal is the sum.

```mermaid
flowchart LR
    O((O)) ---|"a"| A((A))
    O ---|"b"| B((B))
    A ---|"b"| C((A+B))
    B ---|"a"| C
```

Subtraction is addition of the negation: $\vec{a} - \vec{b} = \vec{a} + (-\vec{b})$. Geometrically, $\vec{a} - \vec{b}$ is the arrow *from* $\vec{b}$ *to* $\vec{a}$. This is the single most useful identity in graphics:

> **The displacement from point $P$ to point $Q$ is $\vec{Q} - \vec{P}$.**

"Camera looks at target" → forward direction is `target - eye`. "Player A wants to shoot player B" → bullet direction is `(B.position - A.position)`, then normalized. The renderer is full of this pattern.

## Scalar multiplication

Multiplying a vector by a real number $s$ scales every component:

$$
s \vec{v} = \begin{pmatrix} s v_x \\ s v_y \\ s v_z \end{pmatrix}
$$

Geometrically, $s \vec{v}$ points in the same direction as $\vec{v}$ (if $s > 0$) or opposite (if $s < 0$), and its length is $|s|$ times the length of $\vec{v}$. If $s = 0$, you get the zero vector.

Common usage: `position + velocity * dt` advances a position by velocity scaled by the timestep. This is Euler integration, the simplest physics integrator, and it's two operations from this section combined.

## Magnitude (norm)

The length of a vector is the Euclidean norm. For a 3-vector:

$$
|\vec{v}| = \sqrt{v_x^2 + v_y^2 + v_z^2}
$$

This is just the Pythagorean theorem extended to 3D. In 2D, $|\vec{v}| = \sqrt{v_x^2 + v_y^2}$ is the hypotenuse of a right triangle with legs $v_x$ and $v_y$. In 3D, you first compute the diagonal of the $v_x$/$v_y$ rectangle in the floor plane ($\sqrt{v_x^2 + v_y^2}$), then form a right triangle with that as one leg and $v_z$ as the other; the hypotenuse is $\sqrt{(v_x^2 + v_y^2) + v_z^2}$.

The magnitude is a non-negative real number with units of "length" in whatever space the vector lives in (world meters, screen pixels, NDC units…).

**Performance note.** Computing $|\vec{v}|$ requires a square root, which used to be expensive and is now cheap on modern hardware but still avoided when not needed. The squared magnitude

$$
|\vec{v}|^2 = v_x^2 + v_y^2 + v_z^2
$$

is the workhorse used when only *comparison* matters. "Is $\vec{a}$ closer to me than $\vec{b}$?" can be answered by comparing $|\vec{a}|^2$ to $|\vec{b}|^2$ — the square root is monotonic, so the comparison is preserved, and you save the `sqrt`. You'll see `glm::length2(v)` in performance-sensitive code for exactly this reason.

## Unit vectors and normalization

A **unit vector** is a vector of magnitude 1. Unit vectors carry only direction, no length. To convert any non-zero vector to a unit vector pointing the same way — to **normalize** it — divide by its magnitude:

$$
\hat{v} = \frac{\vec{v}}{|\vec{v}|}
$$

We write unit vectors with a hat: $\hat{v}$. The verification that $|\hat{v}| = 1$ is one line:

$$
|\hat{v}| = \left| \frac{\vec{v}}{|\vec{v}|} \right| = \frac{|\vec{v}|}{|\vec{v}|} = 1
$$

Normalization is **undefined for the zero vector** — you'd divide by zero. Real code guards against this:

```cpp
glm::vec3 safe_normalize(glm::vec3 v) {
    float len = glm::length(v);
    /// glm::length runs sqrt(dot(v, v)). For graphics math we trust the
    /// scalar's finiteness — NaN guards are usually unnecessary.
    if (len < 1e-6f) return glm::vec3(0.0f);
    return v / len;
}
```

Almost every direction-carrying vector in a renderer is kept unit-length: surface normals, light directions, the camera's forward / right / up basis. When in doubt, normalize. When you've normalized and *know* the math preserves length, don't waste a normalize.

## The standard basis

In 3D the three **standard basis vectors** are the unit vectors along the three coordinate axes:

$$
\hat{i} = \begin{pmatrix} 1 \\ 0 \\ 0 \end{pmatrix}, \quad
\hat{j} = \begin{pmatrix} 0 \\ 1 \\ 0 \end{pmatrix}, \quad
\hat{k} = \begin{pmatrix} 0 \\ 0 \\ 1 \end{pmatrix}
$$

Any 3-vector can be written uniquely as a linear combination of these:

$$
\vec{v} = v_x \hat{i} + v_y \hat{j} + v_z \hat{k}
$$

This is so obvious it sounds tautological — and it is — but it's the bedrock of what a "matrix transformation" means. When we get to [matrices and transformations](matrices-and-transformations.md), the trick that derives a rotation matrix is: figure out where the rotation sends $\hat{i}$, $\hat{j}$, $\hat{k}$, and use those three image-vectors as the columns of the matrix. The basis vectors are the only vectors you actually need to think about; everything else follows by linearity.

The hat notation is conventional in physics; GLM and most graphics code just spells it as `glm::vec3(1, 0, 0)`. Internalize that any direction is a weighted sum of the three axes — it makes the rest of this primer easier to read.

## Examples in graphics

The "name" of a vector tells you how to interpret it, even though the underlying data is the same 3 floats:

- **`camera_position`** — a *point*. Where the camera is in world space.
- **`vertex_position`** — a *point*. Where this vertex is, in whatever space the buffer claims (usually model space; the vertex shader transforms it).
- **`light_direction`** — a *direction*, usually a *unit* vector. The way a directional light shines. Sign convention matters: is it the direction the light *points*, or the direction *toward* the light? Code differs by convention; pick one and stick with it.
- **`surface_normal`** — a *direction*, unit vector, perpendicular to a surface. Used for lighting (dot it with the light direction to get cosine of incidence).
- **`velocity`** — a *direction with non-unit magnitude*. The components carry both "which way" and "how fast".
- **`displacement`** — `target - source`, both points; the result is a direction with magnitude equal to the distance between them.

A useful drill: when reading shader or renderer code, when you see a `vec3`, ask yourself "point or direction?" If it's a direction, "unit length or not?" Code that conflates the two — translating a normal as if it were a point, or normalizing a position — is buggy in ways that produce visually plausible but quietly wrong results.

## A compact recap

| Operation | Algebraic | Geometric |
|---|---|---|
| Addition | component-wise sum | parallelogram diagonal |
| Subtraction $\vec{a} - \vec{b}$ | component-wise diff | arrow from $\vec{b}$ to $\vec{a}$ |
| Scalar multiply $s\vec{v}$ | each component times $s$ | stretches by $|s|$, flips if $s<0$ |
| Magnitude $|\vec{v}|$ | $\sqrt{\sum v_i^2}$ | length of the arrow |
| Normalize $\hat{v}$ | $\vec{v} / |\vec{v}|$ | same direction, length 1 |

The next chapter combines two vectors into a scalar (dot product) and into a third vector (cross product). Those two operations carry the geometric information you actually compute with — angles, perpendicularity, projection, area, normals. Vectors alone are nouns; dot and cross are the verbs.

## Cross-references

- [Conventions](../conventions.md) — naming and code-block rules.
- [Dot and cross products](dot-and-cross-products.md) — the next chapter.
- [Homogeneous coordinates](homogeneous-coordinates.md) — where the point-vs-direction distinction becomes a 4th component.

## Current context

_As of 2026-05-25. Status: **stable reference**._

Vectors appear in essentially every line of `src/render/renderer.cpp` (vertex positions, camera state) and in the vertex shader as `vec3` and `vec4`. The renderer uses GLM's `glm::vec2`, `glm::vec3`, `glm::vec4`; the rules in this chapter apply directly. The point-vs-direction distinction will become syntactically visible once we use `vec4(pos, 1.0)` vs `vec4(dir, 0.0)` in shaders (Phase 3.4 onward).
