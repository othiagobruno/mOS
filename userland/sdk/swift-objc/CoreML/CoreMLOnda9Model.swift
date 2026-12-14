// mOS — CoreML (onda 9): a parte Swift do modelo. MLComputeDevice, MLComputePlan (DeviceUsage, Cost), MLModelStructure,
// MLOptimizationHints, MLSendableFeatureValue e as extensões Swift de MLModel, MLState, MLStateConstraint,
// MLModelConfiguration e MLFeatureValue. Assinaturas do CoreML.swiftinterface do SDK; implementação própria sobre as
// classes ObjC do libSystem (coreml.c, coreml_onda8.c, coreml_onda9.c).
//
// O mOS não tem o motor de modelos do CoreML: carregar ou compilar um .mlmodel/.mlpackage falha com o NSError que o
// libSystem monta (domínio com.apple.CoreML; MLModelErrorIO quando o arquivo não existe), e esses erros sobem pelas
// APIs async/Result daqui. O que não depende de modelo (dispositivos, dicas, valores, tensores) funciona por inteiro.

@_exported import CoreML
import Foundation

// ---------------------------------------------------------------- dispositivos

public enum MLComputeDevice: Equatable, Hashable, CustomStringConvertible, Sendable {
    case cpu(MLCPUComputeDevice)
    case gpu(MLGPUComputeDevice)
    case neuralEngine(MLNeuralEngineComputeDevice)

    internal init?(_objc d: AnyObject) {
        if let c = d as? MLCPUComputeDevice { self = .cpu(c) }
        else if let g = d as? MLGPUComputeDevice { self = .gpu(g) }
        else if let n = d as? MLNeuralEngineComputeDevice { self = .neuralEngine(n) }
        else { return nil }
    }

    internal static func _list(_ a: NSArray) -> [MLComputeDevice] {
        a.compactMap { MLComputeDevice(_objc: $0 as AnyObject) }
    }

    public var description: String {
        switch self {
        case .cpu(let d): return "MLComputeDevice.cpu(\(d))"
        case .gpu(let d): return "MLComputeDevice.gpu(\(d))"
        case .neuralEngine(let d): return "MLComputeDevice.neuralEngine(\(d))"
        }
    }

    public static var allComputeDevices: [MLComputeDevice] { _list(__MLAllComputeDevices() as NSArray) }

    public static func == (a: MLComputeDevice, b: MLComputeDevice) -> Bool {
        switch (a, b) {
        case (.cpu(let x), .cpu(let y)): return x.isEqual(y)
        case (.gpu(let x), .gpu(let y)): return x.isEqual(y)
        case (.neuralEngine(let x), .neuralEngine(let y)): return x.isEqual(y)
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .cpu(let d): hasher.combine(0); hasher.combine(d.hash)
        case .gpu(let d): hasher.combine(1); hasher.combine(d.hash)
        case .neuralEngine(let d): hasher.combine(2); hasher.combine(d.hash)
        }
    }
}

// ---------------------------------------------------------------- dicas de otimização

public struct MLOptimizationHints: Equatable, Sendable {
    public enum ReshapeFrequency: Int, Sendable {
        case frequent
        case infrequent
    }

    public enum SpecializationStrategy: Int, Sendable {
        case `default`
        case fastPrediction
    }

    public var reshapeFrequency: MLOptimizationHints.ReshapeFrequency = .frequent

    public var specializationStrategy: MLOptimizationHints.SpecializationStrategy = .default

    public init() {}

    public static func == (a: MLOptimizationHints, b: MLOptimizationHints) -> Bool {
        a.reshapeFrequency == b.reshapeFrequency && a.specializationStrategy == b.specializationStrategy
    }
}

extension MLModelConfiguration {
    public var optimizationHints: MLOptimizationHints {
        get {
            var r = MLOptimizationHints()
            let h = __optimizationHints
            r.reshapeFrequency = MLOptimizationHints.ReshapeFrequency(rawValue: Int(h.reshapeFrequency.rawValue)) ?? .frequent
            r.specializationStrategy = MLOptimizationHints.SpecializationStrategy(rawValue: Int(h.specializationStrategy.rawValue)) ?? .default
            return r
        }
        set {
            guard let h = __MLOptimizationHints() else { return }
            h.reshapeFrequency = MLReshapeFrequencyHint(rawValue: newValue.reshapeFrequency.rawValue) ?? h.reshapeFrequency
            h.specializationStrategy = MLSpecializationStrategy(rawValue: newValue.specializationStrategy.rawValue) ?? h.specializationStrategy
            __optimizationHints = h
        }
    }
}

extension MLStateConstraint {
    public var bufferShape: [Int] { _mlInts(__bufferShape as NSArray) }
}

extension MLState {
    @available(*, deprecated, message: "Use withMultiArray(for:) instead.")
    public func withMultiArray<R>(_ body: (MLMultiArray) -> R) throws -> R {
        // o macOS só aceita esta forma num modelo com um único estado; sem modelo carregado não há estado nenhum
        throw _mlMultiArrayError("The state object has no state buffer: the model declares no state.")
    }

    public func withMultiArray<R>(for stateName: String, _ body: (MLMultiArray) throws -> R) rethrows -> R {
        var buffer: MLMultiArray?
        __getMultiArray(forStateNamed: stateName._bridgeToObjectiveC()) { buffer = $0 }
        guard let b = buffer else {
            preconditionFailure("MLState.withMultiArray(for:): o modelo não declara o estado \"\(stateName)\"")
        }
        return try body(b)
    }
}

// ---------------------------------------------------------------- estrutura do modelo

public enum MLModelStructure: Sendable {
    public struct Program: Sendable {
        public struct ValueType: Sendable {
            internal init() {}
        }

        public struct Value: Sendable {
            internal init() {}
        }

        public struct NamedValueType: Sendable {
            public let name: String
            public let type: MLModelStructure.Program.ValueType

            internal init(_ o: __MLModelStructureProgramNamedValueType) {
                name = String(o.name)
                type = ValueType()
            }
        }

        public enum Binding: Sendable {
            case value(MLModelStructure.Program.Value)
            case name(String)
        }

        public struct Argument: Sendable {
            public let bindings: [MLModelStructure.Program.Binding]

            internal init(_ o: __MLModelStructureProgramArgument) {
                bindings = (o.bindings as NSArray).compactMap { e in
                    guard let b = e as? __MLModelStructureProgramBinding else { return nil }
                    if let n = b.name { return .name(String(n)) }
                    return .value(Value())
                }
            }
        }

        public struct Function: Sendable {
            public let inputs: [MLModelStructure.Program.NamedValueType]
            public let block: MLModelStructure.Program.Block

            internal init(_ o: __MLModelStructureProgramFunction) {
                inputs = _mlNamed(o.inputs as NSArray)
                block = Block(o.block)
            }
        }

        public struct Block: Sendable {
            public let inputs: [MLModelStructure.Program.NamedValueType]
            public let outputNames: [String]
            public let operations: [MLModelStructure.Program.Operation]

            internal init(_ o: __MLModelStructureProgramBlock) {
                inputs = _mlNamed(o.inputs as NSArray)
                outputNames = _mlStrings(o.outputNames as NSArray)
                operations = (o.operations as NSArray).compactMap { ($0 as? __MLModelStructureProgramOperation).map(Operation.init) }
            }
        }

        public struct Operation: Sendable {
            public let operatorName: String
            public let inputs: [String: MLModelStructure.Program.Argument]
            public let outputs: [MLModelStructure.Program.NamedValueType]
            public let blocks: [MLModelStructure.Program.Block]
            nonisolated(unsafe) internal let _objc: __MLModelStructureProgramOperation

            internal init(_ o: __MLModelStructureProgramOperation) {
                _objc = o
                operatorName = String(o.operatorName)
                var d = [String: Argument]()
                let dict = o.inputs as NSDictionary
                for k in dict.allKeys {
                    if let key = k as? NSString, let a = dict.object(forKey: key) as? __MLModelStructureProgramArgument {
                        d[String(key)] = Argument(a)
                    }
                }
                inputs = d
                outputs = _mlNamed(o.outputs as NSArray)
                blocks = (o.blocks as NSArray).compactMap { ($0 as? __MLModelStructureProgramBlock).map(Block.init) }
            }
        }

        public let functions: [String: MLModelStructure.Program.Function]

        internal init(_ o: __MLModelStructureProgram) {
            var d = [String: Function]()
            let dict = o.functions as NSDictionary
            for k in dict.allKeys {
                if let key = k as? NSString, let f = dict.object(forKey: key) as? __MLModelStructureProgramFunction {
                    d[String(key)] = Function(f)
                }
            }
            functions = d
        }
    }

    public struct NeuralNetwork: Sendable {
        public struct Layer: Sendable {
            public let name: String
            public let type: String
            public let inputNames: [String]
            public let outputNames: [String]
            nonisolated(unsafe) internal let _objc: __MLModelStructureNeuralNetworkLayer

            internal init(_ o: __MLModelStructureNeuralNetworkLayer) {
                _objc = o
                name = String(o.name)
                type = String(o.type)
                inputNames = _mlStrings(o.inputNames as NSArray)
                outputNames = _mlStrings(o.outputNames as NSArray)
            }
        }

        public let layers: [MLModelStructure.NeuralNetwork.Layer]

        internal init(_ o: __MLModelStructureNeuralNetwork) {
            layers = (o.layers as NSArray).compactMap { ($0 as? __MLModelStructureNeuralNetworkLayer).map(Layer.init) }
        }
    }

    public struct Pipeline: Sendable {
        public let subModelNames: [String]
        public let subModels: [MLModelStructure]

        internal init(_ o: __MLModelStructurePipeline) {
            subModelNames = _mlStrings(o.subModelNames as NSArray)
            subModels = (o.subModels as NSArray).compactMap { ($0 as? __MLModelStructure).map(MLModelStructure.init(_objc:)) }
        }
    }

    case neuralNetwork(MLModelStructure.NeuralNetwork)
    case program(MLModelStructure.Program)
    case pipeline(MLModelStructure.Pipeline)
    case unsupported

    internal init(_objc o: __MLModelStructure) {
        if let n = o.neuralNetwork { self = .neuralNetwork(NeuralNetwork(n)) }
        else if let p = o.program { self = .program(Program(p)) }
        else if let p = o.pipeline { self = .pipeline(Pipeline(p)) }
        else { self = .unsupported }
    }

    public static func load(contentsOf url: URL) async throws -> MLModelStructure {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<MLModelStructure, Error>) in
            __MLModelStructure.loadContents(of: url._bridgeToObjectiveC()) { s, e in
                if let s = s { k.resume(returning: MLModelStructure(_objc: s)) }
                else { k.resume(throwing: e ?? _mlMultiArrayError("The model structure could not be loaded.")) }
            }
        }
    }

    public static func load(asset: MLModelAsset) async throws -> MLModelStructure {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<MLModelStructure, Error>) in
            __MLModelStructure.load(asset) { s, e in
                if let s = s { k.resume(returning: MLModelStructure(_objc: s)) }
                else { k.resume(throwing: e ?? _mlMultiArrayError("The model structure could not be loaded.")) }
            }
        }
    }
}

internal func _mlStrings(_ a: NSArray) -> [String] { a.compactMap { ($0 as? NSString).map { String($0) } } }

internal func _mlNamed(_ a: NSArray) -> [MLModelStructure.Program.NamedValueType] {
    a.compactMap { ($0 as? __MLModelStructureProgramNamedValueType).map(MLModelStructure.Program.NamedValueType.init) }
}

// ---------------------------------------------------------------- plano de cálculo

public class MLComputePlan {
    public struct DeviceUsage: Sendable {
        public let supported: [MLComputeDevice]
        public let preferred: MLComputeDevice
    }

    public struct Cost: Sendable {
        public let weight: Double
    }

    final public let modelStructure: MLModelStructure
    nonisolated(unsafe) internal let _objc: __MLComputePlan

    internal init(_objc o: __MLComputePlan) {
        _objc = o
        modelStructure = MLModelStructure(_objc: o.modelStructure)
    }

    internal static func _finish(_ k: CheckedContinuation<MLComputePlan, Error>, _ p: __MLComputePlan?, _ e: Error?) {
        if let p = p { k.resume(returning: MLComputePlan(_objc: p)) }
        else { k.resume(throwing: e ?? _mlMultiArrayError("The compute plan could not be loaded.")) }
    }

    public static func load(asset: MLModelAsset, configuration: MLModelConfiguration) async throws -> MLComputePlan {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<MLComputePlan, Error>) in
            __MLComputePlan.load(asset, configuration: configuration) { p, e in _finish(k, p, e) }
        }
    }

    public static func load(contentsOf url: URL, configuration: MLModelConfiguration) async throws -> MLComputePlan {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<MLComputePlan, Error>) in
            __MLComputePlan.loadContents(of: url._bridgeToObjectiveC(), configuration: configuration) { p, e in _finish(k, p, e) }
        }
    }

    public func estimatedCost(of operation: MLModelStructure.Program.Operation) -> MLComputePlan.Cost? {
        _objc.estimatedCost(ofMLProgramOperation: operation._objc).map { Cost(weight: $0.weight) }
    }

    internal static func _usage(_ u: __MLComputePlanDeviceUsage?) -> DeviceUsage? {
        guard let u = u, let pref = MLComputeDevice(_objc: u.preferredComputeDevice as AnyObject) else { return nil }
        return DeviceUsage(supported: MLComputeDevice._list(u.supportedComputeDevices as NSArray), preferred: pref)
    }

    public func deviceUsage(for layer: MLModelStructure.NeuralNetwork.Layer) -> MLComputePlan.DeviceUsage? {
        MLComputePlan._usage(_objc.computeDeviceUsage(for: layer._objc))
    }

    public func deviceUsage(for operation: MLModelStructure.Program.Operation) -> MLComputePlan.DeviceUsage? {
        MLComputePlan._usage(_objc.computeDeviceUsage(forMLProgramOperation: operation._objc))
    }
}

extension MLComputePlan: @unchecked Sendable {}

// ---------------------------------------------------------------- valor de atributo Sendable

public struct MLSendableFeatureValue: Equatable, Sendable {
    internal enum _Storage: Equatable, Sendable {
        case undefined(Int)
        case int(Int)
        case float(Float)
        case double(Double)
        case string(String)
        case strings([String])
        case stringDictionary([String: Double])
        case integerDictionary([Int: Double])
        case shaped(shape: [Int], scalars: [Double], dataType: Int)
    }

    internal let _storage: _Storage

    internal init(_storage: _Storage) { self._storage = _storage }

    public var type: MLFeatureType {
        switch _storage {
        case .undefined(let t): return MLFeatureType(rawValue: t) ?? .invalid
        case .int: return .int64
        case .float, .double: return .double
        case .string: return .string
        case .strings: return .sequence
        case .stringDictionary, .integerDictionary: return .dictionary
        case .shaped: return .multiArray
        }
    }

    public var isUndefined: Bool { if case .undefined = _storage { return true }; return false }

    public var isScalar: Bool {
        switch _storage {
        case .int, .float, .double, .string: return true
        default: return false
        }
    }

    public var isShapedArray: Bool { if case .shaped = _storage { return true }; return false }

    public var integerValue: Int? { if case .int(let v) = _storage { return v }; return nil }

    public var floatValue: Float? {
        switch _storage {
        case .float(let v): return v
        case .double(let v): return Float(v)
        default: return nil
        }
    }

    public var doubleValue: Double? {
        switch _storage {
        case .float(let v): return Double(v)
        case .double(let v): return v
        default: return nil
        }
    }

    public var stringValue: String? { if case .string(let v) = _storage { return v }; return nil }

    public var stringArrayValue: [String]? { if case .strings(let v) = _storage { return v }; return nil }

    public var stringDictionaryValue: [String: Double]? { if case .stringDictionary(let v) = _storage { return v }; return nil }

    public var integerDictionaryValue: [Int: Double]? { if case .integerDictionary(let v) = _storage { return v }; return nil }

    public func shapedArrayValue<Scalar>(of type: Scalar.Type) -> MLShapedArray<Scalar>? where Scalar: MLShapedArrayScalar {
        guard case .shaped(let shape, let scalars, let dt) = _storage, dt == Int(Scalar.multiArrayDataType.rawValue) else { return nil }
        return MLShapedArray<Scalar>(scalars: scalars.map { _mlScalarFromDouble($0, as: Scalar.self) }, shape: shape)
    }

    public init(undefined type: MLFeatureType) { _storage = .undefined(Int(type.rawValue)) }

    public init(_ value: Int) { _storage = .int(value) }

    public init(_ value: Int32) { _storage = .int(Int(value)) }

    public init(_ value: Float) { _storage = .float(value) }

    public init(_ value: Double) { _storage = .double(value) }

    public init(_ value: String) { _storage = .string(value) }

    public init(_ value: [String]) { _storage = .strings(value) }

    public init(_ value: [String: Double]) { _storage = .stringDictionary(value) }

    public init(_ value: [String: Int]) { _storage = .stringDictionary(value.mapValues { Double($0) }) }

    public init(_ value: [Int: Double]) { _storage = .integerDictionary(value) }

    public init(_ value: [Int: Int]) { _storage = .integerDictionary(value.mapValues { Double($0) }) }

    public init<Scalar>(_ value: MLShapedArray<Scalar>) where Scalar: MLShapedArrayScalar {
        _storage = .shaped(shape: value.shape, scalars: value.scalars.map { _mlScalarToDouble($0) },
                           dataType: Int(Scalar.multiArrayDataType.rawValue))
    }

    public init?(_ value: MLFeatureValue) {
        if value.isUndefined { _storage = .undefined(Int(value.type.rawValue)); return }
        switch value.type {
        case .int64: _storage = .int(Int(value.int64Value))
        case .double: _storage = .double(value.doubleValue)
        case .string: _storage = .string(String(value.stringValue))
        case .sequence:
            guard let q = value.sequenceValue else { return nil }
            _storage = .strings(_mlStrings(q.stringValues as NSArray))
        case .dictionary:
            let d = value.dictionaryValue as NSDictionary
            var sd = [String: Double](), id = [Int: Double]()
            for k in d.allKeys {
                guard let v = d.object(forKey: k) as? NSNumber else { continue }
                if let s = k as? NSString { sd[String(s)] = v.doubleValue }
                else if let n = k as? NSNumber { id[n.intValue] = v.doubleValue }
            }
            _storage = id.isEmpty ? .stringDictionary(sd) : .integerDictionary(id)
        case .multiArray:
            guard let m = value.multiArrayValue else { return nil }
            _storage = .shaped(shape: _mlInts(m.shape as NSArray), scalars: m._doubles, dataType: Int(m.dataType.rawValue))
        default:
            return nil
        }
    }

    public static func == (a: MLSendableFeatureValue, b: MLSendableFeatureValue) -> Bool { a._storage == b._storage }
}

extension MLSendableFeatureValue: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch _storage {
        case .undefined: return "MLSendableFeatureValue(undefined: \(type))"
        case .int(let v): return "MLSendableFeatureValue(\(v))"
        case .float(let v): return "MLSendableFeatureValue(\(v))"
        case .double(let v): return "MLSendableFeatureValue(\(v))"
        case .string(let v): return "MLSendableFeatureValue(\"\(v)\")"
        case .strings(let v): return "MLSendableFeatureValue(\(v))"
        case .stringDictionary(let v): return "MLSendableFeatureValue(\(v))"
        case .integerDictionary(let v): return "MLSendableFeatureValue(\(v))"
        case .shaped(let shape, _, _): return "MLSendableFeatureValue(shapedArray: shape \(shape))"
        }
    }
}

extension MLFeatureValue {
    public convenience init(_ value: MLSendableFeatureValue) {
        switch value._storage {
        case .undefined(let t):
            self.init(__undefinedType: MLFeatureType(rawValue: t) ?? .invalid)
        case .int(let v): self.init(int64: Int64(v))
        case .float(let v): self.init(double: Double(v))
        case .double(let v): self.init(double: v)
        case .string(let v): self.init(string: v._bridgeToObjectiveC())
        case .strings(let v): self.init(sequence: MLSequence(stringArray: _mlNSArray(v.map { $0._bridgeToObjectiveC() })))
        case .stringDictionary(let v):
            let d = NSMutableDictionary()
            for (k, x) in v { d.setObject(NSNumber(value: x), forKey: k._bridgeToObjectiveC()) }
            try! self.init(dictionary: d)
        case .integerDictionary(let v):
            let d = NSMutableDictionary()
            for (k, x) in v { d.setObject(NSNumber(value: x), forKey: NSNumber(value: k)) }
            try! self.init(dictionary: d)
        case .shaped(let shape, let scalars, let dt):
            let m = try! MLMultiArray(shape: _mlNumbers(shape), dataType: MLMultiArrayDataType(rawValue: dt) ?? .double)
            m._fill(from: scalars)
            self.init(multiArray: m)
        }
    }
}

// ---------------------------------------------------------------- MLModel

extension MLModel {
    public class func load(contentsOf url: URL, configuration: MLModelConfiguration = MLModelConfiguration(), completionHandler handler: @escaping (Result<MLModel, Error>) -> Void) {
        __loadContents(of: url._bridgeToObjectiveC(), configuration: configuration) { m, e in
            if let m = m { handler(.success(m)) } else { handler(.failure(e ?? _mlMultiArrayError("The model could not be loaded."))) }
        }
    }

    public class func load(contentsOf url: URL, configuration: MLModelConfiguration = MLModelConfiguration()) async throws -> MLModel {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<MLModel, Error>) in
            nonisolated(unsafe) let kk = k
            __loadContents(of: url._bridgeToObjectiveC(), configuration: configuration) { m, e in
                if let m = m { kk.resume(returning: m) } else { kk.resume(throwing: e ?? _mlMultiArrayError("The model could not be loaded.")) }
            }
        }
    }

    public class func compileModel(at url: URL, completionHandler handler: @escaping (Result<URL, Error>) -> Void) {
        __compileModel(at: url._bridgeToObjectiveC()) { u, e in
            if let u = u { handler(.success(URL._unconditionallyBridgeFromObjectiveC(u))) } else { handler(.failure(e ?? _mlMultiArrayError("The model could not be compiled."))) }
        }
    }

    public class func compileModel(at url: URL) async throws -> URL {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<URL, Error>) in
            __compileModel(at: url._bridgeToObjectiveC()) { u, e in
                if let u = u { k.resume(returning: URL._unconditionallyBridgeFromObjectiveC(u)) } else { k.resume(throwing: e ?? _mlMultiArrayError("The model could not be compiled.")) }
            }
        }
    }

    public func makeState() -> MLState { __newState() }

    public func prediction(from input: any MLFeatureProvider, options: MLPredictionOptions = MLPredictionOptions()) async throws -> any MLFeatureProvider {
        let run: (any MLFeatureProvider, MLPredictionOptions) throws -> any MLFeatureProvider = self.prediction(from:options:)
        return try run(input, options)
    }

    public func prediction(from input: any MLFeatureProvider, using state: MLState, options: MLPredictionOptions = MLPredictionOptions()) async throws -> any MLFeatureProvider {
        let run: (any MLFeatureProvider, MLState, MLPredictionOptions) throws -> any MLFeatureProvider = self.prediction(from:using:options:)
        return try run(input, state, options)
    }

    public static var availableComputeDevices: [MLComputeDevice] { MLComputeDevice._list(__availableComputeDevices as NSArray) }
}

// previsão com tensores: cada MLTensor vira um MLMultiArray (Float32, ou Int32 para os tipos inteiros), e cada saída
// MLMultiArray volta como MLTensor
internal func _mlFeatures(_ inputs: [String: MLTensor]) throws -> MLDictionaryFeatureProvider {
    let d = NSMutableDictionary()
    for (name, t) in inputs {
        let dt: MLMultiArrayDataType = t._kind.isFloat ? .float32 : .int32
        let m = try MLMultiArray(shape: _mlNumbers(t.shape), dataType: dt)
        m._fill(from: t._scalars)
        d.setObject(MLFeatureValue(multiArray: m), forKey: name._bridgeToObjectiveC())
    }
    return try MLDictionaryFeatureProvider(dictionary: d)
}

internal func _mlTensors(_ out: any MLFeatureProvider) -> [String: MLTensor] {
    var r = [String: MLTensor]()
    for n in (out.featureNames as NSSet).allObjects {
        guard let name = n as? NSString, let v = out.featureValue(forName: name), let m = v.multiArrayValue else { continue }
        let kind: _MLTensorKind = (m.dataType == .int32) ? .int32 : .float
        r[String(name)] = MLTensor(_shape: _mlInts(m.shape as NSArray), kind: kind, scalars: m._doubles)
    }
    return r
}

extension MLModel {
    public func prediction(from inputs: [String: MLTensor]) async throws -> [String: MLTensor] {
        let provider = try _mlFeatures(inputs)
        let out = try await prediction(from: provider, options: MLPredictionOptions())
        return _mlTensors(out)
    }

    public func prediction(from inputs: [String: MLTensor], using state: MLState) async throws -> [String: MLTensor] {
        let provider = try _mlFeatures(inputs)
        let out = try await prediction(from: provider, using: state, options: MLPredictionOptions())
        return _mlTensors(out)
    }
}

extension MLTensor.IndexPath: Sendable {}
