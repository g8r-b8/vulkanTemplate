# Dot and cross products

The dot product and the cross product are the two operations that turn vectors into actionable geometry. Almost every shader you'll read does a dot product (for lighting, projection, or angle tests) and most renderer-side code does a cross product (for surface normals, camera basis vectors, area tests). Both have an algebraic definition that is easy to compute and a geometric definition that tells you what the number means. Understanding the equivalence between the two is the heart of this chapter.

## ELI5

Picture two arrows lying flat on a table, both starting at the same point.

The **dot product** answers the question "*how much* do these two arrows point in the same direction?" If they point exactly the same way, the answer is big and positive. If they're perpendicular, the answer is zero. If they point in opposite directions, the answer is big and negative. It's a scalar — a single number — that captures alignment.

The **cross product** answers a completely different question: "give me a *new* arrow that is perpendicular to both, with a length proportional to how much area the original two arrows sweep out." The result is a vector pointing *up out of the table*, with magnitude equal to the area of the parallelogram the two original arrows form. Whether "up" means "toward you" or "away from you" depends on which arrow is the first one and which is the second — swapping them flips the new arrow upside down.

Dot product = *similarity measure* between two directions. Cross product = *the unique perpendicular* with built-in area information. Once you have these two, you have enough to build cameras, lighting, surface normals, and most collision tests.

## The dot product

### Algebraic definition

For two vectors of the same dimension, the dot product is the sum of component-wise products:

$$
\vec{a} \cdot \vec{b} = \sum_{i=1}^{n} a_i b_i
$$

In 3D:

$$
\vec{a} \cdot \vec{b} = a_x b_x + a_y b_y + a_z b_z
$$

The result is a **scalar** — a single real number. The dot product is commutative ($\vec{a} \cdot \vec{b} = \vec{b} \cdot \vec{a}$), distributive over addition, and linear in each argument.

### Geometric definition

$$
\vec{a} \cdot \vec{b} = |\vec{a}| |\vec{b}| \cos\theta
$$

where $\theta$ is the angle between the two vectors when they are placed tail-to-tail, with $\theta \in [0, \pi]$.

This is the form that gives the dot product its *meaning*. Two consequences pop out immediately:

- If $\vec{a}$ and $\vec{b}$ are unit vectors ($|\vec{a}| = |\vec{b}| = 1$), then $\vec{a} \cdot \vec{b} = \cos\theta$ directly. The dot of two unit vectors is the cosine of the angle between them. **Every lighting calculation in a shader exploits this.**
- $\vec{a} \cdot \vec{b} = 0$ iff $\cos\theta = 0$ iff $\theta = \pi/2$ — the vectors are perpendicular. This is the cheapest perpendicularity test imaginable: one multiply-add per component.

### Deriving the equivalence

It's not obvious that "sum of component products" equals "$|\vec{a}||\vec{b}|\cos\theta$". The bridge is the **law of cosines**.

Place $\vec{a}$ and $\vec{b}$ tail-to-tail at the origin, with angle $\theta$ between them. The vector from $\vec{b}$'s head to $\vec{a}$'s head is $\vec{a} - \vec{b}$. The law of cosines on the triangle with sides $|\vec{a}|$, $|\vec{b}|$, and $|\vec{a} - \vec{b}|$ gives:

$$
|\vec{a} - \vec{b}|^2 = |\vec{a}|^2 + |\vec{b}|^2 - 2|\vec{a}||\vec{b}|\cos\theta
$$

Now expand $|\vec{a} - \vec{b}|^2$ algebraically using the component definition:

$$
\begin{aligned}
|\vec{a} - \vec{b}|^2 &= (a_x - b_x)^2 + (a_y - b_y)^2 + (a_z - b_z)^2 \\
                       &= (a_x^2 - 2 a_x b_x + b_x^2) + (a_y^2 - 2 a_y b_y + b_y^2) + (a_z^2 - 2 a_z b_z + b_z^2) \\
                       &= (a_x^2 + a_y^2 + a_z^2) + (b_x^2 + b_y^2 + b_z^2) - 2(a_x b_x + a_y b_y + a_z b_z) \\
                       &= |\vec{a}|^2 + |\vec{b}|^2 - 2(a_x b_x + a_y b_y + a_z b_z)
\end{aligned}
$$

Equate the two expressions for $|\vec{a} - \vec{b}|^2$:

$$
|\vec{a}|^2 + |\vec{b}|^2 - 2|\vec{a}||\vec{b}|\cos\theta = |\vec{a}|^2 + |\vec{b}|^2 - 2(a_x b_x + a_y b_y + a_z b_z)
$$

Cancel the $|\vec{a}|^2 + |\vec{b}|^2$ terms, divide by $-2$, and you're left with:

$$
|\vec{a}||\vec{b}|\cos\theta = a_x b_x + a_y b_y + a_z b_z
$$

That is the equivalence. The component-sum formula and the magnitude-angle formula are the same number, by elementary trigonometry on a triangle. From here on we use whichever form is convenient: components when computing in code, magnitudes-and-angle when reasoning geometrically.

### Applications

**Angle between two vectors.** Solve the geometric form for $\theta$:

$$
\theta = \arccos\left( \frac{\vec{a} \cdot \vec{b}}{|\vec{a}||\vec{b}|} \right)
$$

Used when you actually need an angle (e.g. "is this enemy in front of me within a 45° cone?"). Avoid `acos` if you don't need the angle in radians — compare the cosine directly to $\cos(45°)$.

**Projection.** The scalar projection of $\vec{a}$ onto a unit vector $\hat{n}$ is:

$$
\text{proj}_{\hat{n}}(\vec{a}) = \vec{a} \cdot \hat{n}
$$

This is the *signed* length of $\vec{a}$'s shadow on the $\hat{n}$ axis. Positive means same side as $\hat{n}$; negative means opposite. The vector projection is $(\vec{a} \cdot \hat{n}) \hat{n}$: the shadow itself as a vector.

For a non-unit $\vec{n}$, the projection is $\frac{\vec{a} \cdot \vec{n}}{|\vec{n}|^2} \vec{n}$ — divide by $|\vec{n}|^2$ instead of $|\vec{n}|$ because one $|\vec{n}|$ comes from normalizing $\vec{n}$ and another from converting the dot's $|\vec{a}||\vec{n}|\cos\theta$ back to a length.

**Perpendicularity test.** $\vec{a} \cdot \vec{b} = 0$ iff perpendicular. Used in Gram-Schmidt (the `lookAt` derivation in [view-matrix.md](view-matrix.md) uses this), in plane-equation tests, and in collision math.

**Facing-direction test.** Given a surface normal $\hat{n}$ and a vector from the surface to the camera $\vec{v}$, the sign of $\hat{n} \cdot \vec{v}$ tells you whether the camera is on the front side ($> 0$) or back side ($< 0$) of the surface. This is **backface culling** in a nutshell.

**Lighting.** For a unit surface normal $\hat{n}$ and a unit light direction $\hat{\ell}$ (pointing *toward* the light), Lambert's law says the diffuse light intensity at the surface is

$$
I = \max(0, \hat{n} \cdot \hat{\ell})
$$

That `max(0, ...)` clamps the back side to zero (the surface is in shadow). The entire diffuse term in a phong-style shader is one dot product and a clamp. This is why dot products are everywhere in shader code.

## The cross product

### Algebraic definition

For two 3-vectors (the cross product is *defined only in 3D and 7D*; ignore 7D), the cross product is given by the determinant of a symbolic 3×3 matrix:

$$
\vec{a} \times \vec{b} = \det\begin{pmatrix} \hat{i} & \hat{j} & \hat{k} \\ a_x & a_y & a_z \\ b_x & b_y & b_z \end{pmatrix}
$$

Expand the determinant by cofactors along the top row:

$$
\vec{a} \times \vec{b} = (a_y b_z - a_z b_y) \hat{i} - (a_x b_z - a_z b_x) \hat{j} + (a_x b_y - a_y b_x) \hat{k}
$$

Or as a column vector:

$$
\vec{a} \times \vec{b} = \begin{pmatrix} a_y b_z - a_z b_y \\ a_z b_x - a_x b_z \\ a_x b_y - a_y b_x \end{pmatrix}
$$

Two ways to remember the components: (1) "yz, zx, xy" — each component uses the *other two* axes cyclically; (2) write out the determinant and grind. In practice you'll call `glm::cross` and trust it.

### Geometric definition

The cross product $\vec{a} \times \vec{b}$ is a vector with three geometric properties:

1. **Direction**: perpendicular to both $\vec{a}$ and $\vec{b}$.
2. **Orientation**: given by the **right-hand rule** — point your right hand's fingers along $\vec{a}$, curl them toward $\vec{b}$, and your thumb points in the direction of $\vec{a} \times \vec{b}$.
3. **Magnitude**: $|\vec{a} \times \vec{b}| = |\vec{a}||\vec{b}|\sin\theta$, where $\theta$ is the angle between $\vec{a}$ and $\vec{b}$, $\theta \in [0, \pi]$.

The magnitude equals the **area of the parallelogram** spanned by $\vec{a}$ and $\vec{b}$. (Base times height: $|\vec{a}|$ is the base, $|\vec{b}|\sin\theta$ is the perpendicular height.)

```mermaid
flowchart TD
    A["a × b<br/>(up, perpendicular)"]
    P["parallelogram area<br/>= |a||b| sin θ"]
    A --- P
```

### Anti-commutativity

The cross product is *anti-commutative*:

$$
\vec{a} \times \vec{b} = -(\vec{b} \times \vec{a})
$$

Swap the operands, flip the sign of every component (you can verify from the determinant: swapping the two bottom rows of a determinant negates it). Geometrically, the right-hand rule reverses: curling fingers from $\vec{b}$ to $\vec{a}$ points the thumb the opposite way.

**This is a common bug.** "Why is my surface normal pointing inward?" Almost always because you crossed two edges in the wrong order. There is no "natural" choice; you pick a winding convention (e.g. counter-clockwise vertex order = outward normal) and stick with it.

### Applications

**Surface normals.** A triangle with vertices $A$, $B$, $C$ has two edge vectors:

$$
\vec{e_1} = B - A, \quad \vec{e_2} = C - A
$$

The triangle's normal is

$$
\vec{n} = \vec{e_1} \times \vec{e_2}
$$

If the vertices wind counter-clockwise when viewed from "outside", the normal points outward. Normalize to get the unit normal $\hat{n}$ for use in lighting.

**Camera basis (right vector).** Given the camera's forward direction $\hat{f}$ and a world up vector $\hat{u}_\text{world}$ (often just $(0, 0, 1)$ in Z-up worlds), the camera's right vector is

$$
\hat{r} = \text{normalize}(\hat{f} \times \hat{u}_\text{world})
$$

Then the camera's corrected up vector (perpendicular to forward, in the plane containing forward and the world up) is

$$
\hat{u} = \hat{r} \times \hat{f}
$$

This is the Gram-Schmidt construction that underlies `lookAt` (see [view-matrix.md](view-matrix.md)).

**Triangle area.** From the magnitude property:

$$
\text{area}(\triangle ABC) = \frac{1}{2} |(\vec{B} - \vec{A}) \times (\vec{C} - \vec{A})|
$$

Half because the parallelogram is two triangles glued along a diagonal.

**Winding test (2D, signed area).** In 2D you can treat 2-vectors as 3-vectors with $z = 0$. The cross product is then $(0, 0, a_x b_y - a_y b_x)$. The $z$ component's sign tells you whether $\vec{b}$ is counter-clockwise ($> 0$) or clockwise ($< 0$) from $\vec{a}$. Used in the "is point inside triangle" test (check the sign of the cross at each of the three edges; all same sign = inside).

**Building any orthonormal basis from one vector.** Given a forward, pick any non-parallel vector, cross to get a perpendicular, cross again to complete the basis. The technique is universal — anywhere you need a coordinate frame anchored to a known direction (camera, weapon, light), you build it with two cross products and three normalizations.

### Pseudovector caveat

A subtle but pedantically important point: the cross product produces a **pseudovector** (also called an *axial vector*), not a true vector. Under a mirror-reflection of the coordinate system, true vectors flip sign in the reflected axis, but pseudovectors *don't* — the cross product "remembers" the handedness of the coordinate frame. In practice this almost never matters for graphics, because we don't physically reflect coordinate systems. It does explain why mirroring a model's geometry (e.g. for a left-side gun model on a right-handed weapon) requires flipping the winding order: the cross product that computes normals would otherwise point inward in the mirrored copy. Be aware it exists; ignore it day-to-day.

## Quick comparison

| | Dot product | Cross product |
|---|---|---|
| Inputs | two vectors, any dim | two 3-vectors |
| Output | scalar | 3-vector |
| Algebraic | $\sum a_i b_i$ | determinant expansion |
| Geometric | $|a||b|\cos\theta$ | perpendicular, magnitude $|a||b|\sin\theta$ |
| Commutative? | yes: $\vec{a} \cdot \vec{b} = \vec{b} \cdot \vec{a}$ | no: $\vec{a} \times \vec{b} = -(\vec{b} \times \vec{a})$ |
| Zero when | perpendicular | parallel |
| Main use | angles, projection, lighting | normals, camera basis, area |

These two operations, together with vector addition, scalar multiplication, and magnitude, are the complete algebra of 3D directions. Everything else in this primer is a way of organizing repeated applications of them.

## Cross-references

- [Vectors](vectors.md) — the inputs to both operations.
- [Matrices and transformations](matrices-and-transformations.md) — the next chapter, where these operations show up in matrix construction.
- [View matrix](view-matrix.md) — uses cross products to build the camera basis.
- [Ray / AABB / sphere collision](ray-aabb-sphere-collision.md) — uses cross products in Möller-Trumbore and dot products everywhere.

## Current context

_As of 2026-05-25. Status: **stable reference**._

The dot and cross products are used implicitly by `glm::lookAt`, `glm::perspective`, and `glm::normalize` in the renderer's matrix-construction code (see `src/render/renderer.cpp` Phase 3.4 onward). Explicit dot products will appear in the fragment shader once we add lighting (Phase 4+). Cross products will appear explicitly when we compute per-vertex normals for loaded meshes (Phase 4) and when we build the camera basis for the free-look camera (Phase 3.7).
