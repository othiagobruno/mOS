// mOS — onda 11: a API Swift moderna do vImage (vImage.PixelBuffer e os formatos de pixel, as operações de
// geometria, convolução, morfologia, histograma, alfa, canais, gama e tabelas, o vImageConverter, os tipos de buffer,
// o vImage_PerpsectiveTransform, a tabela multidimensional), o BLAS.ThreadingModel e o AccelerateMatrixBuffer, com
// as declarações do Accelerate.swiftinterface do SDK. Os corpos chamam o núcleo (AccelerateOnda11vImageNucleo.swift)
// e as ajudas (AccelerateOnda11vImageAjudas.swift); os auxiliares internos que recebem uma função vImage a chamam.
// Ficam de fora: o que depende do CoreVideo (vImageCVImageFormat, CVPixelBuffer) e do CGColorConversionInfo.
import CoreGraphics
import simd
// bloco 1 (linha 26)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx2 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx2>) {
      _converter(destination)
    }
}
// bloco 6 (linha 108)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarFx3 {
  public init(interleavedBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
    self.init(_alocando: interleavedBuffer.width, interleavedBuffer.height)
      interleavedBuffer._aplicar(self) { _ in }
  }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _converter(destination)
    }
    public func interleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 7 (linha 137)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 8 (linha 149)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x2 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx2>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 9 (linha 161)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x3 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 10 (linha 173)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 11 (linha 185)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 12 (linha 206)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx2 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x2>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 13 (linha 227)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx3 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 14 (linha 248)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
    public func applyPolynomial(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _porComponente(destination) { v, _ in _vImgMotor.polinomio(v, segmentos: coefficientSegments, limites: boundaries) }
    }
}
// bloco 15 (linha 269)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias PiecewisePolynomialFunc = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutablePointer<Swift.UnsafePointer<Swift.Float>?>, Swift.UnsafePointer<Swift.Float>, Swift.UInt32, Swift.UInt32, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _applyPolynomial<T>(coefficientSegments: [[Swift.Float]], boundaries: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<T>, polynomialFunc: Accelerate.vImage.PixelBuffer<Format>.PiecewisePolynomialFunc, widthMultiplier: Swift.Int) where T : Accelerate.SinglePlanePixelFormat {
    _polinomioC(coefficientSegments, boundaries, destination, polynomialFunc, widthMultiplier)
  }
}
// bloco 22 (linha 814)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func multiply<Matrix, DestFormat>(by matrix: Matrix, divisor: Swift.Int, preBias: [Swift.Int], postBias: [Swift.Int], destination: Accelerate.vImage.PixelBuffer<DestFormat>) where Matrix : Accelerate.AccelerateBuffer, DestFormat : Accelerate.MultiplePlanePixelFormat, Matrix.Element == Swift.Int, DestFormat.ComponentType == Swift.UInt8 {
      _multiplicar(matrix.withUnsafeBufferPointer { $0.map(Float.init) }, ce: Format.planeCount, cs: DestFormat.planeCount, divisor: Float(divisor), pre: preBias.map(Float.init), pos: postBias.map(Float.init), destino: destination)
    }
}
// bloco 23 (linha 874)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
    public func multiply<Matrix, DestFormat>(by matrix: Matrix, preBias: [Swift.Float], postBias: [Swift.Float], destination: Accelerate.vImage.PixelBuffer<DestFormat>) where Matrix : Accelerate.AccelerateBuffer, DestFormat : Accelerate.MultiplePlanePixelFormat, Matrix.Element == Swift.Float, DestFormat.ComponentType == Swift.Float {
      _multiplicar(matrix.withUnsafeBufferPointer { Array($0) }, ce: Format.planeCount, cs: DestFormat.planeCount, divisor: 1, pre: preBias, pos: postBias, destino: destination)
    }
}
// bloco 24 (linha 925)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func multiply(by factor: Swift.Int, divisor: Swift.Int, preBias: Swift.Int, postBias: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _multiplicar([Float(factor)], ce: 1, cs: 1, divisor: Float(divisor), pre: [Float(preBias)], pos: [Float(postBias)], destino: destination)
    }
}
// bloco 25 (linha 965)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func multiply(by matrix: (Swift.Int, Swift.Int, Swift.Int, Swift.Int), divisor: Swift.Int, preBias: (Swift.Int, Swift.Int, Swift.Int, Swift.Int), postBias: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _multiplicar(_vImgTupla(matrix, Int.self).map(Float.init), ce: 4, cs: 1, divisor: Float(divisor), pre: _vImgTupla(preBias, Int.self).map(Float.init), pos: [Float(postBias)], destino: destination)
    }
}
// bloco 26 (linha 997)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func multiply<Matrix>(by matrix: Matrix, divisor: Swift.Int, preBias: (Swift.Int, Swift.Int, Swift.Int, Swift.Int), postBias: (Swift.Int, Swift.Int, Swift.Int, Swift.Int), destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) where Matrix : Accelerate.AccelerateBuffer, Matrix.Element == Swift.Int {
      _multiplicar(matrix.withUnsafeBufferPointer { $0.map(Float.init) }, ce: 4, cs: 4, divisor: Float(divisor), pre: _vImgTupla(preBias, Int.self).map(Float.init), pos: _vImgTupla(postBias, Int.self).map(Float.init), destino: destination)
    }
}
// bloco 27 (linha 1036)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func multiply(by factor: Swift.Float, preBias: Swift.Float, postBias: Swift.Float, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _multiplicar([factor], ce: 1, cs: 1, divisor: 1, pre: [preBias], pos: [postBias], destino: destination)
    }
}
// bloco 28 (linha 1066)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func multiply(by matrix: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), preBias: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), postBias: Swift.Float, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _multiplicar(_vImgTupla(matrix, Float.self), ce: 4, cs: 1, divisor: 1, pre: _vImgTupla(preBias, Float.self), pos: [postBias], destino: destination)
    }
    public func multiply<Matrix>(by matrix: Matrix, preBias: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), postBias: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) where Matrix : Accelerate.AccelerateBuffer, Matrix.Element == Swift.Float {
      _multiplicar(matrix.withUnsafeBufferPointer { Array($0) }, ce: 4, cs: 4, divisor: 1, pre: _vImgTupla(preBias, Float.self), pos: _vImgTupla(postBias, Float.self), destino: destination)
    }
    public func multiply(by matrix: simd.simd_float4x4, preBias: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), postBias: (Swift.Float, Swift.Float, Swift.Float, Swift.Float), destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _multiplicar([matrix.columns.0, matrix.columns.1, matrix.columns.2, matrix.columns.3].flatMap { [$0.x, $0.y, $0.z, $0.w] }, ce: 4, cs: 4, divisor: 1, pre: _vImgTupla(preBias, Float.self), pos: _vImgTupla(postBias, Float.self), destino: destination)
    }
}
// bloco 29 (linha 1137)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func extractChannel(at channelIndex: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: [channelIndex])
    }
}
// bloco 30 (linha 1146)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func extractChannel(at channelIndex: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: [channelIndex])
    }
}
// bloco 31 (linha 1155)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func extractChannel(at channelIndex: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: [channelIndex])
    }
}
// bloco 32 (linha 1164)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias ExtractFunc = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.Int, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _extractChannel<T>(channelIndex: Swift.Int, destination: Accelerate.vImage.PixelBuffer<T>, extractFunc: Accelerate.vImage.PixelBuffer<Format>.ExtractFunc) where T : Accelerate.StaticPixelFormat {
    var s = _vbs[0], d = destination._vbs[0]
      _ = extractFunc(&s, &d, channelIndex, vImage_Flags(kvImageNoFlags))
  }
}
// bloco 59 (linha 1503)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func flatten(channelOrdering: Accelerate.vImage.ChannelOrdering, backgroundColor: Accelerate.Pixel_8888, isPremultiplied: Swift.Bool, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _achatar(alfa: channelOrdering == .ARGB ? 0 : 3, fundo: _vImgPixel(backgroundColor), preMultiplicado: isPremultiplied, destino: destination)
    }
}
// bloco 60 (linha 1541)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func flatten(channelOrdering: Accelerate.vImage.ChannelOrdering, backgroundColor: Accelerate.Pixel_FFFF, isPremultiplied: Swift.Bool, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _achatar(alfa: channelOrdering == .ARGB ? 0 : 3, fundo: _vImgPixel(backgroundColor), preMultiplicado: isPremultiplied, destino: destination)
    }
}
// bloco 61 (linha 1579)
extension Accelerate.vImage {
  public enum ChannelOrdering {
    case ARGB
    case RGBA
    public static func == (a: Accelerate.vImage.ChannelOrdering, b: Accelerate.vImage.ChannelOrdering) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
    public func hash(into hasher: inout Swift.Hasher) {
      hasher.combine(_vImgOrdinal(self))
    }
        public var hashValue: Swift.Int {
          _vImgOrdinal(self).hashValue
        }
  }
}
// bloco 94 (linha 3073)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x2>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Ux2>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx2>) {
      _converter(destination)
    }
}
// bloco 95 (linha 3148)
extension Accelerate.vImage {
  public enum FloodFillConnectivity : Swift.Int32 {
    case edges
    case edgesAndCorners
    public init?(rawValue: Swift.Int32) {
      switch rawValue {
          case 4: self = .edges
          case 8: self = .edgesAndCorners
          default: return nil
          }
    }
    public typealias RawValue = Swift.Int32
        public var rawValue: Swift.Int32 {
          switch self {
                  case .edges: return 4
                  case .edgesAndCorners: return 8
                  }
        }
  }
}
// bloco 96 (linha 3161)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func floodFill(from seed: CoreFoundation.CGPoint, newColor: Accelerate.Pixel_8, connectivity: Accelerate.vImage.FloodFillConnectivity) {
      _inundar(seed, cor: _vImgPixel(newColor), oito: connectivity == .edgesAndCorners)
    }
}
// bloco 97 (linha 3181)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func floodFill(from seed: CoreFoundation.CGPoint, newColor: Accelerate.Pixel_16U, connectivity: Accelerate.vImage.FloodFillConnectivity) {
      _inundar(seed, cor: _vImgPixel(newColor), oito: connectivity == .edgesAndCorners)
    }
}
// bloco 98 (linha 3201)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func floodFill(from seed: CoreFoundation.CGPoint, newColor: Accelerate.Pixel_8888, connectivity: Accelerate.vImage.FloodFillConnectivity) {
      _inundar(seed, cor: _vImgPixel(newColor), oito: connectivity == .edgesAndCorners)
    }
}
// bloco 99 (linha 3222)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func floodFill(from seed: CoreFoundation.CGPoint, newColor: Accelerate.Pixel_ARGB_16U, connectivity: Accelerate.vImage.FloodFillConnectivity) {
      _inundar(seed, cor: _vImgPixel(newColor), oito: connectivity == .edgesAndCorners)
    }
}
// bloco 116 (linha 3540)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.DynamicPixelFormat {
    public func makeArray<U>(of scalarType: U.Type, channelCount: Swift.Int) -> [U] {
      _matrizDinamica(of: scalarType, channelCount: channelCount)
    }
}
// bloco 119 (linha 3592)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8x4 {
  public init(interleavedBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
    self.init(_alocando: interleavedBuffer.width, interleavedBuffer.height)
      interleavedBuffer._aplicar(self) { _ in }
  }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _converter(destination)
    }
    public func interleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 120 (linha 3624)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func applyGamma(_ gamma: Accelerate.vImage.Gamma, intermediateBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>? = nil, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
    }
}
// bloco 121 (linha 3635)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x3 {
    public func applyGamma(_ gamma: Accelerate.vImage.Gamma, intermediateBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>? = nil, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
    }
}
// bloco 122 (linha 3646)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x2 {
    public func applyGamma(_ gamma: Accelerate.vImage.Gamma, intermediateBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx2>? = nil, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x2>) {
      _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
    }
}
// bloco 123 (linha 3657)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func applyGamma(_ gamma: Accelerate.vImage.Gamma, intermediateBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>? = nil, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
    }
}
// bloco 124 (linha 3668)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat, Format.ComponentType == Swift.UInt8 {
  @usableFromInline
  internal func _applyGamma<DEST, IB>(_ gamma: Accelerate.vImage.Gamma, intermediateBuffer: Accelerate.vImage.PixelBuffer<IB>? = nil, destination: Accelerate.vImage.PixelBuffer<DEST>, widthMultiplier: Swift.Int, pixelFormat: DEST.Type) where DEST : Accelerate.StaticPixelFormat, IB : Accelerate.StaticPixelFormat {
    _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
  }
}
// bloco 125 (linha 3673)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat, Format.ComponentType == Swift.Float {
    public func applyGamma(_ gamma: Accelerate.vImage.Gamma, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
    }
  @usableFromInline
  internal func _applyGamma<DEST>(_ gamma: Accelerate.vImage.Gamma, destination: Accelerate.vImage.PixelBuffer<DEST>, widthMultiplier: Swift.Int, pixelFormat: DEST.Type) where DEST : Accelerate.StaticPixelFormat {
    _porComponente(destination, norm: true) { v, _ in _vImgMotor.gama(gamma, v) }
  }
}
// bloco 126 (linha 3685)
extension Accelerate.vImage {
  public enum Gamma {
    case fullPrecision(_: Swift.Float)
    case halfPrecision(_: Swift.Float)
    case fiveOverNineHalfPrecision
    case nineOverFiveHalfPrecision
    case fiveOverElevenHalfPrecision
    case elevenOverFiveHalfPrecision
    case sRGBForwardHalfPrecision
    case sRGBReverseHalfPrecision
    case elevenOverNineHalfPrecision
    case nineOverElevenHalfPrecision
    case bt709ForwardHalfPrecision
    case bt709ReverseHalfPrecision
  }
}
// bloco 127 (linha 3702)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat, Format.ComponentType == Swift.Float {
    public func applyGamma(linearParameters: (scale: Swift.Float, bias: Swift.Float), exponentialParameters: (scale: Swift.Float, preBias: Swift.Float, gamma: Swift.Float, postBias: Swift.Float), boundary: Swift.Float, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination, norm: true) { v, _ in _vImgGamaPorPartes(v, linearParameters, exponentialParameters, boundary) }
    }
}
// bloco 128 (linha 3739)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat, Format.ComponentType == Swift.UInt8 {
    public func applyGamma(linearParameters: (scale: Swift.Float, bias: Swift.Float), exponentialParameters: (scale: Swift.Float, preBias: Swift.Float, gamma: Swift.Float, postBias: Swift.Float), boundary: Accelerate.Pixel_8, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _porComponente(destination, norm: true) { v, _ in _vImgGamaPorPartes(v, linearParameters, exponentialParameters, Float(boundary) / 255) }
    }
}
// bloco 131 (linha 3803)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16F>) {
      _converter(destination)
    }
}
// bloco 132 (linha 3820)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
  public init(interleavedBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
    self.init(_alocando: interleavedBuffer.width, interleavedBuffer.height)
      interleavedBuffer._aplicar(self) { _ in }
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>] {
      _separar()
    }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>, channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _converter(destination, mapa: channelOrdering == .ARGB ? [1, 2, 3] : [0, 1, 2])
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Ux4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx4>) {
      _converter(destination)
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
      _espalhar(planarDestinationBuffers)
    }
    public func deinterleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarFx4>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 133 (linha 4040)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x2 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx2>) {
      _converter(destination)
    }
}
// bloco 134 (linha 4102)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func overwriteChannels(withScalar scalar: Accelerate.Pixel_8) {
      _preencherEscalar(Float(scalar))
    }
}
// bloco 135 (linha 4113)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func overwriteChannels(_ channels: [Swift.UInt8], withScalar scalar: Accelerate.Pixel_8, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescrever(channels, valores: [Float](repeating: _vImgPixel(scalar)[0], count: 4), destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withPixel pixel: Accelerate.Pixel_8888, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescrever(channels, valores: _vImgPixel(pixel), destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withInterleavedBuffer buffer: Accelerate.vImage.PixelBuffer<Format>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescreverComBuffer(channels, outro: buffer, destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withPlanarBuffer buffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescreverComPlano(channels, plano: buffer, destino: destination)
    }
}
// bloco 136 (linha 4222)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func overwriteChannels(withScalar scalar: Accelerate.Pixel_16F) {
      _preencherEscalar(_vImgH2F(scalar))
    }
}
// bloco 137 (linha 4233)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func overwriteChannels(_ channels: [Swift.UInt8], withPixel pixel: Accelerate.Pixel_ARGB_16U, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescrever(channels, valores: _vImgPixel(pixel), destino: destination)
    }
}
// bloco 138 (linha 4262)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func overwriteChannels(withScalar scalar: Accelerate.Pixel_F) {
      _preencherEscalar(Float(scalar))
    }
}
// bloco 139 (linha 4273)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func overwriteChannels(_ channels: [Swift.UInt8], withScalar scalar: Accelerate.Pixel_F, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescrever(channels, valores: [Float](repeating: _vImgPixel(scalar)[0], count: 4), destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withPixel pixel: Accelerate.Pixel_FFFF, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescrever(channels, valores: _vImgPixel(pixel), destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withInterleavedBuffer buffer: Accelerate.vImage.PixelBuffer<Format>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescreverComBuffer(channels, outro: buffer, destino: destination)
    }
    public func overwriteChannels(_ channels: [Swift.UInt8], withPlanarBuffer buffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _sobrescreverComPlano(channels, plano: buffer, destino: destination)
    }
}
// bloco 157 (linha 4823)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Ux4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _converter(destination)
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16F>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16F>]) {
      _espalhar(planarDestinationBuffers)
    }
}
// bloco 167 (linha 5436)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16F>) {
      _converter(destination)
    }
}
// bloco 168 (linha 5467)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func permuteChannels(to permuteMap: (Swift.UInt8, Swift.UInt8, Swift.UInt8, Swift.UInt8), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: _vImgTupla(permuteMap, UInt8.self).map(Int.init), cru: true)
    }
}
// bloco 169 (linha 5481)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x3 {
    public func permuteChannels(to permuteMap: (Swift.UInt8, Swift.UInt8, Swift.UInt8), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: _vImgTupla(permuteMap, UInt8.self).map(Int.init), cru: true)
    }
}
// bloco 170 (linha 5494)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func permuteChannels(to permuteMap: (Swift.UInt8, Swift.UInt8, Swift.UInt8, Swift.UInt8), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: _vImgTupla(permuteMap, UInt8.self).map(Int.init), cru: true)
    }
}
// bloco 171 (linha 5508)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func permuteChannels(to permuteMap: (Swift.UInt8, Swift.UInt8, Swift.UInt8, Swift.UInt8), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: _vImgTupla(permuteMap, UInt8.self).map(Int.init), cru: true)
    }
}
// bloco 172 (linha 5522)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func permuteChannels(to permuteMap: (Swift.UInt8, Swift.UInt8, Swift.UInt8, Swift.UInt8), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesmoTamanho(destination)
        _converter(destination, mapa: _vImgTupla(permuteMap, UInt8.self).map(Int.init), cru: true)
    }
}
// bloco 173 (linha 5536)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias PermuteFunc = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Swift.UInt8>, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _permute<T>(permuteArray: [Swift.UInt8], destination: Accelerate.vImage.PixelBuffer<T>, permuteFunc: Accelerate.vImage.PixelBuffer<Format>.PermuteFunc) where T : Accelerate.StaticPixelFormat {
    var s = _vbs[0], d = destination._vbs[0]
      _ = permuteFunc(&s, &d, permuteArray, vImage_Flags(kvImageNoFlags))
  }
}
// bloco 175 (linha 5776)
extension Accelerate.vImage {
  public struct ConvolutionKernel {
    public static let gaussian1Dx3: [Swift.Float] = [0.25, 0.5, 0.25]
    public static let gaussian1Dx5: [Swift.Float] = [1, 4, 6, 4, 1].map { $0 / 16 }
    public static let gaussian1Dx7: [Swift.Float] = [1, 6, 15, 20, 15, 6, 1].map { $0 / 64 }
  }
}
// bloco 176 (linha 5784)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_16U>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 177 (linha 5816)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_16U>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 178 (linha 5845)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_16F>, useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 179 (linha 5876)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 180 (linha 5908)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 181 (linha 5937)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func boxConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: false, borda: edgeMode, destino: destination)
    }
    public func tentConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: true, borda: edgeMode, destino: destination)
    }
}
// bloco 182 (linha 5998)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
  public func boxConvolved(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>) -> Accelerate.vImage.PixelBuffer<Format> {
    let d = vImage.PixelBuffer<Format>(_alocando: width, height)
      _caixa(kernelSize, tenda: false, borda: edgeMode, destino: d)
      return d
  }
    public func boxConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: false, borda: edgeMode, destino: destination)
    }
  public func tentConvolved(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>) -> Accelerate.vImage.PixelBuffer<Format> {
    let d = vImage.PixelBuffer<Format>(_alocando: width, height)
      _caixa(kernelSize, tenda: true, borda: edgeMode, destino: d)
      return d
  }
    public func tentConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: true, borda: edgeMode, destino: destination)
    }
}
// bloco 183 (linha 6061)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func boxConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: false, borda: edgeMode, destino: destination)
    }
    public func tentConvolve(kernelSize: Accelerate.vImage.Size, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _caixa(kernelSize, tenda: true, borda: edgeMode, destino: destination)
    }
}
// bloco 184 (linha 6127)
extension Accelerate.vImage {
  public struct ConvolutionKernel2D<ComponentType> {
    public let width: Accelerate.vImagePixelCount
    public let height: Accelerate.vImagePixelCount
    public let values: [ComponentType]
    public init(values: [ComponentType], width: Swift.Int, height: Swift.Int) {
      precondition(values.count == width * height, "vImage.ConvolutionKernel2D: valores não batem com largura × altura.")
        self.width = vImagePixelCount(width); self.height = vImagePixelCount(height); self.values = values
    }
    public init(values: [ComponentType], size: Accelerate.vImage.Size) {
      self.init(values: values, width: size.width, height: size.height)
    }
  }
}
// bloco 185 (linha 6137)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
    public func separableConvolve(horizontalKernel: [Swift.Float], verticalKernel: [Swift.Float], bias: Swift.Float = 0, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _separavel(horizontalKernel, verticalKernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 186 (linha 6206)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, divisor: Swift.Int32?, bias: Swift.Int32? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverI(kernel, divisor: divisor, vies: [bias ?? 0], borda: edgeMode, destino: destination)
    }
}
// bloco 187 (linha 6228)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, divisor: Swift.Int32?, bias: Swift.Int32? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverI(kernel, divisor: divisor, vies: [bias ?? 0], borda: edgeMode, destino: destination)
    }
}
// bloco 188 (linha 6250)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, divisor: Swift.Int32?, bias: Swift.Int32? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverI(kernel, divisor: divisor, vies: [bias ?? 0], borda: edgeMode, destino: destination)
    }
}
// bloco 189 (linha 6279)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_FFFF>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 190 (linha 6300)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 191 (linha 6321)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_ARGB_16F>, useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 192 (linha 6371)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_16F>, useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 193 (linha 6421)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
    public func convolve(with kernel: Accelerate.vImage.ConvolutionKernel2D<Swift.Float>, bias: Swift.Float? = nil, edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _convolverF(kernel, vies: bias, borda: edgeMode, destino: destination)
    }
}
// bloco 194 (linha 6449)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias ConvolveFunc<K, BIAS_DIVISOR, BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Swift.UnsafePointer<K>?, Swift.UInt32, Swift.UInt32, BIAS_DIVISOR, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal typealias ConvolveWithBiasFunc<K, BIAS_DIVISOR, BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Swift.UnsafePointer<K>?, Swift.UInt32, Swift.UInt32, BIAS_DIVISOR, BIAS_DIVISOR, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _convolve<T, K, BIAS_DIVISOR, BG>(kernel: Accelerate.vImage.ConvolutionKernel2D<K>, divisor: BIAS_DIVISOR, bias: BIAS_DIVISOR? = nil, backgroundColor: BG, flags: Accelerate.vImage_Flags, destination: Accelerate.vImage.PixelBuffer<T>, convolveFunc: Accelerate.vImage.PixelBuffer<Format>.ConvolveFunc<K, BIAS_DIVISOR, BG>, convolveWithBiasFunc: Accelerate.vImage.PixelBuffer<Format>.ConvolveWithBiasFunc<K, BIAS_DIVISOR, BG>) where T : Accelerate.StaticPixelFormat {
    _convolucaoC(kernel, divisor, bias, backgroundColor, flags, destination, convolveFunc, convolveWithBiasFunc)
  }
}
// bloco 195 (linha 6458)
extension Accelerate.vImage.PixelBuffer where Format.ComponentType == Swift.Float {
  @usableFromInline
  internal func vImageConvolve_ARGBFFFF_wrapper(_ src: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ dest: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ tempBuffer: Swift.UnsafeMutableRawPointer!, _ srcOffsetToROI_X: Accelerate.vImagePixelCount, _ srcOffsetToROI_Y: Accelerate.vImagePixelCount, _ kernel: Swift.UnsafePointer<Swift.Float>!, _ kernel_height: Swift.UInt32, _ kernel_width: Swift.UInt32, unusedDivisor: Swift.Float, _ backgroundColor: Swift.UnsafePointer<Swift.Float>!, _ flags: Accelerate.vImage_Flags) -> Accelerate.vImage_Error {
    _vImgConvolverPonteiro(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel, kernel_height, kernel_width, 0, backgroundColor.map { Array(UnsafeBufferPointer(start: $0, count: 4)) } ?? [0, 0, 0, 0], flags, canais: 4)
  }
  @usableFromInline
  internal func vImageConvolveWithBias_ARGBFFFF_wrapper(_ src: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ dest: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ tempBuffer: Swift.UnsafeMutableRawPointer!, _ srcOffsetToROI_X: Accelerate.vImagePixelCount, _ srcOffsetToROI_Y: Accelerate.vImagePixelCount, _ kernel: Swift.UnsafePointer<Swift.Float>!, _ kernel_height: Swift.UInt32, _ kernel_width: Swift.UInt32, unusedDivisor: Swift.Float, _ bias: Swift.Float, _ backgroundColor: Swift.UnsafePointer<Swift.Float>!, _ flags: Accelerate.vImage_Flags) -> Accelerate.vImage_Error {
    _vImgConvolverPonteiro(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel, kernel_height, kernel_width, bias, backgroundColor.map { Array(UnsafeBufferPointer(start: $0, count: 4)) } ?? [0, 0, 0, 0], flags, canais: 4)
  }
  @usableFromInline
  internal func vImageConvolve_PlanarF_wrapper(_ src: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ dest: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ tempBuffer: Swift.UnsafeMutableRawPointer!, _ srcOffsetToROI_X: Accelerate.vImagePixelCount, _ srcOffsetToROI_Y: Accelerate.vImagePixelCount, _ kernel: Swift.UnsafePointer<Swift.Float>!, _ kernel_height: Swift.UInt32, _ kernel_width: Swift.UInt32, unusedDivisor: Swift.Float, _ backgroundColor: Swift.Float!, _ flags: Accelerate.vImage_Flags) -> Accelerate.vImage_Error {
    _vImgConvolverPonteiro(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel, kernel_height, kernel_width, 0, [backgroundColor ?? 0], flags, canais: 1)
  }
  @usableFromInline
  internal func vImageConvolveWithBias_PlanarF_wrapper(_ src: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ dest: Swift.UnsafePointer<Accelerate.vImage_Buffer>, _ tempBuffer: Swift.UnsafeMutableRawPointer!, _ srcOffsetToROI_X: Accelerate.vImagePixelCount, _ srcOffsetToROI_Y: Accelerate.vImagePixelCount, _ kernel: Swift.UnsafePointer<Swift.Float>!, _ kernel_height: Swift.UInt32, _ kernel_width: Swift.UInt32, unusedDivisor: Swift.Float, _ bias: Swift.Float, _ backgroundColor: Swift.Float!, _ flags: Accelerate.vImage_Flags) -> Accelerate.vImage_Error {
    _vImgConvolverPonteiro(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel, kernel_height, kernel_width, bias, [backgroundColor ?? 0], flags, canais: 1)
  }
}
// bloco 196 (linha 6469)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
  public func convolve(with kernels: (Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>, Accelerate.vImage.ConvolutionKernel2D<Swift.Int16>), divisors: (Swift.Int32, Swift.Int32, Swift.Int32, Swift.Int32)?, biases: (Swift.Int32, Swift.Int32, Swift.Int32, Swift.Int32) = (0, 0, 0, 0), edgeMode: Accelerate.vImage.EdgeMode<Accelerate.Pixel_8888>, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _convolverI4([kernels.0, kernels.1, kernels.2, kernels.3], divisores: divisors.map { [$0.0, $0.1, $0.2, $0.3] }, vieses: [biases.0, biases.1, biases.2, biases.3], borda: edgeMode, destino: destination)
  }
}
// bloco 197 (linha 6473)
extension Accelerate.vImage {
  public enum EdgeMode<PixelType> {
    case copyInPlace
    case truncateKernel
    case fill(backgroundColor: PixelType)
    case extend
    @usableFromInline
        internal var vImageFlags: Accelerate.vImage_Flags {
          switch self {
              case .copyInPlace: return vImage_Flags(kvImageCopyInPlace)
              case .truncateKernel: return vImage_Flags(kvImageTruncateKernel)
              case .fill: return vImage_Flags(kvImageBackgroundColorFill)
              case .extend: return vImage_Flags(kvImageEdgeExtend)
              }
        }
    @usableFromInline
        internal var backgroundColor: PixelType? {
          if case .fill(let c) = self { return c }
              return nil
        }
  }
}
// bloco 198 (linha 6490)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _converter(destination)
    }
}
// bloco 206 (linha 8273)
extension Accelerate.vImage_PerpsectiveTransform : Swift.Equatable {
  public static func == (lhs: Accelerate.vImage_PerpsectiveTransform, rhs: Accelerate.vImage_PerpsectiveTransform) -> Swift.Bool {
    lhs.a == rhs.a && lhs.b == rhs.b && lhs.c == rhs.c && lhs.d == rhs.d && lhs.tx == rhs.tx && lhs.ty == rhs.ty && lhs.vx == rhs.vx && lhs.vy == rhs.vy && lhs.v == rhs.v
  }
  public enum Interpolation {
    case nearest
    case linear
    @usableFromInline
        internal var vImageWarpInterpolation: Accelerate.vImage_WarpInterpolation {
          self == .nearest ? vImage_WarpInterpolation(kvImageInterpolationNearest) : vImage_WarpInterpolation(kvImageInterpolationLinear)
        }
    public static func == (a: Accelerate.vImage_PerpsectiveTransform.Interpolation, b: Accelerate.vImage_PerpsectiveTransform.Interpolation) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
    public func hash(into hasher: inout Swift.Hasher) {
      hasher.combine(_vImgOrdinal(self))
    }
        public var hashValue: Swift.Int {
          _vImgOrdinal(self).hashValue
        }
  }
  public typealias QuadrilateralPoints = (CoreFoundation.CGPoint, CoreFoundation.CGPoint, CoreFoundation.CGPoint, CoreFoundation.CGPoint)
  public init?(source: Accelerate.vImage_PerpsectiveTransform.QuadrilateralPoints, destination: Accelerate.vImage_PerpsectiveTransform.QuadrilateralPoints) {
    guard let t = _vImgHomografia(source, destination) else { return nil }
      self = t
  }
}
// bloco 207 (linha 8292)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_8, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 208 (linha 8315)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_16F, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 209 (linha 8338)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_16U, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 210 (linha 8361)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_8888, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 211 (linha 8385)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_ARGB_16F, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 212 (linha 8409)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func transform(_ transform: Accelerate.vImage_PerpsectiveTransform, interpolation: Accelerate.vImage_PerpsectiveTransform.Interpolation, backgroundColor: Accelerate.Pixel_ARGB_16U, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _perspectiva(transform, linear: interpolation == .linear, fundo: backgroundColor, destino: destination)
    }
}
// bloco 213 (linha 8433)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
  public init(lumaSource: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>, chromaSource: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x2>, conversionInfo: Accelerate.vImage_YpCbCrToARGB) {
    self.init(_alocando: lumaSource.width, lumaSource.height)
      _deYpCbCr(luma: lumaSource, croma: chromaSource, info: conversionInfo)
  }
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>] {
      _separar()
    }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>, channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _converter(destination, mapa: channelOrdering == .ARGB ? [1, 2, 3] : [0, 1, 2])
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Ux4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx4>) {
      _converter(destination)
    }
    public func convert(lumaSource: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>, chromaSource: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x2>, conversionInfo: Accelerate.vImage_YpCbCrToARGB) {
      _deYpCbCr(luma: lumaSource, croma: chromaSource, info: conversionInfo)
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
      _espalhar(planarDestinationBuffers)
    }
    public func deinterleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8x4>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 214 (linha 8703)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x3 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _converter(destination)
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>]) {
      _espalhar(planarDestinationBuffers)
    }
    public func deinterleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8x3>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 215 (linha 8819)
extension Accelerate.vImage {
  public enum Rotation {
    case clockwise0Degrees
    case clockwise90Degrees
    case clockwise180Degrees
    case clockwise270Degrees
    case counterClockwise0Degrees
    case counterClockwise90Degrees
    case counterClockwise180Degrees
    case counterClockwise270Degrees
    case angleInRadians(_: Swift.Float)
    case angleInDegrees(_: Swift.Float)
  }
}
// bloco 216 (linha 8834)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_8? = Pixel_8(0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 217 (linha 8846)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_8888? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 218 (linha 8868)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_ARGB_16U? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 219 (linha 8890)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_FFFF? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 220 (linha 8912)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_F? = Pixel_F(0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 221 (linha 8924)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_16F? = Pixel_16F(0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 222 (linha 8937)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_16F16F? = (0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 223 (linha 8958)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func rotate(_ rotation: Accelerate.vImage.Rotation, backgroundColor: Accelerate.Pixel_ARGB_16F? = (0, 0, 0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _rodar(rotation, fundo: backgroundColor, destino: destination)
    }
}
// bloco 224 (linha 8981)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias RotateFunc<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Swift.Float, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal typealias Rotate90Func<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UInt8, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _rotate<T, BG>(_ rotation: Accelerate.vImage.Rotation, destination: Accelerate.vImage.PixelBuffer<T>, backgroundColor: BG?, nullBackgroundColor: BG, rotateFunc: Accelerate.vImage.PixelBuffer<Format>.RotateFunc<BG>, rotate90Func: Accelerate.vImage.PixelBuffer<Format>.Rotate90Func<BG>, useFloat16Accumulator: Swift.Bool = false) where T : Accelerate.StaticPixelFormat {
    _rotacaoC(rotation, destination, backgroundColor ?? nullBackgroundColor, rotateFunc, rotate90Func)
  }
}
// bloco 225 (linha 8990)
extension Accelerate.vImage {
  public enum ShearDirection {
    case vertical
    case horizontal
    public static func == (a: Accelerate.vImage.ShearDirection, b: Accelerate.vImage.ShearDirection) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
    public func hash(into hasher: inout Swift.Hasher) {
      hasher.combine(_vImgOrdinal(self))
    }
        public var hashValue: Swift.Int {
          _vImgOrdinal(self).hashValue
        }
  }
}
// bloco 226 (linha 9002)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x2 {
    public func shear(direction: Accelerate.vImage.ShearDirection, translate: Swift.Float, slope: Swift.Float, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_88? = (0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 227 (linha 9025)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func shear(direction: Accelerate.vImage.ShearDirection, translate: Swift.Float, slope: Swift.Float, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_16U? = Pixel_16U(0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 228 (linha 9040)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias ShearFunc<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Swift.Float, Swift.Float, Accelerate.ResamplingFilter, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _shear<T, BG>(direction: Accelerate.vImage.ShearDirection, translate: Swift.Float, slope: Swift.Float, resamplingFilter: Accelerate.ResamplingFilter, destination: Accelerate.vImage.PixelBuffer<T>, backgroundColor: BG?, nullBackgroundColor: BG, verticalShearFunc: Accelerate.vImage.PixelBuffer<Format>.ShearFunc<BG>, horizontalShearFunc: Accelerate.vImage.PixelBuffer<Format>.ShearFunc<BG>, useFloat16Accumulator: Swift.Bool = false) where T : Accelerate.StaticPixelFormat {
    _cisalhamentoC(direction, translate, slope, resamplingFilter, destination, backgroundColor ?? nullBackgroundColor, verticalShearFunc, horizontalShearFunc)
  }
}
// bloco 229 (linha 9047)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux2 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_16U16U? = (0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 230 (linha 9070)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_8? = Pixel_8(0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 231 (linha 9085)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_16F? = Pixel_16F(0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 232 (linha 9101)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_16F16F? = (0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 233 (linha 9125)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_8888? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 234 (linha 9150)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_ARGB_16F? = (0, 0, 0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 235 (linha 9176)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_ARGB_16U? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 236 (linha 9201)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_F? = Pixel_F(0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 237 (linha 9216)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func shear<T>(direction: Accelerate.vImage.ShearDirection, translate: T, slope: T, resamplingFilter: Accelerate.ResamplingFilter, backgroundColor: Accelerate.Pixel_FFFF? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) where T : Swift.BinaryFloatingPoint {
      _cisalhar(direction, translado: Float(translate), inclinacao: Float(slope), fundo: backgroundColor, destino: destination)
    }
}
// bloco 238 (linha 9241)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias ShearFuncD<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Swift.Double, Swift.Double, Accelerate.ResamplingFilter, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _shearD<T, BG>(direction: Accelerate.vImage.ShearDirection, translate: Swift.Double, slope: Swift.Double, resamplingFilter: Accelerate.ResamplingFilter, destination: Accelerate.vImage.PixelBuffer<T>, backgroundColor: BG?, nullBackgroundColor: BG, verticalShearFunc: Accelerate.vImage.PixelBuffer<Format>.ShearFuncD<BG>, horizontalShearFunc: Accelerate.vImage.PixelBuffer<Format>.ShearFuncD<BG>, useFloat16Accumulator: Swift.Bool = false) where T : Accelerate.StaticPixelFormat {
    _cisalhamentoC(direction, translate, slope, resamplingFilter, destination, backgroundColor ?? nullBackgroundColor, verticalShearFunc, horizontalShearFunc)
  }
}
// bloco 239 (linha 9248)
extension Accelerate.vImage {
  public enum ReflectionAxis {
    case vertical
    case horizontal
    public static func == (a: Accelerate.vImage.ReflectionAxis, b: Accelerate.vImage.ReflectionAxis) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
    public func hash(into hasher: inout Swift.Hasher) {
      hasher.combine(_vImgOrdinal(self))
    }
        public var hashValue: Swift.Int {
          _vImgOrdinal(self).hashValue
        }
  }
}
// bloco 240 (linha 9260)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 241 (linha 9282)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 242 (linha 9304)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 243 (linha 9326)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 244 (linha 9348)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 245 (linha 9370)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 246 (linha 9392)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 247 (linha 9414)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func reflect(over axis: Accelerate.vImage.ReflectionAxis, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _refletir(axis, destino: destination)
    }
}
// bloco 248 (linha 9438)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal func _reflect(reflectFunc: (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Accelerate.vImage_Flags) -> Accelerate.vImage_Error, destination: Accelerate.vImage.PixelBuffer<Format>) {
    var s = _vbs[0], d = destination._vbs[0]
      _ = reflectFunc(&s, &d, vImage_Flags(kvImageNoFlags))
  }
}
// bloco 249 (linha 9443)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 250 (linha 9456)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func scale(useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 251 (linha 9471)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x2 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 252 (linha 9484)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func scale(useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 253 (linha 9499)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 254 (linha 9512)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func scale(useFloat16Accumulator: Swift.Bool, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 255 (linha 9527)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 256 (linha 9540)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux2 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 257 (linha 9553)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 258 (linha 9566)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 259 (linha 9579)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func scale(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _escalar(destino: destination)
    }
}
// bloco 260 (linha 9592)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_8? = Pixel_8(0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 261 (linha 9603)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16F {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_16F? = Pixel_16F(0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 262 (linha 9615)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx2 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_16F16F? = (0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 263 (linha 9635)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_ARGB_16F? = (0, 0, 0, 0), useFloat16Accumulator: Swift.Bool = false, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 264 (linha 9657)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_8888? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 265 (linha 9678)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_ARGB_16U? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 266 (linha 9699)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_F? = Pixel_F(0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 267 (linha 9710)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func transform(_ transform: CoreFoundation.CGAffineTransform, backgroundColor: Accelerate.Pixel_FFFF? = (0, 0, 0, 0), destination: Accelerate.vImage.PixelBuffer<Format>) {
      _afim(transform, fundo: backgroundColor, destino: destination)
    }
}
// bloco 268 (linha 9731)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias AffineWarpFunc<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Swift.UnsafePointer<Accelerate.vImage_CGAffineTransform>, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _affineWarp<BG>(_ transform: CoreFoundation.CGAffineTransform, destination: Accelerate.vImage.PixelBuffer<Format>, backgroundColor: BG?, nullBackgroundColor: BG, affineWarpFunc: Accelerate.vImage.PixelBuffer<Format>.AffineWarpFunc<BG>) {
    _afimC(transform, destination, backgroundColor ?? nullBackgroundColor, affineWarpFunc)
  }
  @usableFromInline
  internal typealias AffineWarpFuncD<BG> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Swift.UnsafePointer<Accelerate.vImage_AffineTransform_Double>, BG, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _affineWarpD<BG>(_ transform: CoreFoundation.CGAffineTransform, destination: Accelerate.vImage.PixelBuffer<Format>, backgroundColor: BG?, nullBackgroundColor: BG, affineWarpFunc: Accelerate.vImage.PixelBuffer<Format>.AffineWarpFuncD<BG>, useFloat16Accumulator: Swift.Bool = false) {
    _afimDC(transform, destination, backgroundColor ?? nullBackgroundColor, affineWarpFunc)
  }
}
// bloco 269 (linha 9742)
extension Accelerate.vImage_AffineTransform_Double {
  public init(a: CoreFoundation.CGFloat, b: CoreFoundation.CGFloat, c: CoreFoundation.CGFloat, d: CoreFoundation.CGFloat, tx: CoreFoundation.CGFloat, ty: CoreFoundation.CGFloat) {
    self.init(a: Double(a), b: Double(b), c: Double(c), d: Double(d), tx: Double(tx), ty: Double(ty))
  }
}
// bloco 270 (linha 9746)
extension Accelerate.vImage_AffineTransform {
  public init(a: CoreFoundation.CGFloat, b: CoreFoundation.CGFloat, c: CoreFoundation.CGFloat, d: CoreFoundation.CGFloat, tx: CoreFoundation.CGFloat, ty: CoreFoundation.CGFloat) {
    self.init(a: Float(a), b: Float(b), c: Float(c), d: Float(d), tx: Float(tx), ty: Float(ty))
  }
}
// bloco 289 (linha 10009)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat, Format.ComponentType == Swift.Float {
  public func clip(to bounds: Swift.ClosedRange<Swift.Float>, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _porComponente(destination) { v, _ in min(max(v, bounds.lowerBound), bounds.upperBound) }
  }
  public func colorThreshold(_ threshold: Swift.Float, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _porComponente(destination) { v, _ in v >= threshold ? 1 : 0 }
  }
  public func linearInterpolate(bufferB: Accelerate.vImage.PixelBuffer<Format>, interpolationConstant: Swift.Float, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _interpolar(bufferB, t: interpolationConstant, destino: destination)
  }
}
// bloco 293 (linha 10059)
public struct BLAS {
  public struct ThreadingModel : Swift.Equatable, Swift.RawRepresentable {
    public static let multiThreaded: Accelerate.BLAS.ThreadingModel = BLAS.ThreadingModel(rawValue: 0)
    public static let singleThreaded: Accelerate.BLAS.ThreadingModel = BLAS.ThreadingModel(rawValue: 1)
    public init(rawValue: Swift.UInt32) {
      self.rawValue = rawValue
    }
    public var rawValue: Swift.UInt32
    public typealias RawValue = Swift.UInt32
  }
    public static var threadingModel: Accelerate.BLAS.ThreadingModel {
      get { _vBlasModelo }
      set { _vBlasModelo = newValue }
    }
}
// bloco 294 (linha 10074)
extension Accelerate.vImageConverter {
  public func sourceBuffers(colorSpace: CoreGraphics.CGColorSpace) -> [Accelerate.vImage.BufferType?] {
    _vImgTiposBuffer(colorSpace, quantos: sourceBufferCount)
  }
  public func destinationBuffers(colorSpace: CoreGraphics.CGColorSpace) -> [Accelerate.vImage.BufferType?] {
    _vImgTiposBuffer(colorSpace, quantos: destinationBufferCount)
  }
    public var sourceBufferCount: Swift.Int {
      _vImgConversorInfo(self).0
    }
    public var destinationBufferCount: Swift.Int {
      _vImgConversorInfo(self).1
    }
  public func mustOperateOutOfPlace(source: Accelerate.vImage_Buffer, destination: Accelerate.vImage_Buffer, flags options: Accelerate.vImage.Options = .noFlags) throws -> Swift.Bool {
    var s = source, d = destination
      let e = vImageConverter_MustOperateOutOfPlace(self, &s, &d, vImage_Flags(options.rawValue))
      if e == kvImageOutOfPlaceOperationRequired { return true }
      try _vImgChecar(e)
      return false
  }
  public static func make(sourceFormat: Accelerate.vImage_CGImageFormat, destinationFormat: Accelerate.vImage_CGImageFormat, flags options: Accelerate.vImage.Options = .noFlags) throws -> Accelerate.vImageConverter {
    var s = sourceFormat, d = destinationFormat
      var e: vImage_Error = 0
      guard let c = vImageConverter_CreateWithCGImageFormat(&s, &d, nil, vImage_Flags(options.rawValue), &e) else { try _vImgChecar(e == 0 ? vImage_Error(kvImageInvalidImageFormat) : e); throw vImage.Error.invalidImageFormat }
      return c.takeRetainedValue()
  }
  public func convert(source: Accelerate.vImage_Buffer, destination: inout Accelerate.vImage_Buffer, flags options: Accelerate.vImage.Options = .noFlags) throws {
    var s = source
      try _vImgChecar(vImageConvert_AnyToAny(self, &s, &destination, nil, vImage_Flags(options.rawValue)))
  }
}
// bloco 295 (linha 10090)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux2 {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx2>) {
      _converter(destination)
    }
}
// bloco 305 (linha 10237)
extension Accelerate.vImageConverter {
    public func convert<Src, Dest>(from source: Accelerate.vImage.PixelBuffer<Src>, to destination: Accelerate.vImage.PixelBuffer<Dest>) throws where Src : Accelerate.SinglePlanePixelFormat, Dest : Accelerate.SinglePlanePixelFormat {
      var d = destination._vbs[0]
        try convert(source: source._vbs[0], destination: &d)
    }
    public func convert<F1, F2>(from sources: [Accelerate.vImage.PixelBuffer<F1>], to destinations: [Accelerate.vImage.PixelBuffer<F2>]) throws where F1 : Accelerate.SinglePlanePixelFormat, F2 : Accelerate.SinglePlanePixelFormat {
      var s = sources.map { $0._vbs[0] }, d = destinations.map { $0._vbs[0] }
        try _vImgChecar(vImageConvert_AnyToAny(self, &s, &d, nil, vImage_Flags(kvImageNoFlags)))
    }
}
// bloco 331 (linha 10539)
extension Accelerate.AccelerateMutableBuffer where Self.Element == Swift.UInt8 {
    public mutating func withUnsafePixelBuffer<R>(body: (Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) throws -> R) rethrows -> R {
      let n = count
        return try withUnsafeMutableBufferPointer { p in
          try body(vImage.PixelBuffer<vImage.Planar8>(data: UnsafeMutableRawPointer(p.baseAddress!), width: n, height: 1, byteCountPerRow: n * MemoryLayout<Element>.stride, pixelFormat: vImage.Planar8.self))
        }
    }
}
// bloco 332 (linha 10553)
extension Accelerate.AccelerateMutableBuffer where Self.Element == Swift.Float {
    public mutating func withUnsafePixelBuffer<R>(body: (Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) throws -> R) rethrows -> R {
      let n = count
        return try withUnsafeMutableBufferPointer { p in
          try body(vImage.PixelBuffer<vImage.PlanarF>(data: UnsafeMutableRawPointer(p.baseAddress!), width: n, height: 1, byteCountPerRow: n * MemoryLayout<Element>.stride, pixelFormat: vImage.PlanarF.self))
        }
    }
}
// bloco 333 (linha 10567)
extension Accelerate.AccelerateMutableBuffer where Self.Element == Swift.UInt16 {
    public mutating func withUnsafePixelBuffer<R>(body: (Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>) throws -> R) rethrows -> R {
      let n = count
        return try withUnsafeMutableBufferPointer { p in
          try body(vImage.PixelBuffer<vImage.Planar16U>(data: UnsafeMutableRawPointer(p.baseAddress!), width: n, height: 1, byteCountPerRow: n * MemoryLayout<Element>.stride, pixelFormat: vImage.Planar16U.self))
        }
    }
}
// bloco 334 (linha 10581)
@frozen public enum AccelerateMatrixOrder : Swift.Int {
  case rowMajor
  case columnMajor
  public init?(rawValue: Swift.Int) {
    switch rawValue {
      case 101: self = .rowMajor
      case 102: self = .columnMajor
      default: return nil
      }
  }
  public typealias RawValue = Swift.Int
    public var rawValue: Swift.Int {
      switch self {
          case .rowMajor: return 101
          case .columnMajor: return 102
          }
    }
}
// bloco 335 (linha 10592)
public protocol AccelerateMatrixBuffer<Element> {
  associatedtype Element
  var rowCount: Swift.Int { get }
  var columnCount: Swift.Int { get }
  var accelerateMatrixOrder: Accelerate.AccelerateMatrixOrder { get }
  var leadingDimension: Swift.Int { get }
  func withUnsafeBufferPointer<R>(_ body: (Swift.UnsafeBufferPointer<Self.Element>) throws -> R) rethrows -> R
}
// bloco 336 (linha 10601)
public protocol AccelerateMutableMatrixBuffer<Element> : Accelerate.AccelerateMatrixBuffer {
  mutating func withUnsafeMutableBufferPointer<R>(_ body: (inout Swift.UnsafeMutableBufferPointer<Self.Element>) throws -> R) rethrows -> R
}
// bloco 337 (linha 10605)
extension Accelerate.vImage.PixelBuffer : Accelerate.AccelerateMatrixBuffer where Format : Accelerate.StaticPixelFormat {
    public var rowCount: Swift.Int {
      height
    }
    public var columnCount: Swift.Int {
      width * Format.channelCount
    }
    public var accelerateMatrixOrder: Accelerate.AccelerateMatrixOrder {
      .rowMajor
    }
    public var leadingDimension: Swift.Int {
      rowStride
    }
}
// bloco 338 (linha 10620)
extension Accelerate.vImage.PixelBuffer : Accelerate.AccelerateMutableMatrixBuffer where Format : Accelerate.StaticPixelFormat {
}
// bloco 353 (linha 10718)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx3 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _converter(destination)
    }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>] {
      _separar()
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>]) {
      _espalhar(planarDestinationBuffers)
    }
    public func deinterleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarFx3>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 355 (linha 10870)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_8], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_16U], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_F], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_8888], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_FFFF], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx3>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
}
// bloco 356 (linha 10964)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func applyLookup(alphaTable: [Accelerate.Pixel_8]?, redTable: [Accelerate.Pixel_8]?, greenTable: [Accelerate.Pixel_8]?, blueTable: [Accelerate.Pixel_8]?, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _tabelasPorCanal([alphaTable, redTable, greenTable, blueTable], destino: destination)
    }
}
// bloco 357 (linha 10994)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_8], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_F], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
}
// bloco 358 (linha 11034)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar16U {
    public func applyLookup(_ lookupTable: [Accelerate.Pixel_16U], destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>) {
      _tabela(lookupTable.map { _vImgPixel($0) }, destino: destination)
    }
}
// bloco 371 (linha 13181)
public protocol PixelFormat {
  associatedtype ComponentType : Swift.Equatable
}
// bloco 372 (linha 13185)
public protocol SinglePlanePixelFormat : Accelerate.PixelFormat {
}
// bloco 373 (linha 13188)
public protocol MultiplePlanePixelFormat : Accelerate.PixelFormat {
  associatedtype PlanarPixelFormat : Accelerate.StaticPixelFormat
  static var planeCount: Swift.Int { get }
  static var bitCountPerPlanarPixel: Swift.Int { get }
}
// bloco 374 (linha 13194)
public protocol StaticPixelFormat : Accelerate.SinglePlanePixelFormat {
  static var bitCountPerPixel: Swift.Int { get }
  static var channelCount: Swift.Int { get }
}
// bloco 375 (linha 13199)
public protocol InitializableFromCGImage : Accelerate.SinglePlanePixelFormat {
  static var bitCountPerComponent: Swift.Int { get }
}
// bloco 376 (linha 13203)
extension Accelerate.vImage {
  public struct Planar8x2 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
    public typealias PlanarPixelFormat = Accelerate.vImage.Planar8
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct Planar8x3 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
    public typealias PlanarPixelFormat = Accelerate.vImage.Planar8
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct Planar8x4 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
    public typealias PlanarPixelFormat = Accelerate.vImage.Planar8
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct PlanarFx2 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
    public typealias PlanarPixelFormat = Accelerate.vImage.PlanarF
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct PlanarFx3 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
    public typealias PlanarPixelFormat = Accelerate.vImage.PlanarF
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct PlanarFx4 : Accelerate.PixelFormat, Accelerate.MultiplePlanePixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
    public typealias PlanarPixelFormat = Accelerate.vImage.PlanarF
        public static var bitCountPerPlanarPixel: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var planeCount: Swift.Int {
          _vImgInfoObrig(Self.self).planos
        }
  }
  public struct DynamicPixelFormat : Accelerate.SinglePlanePixelFormat {
    public typealias ComponentType = Swift.Never
  }
  public struct Planar8 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved8x2 : Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved8x3 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved8x4 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_8
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Planar16F : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved16Fx2 : Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved16Fx4 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct PlanarF : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct InterleavedFx2 : Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct InterleavedFx3 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct InterleavedFx4 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_F
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Planar16U : Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16U
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved16Ux2 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16U
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
  public struct Interleaved16Ux4 : Accelerate.InitializableFromCGImage, Accelerate.StaticPixelFormat {
    public typealias ComponentType = Accelerate.Pixel_16U
        public static var channelCount: Swift.Int {
          _vImgInfoObrig(Self.self).canais
        }
        public static var bitCountPerComponent: Swift.Int {
          _vImgInfoObrig(Self.self).comp.bytes * 8
        }
        public static var bitCountPerPixel: Swift.Int {
          _vImgInfoObrig(Self.self).bytesPorPixel * 8
        }
  }
}
// bloco 377 (linha 13425)
extension Accelerate.vImage.Planar16F {
    public static func makePixel(_ source: Accelerate.Pixel_F) -> Accelerate.Pixel_16F {
      _vImgF2H(source)
    }
}
// bloco 378 (linha 13438)
extension Accelerate.vImage.Interleaved16Fx2 {
    public static func makePixel(_ source: Accelerate.Pixel_FF) -> Accelerate.Pixel_16F16F {
      (_vImgF2H(source.0), _vImgF2H(source.1))
    }
}
// bloco 379 (linha 13451)
extension Accelerate.vImage.Interleaved16Fx4 {
    public static func makePixel(_ source: Accelerate.Pixel_FFFF) -> Accelerate.Pixel_ARGB_16F {
      (_vImgF2H(source.0), _vImgF2H(source.1), _vImgF2H(source.2), _vImgF2H(source.3))
    }
}
// bloco 380 (linha 13464)
extension Accelerate.vImage.PlanarF {
    public static func makePixel(_ source: Accelerate.Pixel_16F) -> Accelerate.Pixel_F {
      _vImgH2F(source)
    }
}
// bloco 381 (linha 13477)
extension Accelerate.vImage.InterleavedFx2 {
    public static func makePixel(_ source: Accelerate.Pixel_16F16F) -> Accelerate.Pixel_FF {
      (_vImgH2F(source.0), _vImgH2F(source.1))
    }
}
// bloco 382 (linha 13490)
extension Accelerate.vImage.InterleavedFx4 {
    public static func makePixel(_ source: Accelerate.Pixel_ARGB_16F) -> Accelerate.Pixel_FFFF {
      (_vImgH2F(source.0), _vImgH2F(source.1), _vImgH2F(source.2), _vImgH2F(source.3))
    }
}
// bloco 384 (linha 13509)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 385 (linha 13521)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Accelerate.Pixel_8>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 386 (linha 13533)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8, Format.PlanarPixelFormat.ComponentType == Swift.UInt8 {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Format.ComponentType>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 387 (linha 13547)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 388 (linha 13559)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Accelerate.Pixel_F>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 389 (linha 13571)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float, Format.PlanarPixelFormat.ComponentType == Swift.Float {
    public func applyMorphology(operation: Accelerate.vImage.MorphologyOperation<Format.ComponentType>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _morfologia(operation, destino: destination) { _vImgPixel($0).first ?? 0 }
    }
}
// bloco 390 (linha 13585)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  @usableFromInline
  internal typealias MorphologyErodeDilateFunc<T> = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Swift.UnsafePointer<T>, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal typealias MorphologyMinMaxFunc = (Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafePointer<Accelerate.vImage_Buffer>, Swift.UnsafeMutableRawPointer?, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Accelerate.vImagePixelCount, Accelerate.vImage_Flags) -> Accelerate.vImage_Error
  @usableFromInline
  internal func _applyMorphology<T, U>(operation: Accelerate.vImage.MorphologyOperation<U>, destination: Accelerate.vImage.PixelBuffer<T>, erodeFunc: Accelerate.vImage.PixelBuffer<Format>.MorphologyErodeDilateFunc<U>, dilateFunc: Accelerate.vImage.PixelBuffer<Format>.MorphologyErodeDilateFunc<U>, minFunc: Accelerate.vImage.PixelBuffer<Format>.MorphologyMinMaxFunc, maxFunc: Accelerate.vImage.PixelBuffer<Format>.MorphologyMinMaxFunc) where T : Accelerate.StaticPixelFormat, U == T.ComponentType {
    _morfologiaC(operation, destination, erodeFunc, dilateFunc, minFunc, maxFunc)
  }
}
// bloco 391 (linha 13594)
extension Accelerate.vImage {
  public typealias StructuringElement = Accelerate.vImage.ConvolutionKernel2D
  public enum MorphologyOperation<ComponentType> {
    case maximize(kernelSize: Accelerate.vImage.Size)
    case minimize(kernelSize: Accelerate.vImage.Size)
    case dilate(structuringElement: Accelerate.vImage.ConvolutionKernel2D<ComponentType>)
    case erode(structuringElement: Accelerate.vImage.ConvolutionKernel2D<ComponentType>)
        public var structuringElement: Accelerate.vImage.ConvolutionKernel2D<ComponentType>? {
          switch self {
                case .dilate(let e), .erode(let e): return e
                default: return nil
                }
        }
        public var width: Accelerate.vImagePixelCount {
          switch self {
                case .maximize(let k), .minimize(let k): return vImagePixelCount(k.width)
                case .dilate(let e), .erode(let e): return e.width
                }
        }
        public var height: Accelerate.vImagePixelCount {
          switch self {
                case .maximize(let k), .minimize(let k): return vImagePixelCount(k.height)
                case .dilate(let e), .erode(let e): return e.height
                }
        }
  }
}
// bloco 396 (linha 13652)
extension Accelerate.vImage.PixelBuffer where Format.ComponentType == Swift.UInt8 {
  public typealias Histogram888 = ([Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount])
  public typealias Histogram8888 = ([Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount])
}
// bloco 397 (linha 13657)
extension Accelerate.vImage.PixelBuffer where Format.ComponentType == Swift.Float {
  public typealias HistogramFFF = (binCount: Swift.Int, [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount])
  public typealias HistogramFFFF = (binCount: Swift.Int, [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount], [Accelerate.vImagePixelCount])
}
// bloco 398 (linha 13662)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func histogram() -> Accelerate.vImage.PixelBuffer<Format>.Histogram8888 {
      let h = _histogramas(n: 256, lo: 0, hi: 256)
        return (h[0], h[1], h[2], h[3])
    }
}
// bloco 399 (linha 13692)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func histogram(binCount: Swift.Int) -> Accelerate.vImage.PixelBuffer<Format>.HistogramFFFF {
      let h = _histogramas(n: binCount, lo: 0, hi: 1)
        return (binCount, h[0], h[1], h[2], h[3])
    }
}
// bloco 400 (linha 13727)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.HistogramFFFF, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _especificar([histogram.1, histogram.2, histogram.3, histogram.4], n: histogram.binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 401 (linha 13762)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.Histogram8888, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _especificar([histogram.0, histogram.1, histogram.2, histogram.3], n: 256, lo: 0, hi: 256, destino: destination)
    }
}
// bloco 402 (linha 13794)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func equalizeHistogram(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _equalizar(n: 256, lo: 0, hi: 256, destino: destination)
    }
}
// bloco 403 (linha 13810)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func equalizeHistogram(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _equalizar(n: 256, lo: 0, hi: 256, destino: destination)
    }
}
// bloco 404 (linha 13830)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func equalizeHistogram(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _equalizar(n: 256, lo: 0, hi: 256, destino: destination)
    }
}
// bloco 405 (linha 13846)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func equalizeHistogram(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _equalizar(n: binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 406 (linha 13865)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
    public func equalizeHistogram(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _equalizar(n: binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 407 (linha 13887)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func equalizeHistogram(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _equalizar(n: binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 408 (linha 13902)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func contrastStretch(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _esticar(lo: 0, hi: 255, destino: destination)
    }
}
// bloco 409 (linha 13918)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
    public func contrastStretch(destination: Accelerate.vImage.PixelBuffer<Format>) {
      _esticar(lo: 0, hi: 255, destino: destination)
    }
}
// bloco 410 (linha 13938)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func contrastStretch(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _esticar(lo: 0, hi: 255, destino: destination)
    }
}
// bloco 411 (linha 13954)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func contrastStretch(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>) {
      _esticar(lo: 0, hi: 1, destino: destination)
    }
}
// bloco 412 (linha 13973)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
    public func contrastStretch(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _esticar(lo: 0, hi: 1, destino: destination)
    }
}
// bloco 413 (linha 13995)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func contrastStretch(binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _esticar(lo: 0, hi: 1, destino: destination)
    }
}
// bloco 414 (linha 14010)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8x3 {
    public func histogram() -> Accelerate.vImage.PixelBuffer<Format>.Histogram888 {
      let h = _histogramas(n: 256, lo: 0, hi: 256)
        return (h[0], h[1], h[2])
    }
  public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.Histogram888, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _especificar([histogram.0, histogram.1, histogram.2], n: 256, lo: 0, hi: 256, destino: destination)
  }
}
// bloco 415 (linha 14019)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8x4 {
    public func histogram() -> Accelerate.vImage.PixelBuffer<Format>.Histogram8888 {
      let h = _histogramas(n: 256, lo: 0, hi: 256)
        return (h[0], h[1], h[2], h[3])
    }
    public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.Histogram8888, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _especificar([histogram.0, histogram.1, histogram.2, histogram.3], n: 256, lo: 0, hi: 256, destino: destination)
    }
}
// bloco 416 (linha 14032)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.UInt8 {
  @usableFromInline
  internal func _calculateHistogram() -> [[Accelerate.vImagePixelCount]] {
    _histogramas(n: 256, lo: 0, hi: 256)
  }
  @usableFromInline
  internal func _specifyHistogram(_ histogram: [[Accelerate.vImagePixelCount]], destination: Accelerate.vImage.PixelBuffer<Format>) {
    _especificar(histogram, n: 256, lo: 0, hi: 256, destino: destination)
  }
}
// bloco 417 (linha 14039)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarFx3 {
    public func histogram(binCount: Swift.Int) -> Accelerate.vImage.PixelBuffer<Format>.HistogramFFF {
      let h = _histogramas(n: binCount, lo: 0, hi: 1)
        return (binCount, h[0], h[1], h[2])
    }
    public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.HistogramFFF, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _especificar([histogram.1, histogram.2, histogram.3], n: histogram.binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 418 (linha 14054)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarFx4 {
    public func histogram(binCount: Swift.Int) -> Accelerate.vImage.PixelBuffer<Format>.HistogramFFFF {
      let h = _histogramas(n: binCount, lo: 0, hi: 1)
        return (binCount, h[0], h[1], h[2], h[3])
    }
    public func specifyHistogram(_ histogram: Accelerate.vImage.PixelBuffer<Format>.HistogramFFFF, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _especificar([histogram.1, histogram.2, histogram.3, histogram.4], n: histogram.binCount, lo: 0, hi: 1, destino: destination)
    }
}
// bloco 419 (linha 14069)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat, Format.ComponentType == Swift.Float {
  @usableFromInline
  internal func _calculateHistogram(binCount: Swift.Int) -> [[Accelerate.vImagePixelCount]] {
    _histogramas(n: binCount, lo: 0, hi: 1)
  }
  @usableFromInline
  internal func _specifyHistogram(_ histogram: [[Accelerate.vImagePixelCount]], binCount: Swift.Int, destination: Accelerate.vImage.PixelBuffer<Format>) {
    _especificar(histogram, n: binCount, lo: 0, hi: 1, destino: destination)
  }
}
// bloco 421 (linha 14083)
extension Accelerate.vImage {
  public struct PixelBuffer<Format> where Format : Accelerate.PixelFormat {
    internal var _vbs: [Accelerate.vImage_Buffer]
    internal var _memoria: _vImgMemoria?
        public var size: Accelerate.vImage.Size {
          vImage.Size(width: Int(_vbs[0].width), height: Int(_vbs[0].height))
        }
        public var width: Swift.Int {
          Int(_vbs[0].width)
        }
        public var height: Swift.Int {
          Int(_vbs[0].height)
        }
  }
}
// bloco 422 (linha 14097)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.SinglePlanePixelFormat {
  @usableFromInline
    internal var vImageBuffer: Accelerate.vImage_Buffer {
      _vbs[0]
    }
  public func withUnsafeVImageBuffer<R>(_ body: (Accelerate.vImage_Buffer) throws -> R) rethrows -> R {
    try body(_vbs[0])
  }
  public func withUnsafePointerToVImageBuffer<R>(_ body: (Swift.UnsafePointer<Accelerate.vImage_Buffer>) throws -> R) rethrows -> R {
    var b = _vbs[0]
      return try withUnsafePointer(to: &b) { try body($0) }
  }
}
// bloco 423 (linha 14106)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat {
  @usableFromInline
    internal var vImageBuffers: [Accelerate.vImage_Buffer] {
      _vbs
    }
  public func withUnsafeVImageBuffers<R>(_ body: ([Accelerate.vImage_Buffer]) throws -> R) rethrows -> R {
    try body(_vbs)
  }
  public func withUnsafePixelBuffers<R>(_ body: ([Accelerate.vImage.PixelBuffer<Format.PlanarPixelFormat>]) throws -> R) rethrows -> R {
    try body(pixelBuffers)
  }
  public func withUnsafePixelBuffer<R>(at index: Swift.Int, _ body: (Accelerate.vImage.PixelBuffer<Format.PlanarPixelFormat>) throws -> R) rethrows -> R {
    try body(self[index])
  }
  @usableFromInline
    internal var pixelBuffers: [Accelerate.vImage.PixelBuffer<Format.PlanarPixelFormat>] {
      (0..<_vbs.count).map { self[$0] }
    }
  @usableFromInline
    internal subscript(index: Swift.Int) -> Accelerate.vImage.PixelBuffer<Format.PlanarPixelFormat> {
      vImage.PixelBuffer<Format.PlanarPixelFormat>(_vbs: [_vbs[index]], memoria: _memoria)
    }
}
// bloco 424 (linha 14124)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.SinglePlanePixelFormat {
  public init(data: Swift.UnsafeMutableRawPointer, width: Swift.Int, height: Swift.Int, byteCountPerRow: Swift.Int, pixelFormat: Format.Type) {
    self.init(_vbs: [vImage_Buffer(data: data, height: vImagePixelCount(height), width: vImagePixelCount(width), rowBytes: byteCountPerRow)], memoria: nil)
  }
}
// bloco 425 (linha 14128)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  public init(data: Swift.UnsafeMutableRawPointer, width: Swift.Int, height: Swift.Int, byteCountPerRow: Swift.Int? = nil, pixelFormat: Format.Type = Format.self) {
    let linha = byteCountPerRow ?? width * Format.bitCountPerPixel / 8
      self.init(_vbs: [vImage_Buffer(data: data, height: vImagePixelCount(height), width: vImagePixelCount(width), rowBytes: linha)], memoria: nil)
  }
}
// bloco 426 (linha 14132)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.MultiplePlanePixelFormat {
  public init(size: Accelerate.vImage.Size, pixelFormat: Format.Type = Format.self) {
    self.init(_alocando: size.width, size.height)
  }
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Format.PlanarPixelFormat>], pixelFormat: Format.Type = Format.self) {
    precondition(planarBuffers.count == Format.planeCount, "vImage.PixelBuffer: número de planos diferente do formato.")
      self.init(_vbs: planarBuffers.map { $0._vbs[0] }, memoria: _vImgMemoria([], pais: planarBuffers.compactMap { $0._memoria }))
  }
}
// bloco 427 (linha 14137)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  public init(width: Swift.Int, height: Swift.Int, pixelFormat: Format.Type = Format.self) {
    self.init(_alocando: width, height)
  }
  public init(size: Accelerate.vImage.Size, pixelFormat: Format.Type = Format.self) {
    self.init(_alocando: size.width, size.height)
  }
}
// bloco 428 (linha 14142)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
    public var channelCount: Swift.Int {
      Format.channelCount
    }
    public var byteCountPerPixel: Swift.Int {
      Format.bitCountPerPixel / 8
    }
  public func copy(to destinationBuffer: Accelerate.vImage.PixelBuffer<Format>) {
    _mesmoTamanho(destinationBuffer)
      _aplicar(destinationBuffer) { _ in }
  }
    public func cropped(to rect: CoreFoundation.CGRect) -> Accelerate.vImage.PixelBuffer<Format> {
      let r = _recorte(rect)
        let novo = vImage.PixelBuffer<Format>(_alocando: r.width, r.height)
        r._aplicar(novo) { _ in }
        return novo
    }
    public func crop(at origin: CoreFoundation.CGPoint, destination: Accelerate.vImage.PixelBuffer<Format>) {
      let r = _recorte(CGRect(origin: origin, size: CGSize(width: destination.width, height: destination.height)))
        r._aplicar(destination) { _ in }
    }
  public func withUnsafeRegionOfInterest<R>(_ regionOfInterest: CoreFoundation.CGRect, _ body: (Accelerate.vImage.PixelBuffer<Format>) throws -> R) rethrows -> R {
    try body(_recorte(regionOfInterest))
  }
}
// bloco 429 (linha 14198)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.DynamicPixelFormat {
  public static func makeDynamicPixelBufferAndCGImageFormat(cgImage: CoreGraphics.CGImage) throws -> (pixelBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.DynamicPixelFormat>, cgImageFormat: Accelerate.vImage_CGImageFormat) {
    guard var f = vImage_CGImageFormat(cgImage: cgImage) else { throw vImage.Error.invalidImageFormat }
      let vb = try _vImgDeCGImage(cgImage, &f)
      return (vImage.PixelBuffer<vImage.DynamicPixelFormat>(_vbs: [vb], memoria: _vImgMemoria([vb.data!], malloc: true)), f)
  }
}
// bloco 430 (linha 14202)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.InitializableFromCGImage, Format : Accelerate.StaticPixelFormat {
    public static func makePixelBufferAndCGImageFormat(cgImage: CoreGraphics.CGImage, pixelFormat: Format.Type = Format.self) throws -> (pixelBuffer: Accelerate.vImage.PixelBuffer<Format>, cgImageFormat: Accelerate.vImage_CGImageFormat) {
      var f = try _vImgFormatoPara(Format.self, cgImage)
        let b = try vImage.PixelBuffer<Format>(cgImage: cgImage, cgImageFormat: &f)
        return (b, f)
    }
  public init(cgImage: CoreGraphics.CGImage, cgImageFormat: inout Accelerate.vImage_CGImageFormat, pixelFormat: Format.Type = Format.self) throws {
    let vb = try _vImgDeCGImage(cgImage, &cgImageFormat)
      self.init(_vbs: [vb], memoria: _vImgMemoria([vb.data!], malloc: true))
  }
}
// bloco 431 (linha 14214)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.StaticPixelFormat {
  public func makeCGImage(cgImageFormat: Accelerate.vImage_CGImageFormat) -> CoreGraphics.CGImage? {
    _criarCGImage(cgImageFormat)
  }
}
// bloco 432 (linha 14218)
extension Accelerate.vImage.PixelBuffer where Format : Accelerate.SinglePlanePixelFormat {
}
// bloco 433 (linha 14225)
extension Accelerate.vImage.PixelBuffer : Accelerate.AccelerateBuffer, Accelerate.AccelerateMutableBuffer where Format : Accelerate.StaticPixelFormat {
  public typealias Element = Format.ComponentType
    public var count: Swift.Int {
      rowStride * height
    }
  public func withUnsafeBufferPointer<R>(_ body: (Swift.UnsafeBufferPointer<Format.ComponentType>) throws -> R) rethrows -> R {
    try body(UnsafeBufferPointer(start: _vbs[0].data!.assumingMemoryBound(to: Format.ComponentType.self), count: rowStride * height))
  }
  public func withUnsafeMutableBufferPointer<R>(_ body: (inout Swift.UnsafeMutableBufferPointer<Format.ComponentType>) throws -> R) rethrows -> R {
    var p = UnsafeMutableBufferPointer(start: _vbs[0].data!.assumingMemoryBound(to: Format.ComponentType.self), count: rowStride * height)
      return try body(&p)
  }
  public init<U>(pixelValues: U, size: Accelerate.vImage.Size, pixelFormat: Format.Type = Format.self) where U : Accelerate.AccelerateBuffer, Format.ComponentType == U.Element {
    self.init(_alocando: size.width, size.height)
      _preencher(pixelValues)
  }
    public var array: [Format.ComponentType] {
      _matriz()
    }
    public var rowStride: Swift.Int {
      _vbs[0].rowBytes / MemoryLayout<Format.ComponentType>.stride
    }
}
// bloco 435 (linha 14250)
extension Accelerate.vImage {
  public struct Size : Swift.Equatable {
    public let width: Swift.Int
    public let height: Swift.Int
    public init?<T>(exactWidth: T, height: T) where T : Swift.BinaryInteger {
      guard let w = Int(exactly: exactWidth), let h = Int(exactly: height) else { return nil }
        self.init(width: w, height: h)
    }
    public init?<T>(exactWidth: T, height: T) where T : Swift.BinaryFloatingPoint {
      guard let w = Int(exactly: exactWidth), let h = Int(exactly: height) else { return nil }
        self.init(width: w, height: h)
    }
    public init(width: Swift.Int, height: Swift.Int) {
      self.width = width; self.height = height
    }
    public init(width: Accelerate.vImagePixelCount, height: Accelerate.vImagePixelCount) {
      self.init(width: Int(width), height: Int(height))
    }
    public init?(exactly size: CoreFoundation.CGSize) {
      self.init(exactWidth: size.width, height: size.height)
    }
    public static func == (a: Accelerate.vImage.Size, b: Accelerate.vImage.Size) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
  }
}
// bloco 437 (linha 14268)
extension Accelerate.vImage {
  public struct MultidimensionalLookupTable {
    @_hasMissingDesignatedInitializers @usableFromInline
    internal class LookupTableReference {
      @usableFromInline
      final internal let lookupTable: Accelerate.vImage_MultidimensionalTable
      internal init(_tabela: Accelerate.vImage_MultidimensionalTable) { lookupTable = _tabela }
      deinit { _vImgMDLiberar(lookupTable) }
    }
    @usableFromInline
    internal var lookupTableReference: Accelerate.vImage.MultidimensionalLookupTable.LookupTableReference!
    public let entryCountPerSourceChannel: [Swift.UInt8]
    public let sourceChannelCount: Swift.Int
    public let destinationChannelCount: Swift.Int
    public init<T>(entryCountPerSourceChannel: [Swift.UInt8], destinationChannelCount: Swift.Int, data: T) where T : Accelerate.AccelerateBuffer, T.Element == Swift.UInt16 {
      self.entryCountPerSourceChannel = entryCountPerSourceChannel
    self.sourceChannelCount = entryCountPerSourceChannel.count
    self.destinationChannelCount = destinationChannelCount
    self.lookupTableReference = LookupTableReference(_tabela: _vImgMDCriar(entryCountPerSourceChannel, destinationChannelCount, data.withUnsafeBufferPointer { Array($0) }))
    }
    public enum InterpolationMethod {
      case none
      case full
      case half
      @usableFromInline
            internal var vImageInterpolationMethod: Accelerate.vImage_InterpolationMethod {
              switch self {
                    case .none: return kvImageNoInterpolation
                    case .full: return kvImageFullInterpolation
                    case .half: return kvImageHalfInterpolation
                    }
            }
      public static func == (a: Accelerate.vImage.MultidimensionalLookupTable.InterpolationMethod, b: Accelerate.vImage.MultidimensionalLookupTable.InterpolationMethod) -> Swift.Bool {
        _vImgOrdinal(a) == _vImgOrdinal(b)
      }
      public func hash(into hasher: inout Swift.Hasher) {
        hasher.combine(_vImgOrdinal(self))
      }
            public var hashValue: Swift.Int {
              _vImgOrdinal(self).hashValue
            }
    }
        public func apply(sources: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>], destinations: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.PlanarF>], interpolation: Accelerate.vImage.MultidimensionalLookupTable.InterpolationMethod) {
          _vImgMDAplicar(lookupTableReference.lookupTable, sources.map { $0._vbs[0] }, destinations.map { $0._vbs[0] }, interpolation)
        }
        public func apply<SrcFormat, DestFormat>(source: Accelerate.vImage.PixelBuffer<SrcFormat>, destination: Accelerate.vImage.PixelBuffer<DestFormat>, interpolation: Accelerate.vImage.MultidimensionalLookupTable.InterpolationMethod) where SrcFormat : Accelerate.MultiplePlanePixelFormat, DestFormat : Accelerate.MultiplePlanePixelFormat, SrcFormat.ComponentType == Swift.Float, DestFormat.ComponentType == Swift.Float {
          _vImgMDAplicar(lookupTableReference.lookupTable, source._vbs, destination._vbs, interpolation)
        }
  }
}
// bloco 455 (linha 14712)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarFx4 {
  public init(interleavedBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
    self.init(_alocando: interleavedBuffer.width, interleavedBuffer.height)
      interleavedBuffer._aplicar(self) { _ in }
  }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _converter(destination)
    }
    public func interleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}
// bloco 456 (linha 14744)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
  public init(planarBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>]) {
    self.init(_alocando: planarBuffers[0].width, planarBuffers[0].height)
      _juntar(planarBuffers)
  }
    public func planarBuffers() -> [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>] {
      _separar()
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.InterleavedFx4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x4>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved16Fx4>) {
      _converter(destination)
    }
    public func interleave(planarSourceBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>]) {
      _juntar(planarSourceBuffers)
    }
    public func deinterleave(planarDestinationBuffers: [Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16U>]) {
      _espalhar(planarDestinationBuffers)
    }
}
// bloco 459 (linha 14978)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8 {
    public func premultiply(alpha: Accelerate.vImage.PixelBuffer<Format>) {
      _premultiplicarPlanar(alfa: alpha, desfazer: false)
    }
    public func unpremultiply(alpha: Accelerate.vImage.PixelBuffer<Format>) {
      _premultiplicarPlanar(alfa: alpha, desfazer: true)
    }
}
// bloco 460 (linha 15003)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func premultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: false, destino: self)
    }
    public func unpremultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: true, destino: self)
    }
}
// bloco 461 (linha 15042)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Ux4 {
    public func premultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: false, destino: self)
    }
    public func unpremultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: true, destino: self)
    }
}
// bloco 462 (linha 15082)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved16Fx4 {
    public func premultiply() {
      _premultiplicar(alfa: 3, desfazer: false, destino: self)
    }
    public func unpremultiply() {
      _premultiplicar(alfa: 3, desfazer: true, destino: self)
    }
}
// bloco 463 (linha 15101)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func premultiply(alpha: Accelerate.vImage.PixelBuffer<Format>) {
      _premultiplicarPlanar(alfa: alpha, desfazer: false)
    }
    public func unpremultiply(alpha: Accelerate.vImage.PixelBuffer<Format>) {
      _premultiplicarPlanar(alfa: alpha, desfazer: true)
    }
}
// bloco 464 (linha 15126)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func premultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: false, destino: self)
    }
    public func unpremultiply(channelOrdering: Accelerate.vImage.ChannelOrdering) {
      _premultiplicar(alfa: channelOrdering == .ARGB ? 0 : 3, desfazer: true, destino: self)
    }
}
// bloco 465 (linha 15166)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Interleaved8x4 {
    public func premultipliedAlphaBlend(_ blendMode: Accelerate.vImage.BlendMode, topLayer: Accelerate.vImage.PixelBuffer<Format>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _mesclar(blendMode, topo: topLayer, destino: destination)
    }
    public func alphaComposite(_ compositeMode: Accelerate.vImage.CompositeMode<Accelerate.Pixel_8>, topLayer: Accelerate.vImage.PixelBuffer<Format>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _compor(compositeMode, topo: topLayer, alfa: 0, destino: destination) { Float($0) / 255 }
    }
}
// bloco 466 (linha 15249)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.InterleavedFx4 {
    public func alphaComposite(_ compositeMode: Accelerate.vImage.CompositeMode<Accelerate.Pixel_F>, topLayer: Accelerate.vImage.PixelBuffer<Format>, destination: Accelerate.vImage.PixelBuffer<Format>) {
      _compor(compositeMode, topo: topLayer, alfa: 0, destino: destination) { $0 }
    }
}
// bloco 467 (linha 15292)
extension Accelerate.vImage {
  public enum BlendMode {
    case multiply
    case screen
    case darken
    case lighten
    public static func == (a: Accelerate.vImage.BlendMode, b: Accelerate.vImage.BlendMode) -> Swift.Bool {
      _vImgOrdinal(a) == _vImgOrdinal(b)
    }
    public func hash(into hasher: inout Swift.Hasher) {
      hasher.combine(_vImgOrdinal(self))
    }
        public var hashValue: Swift.Int {
          _vImgOrdinal(self).hashValue
        }
  }
  public enum CompositeMode<ComponentType> {
    case nonpremultiplied
    case premultiplied
    case nonpremultipliedToPremultiplied
    case premultipliedWithConstantAlpha(_: ComponentType)
  }
}
// bloco 472 (linha 15845)
extension Accelerate.vImage_CGImageFormat {
  public init?(cgImage: CoreGraphics.CGImage) {
    guard let f = _vImgFormatoDe(cgImage) else { return nil }
      self = f
  }
    public var componentCount: Swift.Int {
      Int(bitsPerPixel / max(bitsPerComponent, 1))
    }
}
// bloco 481 (linha 16741)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.PlanarF {
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar8>) {
      _converter(destination)
    }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Planar16F>) {
      _converter(destination)
    }
}
// bloco 482 (linha 16772)
extension Accelerate.vImage_ARGBToYpCbCrMatrix {
  public static let itu_R_601_4: Accelerate.vImage_ARGBToYpCbCrMatrix = kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4.pointee
  public static let itu_R_709_2: Accelerate.vImage_ARGBToYpCbCrMatrix = kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2.pointee
}
// bloco 484 (linha 16804)
extension Accelerate.vImage {
  public enum BufferType : Swift.Int {
    case alpha
    case coreGraphics
    case cmykBlack
    case cmykCyan
    case cmykMagenta
    case cmykYellow
    case YCbCr
    case Cb
    case Cr
    case chroma
    case chunky
    case indexed
    case labA
    case labB
    case labL
    case luminance
    case monochrome
    case rgbRed
    case rgbGreen
    case rgbBlue
    case xyzX
    case xyzY
    case xyzZ
    public init?(rawValue: Swift.Int) {
      switch rawValue {
          case 0: self = .alpha
          case 1: self = .coreGraphics
          case 2: self = .cmykBlack
          case 3: self = .cmykCyan
          case 4: self = .cmykMagenta
          case 5: self = .cmykYellow
          case 6: self = .YCbCr
          case 7: self = .Cb
          case 8: self = .Cr
          case 9: self = .chroma
          case 10: self = .chunky
          case 11: self = .indexed
          case 12: self = .labA
          case 13: self = .labB
          case 14: self = .labL
          case 15: self = .luminance
          case 16: self = .monochrome
          case 17: self = .rgbRed
          case 18: self = .rgbGreen
          case 19: self = .rgbBlue
          case 20: self = .xyzX
          case 21: self = .xyzY
          case 22: self = .xyzZ
          default: return nil
          }
    }
    public init?(bufferTypeCode: Swift.Int, model: CoreGraphics.CGColorSpaceModel?) {
      guard let t = _vImgBufferTypeDe(bufferTypeCode, model) else { return nil }
        self = t
    }
        public var bufferTypeCode: Accelerate.vImageBufferTypeCode {
          _vImgCodigoBuffer(self)
        }
    public typealias RawValue = Swift.Int
        public var rawValue: Swift.Int {
          switch self {
                  case .alpha: return 0
                  case .coreGraphics: return 1
                  case .cmykBlack: return 2
                  case .cmykCyan: return 3
                  case .cmykMagenta: return 4
                  case .cmykYellow: return 5
                  case .YCbCr: return 6
                  case .Cb: return 7
                  case .Cr: return 8
                  case .chroma: return 9
                  case .chunky: return 10
                  case .indexed: return 11
                  case .labA: return 12
                  case .labB: return 13
                  case .labL: return 14
                  case .luminance: return 15
                  case .monochrome: return 16
                  case .rgbRed: return 17
                  case .rgbGreen: return 18
                  case .rgbBlue: return 19
                  case .xyzX: return 20
                  case .xyzY: return 21
                  case .xyzZ: return 22
                  }
        }
  }
}
// bloco 490 (linha 17003)
extension Accelerate.vImage.PixelBuffer where Format == Accelerate.vImage.Planar8x3 {
  public init(interleavedBuffer: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
    self.init(_alocando: interleavedBuffer.width, interleavedBuffer.height)
      interleavedBuffer._aplicar(self) { _ in }
  }
    public func convert(to destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _converter(destination)
    }
    public func interleave(destination: Accelerate.vImage.PixelBuffer<Accelerate.vImage.Interleaved8x3>) {
      _mesmoTamanho(destination)
        _aplicar(destination) { _ in }
    }
}

extension Accelerate.vImage_Buffer {
  /// Buffer novo com os pixels do CGImage, no formato da própria imagem; a memória é de quem chama (free()).
  public init(cgImage: CoreGraphics.CGImage, flags options: Accelerate.vImage.Options = .noFlags) throws {
    guard var f = vImage_CGImageFormat(cgImage: cgImage) else { throw vImage.Error.invalidImageFormat }
    self = try _vImgDeCGImage(cgImage, &f)
  }
}
