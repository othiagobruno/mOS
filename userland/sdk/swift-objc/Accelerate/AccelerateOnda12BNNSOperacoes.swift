// mOS — onda 12: as operações diretas, os otimizadores, o gerador aleatório e os vizinhos mais próximos da API
// Swift do BNNS. Tudo repassa para o motor C do libSystem (bnns_onda12_diretas.c, bnns_onda12_camadas2.c,
// bnns_matmul.c, wa_media_funcs.c); um código de erro do C vira BNNS.Error, como no macOS.

// MARK: - Operações diretas

extension BNNS {
  public static func transpose(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, firstTransposeAxis: Int,
                               secondTransposeAxis: Int, filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, o = output
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSTranspose(&o, &i, firstTransposeAxis, secondTransposeAxis, $0))
    }
  }

  public static func tile(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                          filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, o = output
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSTile(&i, &o, $0)) }
  }

  public static func tileBackward(outputGradient: BNNSNDArrayDescriptor,
                                  generatingInputGradient inputGradient: BNNSNDArrayDescriptor,
                                  filterParameters: BNNSFilterParameters? = nil) throws {
    var go = outputGradient, gi = inputGradient
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSTileBackward(&gi, &go, $0)) }
  }

  /// Faixa: nil numa das contagens mantém a faixa inteira daquele lado (o -1 do BNNSBandPart).
  public static func copyBandPart(_ source: BNNSNDArrayDescriptor, to destination: BNNSNDArrayDescriptor,
                                  lowerBandCount: Int?, upperBandCount: Int?,
                                  filterParameters: BNNSFilterParameters? = nil) throws {
    var i = source, o = destination
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSBandPart(Int32(lowerBandCount ?? -1), Int32(upperBandCount ?? -1), &i, &o, $0))
    }
  }

  public enum ShuffleType {
    case depthToSpaceNCHW
    case spaceToDepthNCHW
  }

  public static func shuffle(_ shuffleType: BNNS.ShuffleType, input: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, o = output
    let t = BNNSShuffleType(rawValue: shuffleType == .depthToSpaceNCHW ? 2 : 3)
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSShuffle(t, &i, &o, $0)) }
  }

  public static func gather(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                            output: BNNSNDArrayDescriptor, axis: Int,
                            filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, x = indices, o = output
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSGather(axis, &i, &x, &o, $0)) }
  }

  public static func gatherND(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                              output: BNNSNDArrayDescriptor, filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, x = indices, o = output
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSGatherND(&i, &x, &o, $0)) }
  }

  public static func scatter(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, axis: Int, reductionFunction: BNNS.ReductionFunction,
                             filterParameters: BNNSFilterParameters? = nil) throws {
    try _bnns_espalha(axis, reductionFunction.bnnsReduceFunction, input, indices, output, filterParameters)
  }

  public static func scatterND(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                               output: BNNSNDArrayDescriptor, reductionFunction: BNNS.ReductionFunction,
                               filterParameters: BNNSFilterParameters? = nil) throws {
    try _bnns_espalha(nil, reductionFunction.bnnsReduceFunction, input, indices, output, filterParameters)
  }
}

extension BNNS {
  /// Sem função de redução, o valor espalhado substitui o da saída (BNNSReduceFunctionNone).
  public static func scatter(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                             output: BNNSNDArrayDescriptor, axis: Int,
                             filterParameters: BNNSFilterParameters? = nil) throws {
    try _bnns_espalha(axis, BNNSReduceFunction(rawValue: 15), input, indices, output, filterParameters)
  }

  public static func scatterND(input: BNNSNDArrayDescriptor, indices: BNNSNDArrayDescriptor,
                               output: BNNSNDArrayDescriptor, filterParameters: BNNSFilterParameters? = nil) throws {
    try _bnns_espalha(nil, BNNSReduceFunction(rawValue: 15), input, indices, output, filterParameters)
  }
}
extension BNNS.ShuffleType: Equatable {}
extension BNNS.ShuffleType: Hashable {}

internal func _bnns_espalha(_ eixo: Int?, _ op: BNNSReduceFunction, _ input: BNNSNDArrayDescriptor,
                            _ indices: BNNSNDArrayDescriptor, _ output: BNNSNDArrayDescriptor,
                            _ fp: BNNSFilterParameters?) throws {
  var i = input, x = indices, o = output
  try _bnns_comParametros(fp) { p in
    if let e = eixo {
      try _bnns_ok(BNNSScatter(e, op, &i, &x, &o, p))
    } else {
      try _bnns_ok(BNNSScatterND(op, &i, &x, &o, p))
    }
  }
}

extension BNNS {
  public static func applyTopK(k: Int, input: BNNSNDArrayDescriptor, bestValues: BNNSNDArrayDescriptor,
                               bestIndices: BNNSNDArrayDescriptor, axis: Int, batchSize: Int,
                               filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, v = bestValues, x = bestIndices
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSDirectApplyTopK(k, axis, batchSize, &i, _bnns_passo(input), &v, _bnns_passo(bestValues), &x,
                                       _bnns_passo(bestIndices), $0))
    }
  }

  public static func applyInTopK(k: Int, input: BNNSNDArrayDescriptor, testIndices: BNNSNDArrayDescriptor,
                                 output: BNNSNDArrayDescriptor, axis: Int, batchSize: Int,
                                 filterParameters: BNNSFilterParameters? = nil) throws {
    var i = input, t = testIndices, o = output
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSDirectApplyInTopK(k, axis, batchSize, &i, _bnns_passo(input), &t, _bnns_passo(testIndices),
                                         &o, _bnns_passo(output), $0))
    }
  }

  @frozen public struct RelationalOperator {
    @usableFromInline
    internal var value: BNNSRelationalOperator

    @usableFromInline @inline(__always)
    internal init(_ value: BNNSRelationalOperator) { self.value = value }

    @inlinable public static var equal: BNNS.RelationalOperator { Self(BNNSRelationalOperatorEqual) }
    @inlinable public static var less: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLess) }
    @inlinable public static var lessEqual: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLessEqual) }
    @inlinable public static var greater: BNNS.RelationalOperator { Self(BNNSRelationalOperatorGreater) }
    @inlinable public static var greaterEqual: BNNS.RelationalOperator { Self(BNNSRelationalOperatorGreaterEqual) }
    @inlinable public static var notEqual: BNNS.RelationalOperator { Self(BNNSRelationalOperatorNotEqual) }
    @inlinable public static var and: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalAND) }
    @inlinable public static var or: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalOR) }
    @inlinable public static var not: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalNOT) }
    @inlinable public static var nand: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalNAND) }
    @inlinable public static var nor: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalNOR) }
    @inlinable public static var xor: BNNS.RelationalOperator { Self(BNNSRelationalOperatorLogicalXOR) }
  }

  public static func compare(_ inputA: BNNSNDArrayDescriptor, _ inputB: BNNSNDArrayDescriptor,
                             using relationalOperator: BNNS.RelationalOperator, output: BNNSNDArrayDescriptor) throws {
    var a = inputA, b = inputB, o = output
    try _bnns_ok(BNNSCompareTensor(&a, &b, relationalOperator.value, &o))
  }
}
extension BNNS.RelationalOperator: Sendable {}
extension BNNS.RelationalOperator: BitwiseCopyable {}

extension BNNS {
  public static func quantize(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                              axis: Int? = nil, scale: BNNSNDArrayDescriptor?, bias: BNNSNDArrayDescriptor?,
                              filterParameters: BNNSFilterParameters? = nil) throws {
    var p = _bnns_parametrosQuantizacao(0, input, output, axis, scale, bias)
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSDirectApplyQuantizer(&p, $0, batchSize, _bnns_passo(input), _bnns_passo(output)))
    }
  }

  public static func dequantize(batchSize: Int, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                                axis: Int? = nil, scale: BNNSNDArrayDescriptor?, bias: BNNSNDArrayDescriptor?,
                                filterParameters: BNNSFilterParameters? = nil) throws {
    var p = _bnns_parametrosQuantizacao(1, input, output, axis, scale, bias)
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSDirectApplyQuantizer(&p, $0, batchSize, _bnns_passo(input), _bnns_passo(output)))
    }
  }

  /// Norma L2 nos eixos pedidos (nil: em todos, como a máscara zero do BNNSComputeNorm).
  public static func computeNorm(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor, axes: [Int]? = nil) throws {
    var i = input, o = output
    try _bnns_ok(BNNSComputeNorm(&o, &i, BNNSNormType(rawValue: 1), _bnns_mascara(axes ?? [])))
  }

  public static func computeNormBackward(input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                                         axes: [Int]? = nil, outputGradient: BNNSNDArrayDescriptor,
                                         generatingInputGradient inputGradient: BNNSNDArrayDescriptor) throws {
    guard let i = input.data, let o = output.data else { throw BNNS.Error.arrayDescriptorInvalidData }
    var gi = inputGradient, go = outputGradient
    try _bnns_ok(BNNSComputeNormBackward(i, &gi, o, &go, BNNSNormType(rawValue: 1), _bnns_mascara(axes ?? [])))
  }

  public static func clipByGlobalNorm(threshold: Float, inputs: [BNNSNDArrayDescriptor],
                                      outputs: [BNNSNDArrayDescriptor], globalNorm: Float = 0) throws {
    guard inputs.count == outputs.count else { throw BNNS.Error.arrayDescriptorInvalidData }
    let e = _BNNSListaDescritores(inputs), s = _BNNSListaDescritores(outputs)
    let r = s.ponteiros.withMemoryRebound(to: UnsafeMutablePointer<BNNSNDArrayDescriptor>.self, capacity: s.n) { sp in
      e.ponteiros.withMemoryRebound(to: UnsafePointer<BNNSNDArrayDescriptor>.self, capacity: e.n) { ep in
        BNNSClipByGlobalNorm(sp, ep, inputs.count, threshold, globalNorm)
      }
    }
    withExtendedLifetime((e, s)) {}
    try _bnns_ok(r)
  }

  public static func clip(to bounds: ClosedRange<Float>, input: BNNSNDArrayDescriptor,
                          output: BNNSNDArrayDescriptor) throws {
    var i = input, o = output
    try _bnns_ok(BNNSClipByValue(&o, &i, bounds.lowerBound, bounds.upperBound))
  }

  public static func clipByNorm(threshold: Float, input: BNNSNDArrayDescriptor, output: BNNSNDArrayDescriptor,
                                axes: [Int]? = nil) throws {
    var i = input, o = output
    try _bnns_ok(BNNSClipByNorm(&o, &i, threshold, _bnns_mascara(axes ?? [])))
  }

  public static func copy(_ source: BNNSNDArrayDescriptor, to destination: BNNSNDArrayDescriptor,
                          filterParameters: BNNSFilterParameters? = nil) throws {
    var s = source, d = destination
    try _bnns_comParametros(filterParameters) { try _bnns_ok(BNNSCopy(&d, &s, $0)) }
  }

  public static func matrixMultiplicationWorkspaceSize(inputA: BNNSNDArrayDescriptor, transposed transposeA: Bool,
                                                       inputB: BNNSNDArrayDescriptor, transposed transposeB: Bool,
                                                       output: BNNSNDArrayDescriptor, alpha: Float,
                                                       filterParameters: BNNSFilterParameters? = nil) -> Int? {
    var a = inputA, b = inputB, o = output
    let r = _bnns_comParametros(filterParameters) { BNNSMatMulWorkspaceSize(transposeA, transposeB, alpha, &a, &b, &o, $0) }
    return r < 0 ? nil : Int(r)
  }

  public static func applyMatrixMultiplication(inputA: BNNSNDArrayDescriptor, transposed transposeA: Bool,
                                               inputB: BNNSNDArrayDescriptor, transposed transposeB: Bool,
                                               output: BNNSNDArrayDescriptor, alpha: Float,
                                               workspace: UnsafeMutableRawBufferPointer?,
                                               filterParameters: BNNSFilterParameters? = nil) throws {
    var a = inputA, b = inputB, o = output
    try _bnns_comParametros(filterParameters) {
      try _bnns_ok(BNNSMatMul(transposeA, transposeB, alpha, &a, &b, &o, workspace?.baseAddress, $0))
    }
  }
}

// MARK: - Esparsidade (tipos)

extension BNNS {
  public enum SparsityType {
    case unstructured
  }

  public struct SparseParameters {
    public init(type: BNNS.SparsityType = .unstructured, ratio: (numerator: UInt32, denominator: UInt32),
                targetSystem: BNNSTargetSystem) {
      self.type = type
      self.ratio = ratio
      self.targetSystem = targetSystem
    }
    public let type: BNNS.SparsityType
    public let ratio: (numerator: UInt32, denominator: UInt32)
    public let targetSystem: BNNSTargetSystem
  }

  public enum SparseLayout {
    case coo(indices: BNNSNDArrayDescriptor)
    case csr(columnIndices: BNNSNDArrayDescriptor, rowStarts: BNNSNDArrayDescriptor)
  }
}
extension BNNS.SparsityType: Equatable {}
extension BNNS.SparsityType: Hashable {}

// MARK: - Otimizadores

extension BNNS {
  public enum GradientClipping {
    case none
    case byValue(bounds: ClosedRange<Float>)
    case byNorm(threshold: Float)
    case byGlobalNorm(threshold: Float, globalNorm: Float = 0)

    /// Recorte por valor cabe nos campos sem recorte; por norma pede a variante "WithClipping".
    internal var _pedeVarianteComRecorte: Bool {
      switch self {
      case .byNorm, .byGlobalNorm: return true
      default: return false
      }
    }

    internal var _campos: (funcao: UInt32, min: Float, max: Float, norma: Float, usada: Float) {
      switch self {
      case .none: return (0, 0, 0, 0, 0)
      case let .byValue(b): return (1, b.lowerBound, b.upperBound, 0, 0)
      case let .byNorm(t): return (2, 0, 0, t, 0)
      case let .byGlobalNorm(t, g): return (3, 0, 0, t, g)
      }
    }

    internal var _limites: ClosedRange<Float>? {
      if case let .byValue(b) = self { return b }
      return nil
    }
  }
}

public protocol BNNSOptimizer {
  func step(parameters: [BNNSNDArrayDescriptor], gradients: [BNNSNDArrayDescriptor],
            accumulators: [BNNSNDArrayDescriptor], filterParameters: BNNSFilterParameters?) throws
  var bnnsOptimizerFunction: BNNSOptimizerFunction { get }
  var accumulatorCountMultiplier: Int { get }
}

/// Os otimizadores do mOS entregam os campos C da função que escolhem.
internal protocol _BNNSCamposOtimizador {
  func _comCampos(_ corpo: (UnsafeRawPointer) throws -> Void) rethrows
}

extension BNNSOptimizer {
  public func step(parameters: [BNNSNDArrayDescriptor], gradients: [BNNSNDArrayDescriptor],
                   accumulators: [BNNSNDArrayDescriptor], filterParameters: BNNSFilterParameters? = nil) throws {
    guard let c = self as? _BNNSCamposOtimizador else { throw BNNS.Error.optimizerStepFail }
    guard parameters.count == gradients.count,
          accumulators.count == parameters.count * accumulatorCountMultiplier else {
      throw BNNS.Error.optimizerStepFail
    }
    let p = _BNNSListaDescritores(parameters), g = _BNNSListaDescritores(gradients)
    let a = _BNNSListaDescritores(accumulators)
    let funcao = bnnsOptimizerFunction
    try c._comCampos { campos in
      let r = p.ponteiros.withMemoryRebound(to: UnsafeMutablePointer<BNNSNDArrayDescriptor>.self, capacity: p.n) { pp in
        g.ponteiros.withMemoryRebound(to: UnsafePointer<BNNSNDArrayDescriptor>.self, capacity: g.n) { gp in
          _bnns_comParametros(filterParameters) {
            BNNSOptimizerStep(funcao, campos, parameters.count, pp, gp, a.n > 0 ? a.ponteiros : nil, $0)
          }
        }
      }
      if r != 0 { throw BNNS.Error.optimizerStepFail }
    }
    withExtendedLifetime((p, g, a)) {}
  }
}

extension BNNS {
  public struct AdamOptimizer: BNNSOptimizer, _BNNSCamposOtimizador {
    public var learningRate: Float
    public var beta1: Float
    public var beta2: Float
    public var timeStep: Float
    public var epsilon: Float
    public var gradientScale: Float
    public var regularizationScale: Float
    public var regularizationFunction: BNNSOptimizerRegularizationFunction
    internal var _recorte: BNNS.GradientClipping
    internal var _amsgrad: Bool

    public var accumulatorCountMultiplier: Int { _amsgrad ? 3 : 2 }

    public var gradientBounds: ClosedRange<Float>? {
      get { _recorte._limites }
      set { _recorte = newValue.map { .byValue(bounds: $0) } ?? .none }
    }

    public init(learningRate: Float, beta1: Float, beta2: Float, timeStep: Float, epsilon: Float, gradientScale: Float,
                regularizationScale: Float, clipsGradientsTo gradientBounds: ClosedRange<Float>? = nil,
                regularizationFunction: BNNSOptimizerRegularizationFunction) {
      self.learningRate = learningRate
      self.beta1 = beta1
      self.beta2 = beta2
      self.timeStep = timeStep
      self.epsilon = epsilon
      self.gradientScale = gradientScale
      self.regularizationScale = regularizationScale
      self.regularizationFunction = regularizationFunction
      self._recorte = gradientBounds.map { .byValue(bounds: $0) } ?? .none
      self._amsgrad = false
    }

    public var bnnsOptimizerFunction: BNNSOptimizerFunction {
      let v: UInt32 = _recorte._pedeVarianteComRecorte ? (_amsgrad ? 11 : 8) : (_amsgrad ? 5 : 2)
      return BNNSOptimizerFunction(rawValue: v)
    }

    internal func _comCampos(_ corpo: (UnsafeRawPointer) throws -> Void) rethrows {
      try _bnns_camposAdam(learningRate, beta1, beta2, timeStep, epsilon, gradientScale, regularizationScale,
                           regularizationFunction, _recorte, corpo)
    }
  }

  public struct AdamWOptimizer: BNNSOptimizer, _BNNSCamposOtimizador {
    public var learningRate: Float
    public var beta1: Float
    public var beta2: Float
    public var timeStep: Float
    public var epsilon: Float
    public var gradientScale: Float
    public var weightDecay: Float
    public var gradientClipping: BNNS.GradientClipping
    internal var _amsgrad: Bool

    public var accumulatorCountMultiplier: Int { _amsgrad ? 3 : 2 }

    public init(learningRate: Float = 0.001, beta1: Float = 0.9, beta2: Float = 0.999, timeStep: Float = 1,
                epsilon: Float = 1e-8, gradientScale: Float, weightDecay: Float = 1e-2,
                gradientClipping: BNNS.GradientClipping, usesAMSGrad: Bool = false) {
      self.learningRate = learningRate
      self.beta1 = beta1
      self.beta2 = beta2
      self.timeStep = timeStep
      self.epsilon = epsilon
      self.gradientScale = gradientScale
      self.weightDecay = weightDecay
      self.gradientClipping = gradientClipping
      self._amsgrad = usesAMSGrad
    }

    public var bnnsOptimizerFunction: BNNSOptimizerFunction {
      let v: UInt32 = gradientClipping._pedeVarianteComRecorte ? (_amsgrad ? 12 : 10) : (_amsgrad ? 6 : 4)
      return BNNSOptimizerFunction(rawValue: v)
    }

    /// O decaimento de peso do AdamW vai no regularization_scale (decaimento desacoplado), sem regularização L1/L2.
    internal func _comCampos(_ corpo: (UnsafeRawPointer) throws -> Void) rethrows {
      try _bnns_camposAdam(learningRate, beta1, beta2, timeStep, epsilon, gradientScale, weightDecay,
                           BNNSOptimizerRegularizationFunction(rawValue: 0), gradientClipping, corpo)
    }
  }

  public struct RMSPropOptimizer: BNNSOptimizer, _BNNSCamposOtimizador {
    public var learningRate: Float
    public var alpha: Float
    public var epsilon: Float
    public var centered: Bool
    public var momentum: Float
    public var gradientScale: Float
    public var regularizationScale: Float
    public var regularizationFunction: BNNSOptimizerRegularizationFunction
    internal var _recorte: BNNS.GradientClipping

    /// n, mais g se centrado, mais Δ com momento.
    public var accumulatorCountMultiplier: Int { 1 + (centered ? 1 : 0) + (momentum != 0 ? 1 : 0) }

    public var gradientBounds: ClosedRange<Float>? {
      get { _recorte._limites }
      set { _recorte = newValue.map { .byValue(bounds: $0) } ?? .none }
    }

    public init(learningRate: Float, alpha: Float, epsilon: Float, centered: Bool, momentum: Float, gradientScale: Float,
                regularizationScale: Float, clipsGradientsTo gradientBounds: ClosedRange<Float>? = nil,
                regularizationFunction: BNNSOptimizerRegularizationFunction) {
      self.learningRate = learningRate
      self.alpha = alpha
      self.epsilon = epsilon
      self.centered = centered
      self.momentum = momentum
      self.gradientScale = gradientScale
      self.regularizationScale = regularizationScale
      self.regularizationFunction = regularizationFunction
      self._recorte = gradientBounds.map { .byValue(bounds: $0) } ?? .none
    }

    public var bnnsOptimizerFunction: BNNSOptimizerFunction {
      BNNSOptimizerFunction(rawValue: _recorte._pedeVarianteComRecorte ? 9 : 3)
    }

    internal func _comCampos(_ corpo: (UnsafeRawPointer) throws -> Void) rethrows {
      let c = _recorte._campos
      if _recorte._pedeVarianteComRecorte {
        var f = BNNSOptimizerRMSPropWithClippingFields()
        f.learning_rate = learningRate; f.alpha = alpha; f.epsilon = epsilon; f.centered = centered
        f.momentum = momentum; f.gradient_scale = gradientScale; f.regularization_scale = regularizationScale
        f.regularization_func = regularizationFunction
        f.clipping_func = BNNSOptimizerClippingFunction(rawValue: c.funcao)
        f.clip_gradients_min = c.min; f.clip_gradients_max = c.max
        f.clip_gradients_max_norm = c.norma; f.clip_gradients_use_norm = c.usada
        try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
      } else {
        var f = BNNSOptimizerRMSPropFields()
        f.learning_rate = learningRate; f.alpha = alpha; f.epsilon = epsilon; f.centered = centered
        f.momentum = momentum; f.gradient_scale = gradientScale; f.regularization_scale = regularizationScale
        f.clip_gradients = c.funcao == 1; f.clip_gradients_min = c.min; f.clip_gradients_max = c.max
        f.regularization_func = regularizationFunction
        try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
      }
    }
  }

  public struct SGDMomentumOptimizer: BNNSOptimizer, _BNNSCamposOtimizador {
    public var learningRate: Float
    public var momentum: Float
    public var gradientScale: Float
    public var regularizationScale: Float
    public var usesNesterovMomentum: Bool
    public var regularizationFunction: BNNSOptimizerRegularizationFunction
    public var sgdMomentumVariant: BNNSOptimizerSGDMomentumVariant
    internal var _recorte: BNNS.GradientClipping

    public var accumulatorCountMultiplier: Int { 1 }

    public var gradientBounds: ClosedRange<Float>? {
      get { _recorte._limites }
      set { _recorte = newValue.map { .byValue(bounds: $0) } ?? .none }
    }

    @available(*, deprecated, renamed: "usesNesterovMomentum")
    public var usesNestrovMomentum: Bool {
      get { usesNesterovMomentum }
      set { usesNesterovMomentum = newValue }
    }

    @available(*, deprecated, renamed: "init(learningRate:momentum:gradientScale:regularizationScale:clipsGradientsTo:usesNesterovMomentum:regularizationFunction:sgdMomentumVariant:)")
    public init(learningRate: Float, momentum: Float, gradientScale: Float, regularizationScale: Float,
                clipsGradientsTo gradientBounds: ClosedRange<Float>? = nil, usesNestrovMomentum: Bool,
                regularizationFunction: BNNSOptimizerRegularizationFunction,
                sgdMomentumVariant: BNNSOptimizerSGDMomentumVariant) {
      self.init(learningRate: learningRate, momentum: momentum, gradientScale: gradientScale,
                regularizationScale: regularizationScale, clipsGradientsTo: gradientBounds,
                usesNesterovMomentum: usesNestrovMomentum, regularizationFunction: regularizationFunction,
                sgdMomentumVariant: sgdMomentumVariant)
    }

    public init(learningRate: Float, momentum: Float, gradientScale: Float, regularizationScale: Float,
                clipsGradientsTo gradientBounds: ClosedRange<Float>? = nil, usesNesterovMomentum: Bool,
                regularizationFunction: BNNSOptimizerRegularizationFunction,
                sgdMomentumVariant: BNNSOptimizerSGDMomentumVariant) {
      self.learningRate = learningRate
      self.momentum = momentum
      self.gradientScale = gradientScale
      self.regularizationScale = regularizationScale
      self.usesNesterovMomentum = usesNesterovMomentum
      self.regularizationFunction = regularizationFunction
      self.sgdMomentumVariant = sgdMomentumVariant
      self._recorte = gradientBounds.map { .byValue(bounds: $0) } ?? .none
    }

    public var bnnsOptimizerFunction: BNNSOptimizerFunction {
      BNNSOptimizerFunction(rawValue: _recorte._pedeVarianteComRecorte ? 7 : 1)
    }

    internal func _comCampos(_ corpo: (UnsafeRawPointer) throws -> Void) rethrows {
      let c = _recorte._campos
      if _recorte._pedeVarianteComRecorte {
        var f = BNNSOptimizerSGDMomentumWithClippingFields()
        f.learning_rate = learningRate; f.momentum = momentum; f.gradient_scale = gradientScale
        f.regularization_scale = regularizationScale; f.nesterov = usesNesterovMomentum
        f.regularization_func = regularizationFunction; f.sgd_momentum_variant = sgdMomentumVariant
        f.clipping_func = BNNSOptimizerClippingFunction(rawValue: c.funcao)
        f.clip_gradients_min = c.min; f.clip_gradients_max = c.max
        f.clip_gradients_max_norm = c.norma; f.clip_gradients_use_norm = c.usada
        try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
      } else {
        var f = BNNSOptimizerSGDMomentumFields()
        f.learning_rate = learningRate; f.momentum = momentum; f.gradient_scale = gradientScale
        f.regularization_scale = regularizationScale; f.clip_gradients = c.funcao == 1
        f.clip_gradients_min = c.min; f.clip_gradients_max = c.max; f.nesterov = usesNesterovMomentum
        f.regularization_func = regularizationFunction; f.sgd_momentum_variant = sgdMomentumVariant
        try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
      }
    }
  }
}

internal func _bnns_camposAdam(_ lr: Float, _ b1: Float, _ b2: Float, _ t: Float, _ eps: Float, _ gs: Float,
                               _ rs: Float, _ rf: BNNSOptimizerRegularizationFunction, _ recorte: BNNS.GradientClipping,
                               _ corpo: (UnsafeRawPointer) throws -> Void) rethrows {
  let c = recorte._campos
  if recorte._pedeVarianteComRecorte {
    var f = BNNSOptimizerAdamWithClippingFields()
    f.learning_rate = lr; f.beta1 = b1; f.beta2 = b2; f.time_step = t; f.epsilon = eps
    f.gradient_scale = gs; f.regularization_scale = rs; f.regularization_func = rf
    f.clipping_func = BNNSOptimizerClippingFunction(rawValue: c.funcao)
    f.clip_gradients_min = c.min; f.clip_gradients_max = c.max
    f.clip_gradients_max_norm = c.norma; f.clip_gradients_use_norm = c.usada
    try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
  } else {
    var f = BNNSOptimizerAdamFields()
    f.learning_rate = lr; f.beta1 = b1; f.beta2 = b2; f.time_step = t; f.epsilon = eps
    f.gradient_scale = gs; f.regularization_scale = rs; f.clip_gradients = c.funcao == 1
    f.clip_gradients_min = c.min; f.clip_gradients_max = c.max; f.regularization_func = rf
    try withUnsafePointer(to: &f) { try corpo(UnsafeRawPointer($0)) }
  }
}

extension BNNS.AdamOptimizer {
  public init(learningRate: Float = 0.001, beta1: Float = 0.9, beta2: Float = 0.999, timeStep: Float,
              epsilon: Float = 1e-8, gradientScale: Float, regularizationScale: Float,
              gradientClipping: BNNS.GradientClipping, regularizationFunction: BNNSOptimizerRegularizationFunction,
              usesAMSGrad: Bool = false) {
    self.init(learningRate: learningRate, beta1: beta1, beta2: beta2, timeStep: timeStep, epsilon: epsilon,
              gradientScale: gradientScale, regularizationScale: regularizationScale,
              regularizationFunction: regularizationFunction)
    self._recorte = gradientClipping
    self._amsgrad = usesAMSGrad
  }

  public var usesAMSGrad: Bool {
    get { _amsgrad }
    set { _amsgrad = newValue }
  }

  public var gradientClipping: BNNS.GradientClipping {
    get { _recorte }
    set { _recorte = newValue }
  }
}

extension BNNS.SGDMomentumOptimizer {
  public init(learningRate: Float, momentum: Float = 0, gradientScale: Float, regularizationScale: Float,
              gradientClipping: BNNS.GradientClipping, usesNesterovMomentum: Bool = false,
              regularizationFunction: BNNSOptimizerRegularizationFunction,
              sgdMomentumVariant: BNNSOptimizerSGDMomentumVariant) {
    self.init(learningRate: learningRate, momentum: momentum, gradientScale: gradientScale,
              regularizationScale: regularizationScale, clipsGradientsTo: nil,
              usesNesterovMomentum: usesNesterovMomentum, regularizationFunction: regularizationFunction,
              sgdMomentumVariant: sgdMomentumVariant)
    self._recorte = gradientClipping
  }

  public var gradientClipping: BNNS.GradientClipping {
    get { _recorte }
    set { _recorte = newValue }
  }
}

extension BNNS.RMSPropOptimizer {
  public init(learningRate: Float = 1e-2, alpha: Float = 0.99, epsilon: Float = 1e-8, centered: Bool,
              momentum: Float = 0, gradientScale: Float, regularizationScale: Float,
              gradientClipping: BNNS.GradientClipping, regularizationFunction: BNNSOptimizerRegularizationFunction) {
    self.init(learningRate: learningRate, alpha: alpha, epsilon: epsilon, centered: centered, momentum: momentum,
              gradientScale: gradientScale, regularizationScale: regularizationScale, clipsGradientsTo: nil,
              regularizationFunction: regularizationFunction)
    self._recorte = gradientClipping
  }

  public var gradientClipping: BNNS.GradientClipping {
    get { _recorte }
    set { _recorte = newValue }
  }
}

// MARK: - Gerador aleatório

extension BNNS {
  /// O macOS gera por AES-CTR; o mOS usa outro gerador (xoshiro256**), então as sequências não coincidem com as do
  /// Mac para a mesma semente, mas a distribuição e o salvar/restaurar do estado se comportam igual.
  public enum RandomGeneratorMethod {
    case aesCtr
  }

  public class RandomGeneratorState {
    internal let bytes: [UInt8]
    internal init(bytes: [UInt8]) { self.bytes = bytes }
  }

  public class RandomGenerator {
    internal let gerador: BNNSRandomGenerator

    public init?(method: BNNS.RandomGeneratorMethod, seed: UInt64? = nil, filterParameters: BNNSFilterParameters? = nil) {
      let m = BNNSRandomGeneratorMethod(rawValue: 0)
      let g: BNNSRandomGenerator? = _bnns_comParametros(filterParameters) { fp in
        if let s = seed { return BNNSCreateRandomGeneratorWithSeed(m, s, fp) }
        return BNNSCreateRandomGenerator(m, fp)
      }
      guard let g = g else { return nil }
      gerador = g
    }

    deinit { BNNSDestroyRandomGenerator(gerador) }

    public var state: BNNS.RandomGeneratorState {
      get {
        let n = BNNSRandomGeneratorStateSize(gerador)
        var b = [UInt8](repeating: 0, count: n)
        _ = b.withUnsafeMutableBytes { BNNSRandomGeneratorGetState(gerador, n, $0.baseAddress!) }
        return RandomGeneratorState(bytes: b)
      }
      set {
        var b = newValue.bytes
        _ = b.withUnsafeMutableBytes { BNNSRandomGeneratorSetState(gerador, $0.count, $0.baseAddress!) }
      }
    }
  }
}
extension BNNS.RandomGeneratorMethod: Equatable {}
extension BNNS.RandomGeneratorMethod: Hashable {}

extension BNNSNDArrayDescriptor {
  public static func allocate<Scalar>(randomUniformUsing: BNNS.RandomGenerator, range: ClosedRange<Scalar>,
                                      shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor?
    where Scalar: BNNSScalar, Scalar: BinaryFloatingPoint {
    var d = allocateUninitialized(scalarType: Scalar.self, shape: shape, batchSize: batchSize)
    _bnns_loteNaForma(&d, batchSize)
    if BNNSRandomFillUniformFloat(randomUniformUsing.gerador, &d, Float(range.lowerBound), Float(range.upperBound)) != 0 {
      d.deallocate()
      return nil
    }
    return _bnns_semLote(d, shape)
  }

  public static func allocate<Scalar>(randomUniformUsing: BNNS.RandomGenerator, range: ClosedRange<Scalar>,
                                      shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor?
    where Scalar: BNNSScalar, Scalar: FixedWidthInteger {
    var d = allocateUninitialized(scalarType: Scalar.self, shape: shape, batchSize: batchSize)
    _bnns_loteNaForma(&d, batchSize)
    if BNNSRandomFillUniformInt(randomUniformUsing.gerador, &d, Int64(range.lowerBound), Int64(range.upperBound)) != 0 {
      d.deallocate()
      return nil
    }
    return _bnns_semLote(d, shape)
  }

  public static func allocate<Scalar>(randomNormalUsing: BNNS.RandomGenerator, mean: Scalar, standardDeviation: Scalar,
                                      shape: BNNS.Shape, batchSize: Int = 1) -> BNNSNDArrayDescriptor?
    where Scalar: BNNSScalar, Scalar: BinaryFloatingPoint {
    var d = allocateUninitialized(scalarType: Scalar.self, shape: shape, batchSize: batchSize)
    _bnns_loteNaForma(&d, batchSize)
    if BNNSRandomFillNormalFloat(randomNormalUsing.gerador, &d, Float(mean), Float(standardDeviation)) != 0 {
      d.deallocate()
      return nil
    }
    return _bnns_semLote(d, shape)
  }
}

/// Para encher o lote inteiro de uma vez: um vetor denso com todos os elementos.
internal func _bnns_loteNaForma(_ d: inout BNNSNDArrayDescriptor, _ lote: Int) {
  let n = d.shape.batchStride * lote
  d.layout = BNNSDataLayout(rawValue: 0x10000)
  d.size = _bnns_tupla8([n])
  d.stride = _bnns_tupla8([0])
}

internal func _bnns_semLote(_ d: BNNSNDArrayDescriptor, _ forma: BNNS.Shape) -> BNNSNDArrayDescriptor {
  var r = BNNSNDArrayDescriptor(dataType: d.data_type, shape: forma)
  r.data = d.data
  return r
}

// MARK: - Vizinhos mais próximos

extension BNNS {
  public struct NearestNeighbors {
    internal final class _Caixa {
      let knn: BNNSNearestNeighbors?
      let dimensoes: Int
      init(_ k: BNNSNearestNeighbors?, _ d: Int) { knn = k; dimensoes = d }
      deinit { if let k = knn { BNNSDestroyNearestNeighbors(k) } }
    }
    internal let _caixa: _Caixa

    public init(capacity: Int, dimensionCount: Int, neighborCount: Int, dataType: BNNSDataType) {
      let k = BNNSCreateNearestNeighbors(UInt32(capacity), UInt32(dimensionCount), UInt32(neighborCount), dataType, nil)
      _caixa = _Caixa(k, dimensionCount)
    }

    /// Acrescenta as amostras do descritor (dimensionCount valores por amostra, em sequência).
    public func append(samples: BNNSNDArrayDescriptor) {
      guard let k = _caixa.knn, let d = samples.data, _caixa.dimensoes > 0 else { return }
      let n = _bnns_passo(samples) / _caixa.dimensoes
      _ = BNNSNearestNeighborsLoad(k, UInt32(n), d)
    }

    /// Os vizinhos de uma amostra (index) ou de todas (nil), com as distâncias.
    public func apply(index: Int?, outputIndices: BNNSNDArrayDescriptor, outputDistances: BNNSNDArrayDescriptor) {
      guard let k = _caixa.knn else { return }
      _ = BNNSNearestNeighborsGetInfo(k, Int32(index ?? -1),
                                      outputIndices.data?.assumingMemoryBound(to: Int32.self), outputDistances.data)
    }
  }
}
