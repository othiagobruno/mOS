// mOS — onda 12: as camadas da API Swift do BNNS. Cada classe guarda o BNNSFilter que o motor C do libSystem cria
// (bnns_onda12_camadas.c, bnns_onda12_camadas2.c, bnns_matmul.c) e o destrói no deinit. Um filtro que o motor
// recusa vira um init? que devolve nil, e uma aplicação que falha lança BNNS.Error.layerApplyFail, como no macOS.

// MARK: - Ajudas

/// Elementos de uma amostra do descritor (o passo entre as amostras do lote).
internal func _bnns_passo(_ d: BNNSNDArrayDescriptor) -> Int { d.shape.batchStride }

internal func _bnns_ok(_ r: Int32, _ erro: BNNS.Error = .layerApplyFail) throws {
  if r != 0 { throw erro }
}

/// Máscara de eixos do BNNS (bit i = eixo i).
internal func _bnns_mascara(_ eixos: [Int]) -> UInt32 {
  var m: UInt32 = 0
  for e in eixos where e >= 0 && e < 32 { m |= 1 << UInt32(e) }
  return m
}

/// Ponteiro opcional para uma cópia de um descritor opcional, válido dentro do corpo.
internal func _bnns_comOpcional<R>(_ d: BNNSNDArrayDescriptor?, _ corpo: (UnsafeMutablePointer<BNNSNDArrayDescriptor>?) throws -> R) rethrows -> R {
  if var x = d { return try withUnsafeMutablePointer(to: &x) { try corpo($0) } }
  return try corpo(nil)
}

/// Uma lista de descritores copiada para memória estável, com os ponteiros de cada um.
internal final class _BNNSListaDescritores {
  let base: UnsafeMutablePointer<BNNSNDArrayDescriptor>
  let ponteiros: UnsafeMutablePointer<UnsafeMutablePointer<BNNSNDArrayDescriptor>?>
  let n: Int
  init(_ lista: [BNNSNDArrayDescriptor]) {
    n = lista.count
    base = .allocate(capacity: Swift.max(n, 1))
    ponteiros = .allocate(capacity: Swift.max(n, 1))
    for i in 0..<n {
      (base + i).initialize(to: lista[i])
      ponteiros[i] = base + i
    }
  }
  deinit {
    base.deinitialize(count: n)
    base.deallocate()
    ponteiros.deallocate()
  }
}

// MARK: - Funções de ativação

extension BNNS {
  public enum ActivationFunction {
    case identity
    case rectifiedLinear
    case leakyRectifiedLinear(alpha: Float)
    case sigmoid
    case logSigmoid
    case tanh
    case scaledTanh(alpha: Float, beta: Float)
    case abs
    case linear(alpha: Float)
    case clamp(bounds: ClosedRange<Float>)
    case softmax
    case geluApproximation(alpha: Float, beta: Float)
    case geluApproximation2(alpha: Float, beta: Float)
    case gumbel(alpha: Float, beta: Float)
    case gumbelMax(alpha: Float, beta: Float)
    case hardSigmoid(alpha: Float, beta: Float)
    case softplus(alpha: Float, beta: Float)
    case softsign
    case elu(alpha: Float)
    case selu
    case celu(alpha: Float)
    case clampedLeakyRectifiedLinear(alpha: Float, beta: Float)
    case linearWithBias(alpha: Float, beta: Float)
    case logSoftmax
    case hardShrink(alpha: Float)
    case softShrink(alpha: Float)
    case tanhShrink
    case threshold(alpha: Float, beta: Float)
    case hardSwish(alpha: Float, beta: Float)
    case silu

    public var bnnsActivation: BNNSActivation {
      func a(_ f: UInt32, _ alfa: Float = 0, _ beta: Float = 0) -> BNNSActivation {
        BNNSActivation(function: BNNSActivationFunction(rawValue: f), alpha: alfa, beta: beta)
      }
      switch self {
      case .identity: return a(0)
      case .rectifiedLinear: return a(1)
      case let .leakyRectifiedLinear(x): return a(2, x)
      case .sigmoid: return a(3)
      case .logSigmoid: return a(22)
      case .tanh: return a(4)
      case let .scaledTanh(x, y): return a(5, x, y)
      case .abs: return a(6)
      case let .linear(x): return a(7, x)
      case let .clamp(b): return a(8, b.lowerBound, b.upperBound)
      case .softmax: return a(11)
      case let .geluApproximation(x, y): return a(12, x, y)
      case let .geluApproximation2(x, y): return a(30, x, y)
      case let .gumbel(x, y): return a(13, x, y)
      case let .gumbelMax(x, y): return a(14, x, y)
      case let .hardSigmoid(x, y): return a(15, x, y)
      case let .softplus(x, y): return a(16, x, y)
      case .softsign: return a(17)
      case let .elu(x): return a(18, x)
      case .selu: return a(23)
      case let .celu(x): return a(24, x)
      case let .clampedLeakyRectifiedLinear(x, y): return a(19, x, y)
      case let .linearWithBias(x, y): return a(20, x, y)
      case .logSoftmax: return a(21)
      case let .hardShrink(x): return a(25, x)
      case let .softShrink(x): return a(26, x)
      case .tanhShrink: return a(27)
      case let .threshold(x, y): return a(28, x, y)
      case let .hardSwish(x, y): return a(30, x, y)
      case .silu: return a(31)
      }
    }
  }
}

// MARK: - Classes de base

extension BNNS {
  public class Layer {
    final public let bnnsFilter: BNNSFilter
    internal init(bnnsFilter: BNNSFilter) { self.bnnsFilter = bnnsFilter }
    deinit { BNNSFilterDestroy(bnnsFilter) }
  }

  public class UnaryLayer: BNNS.Layer {
    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor) throws {
      guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
      try _bnns_ok(BNNSFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), o, _bnns_passo(output)))
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor) throws {
      var gi = inputGradient, go = outputGradient
      try _bnns_ok(BNNSFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, _bnns_passo(input), &gi,
                                                _bnns_passo(inputGradient), output.data, _bnns_passo(output), &go,
                                                _bnns_passo(outputGradient), nil, nil))
    }
  }

  public class BinaryLayer: BNNS.Layer {
    public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                      output: BNNSNDArrayDescriptor) throws {
      guard let a = inputA.data, let b = inputB.data, let o = output.data else {
        throw BNNS.Error.arrayDescriptorInvalidData
      }
      try _bnns_ok(BNNSFilterApplyTwoInputBatch(bnnsFilter, batchSize, a, _bnns_passo(inputA), b, _bnns_passo(inputB),
                                                o, _bnns_passo(output)))
    }

    public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                              output: BNNSNDArrayDescriptor, outputGradient: BNNSNDArrayDescriptor,
                              generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                              generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor) throws {
      var ga = inputAGradient, gb = inputBGradient, go = outputGradient
      try _bnns_ok(BNNSFilterApplyBackwardTwoInputBatch(
        bnnsFilter, batchSize, inputA.data, _bnns_passo(inputA), &ga, _bnns_passo(inputAGradient),
        inputB.data, _bnns_passo(inputB), &gb, _bnns_passo(inputBGradient), output.data, _bnns_passo(output),
        &go, _bnns_passo(outputGradient), nil, nil))
    }
  }
}

// MARK: - Ativação

extension BNNS {
  public class ActivationLayer: BNNS.UnaryLayer {
    convenience public init?(function activationFunction: BNNS.ActivationFunction, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, filterParameters: BNNSFilterParameters? = nil) {
      self.init(function: activationFunction, axes: [], input: input, output: output, filterParameters: filterParameters)
    }
  }

  public static func applyActivation(activation: BNNS.ActivationFunction, input: BNNSNDArrayDescriptor,
                                     output: BNNSNDArrayDescriptor, batchSize: Int,
                                     filterParameters: BNNSFilterParameters? = nil) throws {
    try applyActivation(activation: activation, axes: [], input: input, output: output, batchSize: batchSize,
                        filterParameters: filterParameters)
  }
}

extension BNNS.ActivationLayer {
  convenience public init?(function activationFunction: BNNS.ActivationFunction, axes: [Int],
                           input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                           filterParameters: BNNSFilterParameters? = nil) {
    var p = BNNSLayerParametersActivation()
    p.i_desc = input
    p.o_desc = output
    p.activation = activationFunction.bnnsActivation
    p.axis_flags = _bnns_mascara(axes)
    guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerActivation(&p, $0) }) else { return nil }
    self.init(bnnsFilter: f)
  }
}

extension BNNS {
  public static func applyActivation(activation: BNNS.ActivationFunction, axes: [Int], input: BNNSNDArrayDescriptor,
                                     output: BNNSNDArrayDescriptor, batchSize: Int,
                                     filterParameters: BNNSFilterParameters? = nil) throws {
    var p = BNNSLayerParametersActivation()
    p.i_desc = input
    p.o_desc = output
    p.activation = activation.bnnsActivation
    p.axis_flags = _bnns_mascara(axes)
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSDirectApplyActivationBatch(&p, $0, batchSize, _bnns_passo(input), _bnns_passo(output)))
    }
  }
}

// MARK: - Pooling

extension BNNS {
  public enum PoolingType {
    case max(indices: UnsafeMutableBufferPointer<Int>? = nil, xDilationStride: Int = 0, yDilationStride: Int = 0)
    case unMax(indices: UnsafeMutableBufferPointer<Int>? = nil, xDilationStride: Int = 0, yDilationStride: Int = 0)
    case average(countIncludesPadding: Bool)
    case l2Norm
    case maxEx(indicesDescriptor: BNNSNDArrayDescriptor? = nil, xDilationStride: Int = 0, yDilationStride: Int = 0)
    case unMaxEx(indicesDescriptor: BNNSNDArrayDescriptor, xDilationStride: Int = 0, yDilationStride: Int = 0)

    public var bnnsPoolingFunction: BNNSPoolingFunction {
      switch self {
      case .max, .maxEx: return BNNSPoolingFunction(rawValue: 0)
      case .unMax, .unMaxEx: return BNNSPoolingFunction(rawValue: 3)
      case let .average(inclui): return BNNSPoolingFunction(rawValue: inclui ? 1 : 2)
      case .l2Norm: return BNNSPoolingFunction(rawValue: 4)
      }
    }

    internal var _dilatacao: (Int, Int) {
      switch self {
      case let .max(_, x, y), let .unMax(_, x, y): return (x, y)
      case let .maxEx(_, x, y): return (x, y)
      case let .unMaxEx(_, x, y): return (x, y)
      default: return (0, 0)
      }
    }
  }

  public class PoolingLayer: BNNS.Layer {
    internal var _tipo: BNNS.PoolingType = .l2Norm

    convenience public init?(type poolingType: BNNS.PoolingType, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?,
                             activation: BNNS.ActivationFunction, kernelSize: (width: Int, height: Int),
                             stride: (x: Int, y: Int), padding: BNNS.ConvolutionPadding,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersPooling()
      p.i_desc = input
      p.o_desc = output
      if let b = bias { p.bias = b }
      p.activation = activation.bnnsActivation
      p.pooling_function = poolingType.bnnsPoolingFunction
      p.k_width = kernelSize.width
      p.k_height = kernelSize.height
      p.x_stride = stride.x
      p.y_stride = stride.y
      let d = poolingType._dilatacao
      p.x_dilation_stride = d.0
      p.y_dilation_stride = d.1
      switch padding {
      case let .symmetric(x, y): p.x_padding = x; p.y_padding = y
      case let .asymmetric(l, r, u, b): p.pad = (l, r, u, b)
      }
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerPooling(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
      self._tipo = poolingType
    }

    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor) throws {
      guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
      let si = _bnns_passo(input), so = _bnns_passo(output)
      switch _tipo {
      case let .max(ind, _, _):
        try _bnns_ok(BNNSPoolingFilterApplyBatch(bnnsFilter, batchSize, i, si, o, so,
                                                 ind.flatMap { UnsafeMutableRawPointer($0.baseAddress)?
                                                   .assumingMemoryBound(to: size_t.self) }, so))
      case let .maxEx(d, _, _):
        if let d = d {
          try _bnns_ok(BNNSPoolingFilterApplyBatchEx(bnnsFilter, batchSize, i, si, o, so, d.data_type, d.data,
                                                     _bnns_passo(d)))
        } else {
          try _bnns_ok(BNNSFilterApplyBatch(bnnsFilter, batchSize, i, si, o, so))
        }
      default:
        try _bnns_ok(BNNSFilterApplyBatch(bnnsFilter, batchSize, i, si, o, so))
      }
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                              generatingBiasGradient biasGradient: BNNSNDArrayDescriptor? = nil) throws {
      var gi = inputGradient, go = outputGradient
      let si = _bnns_passo(input), so = _bnns_passo(output)
      try _bnns_comOpcional(biasGradient) { gb in
        switch _tipo {
        case let .max(ind, _, _), let .unMax(ind, _, _):
          let p = ind.flatMap { UnsafeRawPointer($0.baseAddress)?.assumingMemoryBound(to: size_t.self) }
          try _bnns_ok(BNNSPoolingFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, si, &gi,
                                                           _bnns_passo(inputGradient), output.data, so, &go,
                                                           _bnns_passo(outputGradient), gb, p, so))
        case let .maxEx(d, _, _):
          try _bnns_ok(BNNSPoolingFilterApplyBackwardBatchEx(bnnsFilter, batchSize, input.data, si, &gi,
                                                             _bnns_passo(inputGradient), output.data, so, &go,
                                                             _bnns_passo(outputGradient), gb,
                                                             d?.data_type ?? .int32, d?.data,
                                                             d.map(_bnns_passo) ?? 0))
        case let .unMaxEx(d, _, _):
          try _bnns_ok(BNNSPoolingFilterApplyBackwardBatchEx(bnnsFilter, batchSize, input.data, si, &gi,
                                                             _bnns_passo(inputGradient), output.data, so, &go,
                                                             _bnns_passo(outputGradient), gb, d.data_type, d.data,
                                                             _bnns_passo(d)))
        default:
          try _bnns_ok(BNNSPoolingFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, si, &gi,
                                                           _bnns_passo(inputGradient), output.data, so, &go,
                                                           _bnns_passo(outputGradient), gb, nil, 0))
        }
      }
    }
  }
}

// MARK: - Convolução e totalmente conectada

extension BNNS {
  public class ConvolutionLayer: BNNS.UnaryLayer {
    convenience public init?(type convolutionType: BNNS.ConvolutionType, input: BNNSNDArrayDescriptor,
                             weights: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             bias: BNNSNDArrayDescriptor?, padding: BNNS.ConvolutionPadding,
                             activation: BNNS.ActivationFunction, groupCount: Int, stride: (x: Int, y: Int),
                             dilationStride: (x: Int, y: Int), filterParameters: BNNSFilterParameters? = nil) {
      var p = _bnns_parametrosConvolucao(input: input, weights: weights, output: output, bias: bias, padding: padding,
                                         activation: activation, groupCount: groupCount, stride: stride,
                                         dilationStride: dilationStride)
      let f = _bnns_comParametros(filterParameters) { fp in
        convolutionType == .transposed ? BNNSFilterCreateLayerTransposedConvolution(&p, fp)
                                       : BNNSFilterCreateLayerConvolution(&p, fp)
      }
      guard let f = f else { return nil }
      self.init(bnnsFilter: f)
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                              generatingWeightsGradient weightsGradient: BNNSNDArrayDescriptor? = nil,
                              generatingBiasGradient biasGradient: BNNSNDArrayDescriptor? = nil) throws {
      var gi = inputGradient, go = outputGradient
      try _bnns_comOpcional(weightsGradient) { gw in
        try _bnns_comOpcional(biasGradient) { gb in
          try _bnns_ok(BNNSFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, _bnns_passo(input), &gi,
                                                    _bnns_passo(inputGradient), output.data, _bnns_passo(output), &go,
                                                    _bnns_passo(outputGradient), gw, gb))
        }
      }
    }
  }

  public enum ConvolutionPadding {
    case symmetric(x: Int, y: Int)
    case asymmetric(left: Int, right: Int, up: Int, down: Int)
    public static var zero: BNNS.ConvolutionPadding { .symmetric(x: 0, y: 0) }
  }

  public enum ConvolutionType {
    case standard
    case transposed
  }

  public class FullyConnectedLayer: BNNS.ConvolutionLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             weights: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?,
                             activation: BNNS.ActivationFunction, filterParameters: BNNSFilterParameters? = nil) {
      var p = _bnns_parametrosTotalmenteConectada(input: input, output: output, weights: weights, bias: bias,
                                                 activation: activation)
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerFullyConnected(&p, $0) }) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }
  }
}
extension BNNS.ConvolutionType: Equatable {}
extension BNNS.ConvolutionType: Hashable {}

internal func _bnns_parametrosConvolucao(input: BNNSNDArrayDescriptor, weights: BNNSNDArrayDescriptor,
                                         output: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?,
                                         padding: BNNS.ConvolutionPadding, activation: BNNS.ActivationFunction,
                                         groupCount: Int, stride: (x: Int, y: Int),
                                         dilationStride: (x: Int, y: Int)) -> BNNSLayerParametersConvolution {
  var p = BNNSLayerParametersConvolution()
  p.i_desc = input
  p.w_desc = weights
  p.o_desc = output
  if let b = bias { p.bias = b }
  p.activation = activation.bnnsActivation
  p.x_stride = stride.x
  p.y_stride = stride.y
  p.x_dilation_stride = dilationStride.x
  p.y_dilation_stride = dilationStride.y
  p.groups = groupCount
  switch padding {
  case let .symmetric(x, y): p.x_padding = x; p.y_padding = y
  case let .asymmetric(l, r, u, d): p.pad = (l, r, u, d)
  }
  return p
}

internal func _bnns_parametrosTotalmenteConectada(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                                                 weights: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?,
                                                 activation: BNNS.ActivationFunction) -> BNNSLayerParametersFullyConnected {
  var p = BNNSLayerParametersFullyConnected()
  p.i_desc = input
  p.w_desc = weights
  p.o_desc = output
  if let b = bias { p.bias = b }
  p.activation = activation.bnnsActivation
  return p
}

// MARK: - Normalização

extension BNNS {
  @frozen public enum LearningPhase {
    case training
    case inference
  }

  public enum NormalizationType {
    case batch(movingMean: BNNSNDArrayDescriptor?, movingVariance: BNNSNDArrayDescriptor?)
    case instance(movingMean: BNNSNDArrayDescriptor?, movingVariance: BNNSNDArrayDescriptor?)
    case layer(normalizationAxis: Int)
    case group(groupCount: Int)

    internal var _tipoFiltro: BNNSFilterType {
      switch self {
      case .batch: return BNNSFilterType(rawValue: 2)
      case .instance: return BNNSFilterType(rawValue: 3)
      case .layer: return BNNSFilterType(rawValue: 4)
      case .group: return BNNSFilterType(rawValue: 5)
      }
    }
  }

  public class NormalizationLayer: BNNS.Layer {
    convenience public init?(type normalization: BNNS.NormalizationType, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, beta: BNNSNDArrayDescriptor, gamma: BNNSNDArrayDescriptor,
                             momentum: Float = 0, epsilon: Float, activation: BNNS.ActivationFunction,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = _bnns_parametrosNormalizacao(normalization, input: input, output: output, beta: beta, gamma: gamma,
                                           momentum: momentum, epsilon: epsilon, activation: activation)
      let t = normalization._tipoFiltro
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerNormalization(t, &p, $0) }) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                      for learningPhase: BNNS.LearningPhase) throws {
      guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
      try _bnns_ok(BNNSNormalizationFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), o,
                                                     _bnns_passo(output), learningPhase == .training))
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                              generatingBetaGradient betaGradient: BNNSNDArrayDescriptor? = nil,
                              generatingGammaGradient gammaGradient: BNNSNDArrayDescriptor? = nil) throws {
      var gi = inputGradient, go = outputGradient
      try _bnns_comOpcional(betaGradient) { gb in
        try _bnns_comOpcional(gammaGradient) { gg in
          try _bnns_ok(BNNSNormalizationFilterApplyBackwardBatch(bnnsFilter, batchSize, &gi, _bnns_passo(inputGradient),
                                                                 output.data, _bnns_passo(output), &go,
                                                                 _bnns_passo(outputGradient), gb, gg))
        }
      }
    }
  }
}
extension BNNS.LearningPhase: Equatable {}
extension BNNS.LearningPhase: Hashable {}
extension BNNS.LearningPhase: Sendable {}
extension BNNS.LearningPhase: BitwiseCopyable {}

internal func _bnns_parametrosNormalizacao(_ n: BNNS.NormalizationType, input: BNNSNDArrayDescriptor,
                                           output: BNNSNDArrayDescriptor, beta: BNNSNDArrayDescriptor?,
                                           gamma: BNNSNDArrayDescriptor?, momentum: Float, epsilon: Float,
                                           activation: BNNS.ActivationFunction) -> BNNSLayerParametersNormalization {
  var p = BNNSLayerParametersNormalization()
  p.i_desc = input
  p.o_desc = output
  if let b = beta { p.beta_desc = b }
  if let g = gamma { p.gamma_desc = g }
  p.momentum = momentum
  p.epsilon = epsilon
  p.activation = activation.bnnsActivation
  switch n {
  case let .batch(m, v), let .instance(m, v):
    if let m = m { p.moving_mean_desc = m }
    if let v = v { p.moving_variance_desc = v }
  case let .layer(eixo): p.normalization_axis = eixo
  case let .group(g): p.num_groups = g
  }
  return p
}

// MARK: - Camadas fundidas

public protocol FusableLayerParameters {
}

extension BNNS {
  public class FusedLayer: BNNS.Layer {
    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                      for learningPhase: BNNS.LearningPhase) throws {
      guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
      try _bnns_ok(BNNSFusedFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), o, _bnns_passo(output),
                                             learningPhase == .training))
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                              generatingParameterGradients parameterGradients: [BNNSNDArrayDescriptor]) throws {
      var gi = inputGradient, go = outputGradient
      let lista = _BNNSListaDescritores(parameterGradients)
      try _bnns_ok(BNNSFusedFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, _bnns_passo(input), &gi,
                                                     _bnns_passo(inputGradient), output.data, _bnns_passo(output), &go,
                                                     _bnns_passo(outputGradient), lista.ponteiros))
      withExtendedLifetime(lista) {}
    }
  }

  public class FusedConvolutionNormalizationLayer: BNNS.FusedLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             convolutionWeights: BNNSNDArrayDescriptor, convolutionBias: BNNSNDArrayDescriptor?,
                             convolutionStride: (x: Int, y: Int), convolutionDilationStride: (x: Int, y: Int),
                             convolutionPadding: BNNS.ConvolutionPadding, normalization: BNNS.NormalizationType,
                             normalizationBeta: BNNSNDArrayDescriptor, normalizationGamma: BNNSNDArrayDescriptor,
                             normalizationMomentum: Float, normalizationEpsilon: Float,
                             normalizationActivation: BNNS.ActivationFunction,
                             filterParameters: BNNSFilterParameters? = nil) {
      let conv = BNNS.FusedConvolutionParameters(type: .standard, weights: convolutionWeights, bias: convolutionBias,
                                                 stride: convolutionStride, dilationStride: convolutionDilationStride,
                                                 groupSize: 1, padding: convolutionPadding)
      let norm = BNNS.FusedNormalizationParameters(type: normalization, beta: normalizationBeta,
                                                   gamma: normalizationGamma, momentum: normalizationMomentum,
                                                   epsilon: normalizationEpsilon, activation: normalizationActivation)
      guard let f = _bnns_criaFundida(entradas: [input], output: output, [conv, norm], filterParameters) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }
  }

  public class FusedFullyConnectedNormalizationLayer: BNNS.FusedLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             fullyConnectedWeights: BNNSNDArrayDescriptor, fullyConnectedBias: BNNSNDArrayDescriptor?,
                             normalization: BNNS.NormalizationType, normalizationBeta: BNNSNDArrayDescriptor,
                             normalizationGamma: BNNSNDArrayDescriptor, normalizationMomentum: Float,
                             normalizationEpsilon: Float, normalizationActivation: BNNS.ActivationFunction,
                             filterParameters: BNNSFilterParameters? = nil) {
      let fc = BNNS.FusedFullyConnectedParameters(weights: fullyConnectedWeights, bias: fullyConnectedBias)
      let norm = BNNS.FusedNormalizationParameters(type: normalization, beta: normalizationBeta,
                                                   gamma: normalizationGamma, momentum: normalizationMomentum,
                                                   epsilon: normalizationEpsilon, activation: normalizationActivation)
      guard let f = _bnns_criaFundida(entradas: [input], output: output, [fc, norm], filterParameters) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }
  }

  public class FusedParametersLayer: BNNS.FusedLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             fusedLayerParameters: [any FusableLayerParameters],
                             filterParameters: BNNSFilterParameters? = nil) {
      guard let f = _bnns_criaFundida(entradas: [input], output: output, fusedLayerParameters, filterParameters) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }
  }

  public struct FusedConvolutionParameters: FusableLayerParameters {
    public init(type: BNNS.ConvolutionType, weights: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?,
                stride: (x: Int, y: Int), dilationStride: (x: Int, y: Int), groupSize: Int,
                padding: BNNS.ConvolutionPadding) {
      self.type = type
      self.weights = weights
      self.bias = bias
      self.stride = stride
      self.dilationStride = dilationStride
      self.groupSize = groupSize
      self.padding = padding
    }
    public var type: BNNS.ConvolutionType
    public var weights: BNNSNDArrayDescriptor
    public var bias: BNNSNDArrayDescriptor?
    public var stride: (x: Int, y: Int)
    public var dilationStride: (x: Int, y: Int)
    public var groupSize: Int
    public var padding: BNNS.ConvolutionPadding
  }

  public struct FusedFullyConnectedParameters: FusableLayerParameters {
    public init(weights: BNNSNDArrayDescriptor, bias: BNNSNDArrayDescriptor?) {
      self.weights = weights
      self.bias = bias
    }
    public var weights: BNNSNDArrayDescriptor
    public var bias: BNNSNDArrayDescriptor?
  }

  public struct FusedNormalizationParameters: FusableLayerParameters {
    public init(type: BNNS.NormalizationType, beta: BNNSNDArrayDescriptor? = nil, gamma: BNNSNDArrayDescriptor? = nil,
                momentum: Float = 0, epsilon: Float, activation: BNNS.ActivationFunction) {
      self.type = type
      self.beta = beta
      self.gamma = gamma
      self.momentum = momentum
      self.epsilon = epsilon
      self.activation = activation
    }
    public var type: BNNS.NormalizationType
    public var beta: BNNSNDArrayDescriptor?
    public var gamma: BNNSNDArrayDescriptor?
    public var momentum: Float
    public var epsilon: Float
    public var activation: BNNS.ActivationFunction
  }

  public struct FusedQuantizationParameters: FusableLayerParameters {
    public init(scale: BNNSNDArrayDescriptor?, bias: BNNSNDArrayDescriptor?) {
      self.axis = nil
      self.scale = scale
      self.bias = bias
    }
    public var axis: Int?
    public var scale: BNNSNDArrayDescriptor?
    public var bias: BNNSNDArrayDescriptor?
  }

  public struct FusedDequantizationParameters: FusableLayerParameters {
    public init(scale: BNNSNDArrayDescriptor?, bias: BNNSNDArrayDescriptor?) {
      self.axis = nil
      self.scale = scale
      self.bias = bias
    }
    public var axis: Int?
    public var scale: BNNSNDArrayDescriptor?
    public var bias: BNNSNDArrayDescriptor?
  }

  public struct FusedUnaryArithmeticParameters: FusableLayerParameters {
    public var inputDescriptorType: BNNS.DescriptorType
    public var outputDescriptorType: BNNS.DescriptorType
    public var function: BNNS.ArithmeticUnaryFunction
    public init(inputDescriptorType: BNNS.DescriptorType, outputDescriptorType: BNNS.DescriptorType,
                function: BNNS.ArithmeticUnaryFunction) {
      self.inputDescriptorType = inputDescriptorType
      self.outputDescriptorType = outputDescriptorType
      self.function = function
    }
  }

  public struct FusedBinaryArithmeticParameters: FusableLayerParameters {
    public var inputADescriptorType: BNNS.DescriptorType
    public var inputBDescriptorType: BNNS.DescriptorType
    public var outputDescriptorType: BNNS.DescriptorType
    public var function: BNNS.ArithmeticBinaryFunction
    public init(inputADescriptorType: BNNS.DescriptorType, inputBDescriptorType: BNNS.DescriptorType,
                outputDescriptorType: BNNS.DescriptorType, function: BNNS.ArithmeticBinaryFunction) {
      self.inputADescriptorType = inputADescriptorType
      self.inputBDescriptorType = inputBDescriptorType
      self.outputDescriptorType = outputDescriptorType
      self.function = function
    }
  }

  public struct FusedTernaryArithmeticParameters: FusableLayerParameters {
    public var inputADescriptorType: BNNS.DescriptorType
    public var inputBDescriptorType: BNNS.DescriptorType
    public var inputCDescriptorType: BNNS.DescriptorType
    public var outputDescriptorType: BNNS.DescriptorType
    public var function: BNNS.ArithmeticTernaryFunction
    public init(inputADescriptorType: BNNS.DescriptorType, inputBDescriptorType: BNNS.DescriptorType,
                inputCDescriptorType: BNNS.DescriptorType, outputDescriptorType: BNNS.DescriptorType,
                function: BNNS.ArithmeticTernaryFunction) {
      self.inputADescriptorType = inputADescriptorType
      self.inputBDescriptorType = inputBDescriptorType
      self.inputCDescriptorType = inputCDescriptorType
      self.outputDescriptorType = outputDescriptorType
      self.function = function
    }
  }
}

extension BNNS.FusedParametersLayer {
  convenience public init?(inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                           fusedLayerParameters: [any FusableLayerParameters],
                           filterParameters: BNNSFilterParameters? = nil) {
    guard let f = _bnns_criaFundida(entradas: [inputA, inputB], output: output, fusedLayerParameters,
                                    filterParameters) else { return nil }
    self.init(bnnsFilter: f)
  }

  public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                    output: BNNSNDArrayDescriptor, for learningPhase: BNNS.LearningPhase) throws {
    try _bnns_aplicaFundidaMulti(bnnsFilter, batchSize, [inputA, inputB], output, learningPhase)
  }

  public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                            output: BNNSNDArrayDescriptor, outputGradient: BNNSNDArrayDescriptor,
                            generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                            generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor,
                            generatingParameterGradients parameterGradients: [BNNSNDArrayDescriptor]) throws {
    try _bnns_retroFundidaMulti(bnnsFilter, batchSize, [inputA, inputB], [inputAGradient, inputBGradient], output,
                                outputGradient, parameterGradients)
  }
}

extension BNNS.FusedParametersLayer {
  convenience public init?(inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor, inputC: BNNSNDArrayDescriptor,
                           output: BNNSNDArrayDescriptor, fusedLayerParameters: [any FusableLayerParameters],
                           filterParameters: BNNSFilterParameters? = nil) {
    guard let f = _bnns_criaFundida(entradas: [inputA, inputB, inputC], output: output, fusedLayerParameters,
                                    filterParameters) else { return nil }
    self.init(bnnsFilter: f)
  }

  public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                    inputC: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                    for learningPhase: BNNS.LearningPhase) throws {
    try _bnns_aplicaFundidaMulti(bnnsFilter, batchSize, [inputA, inputB, inputC], output, learningPhase)
  }

  public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                            inputC: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                            outputGradient: BNNSNDArrayDescriptor,
                            generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                            generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor,
                            generatingInputCGradient inputCGradient: BNNSNDArrayDescriptor,
                            generatingParameterGradients parameterGradients: [BNNSNDArrayDescriptor]) throws {
    try _bnns_retroFundidaMulti(bnnsFilter, batchSize, [inputA, inputB, inputC],
                                [inputAGradient, inputBGradient, inputCGradient], output, outputGradient,
                                parameterGradients)
  }
}

internal func _bnns_aplicaFundidaMulti(_ f: BNNSFilter, _ lote: Int, _ entradas: [BNNSNDArrayDescriptor],
                                       _ output: BNNSNDArrayDescriptor, _ fase: BNNS.LearningPhase) throws {
  guard let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
  var ptrs: [UnsafeRawPointer?] = entradas.map { $0.data.map { UnsafeRawPointer($0) } }
  if ptrs.contains(where: { $0 == nil }) { throw BNNS.Error.arrayDescriptorInvalidData }
  var passos: [size_t] = entradas.map { _bnns_passo($0) }
  try ptrs.withUnsafeMutableBufferPointer { pp in
    try passos.withUnsafeMutableBufferPointer { ps in
      try pp.withMemoryRebound(to: UnsafeRawPointer.self) { pr in
        try _bnns_ok(BNNSFusedFilterApplyMultiInputBatch(f, lote, entradas.count, pr.baseAddress!, ps.baseAddress!, o,
                                                         _bnns_passo(output), fase == .training))
      }
    }
  }
}

internal func _bnns_retroFundidaMulti(_ f: BNNSFilter, _ lote: Int, _ entradas: [BNNSNDArrayDescriptor],
                                      _ gradientes: [BNNSNDArrayDescriptor], _ output: BNNSNDArrayDescriptor,
                                      _ outputGradient: BNNSNDArrayDescriptor,
                                      _ parametros: [BNNSNDArrayDescriptor]) throws {
  var ptrs: [UnsafeRawPointer?] = entradas.map { $0.data.map { UnsafeRawPointer($0) } }
  var passos: [size_t] = entradas.map { _bnns_passo($0) }
  let gs = _BNNSListaDescritores(gradientes)
  var passosG: [size_t] = gradientes.map { _bnns_passo($0) }
  let ps = _BNNSListaDescritores(parametros)
  var go = outputGradient
  try ptrs.withUnsafeMutableBufferPointer { pp in
    try passos.withUnsafeMutableBufferPointer { pa in
      try passosG.withUnsafeMutableBufferPointer { pg in
        try gs.ponteiros.withMemoryRebound(to: UnsafeMutablePointer<BNNSNDArrayDescriptor>.self,
                                           capacity: gs.n) { gp in
          try _bnns_ok(BNNSFusedFilterApplyBackwardMultiInputBatch(
            f, lote, entradas.count, pp.baseAddress, pa.baseAddress, gp, pg.baseAddress!, output.data,
            _bnns_passo(output), &go, _bnns_passo(outputGradient), ps.ponteiros))
        }
      }
    }
  }
  withExtendedLifetime((gs, ps)) {}
}

/// Monta os parâmetros C de cada camada da fusão (a saída intermediária tem a forma da saída final, como o
/// BNNSFilterCreateFusedLayer pede) e cria o filtro. Combinação que o motor não aceita devolve nil.
internal func _bnns_criaFundida(entradas: [BNNSNDArrayDescriptor], output: BNNSNDArrayDescriptor,
                                _ camadas: [any FusableLayerParameters],
                                _ fp: BNNSFilterParameters?) -> BNNSFilter? {
  guard camadas.count == 2 else { return nil }
  var tipos: [BNNSFilterType] = []
  var blocos: [UnsafeMutableRawPointer] = []
  var extras: [UnsafeMutableRawPointer] = []
  defer {
    for b in blocos { b.deallocate() }
    for e in extras { e.deallocate() }
  }
  func guarda<T>(_ v: T) -> UnsafeMutableRawPointer {
    let p = UnsafeMutablePointer<T>.allocate(capacity: 1)
    p.initialize(to: v)
    return UnsafeMutableRawPointer(p)
  }
  for (k, c) in camadas.enumerated() {
    let entrada = k == 0 ? entradas[0] : output
    if let x = c as? BNNS.FusedConvolutionParameters {
      var p = _bnns_parametrosConvolucao(input: entrada, weights: x.weights, output: output, bias: x.bias,
                                         padding: x.padding, activation: .identity, groupCount: x.groupSize,
                                         stride: x.stride, dilationStride: x.dilationStride)
      if p.groups == 0 { p.groups = 1 }
      tipos.append(BNNSFilterType(rawValue: x.type == .transposed ? 6 : 0))
      blocos.append(guarda(p))
    } else if let x = c as? BNNS.FusedFullyConnectedParameters {
      tipos.append(BNNSFilterType(rawValue: 1))
      blocos.append(guarda(_bnns_parametrosTotalmenteConectada(input: entrada, output: output, weights: x.weights,
                                                               bias: x.bias, activation: .identity)))
    } else if let x = c as? BNNS.FusedNormalizationParameters {
      tipos.append(x.type._tipoFiltro)
      blocos.append(guarda(_bnns_parametrosNormalizacao(x.type, input: entrada, output: output, beta: x.beta,
                                                        gamma: x.gamma, momentum: x.momentum, epsilon: x.epsilon,
                                                        activation: x.activation)))
    } else if let x = c as? BNNS.FusedQuantizationParameters {
      tipos.append(BNNSFilterType(rawValue: 7))
      blocos.append(guarda(_bnns_parametrosQuantizacao(0, entrada, output, x.axis, x.scale, x.bias)))
    } else if let x = c as? BNNS.FusedDequantizationParameters {
      tipos.append(BNNSFilterType(rawValue: 7))
      blocos.append(guarda(_bnns_parametrosQuantizacao(1, entrada, output, x.axis, x.scale, x.bias)))
    } else if let x = c as? BNNS.FusedUnaryArithmeticParameters {
      var u = BNNSArithmeticUnary()
      u.in = entrada; u.in_type = x.inputDescriptorType.bnnsDescriptorType
      u.out = output; u.out_type = x.outputDescriptorType.bnnsDescriptorType
      let campos = guarda(u); extras.append(campos)
      let p = BNNSLayerParametersArithmetic(arithmetic_function: x.function.bnnsArithmeticFunction,
                                            arithmetic_function_fields: campos,
                                            activation: BNNSActivation(function: .identity))
      tipos.append(BNNSFilterType(rawValue: 8))
      blocos.append(guarda(p))
    } else if let x = c as? BNNS.FusedBinaryArithmeticParameters {
      guard entradas.count >= 2 else { return nil }
      var b = BNNSArithmeticBinary()
      b.in1 = entradas[0]; b.in1_type = x.inputADescriptorType.bnnsDescriptorType
      b.in2 = entradas[1]; b.in2_type = x.inputBDescriptorType.bnnsDescriptorType
      b.out = output; b.out_type = x.outputDescriptorType.bnnsDescriptorType
      let campos = guarda(b); extras.append(campos)
      let p = BNNSLayerParametersArithmetic(arithmetic_function: x.function.bnnsArithmeticFunction,
                                            arithmetic_function_fields: campos,
                                            activation: BNNSActivation(function: .identity))
      tipos.append(BNNSFilterType(rawValue: 8))
      blocos.append(guarda(p))
    } else if let x = c as? BNNS.FusedTernaryArithmeticParameters {
      guard entradas.count >= 3 else { return nil }
      var t = BNNSArithmeticTernary()
      t.in1 = entradas[0]; t.in1_type = x.inputADescriptorType.bnnsDescriptorType
      t.in2 = entradas[1]; t.in2_type = x.inputBDescriptorType.bnnsDescriptorType
      t.in3 = entradas[2]; t.in3_type = x.inputCDescriptorType.bnnsDescriptorType
      t.out = output; t.out_type = x.outputDescriptorType.bnnsDescriptorType
      let campos = guarda(t); extras.append(campos)
      let p = BNNSLayerParametersArithmetic(arithmetic_function: x.function.bnnsArithmeticFunction,
                                            arithmetic_function_fields: campos,
                                            activation: BNNSActivation(function: .identity))
      tipos.append(BNNSFilterType(rawValue: 8))
      blocos.append(guarda(p))
    } else {
      return nil
    }
  }
  var ponteiros: [UnsafeRawPointer?] = blocos.map { UnsafeRawPointer($0) }
  return tipos.withUnsafeBufferPointer { t in
    ponteiros.withUnsafeMutableBufferPointer { pp in
      pp.withMemoryRebound(to: UnsafeRawPointer.self) { pr in
        _bnns_comParametros(fp) { BNNSFilterCreateFusedLayer(camadas.count, t.baseAddress!, pr.baseAddress!, $0) }
      }
    }
  }
}

internal func _bnns_parametrosQuantizacao(_ funcao: UInt32, _ i: BNNSNDArrayDescriptor, _ o: BNNSNDArrayDescriptor,
                                          _ eixo: Int?, _ escala: BNNSNDArrayDescriptor?,
                                          _ bias: BNNSNDArrayDescriptor?) -> BNNSLayerParametersQuantization {
  var p = BNNSLayerParametersQuantization()
  p.function = BNNSQuantizerFunction(rawValue: funcao)
  p.i_desc = i
  p.o_desc = o
  if let e = eixo { p.axis_mask = 1 << e }
  if let s = escala { p.scale = s }
  if let b = bias { p.bias = b }
  return p
}

// MARK: - Aritmética

extension BNNS {
  public enum DescriptorType {
    case constant
    case sample
    case parameter

    internal var bnnsDescriptorType: BNNSDescriptorType {
      switch self {
      case .constant: return BNNSDescriptorType(rawValue: 0)
      case .sample: return BNNSDescriptorType(rawValue: 1)
      case .parameter: return BNNSDescriptorType(rawValue: 2)
      }
    }
  }

  public enum ArithmeticUnaryFunction: CaseIterable {
    case squareRoot
    case reciprocalSquareRoot
    case floor
    case ceil
    case round
    case sin
    case cos
    case tan
    case asin
    case acos
    case atan
    case sinh
    case cosh
    case tanh
    case asinh
    case acosh
    case atanh
    case exp
    case exp2
    case log
    case log2
    case abs
    case sign
    case negate
    case reciprocal
    case square
    case erf

    public var bnnsArithmeticFunction: BNNSArithmeticFunction {
      let v: UInt32
      switch self {
      case .squareRoot: v = 4
      case .reciprocalSquareRoot: v = 5
      case .ceil: v = 6
      case .floor: v = 7
      case .round: v = 8
      case .sin: v = 9
      case .cos: v = 10
      case .tan: v = 11
      case .asin: v = 12
      case .acos: v = 13
      case .atan: v = 14
      case .sinh: v = 15
      case .cosh: v = 16
      case .tanh: v = 17
      case .asinh: v = 18
      case .acosh: v = 19
      case .atanh: v = 20
      case .exp: v = 22
      case .exp2: v = 23
      case .log: v = 24
      case .log2: v = 25
      case .abs: v = 32
      case .sign: v = 33
      case .negate: v = 34
      case .reciprocal: v = 35
      case .square: v = 36
      case .erf: v = 40
      }
      return BNNSArithmeticFunction(rawValue: v)
    }

    public static var allCases: [BNNS.ArithmeticUnaryFunction] {
      [.squareRoot, .reciprocalSquareRoot, .floor, .ceil, .round, .sin, .cos, .tan, .asin, .acos, .atan, .sinh,
       .cosh, .tanh, .asinh, .acosh, .atanh, .exp, .exp2, .log, .log2, .abs, .sign, .negate, .reciprocal, .square,
       .erf]
    }
  }

  public enum ArithmeticBinaryFunction: CaseIterable {
    case add
    case subtract
    case multiply
    case multiplyNoNaN
    case divide
    case divideNoNaN
    case pow
    case max
    case min
    case flooringDivide
    case truncatingDivide
    case truncatingRemainder

    internal var bnnsArithmeticFunction: BNNSArithmeticFunction {
      let v: UInt32
      switch self {
      case .add: v = 0
      case .subtract: v = 1
      case .multiply: v = 2
      case .multiplyNoNaN: v = 26
      case .divide: v = 3
      case .divideNoNaN: v = 27
      case .pow: v = 21
      case .max: v = 30
      case .min: v = 29
      case .flooringDivide: v = 37
      case .truncatingDivide: v = 38
      case .truncatingRemainder: v = 39
      }
      return BNNSArithmeticFunction(rawValue: v)
    }

    public static var allCases: [BNNS.ArithmeticBinaryFunction] {
      [.add, .subtract, .multiply, .multiplyNoNaN, .divide, .divideNoNaN, .pow, .max, .min, .flooringDivide,
       .truncatingDivide, .truncatingRemainder]
    }
  }

  public enum ArithmeticTernaryFunction {
    case multiplyAdd
    public var bnnsArithmeticFunction: BNNSArithmeticFunction { BNNSArithmeticFunction(rawValue: 28) }
  }

  public class UnaryArithmeticLayer: BNNS.Layer {
    convenience public init?(input: BNNSNDArrayDescriptor, inputDescriptorType: BNNS.DescriptorType,
                             output: BNNSNDArrayDescriptor, outputDescriptorType: BNNS.DescriptorType,
                             function: BNNS.ArithmeticUnaryFunction, activation: BNNS.ActivationFunction = .identity,
                             filterParameters: BNNSFilterParameters? = nil) {
      var u = BNNSArithmeticUnary()
      u.in = input; u.in_type = inputDescriptorType.bnnsDescriptorType
      u.out = output; u.out_type = outputDescriptorType.bnnsDescriptorType
      let f: BNNSFilter? = withUnsafeMutablePointer(to: &u) { campos in
        var p = BNNSLayerParametersArithmetic(arithmetic_function: function.bnnsArithmeticFunction,
                                              arithmetic_function_fields: UnsafeMutableRawPointer(campos),
                                              activation: activation.bnnsActivation)
        return _bnns_comParametros(filterParameters) { BNNSFilterCreateLayerArithmetic(&p, $0) }
      }
      guard let f = f else { return nil }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor) throws {
      try _bnns_aplicaAritmetica(bnnsFilter, batchSize, [input], output)
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor) throws {
      try _bnns_retroAritmetica(bnnsFilter, batchSize, [input], [inputGradient], output, outputGradient)
    }
  }

  public class BinaryArithmeticLayer: BNNS.Layer {
    convenience public init?(inputA: BNNSNDArrayDescriptor, inputADescriptorType: BNNS.DescriptorType,
                             inputB: BNNSNDArrayDescriptor, inputBDescriptorType: BNNS.DescriptorType,
                             output: BNNSNDArrayDescriptor, outputDescriptorType: BNNS.DescriptorType,
                             function: BNNS.ArithmeticBinaryFunction, activation: BNNS.ActivationFunction = .identity,
                             filterParameters: BNNSFilterParameters? = nil) {
      var b = BNNSArithmeticBinary()
      b.in1 = inputA; b.in1_type = inputADescriptorType.bnnsDescriptorType
      b.in2 = inputB; b.in2_type = inputBDescriptorType.bnnsDescriptorType
      b.out = output; b.out_type = outputDescriptorType.bnnsDescriptorType
      let f: BNNSFilter? = withUnsafeMutablePointer(to: &b) { campos in
        var p = BNNSLayerParametersArithmetic(arithmetic_function: function.bnnsArithmeticFunction,
                                              arithmetic_function_fields: UnsafeMutableRawPointer(campos),
                                              activation: activation.bnnsActivation)
        return _bnns_comParametros(filterParameters) { BNNSFilterCreateLayerArithmetic(&p, $0) }
      }
      guard let f = f else { return nil }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                      output: BNNSNDArrayDescriptor) throws {
      try _bnns_aplicaAritmetica(bnnsFilter, batchSize, [inputA, inputB], output)
    }

    public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                              output: BNNSNDArrayDescriptor, outputGradient: BNNSNDArrayDescriptor,
                              generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                              generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor) throws {
      try _bnns_retroAritmetica(bnnsFilter, batchSize, [inputA, inputB], [inputAGradient, inputBGradient], output,
                                outputGradient)
    }
  }

  public class TernaryArithmeticLayer: BNNS.Layer {
    convenience public init?(inputA: BNNSNDArrayDescriptor, inputADescriptorType: BNNS.DescriptorType,
                             inputB: BNNSNDArrayDescriptor, inputBDescriptorType: BNNS.DescriptorType,
                             inputC: BNNSNDArrayDescriptor, inputCDescriptorType: BNNS.DescriptorType,
                             output: BNNSNDArrayDescriptor, outputDescriptorType: BNNS.DescriptorType,
                             function: BNNS.ArithmeticTernaryFunction, activation: BNNS.ActivationFunction = .identity,
                             filterParameters: BNNSFilterParameters? = nil) {
      var t = BNNSArithmeticTernary()
      t.in1 = inputA; t.in1_type = inputADescriptorType.bnnsDescriptorType
      t.in2 = inputB; t.in2_type = inputBDescriptorType.bnnsDescriptorType
      t.in3 = inputC; t.in3_type = inputCDescriptorType.bnnsDescriptorType
      t.out = output; t.out_type = outputDescriptorType.bnnsDescriptorType
      let f: BNNSFilter? = withUnsafeMutablePointer(to: &t) { campos in
        var p = BNNSLayerParametersArithmetic(arithmetic_function: function.bnnsArithmeticFunction,
                                              arithmetic_function_fields: UnsafeMutableRawPointer(campos),
                                              activation: activation.bnnsActivation)
        return _bnns_comParametros(filterParameters) { BNNSFilterCreateLayerArithmetic(&p, $0) }
      }
      guard let f = f else { return nil }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                      inputC: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor) throws {
      try _bnns_aplicaAritmetica(bnnsFilter, batchSize, [inputA, inputB, inputC], output)
    }

    public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                              inputC: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                              generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor,
                              generatingInputCGradient inputCGradient: BNNSNDArrayDescriptor) throws {
      try _bnns_retroAritmetica(bnnsFilter, batchSize, [inputA, inputB, inputC],
                                [inputAGradient, inputBGradient, inputCGradient], output, outputGradient)
    }
  }
}
extension BNNS.DescriptorType: Equatable {}
extension BNNS.DescriptorType: Hashable {}
extension BNNS.ArithmeticUnaryFunction: Equatable {}
extension BNNS.ArithmeticUnaryFunction: Hashable {}
extension BNNS.ArithmeticBinaryFunction: Equatable {}
extension BNNS.ArithmeticBinaryFunction: Hashable {}
extension BNNS.ArithmeticTernaryFunction: Equatable {}
extension BNNS.ArithmeticTernaryFunction: Hashable {}

internal func _bnns_aplicaAritmetica(_ f: BNNSFilter, _ lote: Int, _ entradas: [BNNSNDArrayDescriptor],
                                     _ output: BNNSNDArrayDescriptor) throws {
  guard let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
  var ptrs: [UnsafeRawPointer?] = entradas.map { $0.data.map { UnsafeRawPointer($0) } }
  if ptrs.contains(where: { $0 == nil }) { throw BNNS.Error.arrayDescriptorInvalidData }
  var passos: [size_t] = entradas.map { _bnns_passo($0) }
  try ptrs.withUnsafeMutableBufferPointer { pp in
    try passos.withUnsafeMutableBufferPointer { ps in
      try pp.withMemoryRebound(to: UnsafeRawPointer.self) { pr in
        try _bnns_ok(BNNSArithmeticFilterApplyBatch(f, lote, entradas.count, pr.baseAddress!, ps.baseAddress!, o,
                                                    _bnns_passo(output)))
      }
    }
  }
}

internal func _bnns_retroAritmetica(_ f: BNNSFilter, _ lote: Int, _ entradas: [BNNSNDArrayDescriptor],
                                    _ gradientes: [BNNSNDArrayDescriptor], _ output: BNNSNDArrayDescriptor,
                                    _ outputGradient: BNNSNDArrayDescriptor) throws {
  var ptrs: [UnsafeRawPointer?] = entradas.map { $0.data.map { UnsafeRawPointer($0) } }
  var passos: [size_t] = entradas.map { _bnns_passo($0) }
  let gs = _BNNSListaDescritores(gradientes)
  var passosG: [size_t] = gradientes.map { _bnns_passo($0) }
  var go = outputGradient
  try ptrs.withUnsafeMutableBufferPointer { pp in
    try passos.withUnsafeMutableBufferPointer { pa in
      try passosG.withUnsafeMutableBufferPointer { pg in
        try gs.ponteiros.withMemoryRebound(to: UnsafeMutablePointer<BNNSNDArrayDescriptor>.self,
                                           capacity: gs.n) { gp in
          try _bnns_ok(BNNSArithmeticFilterApplyBackwardBatch(f, lote, entradas.count, pp.baseAddress, pa.baseAddress,
                                                              gp, pg.baseAddress!, output.data, _bnns_passo(output),
                                                              &go, _bnns_passo(outputGradient)))
        }
      }
    }
  }
  withExtendedLifetime(gs) {}
}

// MARK: - Dropout, embedding, permutação, Gram, redimensionamento, padding

extension BNNS {
  public class DropoutLayer: BNNS.UnaryLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, rate: Float, seed: UInt32,
                             control: UInt8, filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersDropout()
      p.i_desc = input
      p.o_desc = output
      p.rate = rate
      p.seed = seed
      p.control = control
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerDropout(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
    }
  }

  public class EmbeddingLayer: BNNS.Layer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             dictionary: BNNSNDArrayDescriptor, paddingIndex: Int, maximumNorm: Float,
                             normType: BNNS.Norm, scalesGradientByFrequency: Bool,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersEmbedding()
      p.flags = BNNSEmbeddingFlags(rawValue: scalesGradientByFrequency ? 1 : 0)
      p.i_desc = input
      p.o_desc = output
      p.dictionary = dictionary
      p.padding_idx = paddingIndex
      p.max_norm = maximumNorm
      p.norm_type = normType.rawValue
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerEmbedding(&p, $0) }) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor) throws {
      guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
      try _bnns_ok(BNNSFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), o, _bnns_passo(output)))
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingWeightsGradient weightsGradient: BNNSNDArrayDescriptor) throws {
      var go = outputGradient, gw = weightsGradient
      try _bnns_ok(BNNSFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, _bnns_passo(input), nil, 0,
                                                output.data, _bnns_passo(output), &go, _bnns_passo(outputGradient),
                                                &gw, nil))
    }
  }

  public class PermuteLayer: BNNS.UnaryLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, permutation: [Int],
                             filterParameters: BNNSFilterParameters? = nil) {
      guard permutation.count <= 8 else { return nil }
      var p = BNNSLayerParametersPermute()
      p.i_desc = input
      p.o_desc = output
      p.permutation = _bnns_tupla8(permutation)
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerPermute(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
    }
  }

  public class GramLayer: BNNS.UnaryLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, alpha: Float,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersGram()
      p.alpha = alpha
      p.i_desc = input
      p.o_desc = output
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerGram(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
    }
  }

  public enum InterpolationMethod {
    case linear
    case nearestNeighbor
  }

  public class ResizeLayer: BNNS.UnaryLayer {
    convenience public init?(interpolationMethod: BNNS.InterpolationMethod, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, alignsCorners: Bool,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersResize()
      p.method = BNNSInterpolationMethod(rawValue: interpolationMethod == .linear ? 1 : 0)
      p.i_desc = input
      p.o_desc = output
      p.align_corners = alignsCorners
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerResize(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
    }
  }

  public enum PaddingMode {
    case constantBitPattern(UInt32)
    case constantScalar(Float)
    case reflect
    case symmetric

    public var bnnsPaddingMode: BNNSPaddingMode {
      switch self {
      case .constantBitPattern, .constantScalar: return BNNSPaddingMode(rawValue: 0)
      case .reflect: return BNNSPaddingMode(rawValue: 1)
      case .symmetric: return BNNSPaddingMode(rawValue: 2)
      }
    }

    public var paddingBitPattern: UInt32 {
      switch self {
      case let .constantBitPattern(b): return b
      case let .constantScalar(x): return x.bitPattern
      case .reflect, .symmetric: return 0
      }
    }
  }

  public class PaddingLayer: BNNS.UnaryLayer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, mode: BNNS.PaddingMode,
                             size: [(x: Int, y: Int)], filterParameters: BNNSFilterParameters? = nil) {
      guard size.count <= 8 else { return nil }
      var p = BNNSLayerParametersPadding()
      p.i_desc = input
      p.o_desc = output
      p.padding_mode = mode.bnnsPaddingMode
      p.padding_value = mode.paddingBitPattern
      withUnsafeMutableBytes(of: &p.padding_size) { b in
        let t = b.bindMemory(to: size_t.self)
        for (i, par) in size.enumerated() {
          t[2 * i] = size_t(par.x)
          t[2 * i + 1] = size_t(par.y)
        }
      }
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerPadding(&p, $0) }) else { return nil }
      self.init(bnnsFilter: f)
    }
  }
}
extension BNNS.InterpolationMethod: Equatable {}
extension BNNS.InterpolationMethod: Hashable {}

// MARK: - Perda

extension BNNS {
  public enum LossFunction {
    public struct YoloParameters {
      public init(huberDelta: Float, gridColumnCount: Int, gridRowsCount: Int, anchorBoxCount: Int, anchorBoxSize: Int,
                  rescore: Bool, xyScale: Float, whScale: Float, objectScale: Float, noObjectScale: Float,
                  classificationScale: Float, objectMinimumIoU: Float, noObjectMaximumIoU: Float,
                  anchorsData: UnsafeMutablePointer<Float>) {
        self.huberDelta = huberDelta
        self.gridColumnCount = gridColumnCount
        self.gridRowsCount = gridRowsCount
        self.anchorBoxCount = anchorBoxCount
        self.anchorBoxSize = anchorBoxSize
        self.rescore = rescore
        self.xyScale = xyScale
        self.whScale = whScale
        self.objectScale = objectScale
        self.noObjectScale = noObjectScale
        self.classificationScale = classificationScale
        self.objectMinimumIoU = objectMinimumIoU
        self.noObjectMaximumIoU = noObjectMaximumIoU
        self.anchorsData = anchorsData
      }
      public let huberDelta: Float
      public let gridColumnCount: Int
      public let gridRowsCount: Int
      public let anchorBoxCount: Int
      public let anchorBoxSize: Int
      public let rescore: Bool
      public let xyScale: Float
      public let whScale: Float
      public let objectScale: Float
      public let noObjectScale: Float
      public let classificationScale: Float
      public let objectMinimumIoU: Float
      public let noObjectMaximumIoU: Float
      public let anchorsData: UnsafeMutablePointer<Float>
    }

    case softmaxCrossEntropy(labelSmoothing: Float)
    case sigmoidCrossEntropy(labelSmoothing: Float)
    case huber(huberDelta: Float)
    case yolo(parameters: BNNS.LossFunction.YoloParameters)
    case meanSquareError
    case log
    case cosineDistance
    case hinge
    case meanAbsoluteError
    case categoricalCrossEntropy

    public var bnnsLossFunction: BNNSLossFunction {
      switch self {
      case .softmaxCrossEntropy: return BNNSLossFunction(rawValue: 1)
      case .sigmoidCrossEntropy: return BNNSLossFunction(rawValue: 2)
      case .meanSquareError: return BNNSLossFunction(rawValue: 3)
      case .huber: return BNNSLossFunction(rawValue: 4)
      case .yolo: return BNNSLossFunction(rawValue: 5)
      case .log: return BNNSLossFunction(rawValue: 6)
      case .cosineDistance: return BNNSLossFunction(rawValue: 7)
      case .hinge: return BNNSLossFunction(rawValue: 8)
      case .meanAbsoluteError: return BNNSLossFunction(rawValue: 9)
      case .categoricalCrossEntropy: return BNNSLossFunction(rawValue: 10)
      }
    }
  }

  public enum LossReduction {
    case none
    case sum
    case weightedMean
    case reductionMean
    case zeroWeightMean

    public var bnnsLossReductionFunction: BNNSLossReductionFunction {
      switch self {
      case .none: return BNNSLossReductionFunction(rawValue: 0)
      case .sum: return BNNSLossReductionFunction(rawValue: 1)
      case .weightedMean: return BNNSLossReductionFunction(rawValue: 2)
      case .reductionMean: return BNNSLossReductionFunction(rawValue: 3)
      case .zeroWeightMean: return BNNSLossReductionFunction(rawValue: 4)
      }
    }
  }

  public class LossLayer: BNNS.Layer {
    convenience public init?(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                             lossFunction: BNNS.LossFunction, lossReduction: BNNS.LossReduction,
                             filterParameters: BNNSFilterParameters? = nil) {
      let fn = lossFunction.bnnsLossFunction, red = lossReduction.bnnsLossReductionFunction
      func cria<T>(_ v: inout T) -> BNNSFilter? {
        _bnns_comParametros(filterParameters) { fp in withUnsafePointer(to: &v) { BNNSFilterCreateLayerLoss($0, fp) } }
      }
      let f: BNNSFilter?
      switch lossFunction {
      case let .softmaxCrossEntropy(s):
        var p = BNNSLayerParametersLossSoftmaxCrossEntropy(function: fn, i_desc: input, o_desc: output, reduction: red,
                                                           label_smooth: s)
        f = cria(&p)
      case let .sigmoidCrossEntropy(s):
        var p = BNNSLayerParametersLossSigmoidCrossEntropy(function: fn, i_desc: input, o_desc: output, reduction: red,
                                                           label_smooth: s)
        f = cria(&p)
      case let .huber(d):
        var p = BNNSLayerParametersLossHuber(function: fn, i_desc: input, o_desc: output, reduction: red, huber_delta: d)
        f = cria(&p)
      case let .yolo(y):
        var p = BNNSLayerParametersLossYolo(
          function: fn, i_desc: input, o_desc: output, reduction: red, huber_delta: y.huberDelta,
          number_of_grid_columns: y.gridColumnCount, number_of_grid_rows: y.gridRowsCount,
          number_of_anchor_boxes: y.anchorBoxCount, anchor_box_size: y.anchorBoxSize, rescore: y.rescore,
          scale_xy: y.xyScale, scale_wh: y.whScale, scale_object: y.objectScale, scale_no_object: y.noObjectScale,
          scale_classification: y.classificationScale, object_minimum_iou: y.objectMinimumIoU,
          no_object_maximum_iou: y.noObjectMaximumIoU, anchors_data: y.anchorsData)
        f = cria(&p)
      default:
        var p = BNNSLayerParametersLossBase(function: fn, i_desc: input, o_desc: output, reduction: red)
        f = cria(&p)
      }
      guard let f = f else { return nil }
      self.init(bnnsFilter: f)
    }

    public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, labels: BNNSNDArrayDescriptor,
                      output: BNNSNDArrayDescriptor, generatingInputGradient inputGradient: BNNSNDArrayDescriptor) throws {
      try apply(batchSize: batchSize, input: input, labels: labels, output: output, weights: nil,
                broadcastsWeights: false, generatingInputGradient: inputGradient)
    }
  }
}

extension BNNS.LossLayer {
  public func apply(batchSize: Int, input: BNNSNDArrayDescriptor, labels: BNNSNDArrayDescriptor,
                    output: BNNSNDArrayDescriptor, weights: BNNSNDArrayDescriptor?, broadcastsWeights: Bool,
                    generatingInputGradient inputGradient: BNNSNDArrayDescriptor) throws {
    guard let i = input.data, let l = labels.data, let o = output.data else {
      throw BNNS.Error.arrayDescriptorInvalidData
    }
    var gi = inputGradient
    let nPesos = weights == nil ? 0 : (broadcastsWeights ? 1 : _bnns_passo(weights!))
    let temGradiente = inputGradient.data != nil
    if temGradiente {
      try _bnns_ok(BNNSLossFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), l, _bnns_passo(labels),
                                            weights?.data, nPesos, o, &gi, _bnns_passo(inputGradient)))
    } else {
      try _bnns_ok(BNNSLossFilterApplyBatch(bnnsFilter, batchSize, i, _bnns_passo(input), l, _bnns_passo(labels),
                                            weights?.data, nPesos, o, nil, 0))
    }
  }
}

// MARK: - Redução

extension BNNS {
  public enum ReductionFunction {
    case max
    case min
    case maxIndex
    case argMax
    case minIndex
    case argMin
    case mean
    case meanNonZero
    case sum
    case sumOfSquares
    case sumOfLogs(epsilon: Float)
    case sumOfAbsolutes
    case logicalOr
    case any
    case logicalAnd
    case all
    case l2Norm
    case logSumExp
    case product

    public var bnnsReduceFunction: BNNSReduceFunction {
      let v: UInt32
      switch self {
      case .max: v = 0
      case .min: v = 1
      case .maxIndex, .argMax: v = 2
      case .minIndex, .argMin: v = 3
      case .mean: v = 4
      case .meanNonZero: v = 5
      case .sum: v = 6
      case .sumOfSquares: v = 7
      case .sumOfLogs: v = 8
      case .sumOfAbsolutes: v = 9
      case .logicalOr, .any: v = 10
      case .logicalAnd, .all: v = 11
      case .l2Norm: v = 12
      case .logSumExp: v = 13
      case .product: v = 14
      }
      return BNNSReduceFunction(rawValue: v)
    }

    internal var _epsilon: Float {
      if case let .sumOfLogs(e) = self { return e }
      return 0
    }
  }

  public static func applyReduction(_ reductionFunction: BNNS.ReductionFunction, input: BNNSNDArrayDescriptor,
                                    output: BNNSNDArrayDescriptor, weights: BNNSNDArrayDescriptor?,
                                    filterParameters: BNNSFilterParameters? = nil) throws {
    var p = BNNSLayerParametersReduction()
    p.i_desc = input
    p.o_desc = output
    if let w = weights { p.w_desc = w }
    p.reduce_func = reductionFunction.bnnsReduceFunction
    p.epsilon = reductionFunction._epsilon
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSDirectApplyReduction(&p, $0)) }
  }

  public class ReductionLayer: BNNS.UnaryLayer {
    convenience public init?(function reductionFunction: BNNS.ReductionFunction, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, weights: BNNSNDArrayDescriptor?,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersReduction()
      p.i_desc = input
      p.o_desc = output
      if let w = weights { p.w_desc = w }
      p.reduce_func = reductionFunction.bnnsReduceFunction
      p.epsilon = reductionFunction._epsilon
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerReduction(&p, $0) }) else {
        return nil
      }
      self.init(bnnsFilter: f)
    }

    public func applyBackward(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              outputGradient: BNNSNDArrayDescriptor,
                              generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                              generatingWeightsGradient weightsGradient: BNNSNDArrayDescriptor? = nil) throws {
      var gi = inputGradient, go = outputGradient
      try _bnns_comOpcional(weightsGradient) { gw in
        try _bnns_ok(BNNSFilterApplyBackwardBatch(bnnsFilter, batchSize, input.data, _bnns_passo(input), &gi,
                                                  _bnns_passo(inputGradient), output.data, _bnns_passo(output), &go,
                                                  _bnns_passo(outputGradient), gw, nil))
      }
    }
  }
}

// MARK: - Multiplicação de matrizes com broadcast

extension BNNS {
  public class BroadcastMatrixMultiplyLayer: BNNS.Layer {
    internal var _transA = false
    internal var _transB = false
    internal var _alfa: Float = 1

    convenience public init?(inputA: BNNSNDArrayDescriptor, transposed transposeA: Bool, isWeights aIsWeights: Bool,
                             inputB: BNNSNDArrayDescriptor, transposed transposeB: Bool, isWeights bIsWeights: Bool,
                             output: BNNSNDArrayDescriptor, alpha: Float, accumulatesToOutput: Bool, isQuadratic: Bool,
                             filterParameters: BNNSFilterParameters? = nil) {
      var p = BNNSLayerParametersBroadcastMatMul()
      p.alpha = alpha
      p.beta = accumulatesToOutput ? 1 : 0
      p.transA = transposeA
      p.transB = transposeB
      p.quadratic = isQuadratic
      p.a_is_weights = aIsWeights
      p.b_is_weights = bIsWeights
      p.iA_desc = inputA
      p.iB_desc = inputB
      p.o_desc = output
      guard let f = _bnns_comParametros(filterParameters, { BNNSFilterCreateLayerBroadcastMatMul(&p, $0) }) else {
        return nil
      }
      self.init(bnnsFilter: f)
      _transA = transposeA
      _transB = transposeB
      _alfa = alpha
    }

    public func apply(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                      output: BNNSNDArrayDescriptor) throws {
      guard let a = inputA.data, let b = inputB.data, let o = output.data else {
        throw BNNS.Error.arrayDescriptorInvalidData
      }
      try _bnns_ok(BNNSFilterApplyTwoInputBatch(bnnsFilter, batchSize, a, _bnns_passo(inputA), b, _bnns_passo(inputB),
                                                o, _bnns_passo(output)))
    }

    /// C = α·op(A)·op(B): dA = α·dC·op(B)ᵀ (ou α·op(B)·dCᵀ com A transposta) e dB = α·op(A)ᵀ·dC (ou α·dCᵀ·op(A)),
    /// amostra por amostra, com o BNNSMatMul do libSystem.
    public func applyBackward(batchSize: Int, inputA: BNNSNDArrayDescriptor, inputB: BNNSNDArrayDescriptor,
                              output: BNNSNDArrayDescriptor, outputGradient: BNNSNDArrayDescriptor,
                              generatingInputAGradient inputAGradient: BNNSNDArrayDescriptor,
                              generatingInputBGradient inputBGradient: BNNSNDArrayDescriptor) throws {
      let tA = _transA, tB = _transB, alfa = _alfa
      for k in 0..<batchSize {
        func amostra(_ d: BNNSNDArrayDescriptor) -> BNNSNDArrayDescriptor {
          var x = d
          if let p = d.data { x.data = p + k * _bnns_passo(d) * _bnns_bytes(d.data_type) }
          return x
        }
        var a = amostra(inputA), b = amostra(inputB), dc = amostra(outputGradient)
        var da = amostra(inputAGradient), db = amostra(inputBGradient)
        if da.data != nil {
          let r = tA ? BNNSMatMul(tB, true, alfa, &b, &dc, &da, nil, nil) : BNNSMatMul(false, !tB, alfa, &dc, &b, &da, nil, nil)
          try _bnns_ok(r)
        }
        if db.data != nil {
          let r = tB ? BNNSMatMul(true, tA, alfa, &dc, &a, &db, nil, nil) : BNNSMatMul(!tA, false, alfa, &a, &dc, &db, nil, nil)
          try _bnns_ok(r)
        }
      }
      withExtendedLifetime(output) {}
    }
  }
}
