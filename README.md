# MetalComplex

English | [Français](README.fr.md)

A **header-only** complex number library for the **Metal Shading Language (MSL)**.

Metal has no built-in complex type, and `std::complex` isn't available in shaders (the C++ standard library is not part of MSL). `MetalComplex` fills that gap with a generic `cx::complex<T>` type, all the arithmetic operators, and the usual functions (exponential, logarithm, powers, trigonometric, hyperbolic and their inverses).

Typical uses: fractals (Mandelbrot, Julia, Newton…), domain coloring, FFTs, signal processing, quantum or wave simulations on the GPU, conformal maps.

## Table of contents

- [Features](#features)
- [Installation](#installation)
- [Quick start](#quick-start)
- [Examples](#examples)
- [Complete Swift example](#complete-swift-example)
- [API reference](#api-reference)
- [Notes and limitations](#notes-and-limitations)
- [CPU ↔ GPU memory compatibility](#cpu--gpu-memory-compatibility)
- [Contributing](#contributing)
- [License](#license)

## Features

- A single file: `Complex.h`
- Generic `cx::complex<T>` type for `float` and `half` (aliases `cfloat` and `chalf`)
- `+ - * /` operators between complex numbers, and between a complex and a scalar (both ways)
- Compound assignments (`+=`, `-=`, `*=`, `/=`) and comparisons (`==`, `!=`)
- Robust division (Smith's algorithm), useful in `half` where overflow comes quickly
- Numerically stable principal square root
- Complete elementary functions: `exp`, `log`, `pow`, `sin`, `cos`, `tan`, `sinh`, `cosh`, `tanh`, `asin`, `acos`, `atan`, `asinh`, `acosh`, `atanh`
- Rendering helpers: `mobius`, `inversion`, `hue`, `rotate`, `mix`
- No clash with `metal::*`: everything lives in the `cx` namespace

## Installation

1. Copy `Complex.h` into your project (Xcode, Swift Package, etc.).
2. Include it from your `.metal` files:

```cpp
#include <metal_stdlib>
#include "Complex.h"

using namespace metal;
using namespace cx;   // optional, otherwise prefix with cx::
```

> In an Xcode project, make sure the folder containing `Complex.h` is visible to the Metal compiler
> (*Build Settings → Metal Compiler → Header Search Paths*), or simply put the file next to your `.metal` files.

## Quick start

```cpp
cfloat a(1.0f, 2.0f);        // 1 + 2i
cfloat b = cfloat(0.5f);     // 0.5 + 0i

cfloat c = a * b + 3.0f;     // operators
float  r = abs(c);           // modulus |c|
float  t = arg(c);           // argument
cfloat e = exp(c);           // e^c
cfloat s = sqrt(c);          // principal square root
cfloat p = pow(a, 2.5f);     // real power
cfloat q = powi(a, -3);      // integer power (fast)
```

## Examples

### Mandelbrot set

```cpp
#include <metal_stdlib>
#include "Complex.h"
using namespace metal;
using namespace cx;

kernel void mandelbrot(texture2d<float, access::write> out [[texture(0)]],
                       uint2 gid [[thread_position_in_grid]])
{
    float2 size = float2(out.get_width(), out.get_height());
    float2 uv   = (float2(gid) / size) * float2(3.5f, 2.0f) - float2(2.5f, 1.0f);

    cfloat c(uv.x, uv.y);
    cfloat z;                          // 0 + 0i
    int n = 0;
    for (; n < 200 && norm(z) < 4.0f; ++n)
        z = sqr(z) + c;

    out.write(float4(float3(float(n) / 200.0f), 1.0f), gid);
}
```

### Julia set

```cpp
const cfloat c(-0.8f, 0.156f);
cfloat z(uv.x, uv.y);
int n = 0;
for (; n < 150 && norm(z) < 4.0f; ++n)
    z = z * z + c;
```

### Reading from a buffer

```cpp
kernel void apply_exp(device const cfloat* in  [[buffer(0)]],
                      device       cfloat* out [[buffer(1)]],
                      uint i [[thread_position_in_grid]])
{
    cfloat z = in[i];      // copy to a local first (see "Notes")
    out[i] = exp(z);
}
```

### Domain coloring

```cpp
cfloat z(uv.x, uv.y);
cfloat w = (sqr(z) - 1.0f) / (sqr(z) + cfloat(0.0f, 1.0f));   // any f(z)

float h = hue(w);                        // 0…1, from the argument
float v = 1.0f - 1.0f / (1.0f + abs(w)); // brightness from the modulus
// … convert (h, 1, v) to RGB with your favorite HSV function
```

## Complete Swift example

The [`Examples/SwiftDemo`](Examples/SwiftDemo) folder contains a complete macOS command-line program, built with Swift Package Manager, that drives the library from Swift. It:

1. compiles the shaders at runtime (it concatenates `Complex.h` and `Fractals.metal`, so no Xcode project is needed);
2. runs a **self-test** that sends 65,536 random complex numbers to the GPU, computes `exp`, `sqrt` and a division, and checks the results against a CPU reference, which also validates the `SIMD2<Float>` ↔ `cfloat` memory compatibility;
3. renders three images in 1280×800 and saves them as PNG files: the **Mandelbrot set**, a **Julia set** and a **domain coloring** of a rational function.

```text
Examples/SwiftDemo/
├── Package.swift
└── Sources/MetalComplexDemo/
    ├── main.swift
    └── Shaders/
        ├── Complex.h        ← copy of the library header
        └── Fractals.metal
```

Run it (macOS 11+, Xcode or the command line tools, a Metal-capable Mac):

```sh
cd Examples/SwiftDemo
swift run -c release MetalComplexDemo ./output
```

Expected output:

```text
GPU: Apple M1
Self-test (65536 values): max relative error  exp = …  sqrt = …  div = …  -> OK
Wrote ./output/mandelbrot.png
Wrote ./output/julia.png
Wrote ./output/domain_coloring.png
```

> The copy of `Complex.h` in `Shaders/` must be kept in sync with the root one. In a regular Xcode app, you don't need any of this: add `Complex.h` and your `.metal` files to the target and Xcode compiles them into the default library.

## API reference

All functions live in the `cx` namespace and take their arguments **by value**.
`T` stands for `float` or `half`.

### Types and constructors

| Item | Description |
|---|---|
| `complex<T>` | Structure `{ T re; T im; }` |
| `cfloat`, `chalf` | Aliases of `complex<float>` and `complex<half>` |
| `complex<T>()` | Zero |
| `complex<T>(r)` | Purely real complex `r + 0i` |
| `complex<T>(r, i)` | `r + i·i` |
| `complex<T>(vec<T,2>)` | From a vector (`x` = real, `y` = imaginary), `explicit` constructor |
| `z.to_vec()` | To `vec<T,2>` |
| `make_complex(r, i)` | Functional equivalent of the constructor |
| `I<T>()` | The imaginary unit `i` |
| `polar(r, θ)` | `r·(cos θ + i·sin θ)` |
| `cis(θ)` | `e^{iθ}` |

### Properties

| Function | Result |
|---|---|
| `real(z)`, `imag(z)` | Real and imaginary parts |
| `conj(z)` | Conjugate |
| `norm(z)` | `|z|²` (no square root: preferred for escape tests) |
| `abs(z)` | `|z|` |
| `arg(z)` | Argument in `]-π, π]` |
| `dot(a, b)` | `Re(a · conj(b))` |
| `isnan(z)`, `isinf(z)`, `isfinite(z)` | Special-value tests |

### Arithmetic

| Function / operator | Result |
|---|---|
| `+ - * /` | complex ⊕ complex, complex ⊕ scalar, scalar ⊕ complex |
| `-z`, `+z` | Negation, identity |
| `+= -= *= /=` | Compound assignments (complex or scalar) |
| `== !=` | Exact comparisons |
| `sqr(z)` | `z²` |
| `reciprocal(z)` | `1 / z` |
| `mul_i(z)`, `mul_mi(z)` | Multiplication by `i` and by `-i` |
| `powi(z, n)` | `zⁿ`, `n` integer (negative allowed) |
| `mix(a, b, t)` | Linear interpolation |
| `rotate(z, θ)` | Rotates `z` by `θ` radians |

### Elementary functions

| Family | Functions |
|---|---|
| Exponential and logarithm | `exp`, `log`, `log10` |
| Powers and root | `sqrt`, `pow(z, w)`, `pow(z, x)`, `pow(x, z)` |
| Trigonometric | `sin`, `cos`, `tan` |
| Hyperbolic | `sinh`, `cosh`, `tanh` |
| Inverse trigonometric | `asin`, `acos`, `atan` |
| Inverse hyperbolic | `asinh`, `acosh`, `atanh` |

All multivalued functions (`log`, `sqrt`, `pow`, inverse functions) return the **principal branch**.

### Transformations

| Function | Result |
|---|---|
| `mobius(z, a, b, c, d)` | `(a·z + b) / (c·z + d)` |
| `inversion(z)` | `1 / conj(z)` (inversion in the unit circle) |
| `hue(z)` | `arg(z)` normalized to `[0, 1]`, for domain coloring |

## Notes and limitations

- **Address spaces.** MSL handles member functions called on objects in `device` or `threadgroup` memory poorly. That's why every function takes its arguments by value: always copy into a local variable (`cfloat z = buffer[i];`) before computing. The compound assignment operators require a `thread complex<T>&`.
- **Precision.** `half` has a small dynamic range (max ≈ 65,504): `norm(z)` overflows as soon as `|z| > 255`. Prefer `float` for deep fractal iterations.
- **No `double`.** Metal doesn't support `double`; only `float` and `half` are available. Remember the `f` suffix on literals (`4.0f`).
- **Special cases.** `pow(0, w)` returns `0`, except `0⁰ = 1`. Out-of-domain values (for example `log(0)`) give `-inf` or `NaN` depending on the component, as with ordinary floating point.
- **No `std::`.** The functions from `<complex>` are of course not available; this library reproduces their spirit, not their exact API (for instance `cx::abs` rather than `std::abs`).

## CPU ↔ GPU memory compatibility

`cx::complex<T>` is a structure of two consecutive `T` values with no padding, the real part first. It is therefore binary-compatible with:

- `float2` / `half2` on the Metal side;
- `SIMD2<Float>` / `SIMD2<Float16>` in Swift;
- `simd_float2` in Objective-C / C.

An `MTLBuffer` filled with `SIMD2<Float>` can thus be read directly as `device const cfloat*` in a kernel (the Swift example above does exactly that).

## Contributing

Issues and pull requests are welcome. For a compilation bug, please include:

- the Xcode and SDK versions used;
- the target platform (macOS, iOS, tvOS, visionOS) and the MSL version;
- the full error message from the Metal compiler.

## License

To be defined by the author (MIT is a common choice for this kind of library). Add a `LICENSE` file at the root of the repository and replace this section.
