// mOS — overlay Swift do Accelerate (onda 7 da cobertura do SDK): o que o SDK atual tem além do overlay aberto do
// Swift 5.2.5 (vDSP, vForce, Quadrature, vImage.Options/Error, que tools/build-swift-overlays-sdk.sh compila de
// .tools/swift-overlays-525 junto com este arquivo): vDSP.DiscreteFourierTransform (macOS 12), taperedMerge,
// swapElements, gather, compress, normalize, standardDeviation; vForce.log, log1p e atan2; e a parte do vImage_Buffer
// que não depende do CGImage. Tudo sobre as funções C do libSystem do mOS (accelerate_*.c), declaradas em
// include/Accelerate_mos.h com as assinaturas do SDK.
@_exported import Accelerate
import CoreGraphics
import Darwin

// MARK: - vDSP.DiscreteFourierTransform

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public protocol vDSP_DiscreteFourierTransformable {
    associatedtype DiscreteFourierTransformFunctions: vDSP_DiscreteTransformLifecycleFunctions
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public protocol vDSP_DiscreteTransformLifecycleFunctions {
    static func makeDiscreteFourierTransform(previous: OpaquePointer?,
                                             count: Int,
                                             direction: vDSP.FourierTransformDirection,
                                             transformType: vDSP.DFTTransformType) throws -> OpaquePointer

    static func destroySetup(_ setup: OpaquePointer)
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension Float: vDSP_DiscreteFourierTransformable {
    public typealias DiscreteFourierTransformFunctions = vDSP.DFTSinglePrecisionSplitComplexFunctions
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension Double: vDSP_DiscreteFourierTransformable {
    public typealias DiscreteFourierTransformFunctions = vDSP.DFTDoublePrecisionSplitComplexFunctions
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension DSPComplex: vDSP_DiscreteFourierTransformable {
    public typealias DiscreteFourierTransformFunctions = vDSP.DFTSinglePrecisionInterleavedFunctions
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension DSPDoubleComplex: vDSP_DiscreteFourierTransformable {
    public typealias DiscreteFourierTransformFunctions = vDSP.DFTDoublePrecisionInterleavedFunctions
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP {
    // o vDSP_DFT_*_CreateSetup devolve NULL para um tamanho que ele não sabe fatorar (f * 2^n, f em 1, 3, 5, 15)
    public struct DFTSinglePrecisionSplitComplexFunctions: vDSP_DiscreteTransformLifecycleFunctions {
        public static func makeDiscreteFourierTransform(previous: OpaquePointer? = nil,
                                                        count: Int,
                                                        direction: vDSP.FourierTransformDirection,
                                                        transformType: vDSP.DFTTransformType) throws -> OpaquePointer {
            guard count > 0 else {
                throw vDSP.DFTError.invalidSplitComplexCount(count: count, transformType: transformType)
            }
            let setup: vDSP_DFT_Setup?
            switch transformType {
            case .complexComplex:
                setup = vDSP_DFT_zop_CreateSetup(previous, vDSP_Length(count), direction.dftDirection)
            case .complexReal:
                setup = vDSP_DFT_zrop_CreateSetup(previous, vDSP_Length(count), direction.dftDirection)
            }
            guard let s = setup else {
                throw vDSP.DFTError.invalidSplitComplexCount(count: count, transformType: transformType)
            }
            return s
        }

        public static func destroySetup(_ setup: OpaquePointer) {
            vDSP_DFT_DestroySetup(setup)
        }
    }

    public struct DFTDoublePrecisionSplitComplexFunctions: vDSP_DiscreteTransformLifecycleFunctions {
        public static func makeDiscreteFourierTransform(previous: OpaquePointer? = nil,
                                                        count: Int,
                                                        direction: vDSP.FourierTransformDirection,
                                                        transformType: vDSP.DFTTransformType) throws -> OpaquePointer {
            guard count > 0 else {
                throw vDSP.DFTError.invalidSplitComplexCount(count: count, transformType: transformType)
            }
            let setup: vDSP_DFT_SetupD?
            switch transformType {
            case .complexComplex:
                setup = vDSP_DFT_zop_CreateSetupD(previous, vDSP_Length(count), direction.dftDirection)
            case .complexReal:
                setup = vDSP_DFT_zrop_CreateSetupD(previous, vDSP_Length(count), direction.dftDirection)
            }
            guard let s = setup else {
                throw vDSP.DFTError.invalidSplitComplexCount(count: count, transformType: transformType)
            }
            return s
        }

        public static func destroySetup(_ setup: OpaquePointer) {
            vDSP_DFT_DestroySetupD(setup)
        }
    }

    public struct DFTSinglePrecisionInterleavedFunctions: vDSP_DiscreteTransformLifecycleFunctions {
        public static func makeDiscreteFourierTransform(previous: OpaquePointer? = nil,
                                                        count: Int,
                                                        direction: vDSP.FourierTransformDirection,
                                                        transformType: vDSP.DFTTransformType) throws -> OpaquePointer {
            guard count > 0 else {
                throw vDSP.DFTError.invalidInterleavedCount(count: count)
            }
            guard let s = vDSP_DFT_Interleaved_CreateSetup(previous, vDSP_Length(count), direction.dftDirection,
                                                           transformType == .complexReal) else {
                throw vDSP.DFTError.invalidInterleavedCount(count: count)
            }
            return s
        }

        public static func destroySetup(_ setup: OpaquePointer) {
            vDSP_DFT_Interleaved_DestroySetup(setup)
        }
    }

    public struct DFTDoublePrecisionInterleavedFunctions: vDSP_DiscreteTransformLifecycleFunctions {
        public static func makeDiscreteFourierTransform(previous: OpaquePointer? = nil,
                                                        count: Int,
                                                        direction: vDSP.FourierTransformDirection,
                                                        transformType: vDSP.DFTTransformType) throws -> OpaquePointer {
            guard count > 0 else {
                throw vDSP.DFTError.invalidInterleavedCount(count: count)
            }
            guard let s = vDSP_DFT_Interleaved_CreateSetupD(previous, vDSP_Length(count), direction.dftDirection,
                                                            transformType == .complexReal) else {
                throw vDSP.DFTError.invalidInterleavedCount(count: count)
            }
            return s
        }

        public static func destroySetup(_ setup: OpaquePointer) {
            vDSP_DFT_Interleaved_DestroySetupD(setup)
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP {
    public enum DFTError: Error {
        case invalidSplitComplexCount(count: Int, transformType: vDSP.DFTTransformType)
        case invalidInterleavedCount(count: Int)

        public var errorDescription: String? {
            switch self {
            case .invalidSplitComplexCount(let count, let transformType):
                let tipo = transformType == .complexComplex ? "complex-to-complex" : "complex-to-real"
                return "Invalid count (\(count)) for a \(tipo) split-complex discrete Fourier transform."
            case .invalidInterleavedCount(let count):
                return "Invalid count (\(count)) for an interleaved discrete Fourier transform."
            }
        }
    }

    public class DiscreteFourierTransform<T> where T: vDSP_DiscreteFourierTransformable {
        internal let _setup: OpaquePointer
        internal let _count: Int
        internal let _transformType: vDSP.DFTTransformType

        public init(previous: vDSP.DiscreteFourierTransform<Float>? = nil,
                    count: Int,
                    direction: vDSP.FourierTransformDirection,
                    transformType: vDSP.DFTTransformType,
                    ofType: T.Type) throws {
            // o setup anterior só serve se for da mesma precisão e do mesmo formato (o parâmetro é sempre <Float>)
            let anterior: OpaquePointer? = T.self == Float.self ? previous?._setup : nil
            let s = try T.DiscreteFourierTransformFunctions.makeDiscreteFourierTransform(previous: anterior,
                                                                                         count: count,
                                                                                         direction: direction,
                                                                                         transformType: transformType)
            _setup = s
            _count = count
            _transformType = transformType
        }

        @available(macOS 26, iOS 26, tvOS 26, watchOS 26.0, *)
        public init(previousDFT: vDSP.DiscreteFourierTransform<T>?,
                    count: Int,
                    direction: vDSP.FourierTransformDirection,
                    transformType: vDSP.DFTTransformType,
                    ofType: T.Type) throws {
            let s = try T.DiscreteFourierTransformFunctions.makeDiscreteFourierTransform(previous: previousDFT?._setup,
                                                                                         count: count,
                                                                                         direction: direction,
                                                                                         transformType: transformType)
            _setup = s
            _count = count
            _transformType = transformType
        }

        // número de elementos de cada saída: o zrop de tamanho N lê e escreve N/2 pares (real, imaginário)
        internal var _outputCount: Int {
            return _transformType == .complexReal ? _count / 2 : _count
        }

        deinit {
            T.DiscreteFourierTransformFunctions.destroySetup(_setup)
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP.DiscreteFourierTransform where T == Float {
    public func transform<U>(real: U, imaginary: U) -> (real: [Float], imaginary: [Float])
        where U: AccelerateBuffer, U.Element == Float {
        let n = _outputCount
        var imaginaryResult = [Float]()
        let realResult = [Float](unsafeUninitializedCapacity: n) { realBuffer, realCount in
            imaginaryResult = [Float](unsafeUninitializedCapacity: n) { imaginaryBuffer, imaginaryCount in
                transform(inputReal: real, inputImaginary: imaginary,
                          outputReal: &realBuffer, outputImaginary: &imaginaryBuffer)
                imaginaryCount = n
            }
            realCount = n
        }
        return (real: realResult, imaginary: imaginaryResult)
    }

    public func transform<U, V>(inputReal: U, inputImaginary: U, outputReal: inout V, outputImaginary: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Float, V.Element == Float {
        let setup = _setup
        inputReal.withUnsafeBufferPointer { ir in
            inputImaginary.withUnsafeBufferPointer { ii in
                outputReal.withUnsafeMutableBufferPointer { or in
                    outputImaginary.withUnsafeMutableBufferPointer { oi in
                        vDSP_DFT_Execute(setup, ir.baseAddress!, ii.baseAddress!, or.baseAddress!, oi.baseAddress!)
                    }
                }
            }
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP.DiscreteFourierTransform where T == Double {
    public func transform<U>(real: U, imaginary: U) -> (real: [Double], imaginary: [Double])
        where U: AccelerateBuffer, U.Element == Double {
        let n = _outputCount
        var imaginaryResult = [Double]()
        let realResult = [Double](unsafeUninitializedCapacity: n) { realBuffer, realCount in
            imaginaryResult = [Double](unsafeUninitializedCapacity: n) { imaginaryBuffer, imaginaryCount in
                transform(inputReal: real, inputImaginary: imaginary,
                          outputReal: &realBuffer, outputImaginary: &imaginaryBuffer)
                imaginaryCount = n
            }
            realCount = n
        }
        return (real: realResult, imaginary: imaginaryResult)
    }

    public func transform<U, V>(inputReal: U, inputImaginary: U, outputReal: inout V, outputImaginary: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Double, V.Element == Double {
        let setup = _setup
        inputReal.withUnsafeBufferPointer { ir in
            inputImaginary.withUnsafeBufferPointer { ii in
                outputReal.withUnsafeMutableBufferPointer { or in
                    outputImaginary.withUnsafeMutableBufferPointer { oi in
                        vDSP_DFT_ExecuteD(setup, ir.baseAddress!, ii.baseAddress!, or.baseAddress!, oi.baseAddress!)
                    }
                }
            }
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP.DiscreteFourierTransform where T == DSPComplex {
    public func transform<U>(input: U) -> [DSPComplex] where U: AccelerateBuffer, U.Element == DSPComplex {
        let n = input.count
        return [DSPComplex](unsafeUninitializedCapacity: n) { buffer, count in
            transform(input: input, output: &buffer)
            count = n
        }
    }

    public func transform<U, V>(input: U, output: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == DSPComplex, V.Element == DSPComplex {
        let setup = _setup
        input.withUnsafeBufferPointer { src in
            output.withUnsafeMutableBufferPointer { dst in
                vDSP_DFT_Interleaved_Execute(setup, src.baseAddress!, dst.baseAddress!)
            }
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension vDSP.DiscreteFourierTransform where T == DSPDoubleComplex {
    public func transform<U>(input: U) -> [DSPDoubleComplex] where U: AccelerateBuffer, U.Element == DSPDoubleComplex {
        let n = input.count
        return [DSPDoubleComplex](unsafeUninitializedCapacity: n) { buffer, count in
            transform(input: input, output: &buffer)
            count = n
        }
    }

    public func transform<U, V>(input: U, output: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == DSPDoubleComplex,
        V.Element == DSPDoubleComplex {
        let setup = _setup
        input.withUnsafeBufferPointer { src in
            output.withUnsafeMutableBufferPointer { dst in
                vDSP_DFT_Interleaved_ExecuteD(setup, src.baseAddress!, dst.baseAddress!)
            }
        }
    }
}

// MARK: - vDSP: mistura, troca, coleta, compressão e normalização

@available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension vDSP {
    // c[i] = a[i] + (b[i] - a[i]) * i / (n - 1)   (vDSP_vtmerg)
    @inlinable
    public static func taperedMerge<T, U, V>(_ vectorA: T, _ vectorB: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Float, U.Element == Float, V.Element == Float {
        let n = vDSP_Length(Swift.min(vectorA.count, vectorB.count, result.count))
        vectorA.withUnsafeBufferPointer { a in
            vectorB.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vtmerg(a.baseAddress!, 1, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func taperedMerge<T, U, V>(_ vectorA: T, _ vectorB: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Double, U.Element == Double, V.Element == Double {
        let n = vDSP_Length(Swift.min(vectorA.count, vectorB.count, result.count))
        vectorA.withUnsafeBufferPointer { a in
            vectorB.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vtmergD(a.baseAddress!, 1, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func taperedMerge<T, U>(_ vectorA: T, _ vectorB: U) -> [Float]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Float, U.Element == Float {
        let n = Swift.min(vectorA.count, vectorB.count)
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            taperedMerge(vectorA, vectorB, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func taperedMerge<T, U>(_ vectorA: T, _ vectorB: U) -> [Double]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Double, U.Element == Double {
        let n = Swift.min(vectorA.count, vectorB.count)
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            taperedMerge(vectorA, vectorB, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func swapElements<T, U>(_ vectorA: inout T, _ vectorB: inout U)
        where T: AccelerateMutableBuffer, U: AccelerateMutableBuffer, T.Element == Float, U.Element == Float {
        let n = vDSP_Length(Swift.min(vectorA.count, vectorB.count))
        vectorA.withUnsafeMutableBufferPointer { a in
            vectorB.withUnsafeMutableBufferPointer { b in
                vDSP_vswap(a.baseAddress!, 1, b.baseAddress!, 1, n)
            }
        }
    }

    @inlinable
    public static func swapElements<T, U>(_ vectorA: inout T, _ vectorB: inout U)
        where T: AccelerateMutableBuffer, U: AccelerateMutableBuffer, T.Element == Double, U.Element == Double {
        let n = vDSP_Length(Swift.min(vectorA.count, vectorB.count))
        vectorA.withUnsafeMutableBufferPointer { a in
            vectorB.withUnsafeMutableBufferPointer { b in
                vDSP_vswapD(a.baseAddress!, 1, b.baseAddress!, 1, n)
            }
        }
    }

    // os índices são a partir de 1, como no vDSP_vgathr
    @inlinable
    public static func gather<T, U, V>(_ vector: T, indices: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Float, U.Element == UInt, V.Element == Float {
        let n = vDSP_Length(Swift.min(indices.count, result.count))
        vector.withUnsafeBufferPointer { a in
            indices.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vgathr(a.baseAddress!, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func gather<T, U, V>(_ vector: T, indices: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Double, U.Element == UInt, V.Element == Double {
        let n = vDSP_Length(Swift.min(indices.count, result.count))
        vector.withUnsafeBufferPointer { a in
            indices.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vgathrD(a.baseAddress!, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func gather<T, U>(_ vector: T, indices: U) -> [Float]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Float, U.Element == UInt {
        let n = indices.count
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            gather(vector, indices: indices, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func gather<T, U>(_ vector: T, indices: U) -> [Double]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Double, U.Element == UInt {
        let n = indices.count
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            gather(vector, indices: indices, result: &buffer)
            count = n
        }
    }

    // copia os elementos de vector cujo gatingVector[i] != 0, em ordem (vDSP_vcmprs)
    @inlinable
    public static func compress<T, U, V>(_ vector: T, gatingVector: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Float, U.Element == Float, V.Element == Float {
        let n = vDSP_Length(Swift.min(vector.count, gatingVector.count))
        vector.withUnsafeBufferPointer { a in
            gatingVector.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vcmprs(a.baseAddress!, 1, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func compress<T, U, V>(_ vector: T, gatingVector: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Double, U.Element == Double, V.Element == Double {
        let n = vDSP_Length(Swift.min(vector.count, gatingVector.count))
        vector.withUnsafeBufferPointer { a in
            gatingVector.withUnsafeBufferPointer { b in
                result.withUnsafeMutableBufferPointer { c in
                    vDSP_vcmprsD(a.baseAddress!, 1, b.baseAddress!, 1, c.baseAddress!, 1, n)
                }
            }
        }
    }

    @inlinable
    public static func compress<T, U>(_ vector: T, gatingVector: U, nonZeroGatingCount: Int?) -> [Float]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Float, U.Element == Float {
        let n = nonZeroGatingCount ?? gatingVector.withUnsafeBufferPointer { g in
            g.prefix(vector.count).reduce(0) { $1 != 0 ? $0 + 1 : $0 }
        }
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            compress(vector, gatingVector: gatingVector, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func compress<T, U>(_ vector: T, gatingVector: U, nonZeroGatingCount: Int?) -> [Double]
        where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Double, U.Element == Double {
        let n = nonZeroGatingCount ?? gatingVector.withUnsafeBufferPointer { g in
            g.prefix(vector.count).reduce(0) { $1 != 0 ? $0 + 1 : $0 }
        }
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            compress(vector, gatingVector: gatingVector, result: &buffer)
            count = n
        }
    }

    // c[i] = (a[i] - média) / desvio padrão; devolve a média e o desvio padrão (vDSP_normalize)
    public static func normalize<U>(_ vector: U) -> [Double] where U: AccelerateBuffer, U.Element == Double {
        let n = vector.count
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            _ = normalize(vector, result: &buffer)
            count = n
        }
    }

    public static func normalize<U, V>(_ vector: U, result: inout V) -> (mean: Double, stdDev: Double)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Double, V.Element == Double {
        var mean = 0.0
        var stdDev = 0.0
        let n = vDSP_Length(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { a in
            result.withUnsafeMutableBufferPointer { c in
                vDSP_normalizeD(a.baseAddress!, 1, c.baseAddress!, 1, &mean, &stdDev, n)
            }
        }
        return (mean: mean, stdDev: stdDev)
    }

    public static func standardDeviation<U>(_ vector: U) -> Double where U: AccelerateMutableBuffer, U.Element == Double {
        var scratch = [Double](repeating: 0, count: vector.count)
        return normalize(vector, result: &scratch).stdDev
    }

    public static func normalize<U>(_ vector: U) -> [Float] where U: AccelerateBuffer, U.Element == Float {
        let n = vector.count
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            _ = normalize(vector, result: &buffer)
            count = n
        }
    }

    public static func normalize<U, V>(_ vector: U, result: inout V) -> (mean: Float, stdDev: Float)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Float, V.Element == Float {
        var mean: Float = 0
        var stdDev: Float = 0
        let n = vDSP_Length(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { a in
            result.withUnsafeMutableBufferPointer { c in
                vDSP_normalize(a.baseAddress!, 1, c.baseAddress!, 1, &mean, &stdDev, n)
            }
        }
        return (mean: mean, stdDev: stdDev)
    }

    public static func standardDeviation<U>(_ vector: U) -> Float where U: AccelerateMutableBuffer, U.Element == Float {
        var scratch = [Float](repeating: 0, count: vector.count)
        return normalize(vector, result: &scratch).stdDev
    }
}

// MARK: - vForce: log, log1p, atan2

@available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension vForce {
    @inlinable
    public static func log<U>(_ vector: U) -> [Float] where U: AccelerateBuffer, U.Element == Float {
        let n = vector.count
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            log(vector, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func log<U, V>(_ vector: U, result: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Float, V.Element == Float {
        var n = Int32(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { src in
            result.withUnsafeMutableBufferPointer { dst in
                vvlogf(dst.baseAddress!, src.baseAddress!, &n)
            }
        }
    }

    @inlinable
    public static func log<U>(_ vector: U) -> [Double] where U: AccelerateBuffer, U.Element == Double {
        let n = vector.count
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            log(vector, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func log<U, V>(_ vector: U, result: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Double, V.Element == Double {
        var n = Int32(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { src in
            result.withUnsafeMutableBufferPointer { dst in
                vvlog(dst.baseAddress!, src.baseAddress!, &n)
            }
        }
    }

    @inlinable
    public static func log1p<U>(_ vector: U) -> [Float] where U: AccelerateBuffer, U.Element == Float {
        let n = vector.count
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            log1p(vector, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func log1p<U, V>(_ vector: U, result: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Float, V.Element == Float {
        var n = Int32(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { src in
            result.withUnsafeMutableBufferPointer { dst in
                vvlog1pf(dst.baseAddress!, src.baseAddress!, &n)
            }
        }
    }

    @inlinable
    public static func log1p<U>(_ vector: U) -> [Double] where U: AccelerateBuffer, U.Element == Double {
        let n = vector.count
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            log1p(vector, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func log1p<U, V>(_ vector: U, result: inout V)
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Double, V.Element == Double {
        var n = Int32(Swift.min(vector.count, result.count))
        vector.withUnsafeBufferPointer { src in
            result.withUnsafeMutableBufferPointer { dst in
                vvlog1p(dst.baseAddress!, src.baseAddress!, &n)
            }
        }
    }

    // z[i] = atan2(y[i], x[i]) (vvatan2f(z, y, x, n))
    @inlinable
    public static func atan2<T, U, V>(x: T, y: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Float, U.Element == Float, V.Element == Float {
        var n = Int32(Swift.min(x.count, y.count, result.count))
        x.withUnsafeBufferPointer { xs in
            y.withUnsafeBufferPointer { ys in
                result.withUnsafeMutableBufferPointer { z in
                    vvatan2f(z.baseAddress!, ys.baseAddress!, xs.baseAddress!, &n)
                }
            }
        }
    }

    @inlinable
    public static func atan2<U, V>(x: U, y: V) -> [Float]
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Float, V.Element == Float {
        let n = Swift.min(x.count, y.count)
        return [Float](unsafeUninitializedCapacity: n) { buffer, count in
            atan2(x: x, y: y, result: &buffer)
            count = n
        }
    }

    @inlinable
    public static func atan2<T, U, V>(x: T, y: U, result: inout V)
        where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer,
        T.Element == Double, U.Element == Double, V.Element == Double {
        var n = Int32(Swift.min(x.count, y.count, result.count))
        x.withUnsafeBufferPointer { xs in
            y.withUnsafeBufferPointer { ys in
                result.withUnsafeMutableBufferPointer { z in
                    vvatan2(z.baseAddress!, ys.baseAddress!, xs.baseAddress!, &n)
                }
            }
        }
    }

    @inlinable
    public static func atan2<U, V>(x: U, y: V) -> [Double]
        where U: AccelerateBuffer, V: AccelerateMutableBuffer, U.Element == Double, V.Element == Double {
        let n = Swift.min(x.count, y.count)
        return [Double](unsafeUninitializedCapacity: n) { buffer, count in
            atan2(x: x, y: y, result: &buffer)
            count = n
        }
    }
}

// MARK: - vImage_Buffer (sem CGImage: o init(cgImage:) e o createCGImage pedem o vImage_CGImageFormat com o
// CGBitmapInfo, que o módulo CoreGraphics do mOS ainda não declara)

@available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension vImage_Buffer {
    public init(size: CGSize, bitsPerPixel: UInt32) throws {
        try self.init(width: Int(size.width), height: Int(size.height), bitsPerPixel: bitsPerPixel)
    }
}

@available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension vImage_Buffer {
    public var size: CGSize {
        return CGSize(width: CGFloat(width), height: CGFloat(height))
    }

    // com kvImageNoAllocate o vImageBuffer_Init só calcula o rowBytes e devolve o alinhamento preferido (> 0); o do
    // mOS devolve 0 e alinha as linhas em 16 bytes
    public static func preferredAlignmentAndRowBytes(width: Int, height: Int,
                                                     bitsPerPixel: UInt32) throws -> (alignment: Int, rowBytes: Int) {
        if width < 0 || height < 0 {
            throw vImage.Error.invalidParameter
        }
        var buffer = vImage_Buffer()
        let error = vImageBuffer_Init(&buffer, vImagePixelCount(height), vImagePixelCount(width), bitsPerPixel,
                                      vImage_Flags(kvImageNoAllocate))
        if error < kvImageNoError {
            throw vImage.Error(vImageError: error)
        }
        return (alignment: error > 0 ? error : 16, rowBytes: buffer.rowBytes)
    }

    public init(width: Int, height: Int, bitsPerPixel: UInt32) throws {
        if width < 0 || height < 0 {
            throw vImage.Error.invalidParameter
        }
        self.init()
        let error = vImageBuffer_Init(&self, vImagePixelCount(height), vImagePixelCount(width), bitsPerPixel,
                                      vImage_Flags(kvImageNoFlags))
        if error < kvImageNoError {
            throw vImage.Error(vImageError: error)
        }
    }

    public func free() {
        Darwin.free(data)
    }
}

@available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension vImage_Buffer {
    public func copy(destinationBuffer: inout vImage_Buffer, pixelSize: Int,
                     flags options: vImage.Options = .noFlags) throws {
        if pixelSize <= 0 {
            throw vImage.Error.invalidParameter
        }
        var source = self
        let error = vImageCopyBuffer(&source, &destinationBuffer, pixelSize, options.flags)
        if error != kvImageNoError {
            throw vImage.Error(vImageError: error)
        }
    }
}
