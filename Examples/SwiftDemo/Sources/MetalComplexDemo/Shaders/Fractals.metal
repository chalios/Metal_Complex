// Fractals.metal — demo kernels for MetalComplex
//
// NOTE: when compiling at runtime, the Swift side inlines the content of
// Complex.h in place of the first include directive of this file.
// In a regular Xcode project the include works as-is.

#include <metal_stdlib>
#include "Complex.h"

using namespace metal;
using namespace cx;

// Must match `FractalParams` in main.swift (same field order and types).
struct FractalParams {
    float2 center;     // center of the view in the complex plane
    float  scale;      // height of the view, in complex-plane units
    float2 juliaC;     // constant c for Julia sets
    uint   width;
    uint   height;
    uint   maxIter;
    uint   mode;       // 0 = Mandelbrot, 1 = Julia, 2 = domain coloring
};

// Cosine palette: smooth, cyclic color ramp.
inline float3 palette(float t) {
    return 0.5f + 0.5f * cos(6.28318530718f * (t + float3(0.00f, 0.10f, 0.20f)));
}

kernel void fractal(device uchar4*           out [[buffer(0)]],
                    constant FractalParams&  P   [[buffer(1)]],
                    uint2                    gid [[thread_position_in_grid]])
{
    if (gid.x >= P.width || gid.y >= P.height) return;

    // Pixel -> point of the complex plane (image row 0 is the top).
    float2 pix = float2(float(gid.x) - 0.5f * float(P.width),
                        0.5f * float(P.height) - float(gid.y));
    float2 pos = P.center + pix * (P.scale / float(P.height));

    float3 col = float3(0.0f);

    if (P.mode == 2u) {
        // ---- Domain coloring of f(z) = (z² − 1)(z − 2 − i)² / (z² + 2 + 2i)
        cfloat z(pos.x, pos.y);
        cfloat w = (sqr(z) - 1.0f) * sqr(z - cfloat(2.0f, 1.0f))
                   / (sqr(z) + cfloat(2.0f, 2.0f));

        float h = hue(w);                       // argument  -> color
        float m = abs(w);                       // modulus   -> brightness bands
        float3 base = 0.5f + 0.5f * cos(6.28318530718f *
                          (h + float3(0.0f, 1.0f / 3.0f, 2.0f / 3.0f)));
        float shade = 0.65f + 0.35f * fract(log2(m + 1e-6f));
        col = base * shade;
    } else {
        // ---- Escape-time fractals: z <- z² + c
        cfloat z, c;
        if (P.mode == 0u) {                     // Mandelbrot: c = pixel, z0 = 0
            z = cfloat(0.0f);
            c = cfloat(pos.x, pos.y);
        } else {                                // Julia: z0 = pixel, c = constant
            z = cfloat(pos.x, pos.y);
            c = cfloat(P.juliaC.x, P.juliaC.y);
        }

        uint n = 0;
        while (n < P.maxIter && norm(z) <= 1024.0f) {
            z = sqr(z) + c;
            ++n;
        }

        if (n < P.maxIter) {
            // Smooth (continuous) iteration count to avoid color banding.
            float mu = float(n) + 1.0f - log2(0.5f * log(norm(z)));
            col = palette(0.05f * mu);
        }
    }

    out[gid.y * P.width + gid.x] =
        uchar4(clamp(float4(col, 1.0f), 0.0f, 1.0f) * 255.0f);
}

// ---------------------------------------------------------------------------
// Test kernel: reads an array of complex numbers straight from a buffer that
// the CPU filled with SIMD2<Float>, and applies a few functions.
// ---------------------------------------------------------------------------
kernel void complex_functions(device const cfloat* input   [[buffer(0)]],
                              device       cfloat* outExp  [[buffer(1)]],
                              device       cfloat* outSqrt [[buffer(2)]],
                              device       cfloat* outDiv  [[buffer(3)]],
                              constant     uint&   count   [[buffer(4)]],
                              uint i [[thread_position_in_grid]])
{
    if (i >= count) return;

    cfloat z = input[i];                  // copy to a local first
    cfloat w = input[(i + 1u) % count];   // another operand for the division

    outExp[i]  = exp(z);
    outSqrt[i] = sqrt(z);
    outDiv[i]  = z / w;
}
