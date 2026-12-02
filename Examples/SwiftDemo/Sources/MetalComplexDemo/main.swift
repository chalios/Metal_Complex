// main.swift — MetalComplex demo
//
//  1. Compiles Fractals.metal (+ Complex.h) at runtime.
//  2. Self-test: GPU results (exp, sqrt, division) vs. a CPU reference.
//  3. Renders Mandelbrot, Julia and domain-coloring images to PNG files.
//
// Usage:  swift run -c release MetalComplexDemo [output-directory]

import Foundation
import Metal
import CoreGraphics
import ImageIO

// MARK: - Errors

enum DemoError: Error, CustomStringConvertible {
    case noDevice
    case noQueue
    case resourceMissing(String)
    case functionMissing(String)
    case bufferFailed
    case imageFailed
    case selfTestFailed(String)

    var description: String {
        switch self {
        case .noDevice:                  return "No Metal device available."
        case .noQueue:                   return "Could not create a command queue."
        case .resourceMissing(let r):    return "Missing resource: \(r)"
        case .functionMissing(let f):    return "Metal function not found: \(f)"
        case .bufferFailed:              return "Could not allocate a Metal buffer or encoder."
        case .imageFailed:               return "Could not create or write the image."
        case .selfTestFailed(let msg):   return "Self-test failed: \(msg)"
        }
    }
}

// MARK: - Types shared with the shader

enum FractalMode: UInt32 {
    case mandelbrot = 0
    case julia = 1
    case domainColoring = 2
}

/// Memory layout must match `struct FractalParams` in Fractals.metal:
///   center  : float2 @ 0
///   scale   : float  @ 8
///   juliaC  : float2 @ 16   (8-byte alignment)
///   width, height, maxIter, mode : uint @ 24, 28, 32, 36   -> size 40
struct FractalParams {
    var center: SIMD2<Float>
    var scale: Float
    var juliaC: SIMD2<Float>
    var width: UInt32
    var height: UInt32
    var maxIter: UInt32
    var mode: UInt32
}

// MARK: - GPU setup

final class GPU {
    let device: MTLDevice
    let queue: MTLCommandQueue
    let library: MTLLibrary

    init() throws {
        guard let device = MTLCreateSystemDefaultDevice() else { throw DemoError.noDevice }
        guard let queue = device.makeCommandQueue() else { throw DemoError.noQueue }
        self.device = device
        self.queue = queue
        let source = try GPU.loadShaderSource()
        self.library = try device.makeLibrary(source: source, options: nil)
    }

    /// Runtime compilation can't resolve `#include "Complex.h"` by itself,
    /// so we inline the header into the shader source.
    static func loadShaderSource() throws -> String {
        guard let dir = Bundle.module.url(forResource: "Shaders", withExtension: nil) else {
            throw DemoError.resourceMissing("Shaders directory")
        }
        let header  = try String(contentsOf: dir.appendingPathComponent("Complex.h"),
                                 encoding: .utf8)
        let shaders = try String(contentsOf: dir.appendingPathComponent("Fractals.metal"),
                                 encoding: .utf8)
        // Replace only the first occurrence (the real directive), nothing else.
        let directive = "#include \"Complex.h\""
        guard let range = shaders.range(of: directive) else {
            throw DemoError.resourceMissing("include directive for Complex.h in Fractals.metal")
        }
        return shaders.replacingCharacters(in: range, with: header)
    }

    func pipeline(_ functionName: String) throws -> MTLComputePipelineState {
        guard let function = library.makeFunction(name: functionName) else {
            throw DemoError.functionMissing(functionName)
        }
        return try device.makeComputePipelineState(function: function)
    }
}

// MARK: - PNG output

func writePNG(pixels: UnsafeMutableRawPointer, width: Int, height: Int, to url: URL) throws {
    guard let colorSpace = CGColorSpace(name: CGColorSpace.sRGB),
          let context = CGContext(data: pixels,
                                  width: width,
                                  height: height,
                                  bitsPerComponent: 8,
                                  bytesPerRow: width * 4,
                                  space: colorSpace,
                                  bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue),
          let image = context.makeImage(),
          let destination = CGImageDestinationCreateWithURL(url as CFURL,
                                                            "public.png" as CFString,
                                                            1, nil)
    else { throw DemoError.imageFailed }

    CGImageDestinationAddImage(destination, image, nil)
    guard CGImageDestinationFinalize(destination) else { throw DemoError.imageFailed }
}

// MARK: - Rendering

func render(_ gpu: GPU, params: FractalParams, to url: URL) throws {
    let pso = try gpu.pipeline("fractal")
    let width = Int(params.width)
    let height = Int(params.height)

    guard let output = gpu.device.makeBuffer(length: width * height * 4,
                                             options: .storageModeShared),
          let commandBuffer = gpu.queue.makeCommandBuffer(),
          let encoder = commandBuffer.makeComputeCommandEncoder()
    else { throw DemoError.bufferFailed }

    var p = params
    encoder.setComputePipelineState(pso)
    encoder.setBuffer(output, offset: 0, index: 0)
    encoder.setBytes(&p, length: MemoryLayout<FractalParams>.stride, index: 1)

    let tgWidth  = pso.threadExecutionWidth
    let tgHeight = max(1, pso.maxTotalThreadsPerThreadgroup / tgWidth)
    encoder.dispatchThreads(MTLSize(width: width, height: height, depth: 1),
                            threadsPerThreadgroup: MTLSize(width: tgWidth, height: tgHeight, depth: 1))
    encoder.endEncoding()
    commandBuffer.commit()
    commandBuffer.waitUntilCompleted()
    if let error = commandBuffer.error { throw error }

    try writePNG(pixels: output.contents(), width: width, height: height, to: url)
    print("Wrote \(url.path)")
}

// MARK: - Self-test (GPU vs. CPU)

func selfTest(_ gpu: GPU) throws {
    let n = 1 << 16
    let stride = MemoryLayout<SIMD2<Float>>.stride          // 8 bytes, same as `cfloat`

    // Random inputs in [-3, 3] x [-3, 3] (as SIMD2<Float>: x = real, y = imaginary).
    var inputs = [SIMD2<Float>]()
    inputs.reserveCapacity(n)
    for _ in 0..<n {
        inputs.append(SIMD2<Float>(Float.random(in: -3...3), Float.random(in: -3...3)))
    }

    let opts: MTLResourceOptions = .storageModeShared
    guard let inBuf   = gpu.device.makeBuffer(bytes: inputs, length: n * stride, options: opts),
          let expBuf  = gpu.device.makeBuffer(length: n * stride, options: opts),
          let sqrtBuf = gpu.device.makeBuffer(length: n * stride, options: opts),
          let divBuf  = gpu.device.makeBuffer(length: n * stride, options: opts),
          let commandBuffer = gpu.queue.makeCommandBuffer(),
          let encoder = commandBuffer.makeComputeCommandEncoder()
    else { throw DemoError.bufferFailed }

    let pso = try gpu.pipeline("complex_functions")
    var count = UInt32(n)

    encoder.setComputePipelineState(pso)
    encoder.setBuffer(inBuf,   offset: 0, index: 0)
    encoder.setBuffer(expBuf,  offset: 0, index: 1)
    encoder.setBuffer(sqrtBuf, offset: 0, index: 2)
    encoder.setBuffer(divBuf,  offset: 0, index: 3)
    encoder.setBytes(&count, length: MemoryLayout<UInt32>.size, index: 4)
    encoder.dispatchThreads(MTLSize(width: n, height: 1, depth: 1),
                            threadsPerThreadgroup: MTLSize(width: min(pso.maxTotalThreadsPerThreadgroup, 256),
                                                           height: 1, depth: 1))
    encoder.endEncoding()
    commandBuffer.commit()
    commandBuffer.waitUntilCompleted()
    if let error = commandBuffer.error { throw error }

    func view(_ buffer: MTLBuffer) -> UnsafeBufferPointer<SIMD2<Float>> {
        UnsafeBufferPointer(start: buffer.contents().assumingMemoryBound(to: SIMD2<Float>.self),
                            count: n)
    }
    let gotExp = view(expBuf), gotSqrt = view(sqrtBuf), gotDiv = view(divBuf)

    // Double-precision CPU helpers.
    func d(_ v: SIMD2<Float>) -> SIMD2<Double> { SIMD2<Double>(Double(v.x), Double(v.y)) }
    func len(_ v: SIMD2<Double>) -> Double { (v.x * v.x + v.y * v.y).squareRoot() }
    func mul(_ a: SIMD2<Double>, _ b: SIMD2<Double>) -> SIMD2<Double> {
        SIMD2<Double>(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x)
    }

    var errExp = 0.0, errSqrt = 0.0, errDiv = 0.0
    for i in 0..<n {
        let z = d(inputs[i])
        let w = d(inputs[(i + 1) % n])

        // exp(z) = e^x (cos y + i sin y)
        let e = exp(z.x)
        let refExp = SIMD2<Double>(e * cos(z.y), e * sin(z.y))
        errExp = max(errExp, len(d(gotExp[i]) - refExp) / max(len(refExp), 1e-12))

        // sqrt(z)² must give z back.
        let s = d(gotSqrt[i])
        errSqrt = max(errSqrt, len(mul(s, s) - z) / max(len(z), 1e-12))

        // (z / w) * w must give z back.
        let q = d(gotDiv[i])
        errDiv = max(errDiv, len(mul(q, w) - z) / max(len(z), 1e-12))
    }

    let ok = errExp < 1e-4 && errSqrt < 1e-4 && errDiv < 1e-4
    print(String(format: "Self-test (%d values): max relative error  exp = %.2e  sqrt = %.2e  div = %.2e  -> %@",
                 n, errExp, errSqrt, errDiv, ok ? "OK" : "FAILED"))
    if !ok { throw DemoError.selfTestFailed("error above 1e-4") }
}

// MARK: - Main

do {
    let outputDir = URL(fileURLWithPath: CommandLine.arguments.dropFirst().first ?? ".",
                        isDirectory: true)
    try FileManager.default.createDirectory(at: outputDir, withIntermediateDirectories: true)

    let gpu = try GPU()
    print("GPU: \(gpu.device.name)")

    try selfTest(gpu)

    func params(mode: FractalMode,
                center: SIMD2<Float>,
                scale: Float,
                maxIter: UInt32,
                juliaC: SIMD2<Float> = .zero) -> FractalParams {
        FractalParams(center: center, scale: scale, juliaC: juliaC,
                      width: 1280, height: 800, maxIter: maxIter, mode: mode.rawValue)
    }

    try render(gpu,
               params: params(mode: .mandelbrot, center: SIMD2(-0.5, 0), scale: 2.6, maxIter: 300),
               to: outputDir.appendingPathComponent("mandelbrot.png"))

    try render(gpu,
               params: params(mode: .julia, center: .zero, scale: 3.0, maxIter: 200,
                              juliaC: SIMD2(-0.8, 0.156)),
               to: outputDir.appendingPathComponent("julia.png"))

    try render(gpu,
               params: params(mode: .domainColoring, center: .zero, scale: 6.0, maxIter: 1),
               to: outputDir.appendingPathComponent("domain_coloring.png"))
} catch {
    FileHandle.standardError.write(Data("Error: \(error)\n".utf8))
    exit(1)
}
