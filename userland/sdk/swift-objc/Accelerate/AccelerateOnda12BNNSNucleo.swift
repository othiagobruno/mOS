// mOS — onda 12: o núcleo da API Swift do BNNS (libswiftAccelerate). O namespace BNNS, os leiautes, as formas
// (BNNS.Shape), os escalares (BNNSScalar), as extensões dos tipos C (BNNSNDArrayDescriptor, BNNSTensor,
// BNNSFilterParameters, BNNSActivation, os descritores antigos) e os erros. O cálculo fica no motor C do libSystem
// (userland/libsystem/bnns_onda12_*.c e bnns_matmul.c); os tipos C vêm de include/Accelerate_onda12_bnns.h.

public enum BNNS {
}

extension BNNS {
  public enum Error: Swift.Error {
    case layerApplyFail
    case unableToCreateLayer
    case arrayDescriptorInvalidData
    case optimizerStepFail
  }
}

// MARK: - Leiautes

extension BNNS {
  public enum DataLayout: CaseIterable {
    case vector
    case matrixRowMajor
    case matrixColumnMajor
    case matrixFirstMajor
    case matrixLastMajor
    case imageCHW
    case tensor3DFirstMajor
    case tensor3DLastMajor
    case convolutionWeightsOIHW
    case tensor4DFirstMajor
    case tensor4DLastMajor
    case tensor5DFirstMajor
    case tensor5DLastMajor
    case tensor6DFirstMajor
    case tensor6DLastMajor
    case tensor7DFirstMajor
    case tensor7DLastMajor
    case tensor8DFirstMajor
    case tensor8DLastMajor
    case tensor3DSNE
    case tensor3DNSE

    public static var allCases: [BNNS.DataLayout] {
      [.vector, .matrixRowMajor, .matrixColumnMajor, .matrixFirstMajor, .matrixLastMajor, .imageCHW,
       .tensor3DFirstMajor, .tensor3DLastMajor, .convolutionWeightsOIHW, .tensor4DFirstMajor, .tensor4DLastMajor,
       .tensor5DFirstMajor, .tensor5DLastMajor, .tensor6DFirstMajor, .tensor6DLastMajor, .tensor7DFirstMajor,
       .tensor7DLastMajor, .tensor8DFirstMajor, .tensor8DLastMajor, .tensor3DSNE, .tensor3DNSE]
    }

    public var rank: Int { Int(BNNSDataLayoutGetRank(bnnsLayout)) }

    internal var bnnsLayout: BNNSDataLayout {
      switch self {
      case .vector: return BNNSDataLayout(rawValue: 0x10000)
      case .matrixRowMajor: return BNNSDataLayout(rawValue: 0x20000)
      case .matrixColumnMajor: return BNNSDataLayout(rawValue: 0x20001)
      case .matrixFirstMajor: return BNNSDataLayout(rawValue: 0x28001)
      case .matrixLastMajor: return BNNSDataLayout(rawValue: 0x28000)
      case .imageCHW: return BNNSDataLayout(rawValue: 0x30000)
      case .tensor3DFirstMajor: return BNNSDataLayout(rawValue: 0x38001)
      case .tensor3DLastMajor: return BNNSDataLayout(rawValue: 0x38000)
      case .convolutionWeightsOIHW: return BNNSDataLayout(rawValue: 0x40000)
      case .tensor4DFirstMajor: return BNNSDataLayout(rawValue: 0x48001)
      case .tensor4DLastMajor: return BNNSDataLayout(rawValue: 0x48000)
      case .tensor5DFirstMajor: return BNNSDataLayout(rawValue: 0x58001)
      case .tensor5DLastMajor: return BNNSDataLayout(rawValue: 0x58000)
      case .tensor6DFirstMajor: return BNNSDataLayout(rawValue: 0x68001)
      case .tensor6DLastMajor: return BNNSDataLayout(rawValue: 0x68000)
      case .tensor7DFirstMajor: return BNNSDataLayout(rawValue: 0x78001)
      case .tensor7DLastMajor: return BNNSDataLayout(rawValue: 0x78000)
      case .tensor8DFirstMajor: return BNNSDataLayout(rawValue: 0x88001)
      case .tensor8DLastMajor: return BNNSDataLayout(rawValue: 0x88000)
      case .tensor3DSNE: return BNNSDataLayout(rawValue: 0x30001)
      case .tensor3DNSE: return BNNSDataLayout(rawValue: 0x30002)
      }
    }
  }
}

// MARK: - Formas

extension BNNS {
  public enum Shape {
    case vector(_: Int, stride: Int = 0)
    case matrixColumnMajor(_: Int, _: Int, stride: (Int, Int) = (0, 0))
    case matrixRowMajor(_: Int, _: Int, stride: (Int, Int) = (0, 0))
    case matrixFirstMajor(_: Int, _: Int, stride: (Int, Int) = (0, 0))
    case matrixLastMajor(_: Int, _: Int, stride: (Int, Int) = (0, 0))
    case imageCHW(_: Int, _: Int, _: Int, stride: (Int, Int, Int) = (0, 0, 0))
    case tensor3DFirstMajor(_: Int, _: Int, _: Int, stride: (Int, Int, Int) = (0, 0, 0))
    case tensor3DLastMajor(_: Int, _: Int, _: Int, stride: (Int, Int, Int) = (0, 0, 0))
    case tensor3DSNE(_: Int, _: Int, _: Int, stride: (Int, Int, Int) = (0, 0, 0))
    case tensor3DNSE(_: Int, _: Int, _: Int, stride: (Int, Int, Int) = (0, 0, 0))
    case convolutionWeightsOIHW(_: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int) = (0, 0, 0, 0))
    case tensor4DFirstMajor(_: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int) = (0, 0, 0, 0))
    case tensor4DLastMajor(_: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int) = (0, 0, 0, 0))
    case tensor5DFirstMajor(_: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0))
    case tensor5DLastMajor(_: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0))
    case tensor6DFirstMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0))
    case tensor6DLastMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0))
    case tensor7DFirstMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0, 0))
    case tensor7DLastMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0, 0))
    case tensor8DFirstMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0, 0, 0))
    case tensor8DLastMajor(_: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, _: Int, stride: (Int, Int, Int, Int, Int, Int, Int, Int) = (0, 0, 0, 0, 0, 0, 0, 0))

    /// Sem leiaute, o posto escolhe: 1 vetor, 2 matriz por linhas, 3 imagem CHW, 4 pesos OIHW, 5 a 8 o tensor
    /// "last major" (a primeira dimensão é a mais rápida, como nos outros leiautes de tamanho fixo).
    public init(_ size: [Int], dataLayout: BNNS.DataLayout? = nil, stride: [Int]? = nil) {
      precondition(!size.isEmpty && size.count <= 8, "BNNS.Shape: o posto vai de 1 a 8.")
      let st = stride ?? [Int](repeating: 0, count: size.count)
      precondition(st.count == size.count, "BNNS.Shape: size e stride precisam do mesmo posto.")
      let leiaute: BNNS.DataLayout
      if let d = dataLayout {
        precondition(d.rank == size.count, "BNNS.Shape: o leiaute não tem o posto de size.")
        leiaute = d
      } else {
        switch size.count {
        case 1: leiaute = .vector
        case 2: leiaute = .matrixRowMajor
        case 3: leiaute = .imageCHW
        case 4: leiaute = .convolutionWeightsOIHW
        case 5: leiaute = .tensor5DLastMajor
        case 6: leiaute = .tensor6DLastMajor
        case 7: leiaute = .tensor7DLastMajor
        default: leiaute = .tensor8DLastMajor
        }
      }
      let s = size, t = st
      switch leiaute {
      case .vector: self = .vector(s[0], stride: t[0])
      case .matrixRowMajor: self = .matrixRowMajor(s[0], s[1], stride: (t[0], t[1]))
      case .matrixColumnMajor: self = .matrixColumnMajor(s[0], s[1], stride: (t[0], t[1]))
      case .matrixFirstMajor: self = .matrixFirstMajor(s[0], s[1], stride: (t[0], t[1]))
      case .matrixLastMajor: self = .matrixLastMajor(s[0], s[1], stride: (t[0], t[1]))
      case .imageCHW: self = .imageCHW(s[0], s[1], s[2], stride: (t[0], t[1], t[2]))
      case .tensor3DFirstMajor: self = .tensor3DFirstMajor(s[0], s[1], s[2], stride: (t[0], t[1], t[2]))
      case .tensor3DLastMajor: self = .tensor3DLastMajor(s[0], s[1], s[2], stride: (t[0], t[1], t[2]))
      case .tensor3DSNE: self = .tensor3DSNE(s[0], s[1], s[2], stride: (t[0], t[1], t[2]))
      case .tensor3DNSE: self = .tensor3DNSE(s[0], s[1], s[2], stride: (t[0], t[1], t[2]))
      case .convolutionWeightsOIHW:
        self = .convolutionWeightsOIHW(s[0], s[1], s[2], s[3], stride: (t[0], t[1], t[2], t[3]))
      case .tensor4DFirstMajor: self = .tensor4DFirstMajor(s[0], s[1], s[2], s[3], stride: (t[0], t[1], t[2], t[3]))
      case .tensor4DLastMajor: self = .tensor4DLastMajor(s[0], s[1], s[2], s[3], stride: (t[0], t[1], t[2], t[3]))
      case .tensor5DFirstMajor:
        self = .tensor5DFirstMajor(s[0], s[1], s[2], s[3], s[4], stride: (t[0], t[1], t[2], t[3], t[4]))
      case .tensor5DLastMajor:
        self = .tensor5DLastMajor(s[0], s[1], s[2], s[3], s[4], stride: (t[0], t[1], t[2], t[3], t[4]))
      case .tensor6DFirstMajor:
        self = .tensor6DFirstMajor(s[0], s[1], s[2], s[3], s[4], s[5], stride: (t[0], t[1], t[2], t[3], t[4], t[5]))
      case .tensor6DLastMajor:
        self = .tensor6DLastMajor(s[0], s[1], s[2], s[3], s[4], s[5], stride: (t[0], t[1], t[2], t[3], t[4], t[5]))
      case .tensor7DFirstMajor:
        self = .tensor7DFirstMajor(s[0], s[1], s[2], s[3], s[4], s[5], s[6],
                                   stride: (t[0], t[1], t[2], t[3], t[4], t[5], t[6]))
      case .tensor7DLastMajor:
        self = .tensor7DLastMajor(s[0], s[1], s[2], s[3], s[4], s[5], s[6],
                                  stride: (t[0], t[1], t[2], t[3], t[4], t[5], t[6]))
      case .tensor8DFirstMajor:
        self = .tensor8DFirstMajor(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7],
                                   stride: (t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7]))
      case .tensor8DLastMajor:
        self = .tensor8DLastMajor(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7],
                                  stride: (t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7]))
      }
    }

    /// Leiaute, tamanhos e passos em listas (o posto é o tamanho das listas).
    internal var _partes: (layout: BNNS.DataLayout, size: [Int], stride: [Int]) {
      switch self {
      case let .vector(a, stride: s): return (.vector, [a], [s])
      case let .matrixColumnMajor(a, b, stride: s): return (.matrixColumnMajor, [a, b], [s.0, s.1])
      case let .matrixRowMajor(a, b, stride: s): return (.matrixRowMajor, [a, b], [s.0, s.1])
      case let .matrixFirstMajor(a, b, stride: s): return (.matrixFirstMajor, [a, b], [s.0, s.1])
      case let .matrixLastMajor(a, b, stride: s): return (.matrixLastMajor, [a, b], [s.0, s.1])
      case let .imageCHW(a, b, c, stride: s): return (.imageCHW, [a, b, c], [s.0, s.1, s.2])
      case let .tensor3DFirstMajor(a, b, c, stride: s): return (.tensor3DFirstMajor, [a, b, c], [s.0, s.1, s.2])
      case let .tensor3DLastMajor(a, b, c, stride: s): return (.tensor3DLastMajor, [a, b, c], [s.0, s.1, s.2])
      case let .tensor3DSNE(a, b, c, stride: s): return (.tensor3DSNE, [a, b, c], [s.0, s.1, s.2])
      case let .tensor3DNSE(a, b, c, stride: s): return (.tensor3DNSE, [a, b, c], [s.0, s.1, s.2])
      case let .convolutionWeightsOIHW(a, b, c, d, stride: s):
        return (.convolutionWeightsOIHW, [a, b, c, d], [s.0, s.1, s.2, s.3])
      case let .tensor4DFirstMajor(a, b, c, d, stride: s): return (.tensor4DFirstMajor, [a, b, c, d], [s.0, s.1, s.2, s.3])
      case let .tensor4DLastMajor(a, b, c, d, stride: s): return (.tensor4DLastMajor, [a, b, c, d], [s.0, s.1, s.2, s.3])
      case let .tensor5DFirstMajor(a, b, c, d, e, stride: s):
        return (.tensor5DFirstMajor, [a, b, c, d, e], [s.0, s.1, s.2, s.3, s.4])
      case let .tensor5DLastMajor(a, b, c, d, e, stride: s):
        return (.tensor5DLastMajor, [a, b, c, d, e], [s.0, s.1, s.2, s.3, s.4])
      case let .tensor6DFirstMajor(a, b, c, d, e, f, stride: s):
        return (.tensor6DFirstMajor, [a, b, c, d, e, f], [s.0, s.1, s.2, s.3, s.4, s.5])
      case let .tensor6DLastMajor(a, b, c, d, e, f, stride: s):
        return (.tensor6DLastMajor, [a, b, c, d, e, f], [s.0, s.1, s.2, s.3, s.4, s.5])
      case let .tensor7DFirstMajor(a, b, c, d, e, f, g, stride: s):
        return (.tensor7DFirstMajor, [a, b, c, d, e, f, g], [s.0, s.1, s.2, s.3, s.4, s.5, s.6])
      case let .tensor7DLastMajor(a, b, c, d, e, f, g, stride: s):
        return (.tensor7DLastMajor, [a, b, c, d, e, f, g], [s.0, s.1, s.2, s.3, s.4, s.5, s.6])
      case let .tensor8DFirstMajor(a, b, c, d, e, f, g, h, stride: s):
        return (.tensor8DFirstMajor, [a, b, c, d, e, f, g, h], [s.0, s.1, s.2, s.3, s.4, s.5, s.6, s.7])
      case let .tensor8DLastMajor(a, b, c, d, e, f, g, h, stride: s):
        return (.tensor8DLastMajor, [a, b, c, d, e, f, g, h], [s.0, s.1, s.2, s.3, s.4, s.5, s.6, s.7])
      }
    }

    public var rank: Int { _partes.size.count }

    public var size: (Int, Int, Int, Int, Int, Int, Int, Int) { _bnns_tupla8(_partes.size) }

    public var stride: (Int, Int, Int, Int, Int, Int, Int, Int) { _bnns_tupla8(_partes.stride) }

    /// Elementos de uma amostra: o produto dos tamanhos (passos zerados = denso) ou o maior alcance dos passos.
    public var batchStride: Int {
      let p = _partes
      if p.stride.allSatisfy({ $0 == 0 }) { return p.size.reduce(1, *) }
      var maior = 0
      for i in 0..<p.size.count { maior = Swift.max(maior, p.stride[i] * p.size[i]) }
      return maior
    }

    public var layout: BNNSDataLayout { _partes.layout.bnnsLayout }
  }
}

extension BNNS.Shape: ExpressibleByArrayLiteral {
  public typealias ArrayLiteralElement = Int
  public init(arrayLiteral: BNNS.Shape.ArrayLiteralElement...) {
    self.init(arrayLiteral)
  }
}

internal func _bnns_tupla8(_ a: [Int]) -> (Int, Int, Int, Int, Int, Int, Int, Int) {
  var v = [Int](repeating: 0, count: 8)
  for (i, x) in a.prefix(8).enumerated() { v[i] = x }
  return (v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7])
}

internal func _bnns_lista8(_ t: (size_t, size_t, size_t, size_t, size_t, size_t, size_t, size_t)) -> [Int] {
  [Int(t.0), Int(t.1), Int(t.2), Int(t.3), Int(t.4), Int(t.5), Int(t.6), Int(t.7)]
}

// MARK: - Norma (para o embedding)

extension BNNS {
  @frozen public struct Norm: Equatable {
    public var rawValue: Float
    public init(rawValue: Float) { self.rawValue = rawValue }
    public static var l1: BNNS.Norm { Norm(rawValue: 1) }
    public static var taxicab: BNNS.Norm { Norm(rawValue: 1) }
    public static var l2: BNNS.Norm { Norm(rawValue: 2) }
    public static var euclidean: BNNS.Norm { Norm(rawValue: 2) }
    public static var lInfinity: BNNS.Norm { Norm(rawValue: .infinity) }
    public static var maximum: BNNS.Norm { Norm(rawValue: .infinity) }
    public static func == (a: BNNS.Norm, b: BNNS.Norm) -> Bool { a.rawValue == b.rawValue }
  }
}
extension BNNS.Norm: Sendable {}
extension BNNS.Norm: BitwiseCopyable {}

// MARK: - Escalares

public protocol BNNSScalar {
  static var bnnsDataType: BNNSDataType { get }
}

extension Float: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x10020) }
}
#if arch(arm64)
extension Float16: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x10010) }
}
#endif
extension Int8: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x20008) }
}
extension Int16: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x20010) }
}
extension Int32: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x20020) }
}
extension UInt8: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x40008) }
}
extension UInt16: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x40010) }
}
extension UInt32: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x40020) }
}
extension Bool: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x100008) }
}
extension Int64: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x20040) }
}
extension UInt64: BNNSScalar {
  public static var bnnsDataType: BNNSDataType { BNNSDataType(rawValue: 0x40040) }
}

/// Bytes por elemento de um tipo do BNNS (os tipos de menos de 8 bits contam um byte, como a alocação do macOS).
internal func _bnns_bytes(_ t: BNNSDataType) -> Int {
  let bits = Int(t.rawValue & 0xFF)
  return Swift.max(1, (bits + 7) / 8)
}

// MARK: - Constantes dos tipos C

extension BNNSDataType {
  public static var float16: BNNSDataType { BNNSDataType(rawValue: 0x10010) }
  public static var float: BNNSDataType { BNNSDataType(rawValue: 0x10020) }
  public static var int8: BNNSDataType { BNNSDataType(rawValue: 0x20008) }
  public static var int16: BNNSDataType { BNNSDataType(rawValue: 0x20010) }
  public static var int32: BNNSDataType { BNNSDataType(rawValue: 0x20020) }
  public static var indexed8: BNNSDataType { BNNSDataType(rawValue: 0x80008) }
}
extension BNNSDataType {
  public static var uint8: BNNSDataType { BNNSDataType(rawValue: 0x40008) }
  public static var uint16: BNNSDataType { BNNSDataType(rawValue: 0x40010) }
  public static var uint32: BNNSDataType { BNNSDataType(rawValue: 0x40020) }
}

@available(*, deprecated, renamed: "BNNSDataType.float16")
public var BNNSDataTypeFloat16: BNNSDataType = BNNSDataType(rawValue: 0x10010)
@available(*, deprecated, renamed: "BNNSDataType.float")
public var BNNSDataTypeFloat32: BNNSDataType = BNNSDataType(rawValue: 0x10020)
@available(*, deprecated, renamed: "BNNSDataType.int8")
public var BNNSDataTypeInt8: BNNSDataType = BNNSDataType(rawValue: 0x20008)
@available(*, deprecated, renamed: "BNNSDataType.int16")
public var BNNSDataTypeInt16: BNNSDataType = BNNSDataType(rawValue: 0x20010)
@available(*, deprecated, renamed: "BNNSDataType.int32")
public var BNNSDataTypeInt32: BNNSDataType = BNNSDataType(rawValue: 0x20020)
@available(*, deprecated, renamed: "BNNSDataType.indexed8")
public var BNNSDataTypeIndexed8: BNNSDataType = BNNSDataType(rawValue: 0x80008)

extension BNNSPoolingFunction {
  public static var max: BNNSPoolingFunction { BNNSPoolingFunction(rawValue: 0) }
  public static var average: BNNSPoolingFunction { BNNSPoolingFunction(rawValue: 1) }
}
@available(*, deprecated, renamed: "BNNSPoolingFunction.max")
public var BNNSPoolingFunctionMax: BNNSPoolingFunction = BNNSPoolingFunction(rawValue: 0)
@available(*, deprecated, renamed: "BNNSPoolingFunction.average")
public var BNNSPoolingFunctionAverage: BNNSPoolingFunction = BNNSPoolingFunction(rawValue: 1)

extension BNNSActivationFunction {
  public static var identity: BNNSActivationFunction { BNNSActivationFunction(rawValue: 0) }
  public static var rectifiedLinear: BNNSActivationFunction { BNNSActivationFunction(rawValue: 1) }
  public static var leakyRectifiedLinear: BNNSActivationFunction { BNNSActivationFunction(rawValue: 2) }
  public static var sigmoid: BNNSActivationFunction { BNNSActivationFunction(rawValue: 3) }
  public static var tanh: BNNSActivationFunction { BNNSActivationFunction(rawValue: 4) }
  public static var scaledTanh: BNNSActivationFunction { BNNSActivationFunction(rawValue: 5) }
  public static var abs: BNNSActivationFunction { BNNSActivationFunction(rawValue: 6) }
}
extension BNNSActivationFunction {
  public static var linear: BNNSActivationFunction { BNNSActivationFunction(rawValue: 7) }
  public static var clamp: BNNSActivationFunction { BNNSActivationFunction(rawValue: 8) }
  public static var integerLinearSaturate: BNNSActivationFunction { BNNSActivationFunction(rawValue: 9) }
  public static var integerLinearSaturatePerChannel: BNNSActivationFunction { BNNSActivationFunction(rawValue: 10) }
  public static var softmax: BNNSActivationFunction { BNNSActivationFunction(rawValue: 11) }
}
@available(*, deprecated, renamed: "BNNSActivationFunction.identity")
public var BNNSActivationFunctionIdentity: BNNSActivationFunction = BNNSActivationFunction(rawValue: 0)
@available(*, deprecated, renamed: "BNNSActivationFunction.rectifiedLinear")
public var BNNSActivationFunctionRectifiedLinear: BNNSActivationFunction = BNNSActivationFunction(rawValue: 1)
@available(*, deprecated, renamed: "BNNSActivationFunction.leakyRectifiedLinear")
public var BNNSActivationFunctionLeakyRectifiedLinear: BNNSActivationFunction = BNNSActivationFunction(rawValue: 2)
@available(*, deprecated, renamed: "BNNSActivationFunction.sigmoid")
public var BNNSActivationFunctionSigmoid: BNNSActivationFunction = BNNSActivationFunction(rawValue: 3)
@available(*, deprecated, renamed: "BNNSActivationFunction.tanh")
public var BNNSActivationFunctionTanh: BNNSActivationFunction = BNNSActivationFunction(rawValue: 4)
@available(*, deprecated, renamed: "BNNSActivationFunction.scaledTanh")
public var BNNSActivationFunctionScaledTanh: BNNSActivationFunction = BNNSActivationFunction(rawValue: 5)
@available(*, deprecated, renamed: "BNNSActivationFunction.abs")
public var BNNSActivationFunctionAbs: BNNSActivationFunction = BNNSActivationFunction(rawValue: 6)

extension BNNSFlags: OptionSet {
  public typealias ArrayLiteralElement = BNNSFlags
  public typealias Element = BNNSFlags
}
extension BNNSFlags {
  public static var useClientPointer: BNNSFlags { BNNSFlags(rawValue: 1) }
}
@available(*, deprecated, renamed: "BNNSFlags.useClientPointer")
public var BNNSFlagsUseClientPtr: BNNSFlags = BNNSFlags(rawValue: 1)

// MARK: - Parâmetros do filtro

extension BNNSFilterParameters {
  public init(options: BNNSFlags, threadCount: Int, allocator: BNNSAlloc?, deallocator: BNNSFree?) {
    self.init()
    self.flags = options.rawValue
    self.n_threads = threadCount
    self.alloc_memory = allocator
    self.free_memory = deallocator
  }
  public var options: BNNSFlags {
    get { BNNSFlags(rawValue: flags) }
    set { flags = newValue.rawValue }
  }
  public var threadCount: Int {
    get { n_threads }
    set { n_threads = newValue }
  }
  public var allocator: BNNSAlloc? {
    get { alloc_memory }
    set { alloc_memory = newValue }
  }
  public var deallocator: BNNSFree? {
    get { free_memory }
    set { free_memory = newValue }
  }
}

/// Repassa um BNNSFilterParameters? como ponteiro opcional para a chamada C.
internal func _bnns_comParametros<R>(_ fp: BNNSFilterParameters?, _ corpo: (UnsafePointer<BNNSFilterParameters>?) throws -> R) rethrows -> R {
  if var p = fp { return try withUnsafePointer(to: &p) { try corpo($0) } }
  return try corpo(nil)
}

// MARK: - Descritores antigos e ativação

extension BNNSImageStackDescriptor {
  public init(width: Int, height: Int, channels: Int, row_stride: Int, image_stride: Int, data_type: BNNSDataType) {
    self.init(width: width, height: height, channels: channels, row_stride: row_stride, image_stride: image_stride,
              data_type: data_type, data_scale: 1, data_bias: 0)
  }
}

extension BNNSVectorDescriptor {
  public init(size: Int, data_type: BNNSDataType) {
    self.init(size: size, data_type: data_type, data_scale: 1, data_bias: 0)
  }
}

extension BNNSLayerData {
  public init(data: UnsafeRawPointer?, data_type: BNNSDataType, data_scale: Float = 1, data_bias: Float = 0) {
    self.init(data: data, data_type: data_type, data_scale: data_scale, data_bias: data_bias, data_table: nil)
  }
  public static var zero: BNNSLayerData { BNNSLayerData() }
  public static func indexed8(data: UnsafePointer<Int8>?, data_table: UnsafePointer<Float>) -> BNNSLayerData {
    BNNSLayerData(data: data, data_type: .indexed8, data_scale: 1, data_bias: 0, data_table: data_table)
  }
}

extension BNNSActivation {
  public init(function: BNNSActivationFunction, alpha: Float = .nan, beta: Float = .nan) {
    self.init(function: function, alpha: alpha, beta: beta, iscale: 1, ioffset: 0, ishift: 0,
              iscale_per_channel: nil, ioffset_per_channel: nil, ishift_per_channel: nil)
  }
  public static var identity: BNNSActivation { BNNSActivation(function: .identity) }
}

extension BNNSActivation {
  public static func integerLinearSaturate(scale: Int32 = 1, offset: Int32 = 0, shift: Int32 = 0) -> BNNSActivation {
    BNNSActivation(function: .integerLinearSaturate, alpha: .nan, beta: .nan, iscale: scale, ioffset: offset,
                   ishift: shift, iscale_per_channel: nil, ioffset_per_channel: nil, ishift_per_channel: nil)
  }
  public static func integerLinearSaturatePerChannel(scale: UnsafePointer<Int32>, offset: UnsafePointer<Int32>,
                                                     shift: UnsafePointer<Int32>) -> BNNSActivation {
    BNNSActivation(function: .integerLinearSaturatePerChannel, alpha: .nan, beta: .nan, iscale: 1, ioffset: 0,
                   ishift: 0, iscale_per_channel: UnsafeMutablePointer(mutating: scale),
                   ioffset_per_channel: UnsafeMutablePointer(mutating: offset),
                   ishift_per_channel: UnsafeMutablePointer(mutating: shift))
  }
}

extension BNNSConvolutionLayerParameters {
  public init(x_stride: Int, y_stride: Int, x_padding: Int, y_padding: Int, k_width: Int, k_height: Int,
              in_channels: Int, out_channels: Int, weights: BNNSLayerData) {
    self.init(x_stride: x_stride, y_stride: y_stride, x_padding: x_padding, y_padding: y_padding, k_width: k_width,
              k_height: k_height, in_channels: in_channels, out_channels: out_channels, weights: weights,
              bias: .zero, activation: .identity)
  }
}

extension BNNSPoolingLayerParameters {
  public init(x_stride: Int, y_stride: Int, x_padding: Int, y_padding: Int, k_width: Int, k_height: Int,
              in_channels: Int, out_channels: Int, pooling_function: BNNSPoolingFunction) {
    self.init(x_stride: x_stride, y_stride: y_stride, x_padding: x_padding, y_padding: y_padding, k_width: k_width,
              k_height: k_height, in_channels: in_channels, out_channels: out_channels,
              pooling_function: pooling_function, bias: .zero, activation: .identity)
  }
}

extension BNNSFullyConnectedLayerParameters {
  public init(in_size: Int, out_size: Int, weights: BNNSLayerData) {
    self.init(in_size: in_size, out_size: out_size, weights: weights, bias: .zero, activation: .identity)
  }
}

// MARK: - BNNSNDArrayDescriptor

extension BNNSNDArrayDescriptor {
  public init(dataType: BNNSDataType, shape: BNNS.Shape) {
    self.init()
    let p = shape._partes
    self.layout = p.layout.bnnsLayout
    self.size = _bnns_tupla8(p.size)
    self.stride = _bnns_tupla8(p.stride)
    self.data_type = dataType
    self.data_scale = 1
    self.data_bias = 0
  }

  public init?(data: UnsafeMutableRawBufferPointer, scalarType: any BNNSScalar.Type, shape: BNNS.Shape) {
    self.init(data: data, scalarType: scalarType, shape: shape, batchSize: 1)
  }

  public init?<T>(data: UnsafeMutableBufferPointer<T>, shape: BNNS.Shape) where T: BNNSScalar {
    self.init(data: data, shape: shape, batchSize: 1)
  }

  public init?(data: UnsafeMutableRawBufferPointer, scalarType: any BNNSScalar.Type, shape: BNNS.Shape, batchSize: Int) {
    self.init(dataType: scalarType.bnnsDataType, shape: shape)
    let precisa = shape.batchStride * batchSize * _bnns_bytes(scalarType.bnnsDataType)
    guard let base = data.baseAddress, data.count >= precisa else { return nil }
    self.data = base
  }

  public init?<T>(data: UnsafeMutableBufferPointer<T>, shape: BNNS.Shape, batchSize: Int) where T: BNNSScalar {
    self.init(dataType: T.bnnsDataType, shape: shape)
    guard let base = data.baseAddress, data.count >= shape.batchStride * batchSize else { return nil }
    self.data = UnsafeMutableRawPointer(base)
  }

  public static func allocateUninitialized(scalarType: any BNNSScalar.Type, shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor {
    var d = BNNSNDArrayDescriptor(dataType: scalarType.bnnsDataType, shape: shape)
    let n = Swift.max(1, shape.batchStride * batchSize * _bnns_bytes(scalarType.bnnsDataType))
    d.data = UnsafeMutableRawPointer.allocate(byteCount: n, alignment: 16)
    return d
  }

  public static func allocate<C>(initializingFrom source: C, shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where C: Collection, C.Element: BNNSScalar {
    let d = allocateUninitialized(scalarType: C.Element.self, shape: shape, batchSize: batchSize)
    let n = shape.batchStride * batchSize
    precondition(source.count == n, "BNNSNDArrayDescriptor.allocate: a coleção não tem o tamanho da forma.")
    let p = d.data!.bindMemory(to: C.Element.self, capacity: n)
    var i = 0
    for x in source { (p + i).initialize(to: x); i += 1 }
    return d
  }

  public static func allocate<Scalar>(randomIn range: ClosedRange<Scalar>, shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where Scalar: BNNSScalar, Scalar: FixedWidthInteger {
    var g = SystemRandomNumberGenerator()
    return allocate(randomIn: range, using: &g, shape: shape, batchSize: batchSize)
  }

  public static func allocate<Scalar>(randomIn range: ClosedRange<Scalar>, shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where Scalar: BNNSScalar, Scalar: BinaryFloatingPoint, Scalar.RawSignificand: FixedWidthInteger {
    var g = SystemRandomNumberGenerator()
    return allocate(randomIn: range, using: &g, shape: shape, batchSize: batchSize)
  }

  public static func allocate<Scalar, Generator>(randomIn range: ClosedRange<Scalar>, using generator: inout Generator,
                                                 shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where Scalar: BNNSScalar, Scalar: FixedWidthInteger, Generator: RandomNumberGenerator {
    let n = shape.batchStride * batchSize
    var v = [Scalar]()
    v.reserveCapacity(n)
    for _ in 0..<n { v.append(Scalar.random(in: range, using: &generator)) }
    return allocate(initializingFrom: v, shape: shape, batchSize: batchSize)
  }

  public static func allocate<Scalar, Generator>(randomIn range: ClosedRange<Scalar>, using generator: inout Generator,
                                                 shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where Scalar: BNNSScalar, Scalar: BinaryFloatingPoint, Generator: RandomNumberGenerator,
          Scalar.RawSignificand: FixedWidthInteger {
    let n = shape.batchStride * batchSize
    var v = [Scalar]()
    v.reserveCapacity(n)
    for _ in 0..<n { v.append(Scalar.random(in: range, using: &generator)) }
    return allocate(initializingFrom: v, shape: shape, batchSize: batchSize)
  }

  public static func allocate<T>(repeating repeatedValue: T, shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor
    where T: BNNSScalar {
    allocate(initializingFrom: [T](repeating: repeatedValue, count: shape.batchStride * batchSize), shape: shape,
             batchSize: batchSize)
  }

  /// Os elementos como vetor; nil sem dados ou quando o tipo pedido não é o do descritor.
  public func makeArray<T>(of scalarType: T.Type, batchSize: Int = 1) -> [T]? {
    guard let d = data else { return nil }
    if let s = T.self as? any BNNSScalar.Type, s.bnnsDataType != data_type { return nil }
    let n = shape.batchStride * batchSize
    let p = d.bindMemory(to: T.self, capacity: n)
    return Array(UnsafeBufferPointer(start: p, count: n))
  }

  public var shape: BNNS.Shape {
    let r = Int(BNNSDataLayoutGetRank(layout))
    let l = BNNS.DataLayout.allCases.first { $0.bnnsLayout == layout }
    let sz = Array(_bnns_lista8(size).prefix(Swift.max(r, 1)))
    let st = Array(_bnns_lista8(stride).prefix(Swift.max(r, 1)))
    return BNNS.Shape(sz, dataLayout: (l != nil && l!.rank == sz.count) ? l : nil, stride: st)
  }

  public func deallocate() {
    data?.deallocate()
  }

  public var dataSize: Int {
    var d = self
    return Int(BNNSNDArrayGetDataSize(&d))
  }
}

// MARK: - BNNSTensor

extension BNNSTensor {
  public init(dataType: BNNSDataType, shape: [Int], stride: [Int]) {
    self.init(shape: shape, stride: stride, dataType: dataType)
  }

  public init(shape: [Int], stride: [Int], dataType: BNNSDataType) {
    precondition(shape.count <= 8 && stride.count == shape.count, "BNNSTensor: shape e stride com o mesmo posto (até 8).")
    self.init()
    self.data_type = dataType
    self.rank = UInt8(shape.count)
    var sh = [Int](repeating: 0, count: 8), st = [Int](repeating: 0, count: 8)
    for i in 0..<shape.count { sh[i] = shape[i]; st[i] = stride[i] }
    self.shape = (sh[0], sh[1], sh[2], sh[3], sh[4], sh[5], sh[6], sh[7])
    self.stride = (st[0], st[1], st[2], st[3], st[4], st[5], st[6], st[7])
    self.data = nil
    self.data_size_in_bytes = 0
    self.name = nil
  }

  public init(data: UnsafeMutableRawBufferPointer, shape: [Int], stride: [Int], dataType: BNNSDataType) {
    self.init(shape: shape, stride: stride, dataType: dataType)
    self.data = data.baseAddress
    self.data_size_in_bytes = data.count
  }

  public init<T>(data: UnsafeMutableBufferPointer<T>, shape: [Int], stride: [Int]) where T: BNNSScalar {
    self.init(data: UnsafeMutableRawBufferPointer(data), shape: shape, stride: stride, dataType: T.bnnsDataType)
  }

  public init<T, B>(initializingFrom source: B, shape: [Int], stride: [Int]) where T: BNNSScalar, B: AccelerateBuffer, B.Element == T {
    self.init(shape: shape, stride: stride, dataType: T.bnnsDataType)
    self.allocate(initializingFrom: source)
  }

  /// Elementos do tensor: o produto da forma (posto 0 é um escalar).
  public var count: Int {
    var n = 1
    let s = _bnns_lista8(shape)
    for i in 0..<Int(rank) { n *= s[i] }
    return n
  }

  public mutating func allocate<T>(as scalarType: T.Type, count: Int) where T: BNNSScalar {
    data_type = T.bnnsDataType
    let n = Swift.max(1, count * MemoryLayout<T>.stride)
    data = UnsafeMutableRawPointer.allocate(byteCount: n, alignment: 16)
    data_size_in_bytes = count * MemoryLayout<T>.stride
  }

  public mutating func allocate<T, B>(initializingFrom source: B) where T: BNNSScalar, B: AccelerateBuffer, B.Element == T {
    let n = source.count
    allocate(as: T.self, count: n)
    let p = data!.bindMemory(to: T.self, capacity: n)
    source.withUnsafeBufferPointer { b in
      if let a = b.baseAddress { p.initialize(from: a, count: n) }
    }
  }

  public func makeArray<T>(of scalarType: T.Type) -> [T] where T: BNNSScalar {
    precondition(T.bnnsDataType == data_type, "BNNSTensor.makeArray: o tipo pedido não é o do tensor.")
    guard let d = data else { return [] }
    let n = Swift.min(count, data_size_in_bytes / Swift.max(1, MemoryLayout<T>.stride))
    return Array(UnsafeBufferPointer(start: d.bindMemory(to: T.self, capacity: n), count: n))
  }

  public func deallocate() {
    data?.deallocate()
  }

  public static func allocateUninitialized(scalarType: any BNNSScalar.Type, shape: [Int], stride: [Int]) -> BNNSTensor {
    var t = BNNSTensor(shape: shape, stride: stride, dataType: scalarType.bnnsDataType)
    let bytes = Swift.max(1, Int(BNNSTensorGetAllocationSize(&t)))
    t.data = UnsafeMutableRawPointer.allocate(byteCount: bytes, alignment: 16)
    t.data_size_in_bytes = Int(BNNSTensorGetAllocationSize(&t))
    return t
  }

  public static func allocate<C>(initializingFrom source: C, shape: [Int], stride: [Int]) -> BNNSTensor
    where C: AccelerateBuffer, C.Element: BNNSScalar {
    BNNSTensor(initializingFrom: source, shape: shape, stride: stride)
  }

  public static func allocate<T>(repeating repeatedValue: T, shape: [Int], stride: [Int]) -> BNNSTensor where T: BNNSScalar {
    var t = BNNSTensor(shape: shape, stride: stride, dataType: T.bnnsDataType)
    let n = Swift.max(t.count, Int(BNNSTensorGetAllocationSize(&t)) / Swift.max(1, MemoryLayout<T>.stride))
    t.allocate(as: T.self, count: n)
    t.data!.bindMemory(to: T.self, capacity: n).initialize(repeating: repeatedValue, count: n)
    return t
  }
}

extension vImage.PixelBuffer where Format: StaticPixelFormat, Format.ComponentType: BNNSScalar {
  /// O tensor do plano: forma [altura, largura, canais] com os passos do buffer (linha em bytes / tamanho do
  /// componente), sem copiar os pixels.
  public func withBNNSTensor<R>(_ body: (BNNSTensor) throws -> R) rethrows -> R {
    let vb = vImageBuffer
    let canais = Format.channelCount
    let comp = MemoryLayout<Format.ComponentType>.stride
    let shape = [Int(vb.height), Int(vb.width), canais]
    let stride = [vb.rowBytes / comp, canais, 1]
    let bytes = vb.rowBytes * Int(vb.height)
    let t = BNNSTensor(data: UnsafeMutableRawBufferPointer(start: vb.data, count: bytes), shape: shape,
                       stride: stride, dataType: Format.ComponentType.bnnsDataType)
    return try body(t)
  }
}
