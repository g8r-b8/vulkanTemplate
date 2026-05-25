# Matrices and transformations

Matrices in graphics are not data tables. They are **functions on vectors** — specifically, *linear* functions. A 3×3 matrix is a recipe for turning any 3-vector into another 3-vector by stretching, rotating, shearing, or reflecting the space the vector lives in. Once you internalize matrix-as-function, the rest of graphics math falls into place: composing transformations is multiplying matrices, undoing a transformation is inverting a matrix, applying a transformation is multiplying a matrix by a vector.

## ELI5

Imagine you have a sheet of graph paper with a drawing on it. A matrix is a recipe for *stretching and rotating the graph paper itself*, taking the drawing with it. The columns of the matrix tell you exactly one thing: where each of the gridlines ends up after the stretch.

If a column says "the X-axis arrow moves to here", that line gets *literally moved* there — and everything drawn on the paper gets pulled along proportionally. Same for the Y and Z axes. Three columns, three gridlines, and the entire drawing is reshaped.

Stretching graph paper twice in a row (first stretch, then a rotation, say) is the same as doing one combined operation — and that combined operation is itself describable by a single matrix, which you get by *multiplying* the two original matrices. Order matters: rotating then stretching is *different* from stretching then rotating, just like putting on socks then shoes is different from shoes then socks.

## Definition

An $m \times n$ matrix is a rectangular array of $m \cdot n$ numbers, written with $m$ rows and $n$ columns. In graphics we live mostly in 3×3 (rotations, scales, shears in 3D) and 4×4 (those same operations *plus* translation, via [homogeneous coordinates](homogeneous-coordinates.md)).

We write a 3×3 matrix as:

$$
M = \begin{pmatrix} m_{11} & m_{12} & m_{13} \\ m_{21} & m_{22} & m_{23} \\ m_{31} & m_{32} & m_{33} \end{pmatrix}
$$

Subscript convention: $m_{ij}$ is row $i$, column $j$. (One-indexed in math, zero-indexed in code — GLM uses `M[col][row]` because it's column-major; see the storage note at the end.)

## Matrix-vector multiplication

The product of an $m \times n$ matrix and an $n$-dimensional column vector is an $m$-dimensional column vector. For a 3×3 matrix and a 3-vector:

$$
M \vec{v} = \begin{pmatrix} m_{11} & m_{12} & m_{13} \\ m_{21} & m_{22} & m_{23} \\ m_{31} & m_{32} & m_{33} \end{pmatrix} \begin{pmatrix} v_x \\ v_y \\ v_z \end{pmatrix} = \begin{pmatrix} m_{11} v_x + m_{12} v_y + m_{13} v_z \\ m_{21} v_x + m_{22} v_y + m_{23} v_z \\ m_{31} v_x + m_{32} v_y + m_{33} v_z \end{pmatrix}
$$

Each row of the result is the dot product of the corresponding row of $M$ with $\vec{v}$. That's the mechanical recipe.

The **conceptual** recipe is more important: $M \vec{v}$ is a *linear combination of the columns of $M$*, weighted by the components of $\vec{v}$. Let $\vec{c_1}, \vec{c_2}, \vec{c_3}$ denote the three columns:

$$
M \vec{v} = v_x \vec{c_1} + v_y \vec{c_2} + v_z \vec{c_3}
$$

Verify by expanding: $v_x$ times the first column gives $(m_{11} v_x, m_{21} v_x, m_{31} v_x)$, etc., summed component-wise — same answer.

This recasting is the **key insight** for building matrices: if you want a matrix $M$ that sends $\hat{i} \to \vec{a}$, $\hat{j} \to \vec{b}$, $\hat{k} \to \vec{c}$, then $\vec{a}, \vec{b}, \vec{c}$ are literally the columns of $M$. Pop quiz: what's $M \hat{i}$? Substitute $\hat{i} = (1, 0, 0)$ into the column-combination form: $1 \cdot \vec{c_1} + 0 \cdot \vec{c_2} + 0 \cdot \vec{c_3} = \vec{c_1}$. The first column *is* the image of $\hat{i}$. Same for $\hat{j}$ (second column) and $\hat{k}$ (third column).

> **The columns of a transformation matrix are the images of the basis vectors.**

That sentence is the most important sentence in this chapter. Every standard transformation matrix below is derived by figuring out where the rotation/scale/shear sends $\hat{i}, \hat{j}, \hat{k}$, and writing those three image vectors as columns.

## Linearity

A function $T : \mathbb{R}^n \to \mathbb{R}^m$ is **linear** if for all vectors $\vec{u}, \vec{v}$ and scalars $s$:

$$
T(\vec{u} + \vec{v}) = T(\vec{u}) + T(\vec{v}), \quad T(s \vec{v}) = s \, T(\vec{v})
$$

Matrix multiplication satisfies both: $M(\vec{u} + \vec{v}) = M\vec{u} + M\vec{v}$ and $M(s\vec{v}) = s(M\vec{v})$. Mechanical fact you can check from the definition. The converse is also true: *every* linear function from $\mathbb{R}^n$ to $\mathbb{R}^m$ is matrix multiplication by some unique $m \times n$ matrix.

Crucially, linearity *forbids* translations. $T(\vec{0}) = T(0 \cdot \vec{v}) = 0 \cdot T(\vec{v}) = \vec{0}$ — every linear map sends the zero vector to itself. Translation by a non-zero vector violates this: it moves the origin. That's why we'll need [homogeneous coordinates](homogeneous-coordinates.md) to express translation as a matrix.

## Composition is multiplication

If $A$ and $B$ are matrices and you apply $B$ first then $A$ to a vector:

$$
A(B \vec{v}) = (AB) \vec{v}
$$

The composition $A \circ B$ is the matrix product $AB$. The product is defined so that this identity holds; the row-dot-column rule is the consequence, not the starting point.

For two 3×3 matrices, the product $AB$ has entries

$$
(AB)_{ij} = \sum_{k=1}^{3} a_{ik} b_{kj}
$$

Each entry is a dot product: row $i$ of $A$ with column $j$ of $B$.

**Matrix multiplication is NOT commutative.** $AB \ne BA$ in general. Geometrically: rotate-then-scale produces a different result than scale-then-rotate. The order in which you compose transformations matters, and the convention for column-vectors-multiplied-on-the-right is **read right to left**: in $M = M_\text{proj} M_\text{view} M_\text{model} \vec{v}$, the vector first goes through model, then view, then projection.

Matrix multiplication *is* associative: $(AB)C = A(BC)$. This is why "model-view-projection" can be precomputed as a single matrix on the CPU and uploaded once per frame — the GPU multiplies the combined matrix by each vertex once instead of doing three multiplications per vertex.

## Standard transformations in 2D

We'll do 2D first because the algebra is short and the picture is on a flat page. The 3D versions follow the same pattern with a third row/column.

### 2D scale

Scaling the X-axis by $s_x$ and Y-axis by $s_y$ sends:

$$
\hat{i} = (1, 0) \mapsto (s_x, 0), \quad \hat{j} = (0, 1) \mapsto (0, s_y)
$$

Put those images as columns:

$$
S(s_x, s_y) = \begin{pmatrix} s_x & 0 \\ 0 & s_y \end{pmatrix}
$$

Uniform scale: $s_x = s_y = s$. Mirror about the Y-axis: $S(-1, 1)$. Squash horizontally: $S(0.5, 1)$.

### 2D shear

A horizontal shear by amount $k$ tilts vertical lines while leaving horizontal lines fixed:

$$
\hat{i} = (1, 0) \mapsto (1, 0), \quad \hat{j} = (0, 1) \mapsto (k, 1)
$$

$$
H_x(k) = \begin{pmatrix} 1 & k \\ 0 & 1 \end{pmatrix}
$$

Shears are rare in modern rendering (italic-style text effects, perhaps) but appear in some image-warp pipelines.

### 2D rotation — derivation

The 2D rotation by angle $\theta$ counter-clockwise. We need to find the images of $\hat{i}$ and $\hat{j}$.

```mermaid
flowchart LR
    I["i = (1,0)"] -->|rotate θ| Ip["(cos θ, sin θ)"]
    J["j = (0,1)"] -->|rotate θ| Jp["(-sin θ, cos θ)"]
```

$\hat{i} = (1, 0)$ sits on the positive X-axis at distance 1 from the origin. Rotate it counter-clockwise by $\theta$ and it lies at angle $\theta$ from the X-axis, still at distance 1. By the definition of $\cos$ and $\sin$ on the unit circle, its new position is:

$$
R(\theta) \hat{i} = (\cos\theta, \sin\theta)
$$

$\hat{j} = (0, 1)$ sits on the positive Y-axis at angle $\pi/2$ from the X-axis. Rotate it by $\theta$ and its new angle is $\pi/2 + \theta$. Its new position:

$$
R(\theta) \hat{j} = (\cos(\pi/2 + \theta), \sin(\pi/2 + \theta)) = (-\sin\theta, \cos\theta)
$$

using the identities $\cos(\pi/2 + \theta) = -\sin\theta$ and $\sin(\pi/2 + \theta) = \cos\theta$.

Assemble the columns:

$$
R(\theta) = \begin{pmatrix} \cos\theta & -\sin\theta \\ \sin\theta & \cos\theta \end{pmatrix}
$$

Verify on a known case: $\theta = \pi/2$, so $\cos\theta = 0, \sin\theta = 1$:

$$
R(\pi/2) = \begin{pmatrix} 0 & -1 \\ 1 & 0 \end{pmatrix}, \quad R(\pi/2) \begin{pmatrix} 1 \\ 0 \end{pmatrix} = \begin{pmatrix} 0 \\ 1 \end{pmatrix} \checkmark
$$

The X-axis goes to the Y-axis under a 90° counter-clockwise rotation. Sanity-checks out.

## Standard transformations in 3D

The 3×3 generalizations are direct.

### 3D scale

$$
S(s_x, s_y, s_z) = \begin{pmatrix} s_x & 0 & 0 \\ 0 & s_y & 0 \\ 0 & 0 & s_z \end{pmatrix}
$$

Diagonal matrix. The non-zero entries are exactly the per-axis scale factors.

### 3D rotation about the principal axes

Rotation about the **Z-axis** by $\theta$ leaves $\hat{k}$ fixed and rotates the X–Y plane just like the 2D case:

$$
R_z(\theta) = \begin{pmatrix} \cos\theta & -\sin\theta & 0 \\ \sin\theta & \cos\theta & 0 \\ 0 & 0 & 1 \end{pmatrix}
$$

Rotation about the **X-axis** leaves $\hat{i}$ fixed. The rotation happens in the Y–Z plane. By the same derivation but with $\hat{j} \to (\cos\theta, ?, ?) \hat{j} + ...$ pattern, working in the Y-Z plane (Y is the "in-plane horizontal", Z is the "in-plane vertical"):

$$
\hat{j} = (0, 1, 0) \mapsto (0, \cos\theta, \sin\theta)
$$

$$
\hat{k} = (0, 0, 1) \mapsto (0, -\sin\theta, \cos\theta)
$$

$$
R_x(\theta) = \begin{pmatrix} 1 & 0 & 0 \\ 0 & \cos\theta & -\sin\theta \\ 0 & \sin\theta & \cos\theta \end{pmatrix}
$$

Rotation about the **Y-axis** leaves $\hat{j}$ fixed. The rotation in the Z-X plane has a sign quirk: with the right-hand rule (thumb along $\hat{j}$, fingers curl from $\hat{k}$ to $\hat{i}$), the "positive" cycle is Z → X, not X → Z. The result has $\sin\theta$ in the upper-right and $-\sin\theta$ in the lower-left:

$$
\hat{i} = (1, 0, 0) \mapsto (\cos\theta, 0, -\sin\theta)
$$

$$
\hat{k} = (0, 0, 1) \mapsto (\sin\theta, 0, \cos\theta)
$$

$$
R_y(\theta) = \begin{pmatrix} \cos\theta & 0 & \sin\theta \\ 0 & 1 & 0 \\ -\sin\theta & 0 & \cos\theta \end{pmatrix}
$$

This is the matrix most likely to be misremembered. The sign convention follows from the right-hand rule applied consistently across all three axes. (For left-handed coordinate systems the signs flip; see [coordinate-systems-and-handedness.md](coordinate-systems-and-handedness.md).)

A general 3D rotation about an arbitrary axis is the **Rodrigues' rotation formula**, which we'll defer to [quaternions.md](quaternions.md) — quaternions are the cleaner representation for non-axis-aligned rotations.

## Inverses

The inverse $M^{-1}$ of a matrix is the unique matrix such that $M M^{-1} = M^{-1} M = I$, where $I$ is the identity matrix (1s on the diagonal, 0s elsewhere). Geometrically, the inverse undoes the transformation: if $M$ takes $\vec{v}$ to $\vec{w}$, then $M^{-1}$ takes $\vec{w}$ back to $\vec{v}$.

General matrix inversion is $O(n^3)$ and numerically delicate. For the three special cases that account for almost every inverse in a renderer, there are closed-form shortcuts.

### Inverse of rotation = transpose

A rotation matrix is **orthogonal**: its columns are mutually perpendicular unit vectors. Equivalently, $R R^T = I$, which means $R^{-1} = R^T$. The transpose of a matrix swaps its rows and columns; it's an O(n²) reshuffle, far cheaper than O(n³) inversion.

Why is the rotation matrix orthogonal? Because the columns are the images of $\hat{i}, \hat{j}, \hat{k}$ after rotation, and rotations preserve lengths and angles — so the rotated basis is still an orthonormal frame. The $i$-th column dotted with the $j$-th column is 1 if $i = j$ (unit length) and 0 otherwise (perpendicular). $R^T R$ is the matrix of those dot products, which is $I$.

For $R_z(\theta)$:

$$
R_z(\theta)^T = \begin{pmatrix} \cos\theta & \sin\theta & 0 \\ -\sin\theta & \cos\theta & 0 \\ 0 & 0 & 1 \end{pmatrix} = R_z(-\theta)
$$

Inverting a rotation by $\theta$ is rotating by $-\theta$. Both intuitively and algebraically correct.

### Inverse of translation = negate

Translation by $\vec{t}$ is the affine map $\vec{v} \mapsto \vec{v} + \vec{t}$. Its inverse is translation by $-\vec{t}$:

$$
T(-\vec{t})(T(\vec{t})(\vec{v})) = T(-\vec{t})(\vec{v} + \vec{t}) = (\vec{v} + \vec{t}) - \vec{t} = \vec{v}
$$

In 4×4 homogeneous form (see [homogeneous-coordinates.md](homogeneous-coordinates.md)), this means negating the translation column.

### Inverse of scale = reciprocal

Scaling by $(s_x, s_y, s_z)$ is undone by scaling by $(1/s_x, 1/s_y, 1/s_z)$:

$$
S(s_x, s_y, s_z)^{-1} = S(1/s_x, 1/s_y, 1/s_z)
$$

provided no scale factor is zero (a zero scale collapses dimension; not invertible).

### Inverse of a composition

If $M = AB$, then $M^{-1} = B^{-1} A^{-1}$ — *reverse order*. This pops up immediately in [view-matrix.md](view-matrix.md): the camera's world transform is "rotate then translate", and the view matrix is its inverse, which is "negate-translate then transpose-rotate". The reversal is why.

Proof: $(AB)(B^{-1} A^{-1}) = A(BB^{-1})A^{-1} = AIA^{-1} = AA^{-1} = I$. The inner pair cancels, then the outer pair cancels.

## Storage: row-major vs column-major

The math convention used throughout this primer is *column vectors multiplied by matrices on the left*, $\vec{w} = M \vec{v}$. This matches GLM, GLSL, and the OpenGL/Vulkan family.

In memory, you can store a matrix two ways:

- **Row-major**: rows are contiguous. `M[0]` is the first row. C arrays default to row-major.
- **Column-major**: columns are contiguous. `M[0]` is the first column. GLM stores 4×4 matrices column-major; GLSL's `mat4` is column-major in memory.

The math doesn't change between the two — $M \vec{v}$ is the same vector — but the *element access* indexing differs. In GLM, `M[col][row]` retrieves the entry at the given column and row, because `M[col]` is one full column (a `vec4`) and then `[row]` picks an element from that column. This trips up everyone the first time.

The DirectX historical convention used row vectors and right-multiplication ($\vec{v}^T M$), which is mathematically equivalent to the column-vector convention with all matrices transposed. The same 4×4 in memory under the same column-major storage layout means *different things* to GLSL and to old HLSL. In modern HLSL with `cbuffer` data and `mul(M, v)`, you can match the column-vector convention. In this project we are uniformly column-vector / GLSL convention.

Practical takeaway: in this project, you write `glm::mat4 m = T * R * S;` and the multiplication is read right-to-left as "scale, then rotate, then translate". You access `m[3]` to get the translation column (4th column, 0-indexed). The math in this primer applies directly to GLM with no transposition.

## A worked composition

Suppose we want: take a unit cube at the origin, scale it to size 2, rotate it 45° around the Z-axis, and place it at $(5, 0, 0)$. The combined transformation is

$$
M = T(5, 0, 0) \cdot R_z(45°) \cdot S(2, 2, 2)
$$

Applied to a cube vertex $\vec{v}$: first $S$ stretches it, then $R_z$ rotates, then $T$ translates. The matrix that takes model-space vertices to world-space positions is the **model matrix** $M_\text{model}$, and that's exactly what we compute on the CPU each frame, upload to the uniform buffer, and let the vertex shader apply.

## Cross-references

- [Vectors](vectors.md) — the inputs to a matrix.
- [Dot and cross products](dot-and-cross-products.md) — the operations underlying matrix multiplication and orthogonality.
- [Homogeneous coordinates](homogeneous-coordinates.md) — next chapter; how translation joins the matrix party.
- [Coordinate systems and handedness](coordinate-systems-and-handedness.md) — sign conventions for the rotation matrices above.
- [Quaternions](quaternions.md) — the cleaner story for arbitrary-axis rotations.

## Current context

_As of 2026-05-25. Status: **stable reference**._

The renderer uses `glm::mat4` for all transformations. As of Phase 3.4, the uniform buffer holds three 4×4 matrices (model, view, projection) and the vertex shader composes them: `gl_Position = mvp * vec4(in_pos, 1.0)`. The matrix-construction calls (`glm::scale`, `glm::rotate`, `glm::translate`, `glm::perspective`, `glm::lookAt`) are wrappers over the constructions derived in this and subsequent chapters.
