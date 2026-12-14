// mOS — overlay Swift do CreateMLComponents: tipos de visão que não precisam do Core ML. Juntas e poses (seleção de
// pose e de juntas, período e contagem de repetições de um movimento pela autocorrelação das juntas), detecção de
// objetos (anotações, objetos detectados e a precisão média por rótulo), arquivos anotados por nome ou por pasta e as
// configurações dos estimadores de rede, regressão e séries temporais.
// Os extratores de pose e de imagem e os estimadores sobre MLShapedArray ficam de fora: o mOS não tem o módulo Swift
// do Core ML. Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import CoreGraphics
import UniformTypeIdentifiers

// MARK: - juntas e poses

/// os valores brutos são as chaves de ponto do Vision, as mesmas do VNRecognizedPointsObservation
public struct JointKey: Hashable, RawRepresentable, Sendable {
    public var rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public static let leftEar = JointKey(rawValue: "left_ear_joint")
    public static let leftEye = JointKey(rawValue: "left_eye_joint")
    public static let rightEar = JointKey(rawValue: "right_ear_joint")
    public static let rightEye = JointKey(rawValue: "right_eye_joint")
    public static let neck = JointKey(rawValue: "neck_1_joint")
    public static let nose = JointKey(rawValue: "head_joint")
    public static let leftShoulder = JointKey(rawValue: "left_shoulder_1_joint")
    public static let leftElbow = JointKey(rawValue: "left_forearm_joint")
    public static let leftWrist = JointKey(rawValue: "left_hand_joint")
    public static let rightShoulder = JointKey(rawValue: "right_shoulder_1_joint")
    public static let rightElbow = JointKey(rawValue: "right_forearm_joint")
    public static let rightWrist = JointKey(rawValue: "right_hand_joint")
    public static let root = JointKey(rawValue: "root")
    public static let leftHip = JointKey(rawValue: "left_upLeg_joint")
    public static let leftKnee = JointKey(rawValue: "left_leg_joint")
    public static let leftAnkle = JointKey(rawValue: "left_foot_joint")
    public static let rightHip = JointKey(rawValue: "right_upLeg_joint")
    public static let rightKnee = JointKey(rawValue: "right_leg_joint")
    public static let rightAnkle = JointKey(rawValue: "right_foot_joint")
    public static let thumbTip = JointKey(rawValue: "VNHLKTTIP")
    public static let thumbIP = JointKey(rawValue: "VNHLKTIP")
    public static let thumbMP = JointKey(rawValue: "VNHLKTMP")
    public static let thumbCMC = JointKey(rawValue: "VNHLKTCMC")
    public static let indexTip = JointKey(rawValue: "VNHLKITIP")
    public static let indexDIP = JointKey(rawValue: "VNHLKIDIP")
    public static let indexPIP = JointKey(rawValue: "VNHLKIPIP")
    public static let indexMCP = JointKey(rawValue: "VNHLKIMCP")
    public static let middleTip = JointKey(rawValue: "VNHLKMTIP")
    public static let middleDIP = JointKey(rawValue: "VNHLKMDIP")
    public static let middlePIP = JointKey(rawValue: "VNHLKMPIP")
    public static let middleMCP = JointKey(rawValue: "VNHLKMMCP")
    public static let ringTip = JointKey(rawValue: "VNHLKRTIP")
    public static let ringDIP = JointKey(rawValue: "VNHLKRDIP")
    public static let ringPIP = JointKey(rawValue: "VNHLKRPIP")
    public static let ringMCP = JointKey(rawValue: "VNHLKRMCP")
    public static let littleTip = JointKey(rawValue: "VNHLKPTIP")
    public static let littleDIP = JointKey(rawValue: "VNHLKPDIP")
    public static let littlePIP = JointKey(rawValue: "VNHLKPPIP")
    public static let littleMCP = JointKey(rawValue: "VNHLKPMCP")
    public static let wrist = JointKey(rawValue: "VNHLKWRI")
    public typealias RawValue = String
}

extension JointKey: CustomDebugStringConvertible {
    public var debugDescription: String { rawValue }
}

public struct JointPoint: Sendable {
    public let key: JointKey
    public var location: CGPoint
    public var confidence: Float
    public init(_ key: JointKey, location: CGPoint, confidence: Float) {
        self.key = key
        self.location = location
        self.confidence = confidence
    }
}

extension JointPoint: Equatable {}

public struct Pose: Sendable {
    public var keypoints: [JointKey: JointPoint]
    public init(from points: [JointKey: JointPoint]) { keypoints = points }

    /// área do retângulo que envolve as juntas com confiança suficiente
    public func boundingBoxArea(confidenceThreshold: Float = 0.2) -> Float {
        let pts = keypoints.values.filter { $0.confidence >= confidenceThreshold }.map(\.location)
        guard let x0 = pts.map(\.x).min(), let x1 = pts.map(\.x).max(), let y0 = pts.map(\.y).min(), let y1 = pts.map(\.y).max() else { return 0 }
        return Float((x1 - x0) * (y1 - y0))
    }
}

extension Pose: Equatable {}

public enum PoseSelectionStrategy: Sendable {
    case maximumBoundingBoxArea
    case highestJointLocation
    case lowestJointLocation
    case leftmostJointLocation
    case rightmostJointLocation
}

public struct PoseSelector: Transformer, Sendable {
    public var strategy: PoseSelectionStrategy
    public var confidenceThreshold: Float
    public init(strategy: PoseSelectionStrategy, confidenceThreshold: Float) {
        self.strategy = strategy
        self.confidenceThreshold = confidenceThreshold
    }
    public init(strategy: PoseSelectionStrategy) { self.init(strategy: strategy, confidenceThreshold: 0.2) }
    public init() { self.init(strategy: .maximumBoundingBoxArea) }

    /// a pose que vence pela estratégia (coordenadas normalizadas com a origem embaixo à esquerda, como no Vision);
    /// sem poses, uma pose vazia
    public func applied(to input: [Pose], eventHandler: EventHandler? = nil) -> Pose {
        func extremo(_ p: Pose, _ f: (CGPoint) -> CGFloat, maior: Bool) -> CGFloat? {
            let v = p.keypoints.values.filter { $0.confidence >= confidenceThreshold }.map { f($0.location) }
            return maior ? v.max() : v.min()
        }
        var melhor: (Pose, CGFloat)?
        for p in input {
            let nota: CGFloat?
            switch strategy {
            case .maximumBoundingBoxArea: nota = CGFloat(p.boundingBoxArea(confidenceThreshold: confidenceThreshold))
            case .highestJointLocation: nota = extremo(p, { $0.y }, maior: true)
            case .lowestJointLocation: nota = extremo(p, { $0.y }, maior: false).map { -$0 }
            case .leftmostJointLocation: nota = extremo(p, { $0.x }, maior: false).map { -$0 }
            case .rightmostJointLocation: nota = extremo(p, { $0.x }, maior: true)
            }
            guard let nota else { continue }
            if melhor == nil || nota > melhor!.1 { melhor = (p, nota) }
        }
        return melhor?.0 ?? input.first ?? Pose(from: [:])
    }

    public typealias Input = [Pose]
    public typealias Output = Pose
}

extension PoseSelector: CustomDebugStringConvertible {
    public var debugDescription: String { "PoseSelector(strategy: \(strategy), confidenceThreshold: \(confidenceThreshold))" }
}

public struct JointsSelector: Transformer, Sendable {
    public var ignoredJoints: [JointKey]?
    public var selectedJoints: [JointKey]?
    public init(ignoredJoints: [JointKey]) { self.ignoredJoints = ignoredJoints }
    public init(selectedJoints: [JointKey]) { self.selectedJoints = selectedJoints }

    public func applied(to input: Pose, eventHandler: EventHandler? = nil) -> Pose {
        var k = input.keypoints
        if let s = selectedJoints {
            let sel = Set(s)
            k = k.filter { sel.contains($0.key) }
        }
        if let i = ignoredJoints { for j in i { k[j] = nil } }
        return Pose(from: k)
    }

    public typealias Input = Pose
    public typealias Output = Pose
}

extension JointsSelector: CustomDebugStringConvertible {
    public var debugDescription: String {
        if let s = selectedJoints { return "JointsSelector(selectedJoints: \(s.map(\.rawValue)))" }
        return "JointsSelector(ignoredJoints: \((ignoredJoints ?? []).map(\.rawValue)))"
    }
}

// MARK: - período e contagem de repetições

/// série das juntas normalizadas (centro e escala do corpo em cada quadro), sem a média de cada coordenada
internal func _cmlcSerieJuntas(_ poses: [Pose]) -> [[Double]] {
    let chaves = Array(Set(poses.flatMap { $0.keypoints.keys })).sorted { $0.rawValue < $1.rawValue }
    guard !chaves.isEmpty else { return poses.map { _ in [] } }
    var ultimo = [Double](repeating: 0, count: chaves.count * 2)
    var serie: [[Double]] = []
    for p in poses {
        let pts = p.keypoints.values.map(\.location)
        let cx = pts.isEmpty ? 0 : Double(pts.map(\.x).reduce(0, +)) / Double(pts.count)
        let cy = pts.isEmpty ? 0 : Double(pts.map(\.y).reduce(0, +)) / Double(pts.count)
        let w = Double((pts.map(\.x).max() ?? 0) - (pts.map(\.x).min() ?? 0))
        let h = Double((pts.map(\.y).max() ?? 0) - (pts.map(\.y).min() ?? 0))
        let esc = Swift.max(w, h, 1e-6)
        var v = ultimo
        for (i, k) in chaves.enumerated() {
            guard let j = p.keypoints[k] else { continue }
            v[2 * i] = (Double(j.location.x) - cx) / esc
            v[2 * i + 1] = (Double(j.location.y) - cy) / esc
        }
        ultimo = v
        serie.append(v)
    }
    let d = serie[0].count
    for c in 0..<d {
        let m = serie.map { $0[c] }.reduce(0, +) / Double(serie.count)
        for t in serie.indices { serie[t][c] -= m }
    }
    return serie
}

/// período (em quadros) e periodicidade (0 a 1) pela autocorrelação normalizada da janela
internal func _cmlcPeriodo(_ s: ArraySlice<[Double]>) -> (Float, Float) {
    let x = Array(s)
    let n = x.count
    guard n >= 4, let d = x.first?.count, d > 0 else { return (0, 0) }
    func r(_ lag: Int) -> Double {
        var soma = 0.0
        for t in 0..<(n - lag) { for c in 0..<d { soma += x[t][c] * x[t + lag][c] } }
        return soma / Double(n - lag)
    }
    let r0 = r(0)
    guard r0 > 1e-12 else { return (0, 0) }
    var melhor = (lag: 0, valor: 0.0)
    var cruzou = false
    var anterior = 1.0
    for lag in 1...(n / 2) {
        let v = r(lag) / r0
        if v < 0 { cruzou = true }
        // o primeiro pico depois de a autocorrelação cruzar o zero
        if cruzou, v > melhor.valor, v >= anterior { melhor = (lag, v) }
        anterior = v
    }
    guard melhor.lag > 0 else { return (0, 0) }
    return (Float(melhor.lag), Float(Swift.min(1, Swift.max(0, melhor.valor))))
}

public struct HumanBodyActionPeriodPredictor: Transformer, Sendable {
    public typealias Input = [Pose]
    public typealias Output = [HumanBodyActionPeriodPredictor.Prediction]
    public init() {}

    /// uma previsão por quadro, com a janela de até 64 quadros centrada nele
    public func applied(to input: [Pose], eventHandler: EventHandler? = nil) async throws -> [HumanBodyActionPeriodPredictor.Prediction] {
        let serie = _cmlcSerieJuntas(input)
        let meia = 32
        var r: [Prediction] = []
        r.reserveCapacity(serie.count)
        for i in serie.indices {
            try Task.checkCancellation()
            let a = Swift.max(0, i - meia), b = Swift.min(serie.count, i + meia)
            let (p, q) = _cmlcPeriodo(serie[a..<b])
            r.append(Prediction(period: p, periodicity: q))
        }
        return r
    }
}

extension HumanBodyActionPeriodPredictor {
    public struct Prediction {
        public var period: Float
        public var periodicity: Float
        public init(period: Float, periodicity: Float) {
            self.period = period
            self.periodicity = periodicity
        }
    }
}

extension HumanBodyActionPeriodPredictor.Prediction: Encodable {}
extension HumanBodyActionPeriodPredictor.Prediction: Decodable {}
extension HumanBodyActionPeriodPredictor.Prediction: Equatable {}

public struct HumanBodyActionCounter: TemporalTransformer, Sendable {
    public typealias Input = [Pose]
    public typealias Output = Float
    public typealias OutputSequence = HumanBodyActionCounter.CumulativeSumSequence
    public init() {}

    /// cada janela soma as repetições que cabem nela (quadros / período) quando o movimento é periódico
    /// (periodicidade de ao menos 0,5); as janelas são tomadas como consecutivas, sem sobreposição
    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> HumanBodyActionCounter.OutputSequence where S: TemporalSequence, S.Feature == [Pose] {
        let incrementos = _cmlcMapaTemporal(input) { (janela: [Pose]) -> Float in
            let serie = _cmlcSerieJuntas(janela)
            let (p, q) = _cmlcPeriodo(serie[...])
            return p > 0 && q >= 0.5 ? Float(janela.count) / p : 0
        }
        return CumulativeSumSequence(_base: incrementos)
    }
}

extension HumanBodyActionCounter {
    public struct CumulativeSumSequence: TemporalSequence {
        public typealias AsyncIterator = HumanBodyActionCounter.CumulativeSumSequence.Iterator
        public typealias Feature = Float
        internal let _base: AnyTemporalSequence<Float>
        public var count: Int? { _base.count }
        public func makeAsyncIterator() -> HumanBodyActionCounter.CumulativeSumSequence.Iterator {
            Iterator(_base: _base.makeAsyncIterator(), _soma: 0)
        }
        public typealias Element = TemporalFeature<HumanBodyActionCounter.CumulativeSumSequence.Feature>
    }
}

extension HumanBodyActionCounter.CumulativeSumSequence {
    public struct Iterator: AsyncIteratorProtocol {
        internal var _base: AnyTemporalIterator<TemporalFeature<Float>>
        internal var _soma: Float
        public mutating func next() async throws -> TemporalFeature<Float>? {
            guard let x = try await _base.next() else { return nil }
            _soma += x.feature
            return TemporalFeature(id: x.id, feature: _soma)
        }
        public typealias Element = TemporalFeature<Float>
    }
}

extension HumanBodyActionCounter.CumulativeSumSequence: @unchecked Sendable {}
extension HumanBodyActionCounter.CumulativeSumSequence.Iterator: @unchecked Sendable {}

// MARK: - detecção de objetos

public struct DetectedObject<Label>: Equatable where Label: Comparable, Label: Hashable {
    public var boundingBox: CGRect
    public var label: Label
    public var confidence: Float
    public init(boundingBox: CGRect, label: Label, probability: Float) {
        self.boundingBox = boundingBox
        self.label = label
        confidence = probability
    }
}

internal enum _CMLCChavesDetectado: String, CodingKey { case boundingBox, label, confidence }

extension DetectedObject: Encodable where Label: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesDetectado.self)
        try c.encode(boundingBox, forKey: .boundingBox)
        try c.encode(label, forKey: .label)
        try c.encode(confidence, forKey: .confidence)
    }
}

extension DetectedObject: Decodable where Label: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesDetectado.self)
        self.init(boundingBox: try c.decode(CGRect.self, forKey: .boundingBox), label: try c.decode(Label.self, forKey: .label),
                  probability: try c.decode(Float.self, forKey: .confidence))
    }
}

extension DetectedObject: Sendable where Label: Sendable {}

public struct ObjectDetectionAnnotation<Label>: Decodable, Equatable where Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public struct Annotation: Equatable {
        public let boundingBox: CGRect
        public let label: Label
        public enum CodingKeys: String, CodingKey {
            case boundingBox
            case label
        }
    }

    public let imageFileName: String
    public let objects: [ObjectDetectionAnnotation<Label>.Annotation]
    public let prominentObject: Label

    public enum CodingKeys: String, CodingKey {
        case imageFileName
        case objects
        case prominentObject
    }

    /// sem `prominentObject`, vale o rótulo do maior objeto
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        imageFileName = try c.decode(String.self, forKey: .imageFileName)
        objects = try c.decodeIfPresent([Annotation].self, forKey: .objects) ?? []
        if let p = try c.decodeIfPresent(Label.self, forKey: .prominentObject) {
            prominentObject = p
        } else if let maior = objects.max(by: { $0.boundingBox.width * $0.boundingBox.height < $1.boundingBox.width * $1.boundingBox.height }) {
            prominentObject = maior.label
        } else {
            throw DecodingError.keyNotFound(CodingKeys.prominentObject, DecodingError.Context(codingPath: c.codingPath, debugDescription: "No prominent object and no objects."))
        }
    }
}

extension ObjectDetectionAnnotation: Identifiable {
    public var id: String { imageFileName }
    public typealias ID = String
}

extension ObjectDetectionAnnotation: Sendable where Label: Sendable {}

extension ObjectDetectionAnnotation.Annotation: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        boundingBox = try c.decode(CGRect.self, forKey: .boundingBox)
        label = try c.decode(Label.self, forKey: .label)
    }
}

extension ObjectDetectionAnnotation.Annotation: Sendable where Label: Sendable {}

internal func _cmlcIoU(_ a: CGRect, _ b: CGRect) -> Double {
    let i = a.intersection(b)
    guard !i.isNull, !i.isEmpty else { return 0 }
    let ai = Double(i.width * i.height)
    let u = Double(a.width * a.height + b.width * b.height) - ai
    return u > 0 ? ai / u : 0
}

public struct ObjectDetectionMetrics<Label> where Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public var labels: Set<Label>
    /// limiar de confiança dos rótulos que não estão em `confidenceThresholds`
    public var defaultConfidenceThreshold: Float
    public init() {
        labels = []
        defaultConfidenceThreshold = 0
    }

    public static func extractLabels(from annotations: [ObjectDetectionAnnotation<Label>]) -> Set<Label> {
        Set(annotations.flatMap { $0.objects.map(\.label) })
    }

    internal func _rotulos(_ annotations: [ObjectDetectionAnnotation<Label>]) -> [Label] {
        (labels.isEmpty ? Self.extractLabels(from: annotations) : labels).sorted()
    }

    /// AP de um rótulo: casamento guloso por confiança (IoU mínimo dado, cada verdade uma vez) e área sob a curva de
    /// precisão interpolada, em todos os pontos (como no VOC 2010+)
    internal func _ap(_ l: Label, _ predictions: [[DetectedObject<Label>]], _ annotations: [ObjectDetectionAnnotation<Label>], _ limiar: Float, _ iou: Double) -> Double {
        var verdades: [[CGRect]] = annotations.map { $0.objects.filter { $0.label == l }.map(\.boundingBox) }
        let total = verdades.map(\.count).reduce(0, +)
        guard total > 0 else { return 0 }
        var dets: [(img: Int, caixa: CGRect, conf: Float)] = []
        for (i, ps) in predictions.enumerated() where i < annotations.count {
            for p in ps where p.label == l && p.confidence >= limiar { dets.append((i, p.boundingBox, p.confidence)) }
        }
        dets.sort { $0.conf > $1.conf }
        var tp = 0, fp = 0
        var curva: [(r: Double, p: Double)] = []
        for d in dets {
            var melhor = (-1, iou)
            for (j, v) in verdades[d.img].enumerated() {
                let o = _cmlcIoU(d.caixa, v)
                if o >= melhor.1 { melhor = (j, o) }
            }
            if melhor.0 >= 0 {
                tp += 1
                verdades[d.img].remove(at: melhor.0)
            } else {
                fp += 1
            }
            curva.append((Double(tp) / Double(total), Double(tp) / Double(tp + fp)))
        }
        var ap = 0.0, rAnterior = 0.0
        for k in curva.indices {
            let pMax = curva[k...].map(\.p).max() ?? 0
            ap += (curva[k].r - rAnterior) * pMax
            rAnterior = curva[k].r
        }
        return ap
    }

    public func averagePrecision<Scalar>(predictions: [[DetectedObject<Label>]], annotations: [ObjectDetectionAnnotation<Label>], confidenceThresholds: [Label: Float] = [:], overlapThreshold: Double = 0.5) -> [Label: Scalar] where Scalar: BinaryFloatingPoint {
        var r: [Label: Scalar] = [:]
        for l in _rotulos(annotations) {
            r[l] = Scalar(_ap(l, predictions, annotations, confidenceThresholds[l] ?? defaultConfidenceThreshold, overlapThreshold))
        }
        return r
    }

    public func meanAveragePrecision<Scalar>(predictions: [[DetectedObject<Label>]], annotations: [ObjectDetectionAnnotation<Label>], confidenceThresholds: [Label: Float] = [:], overlapThreshold: Double = 0.5) -> Scalar where Scalar: BinaryFloatingPoint {
        let ap: [Label: Double] = averagePrecision(predictions: predictions, annotations: annotations, confidenceThresholds: confidenceThresholds, overlapThreshold: overlapThreshold)
        return ap.isEmpty ? 0 : Scalar(ap.values.reduce(0, +) / Double(ap.count))
    }

    /// média da AP nos limiares de IoU de 0,5 a 0,95 em passos de 0,05 (como no COCO)
    public func averageOfAveragePrecisionAtVariedThresholds<Scalar>(predictions: [[DetectedObject<Label>]], annotations: [ObjectDetectionAnnotation<Label>], confidenceThresholds: [Label: Float] = [:]) -> [Label: Scalar] where Scalar: BinaryFloatingPoint {
        let limiares = (0..<10).map { 0.5 + 0.05 * Double($0) }
        var r: [Label: Scalar] = [:]
        for l in _rotulos(annotations) {
            let c = confidenceThresholds[l] ?? defaultConfidenceThreshold
            r[l] = Scalar(limiares.map { _ap(l, predictions, annotations, c, $0) }.reduce(0, +) / Double(limiares.count))
        }
        return r
    }

    public func averageOfMeanAveragePrecisionAtVariedThresholds<Scalar>(predictions: [[DetectedObject<Label>]], annotations: [ObjectDetectionAnnotation<Label>], confidenceThresholds: [Label: Float] = [:]) -> Scalar where Scalar: BinaryFloatingPoint {
        let ap: [Label: Double] = averageOfAveragePrecisionAtVariedThresholds(predictions: predictions, annotations: annotations, confidenceThresholds: confidenceThresholds)
        return ap.isEmpty ? 0 : Scalar(ap.values.reduce(0, +) / Double(ap.count))
    }
}

extension ObjectDetectionMetrics: Sendable where Label: Sendable {}

// MARK: - arquivos anotados

public struct AnnotatedFiles: Collection {
    public typealias Element = AnnotatedFeature<URL, String>
    public typealias Index = Array<AnnotatedFiles.Element>.Index
    internal var _itens: [Element]

    public var startIndex: AnnotatedFiles.Index { _itens.startIndex }
    public var endIndex: AnnotatedFiles.Index { _itens.endIndex }
    public subscript(index: AnnotatedFiles.Index) -> IndexingIterator<AnnotatedFiles>.Element { _itens[index] }
    public func index(after i: AnnotatedFiles.Index) -> AnnotatedFiles.Index { _itens.index(after: i) }

    public typealias Indices = DefaultIndices<AnnotatedFiles>
    public typealias Iterator = IndexingIterator<AnnotatedFiles>
    public typealias SubSequence = Slice<AnnotatedFiles>
}

internal func _cmlcEhPasta(_ caminho: String) -> Bool {
    var d = false
    return FileManager.default.fileExists(atPath: caminho, isDirectory: &d) && d
}

/// arquivos visíveis da pasta (ou da árvore toda) cujo tipo, pela extensão, conforma com `tipo`
internal func _cmlcArquivos(_ url: URL, _ tipo: UTType, recursivo: Bool) throws -> [URL] {
    guard _cmlcEhPasta(url.path) else { throw DatasetError.missingResource(url) }
    let fm = FileManager.default
    let nomes: [String]
    do {
        nomes = recursivo ? try fm.subpathsOfDirectory(atPath: url.path) : try fm.contentsOfDirectory(atPath: url.path)
    } catch {
        throw DatasetError.unreadableResource(url)
    }
    return nomes.filter { n in !n.split(separator: "/").contains { $0.hasPrefix(".") } }
        .map { url.appendingPathComponent($0) }
        .filter { u in
            guard !_cmlcEhPasta(u.path), let t = UTType(filenameExtension: u.pathExtension) else { return false }
            return t.conforms(to: tipo)
        }
        .sorted { $0.path < $1.path }
}

extension AnnotatedFiles {
    /// o rótulo é o pedaço `index` do nome do arquivo (sem a extensão) cortado em `separator`
    public init(labeledByNamesAt url: URL, separator: Character = ".", index: Int = 0, type: UTType, continueOnFailure: Bool = false) throws {
        var itens: [Element] = []
        for u in try _cmlcArquivos(url, type, recursivo: false) {
            let partes = u.deletingPathExtension().lastPathComponent.split(separator: separator, omittingEmptySubsequences: false)
            guard index >= 0, index < partes.count, !partes[index].isEmpty else {
                if continueOnFailure { continue }
                throw DatasetError.incorrectName(u, debugDescription: "The file name has no component at index \(index) separated by '\(separator)'.")
            }
            itens.append(AnnotatedFeature(feature: u, annotation: String(partes[index])))
        }
        _itens = itens
    }

    /// o rótulo é o nome da subpasta de primeiro nível onde o arquivo está
    public init(labeledBySubdirectoryNamesAt url: URL, type: UTType, continueOnFailure: Bool = false) throws {
        guard _cmlcEhPasta(url.path), let nomes = try? FileManager.default.contentsOfDirectory(atPath: url.path) else {
            throw DatasetError.missingResource(url)
        }
        var itens: [Element] = []
        for s in nomes.filter({ !$0.hasPrefix(".") }).sorted().map({ url.appendingPathComponent($0) }) {
            guard _cmlcEhPasta(s.path) else { continue }
            let arquivos: [URL]
            do {
                arquivos = try _cmlcArquivos(s, type, recursivo: true)
            } catch {
                if continueOnFailure { continue }
                throw error
            }
            for u in arquivos { itens.append(AnnotatedFeature(feature: u, annotation: s.lastPathComponent)) }
        }
        _itens = itens
    }
}

extension AnnotatedFiles: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_itens)
    }
}

extension AnnotatedFiles: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        _itens = try c.decode([Element].self)
    }
}

extension AnnotatedFiles: Equatable {
    public static func == (a: AnnotatedFiles, b: AnnotatedFiles) -> Bool { a._itens == b._itens }
}

extension AnnotatedFiles: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_itens) }
}

extension AnnotatedFiles: Sendable {}

// MARK: - configurações

public struct FullyConnectedNetworkConfiguration: Hashable, Codable, Sendable {
    public var hiddenUnitCounts: [Int] = [100]
    public var learningRate: Float = 0.001
    public var maximumIterations: Int = 1000
    public var dropoutProbability: Float = 0.2
    public var batchSize: Int = 16
    public var earlyStoppingTolerance: Double = 0.01
    public var earlyStopIterationCount: Int = 10
    public var randomSeed: Int = 0
    public init() {}
}

public struct MultivariateLinearRegressorConfiguration: Hashable, Codable, Sendable {
    public var batchSize: Int = 32
    public var maximumIterationCount: Int = 25
    public var earlyStoppingTolerance: Float = 0.01
    public var earlyStoppingIterationCount: Int = 5
    public var learningRate: Float = 0.005
    public var randomSeed: Int?
    public init() {}
}

public struct LinearTimeSeriesForecasterConfiguration: Hashable, Codable, Sendable {
    public var inputWindowSize: Int
    public var forecastWindowSize: Int
    public var batchSize: Int = 32
    public var maximumIterationCount: Int = 25
    public var earlyStoppingTolerance: Float = 0.01
    public var earlyStoppingIterationCount: Int = 5
    public var learningRate: Float = 0.005
    public var randomSeed: Int?
    public init(inputWindowSize: Int, forecastWindowSize: Int) {
        self.inputWindowSize = inputWindowSize
        self.forecastWindowSize = forecastWindowSize
    }
}

public struct TimeSeriesClassifierConfiguration: Hashable, Codable, Sendable {
    public var minimumSequenceLength: Int = 100
    public var maximumSequenceLength: Int = 1000
    public var batchSize: Int = 32
    public var maximumIterationCount: Int = 25
    public var earlyStoppingTolerance: Float = 0.01
    public var earlyStoppingIterationCount: Int = 5
    public var learningRate: Float = 0.005
    public var randomSeed: Int?
    public init() {}
}
