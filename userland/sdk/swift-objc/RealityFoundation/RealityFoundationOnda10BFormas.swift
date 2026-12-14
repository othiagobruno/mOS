// mOS — RealityFoundation, onda 10 (grupo B): pesos de blend shapes por entidade (BlendShapeWeightsMapping,
// BlendShapeWeightsData, BlendShapeWeightsSet e BlendShapeWeightsComponent) e o Codable de BlendShapeWeights.
// O formato e os nomes seguem o RealityKit do macOS (medidos lá): o mapeamento de uma malha tem uma entrada por parte
// com blend shapes, de id "<modelo>/<parte>-<n>" e nomes de peso em ordem alfabética; o conjunto só troca entradas
// que já existem (set de um id novo não acrescenta nada e devolve nil).
import Foundation

extension BlendShapeWeights: Codable {
    private enum _Chaves: String, CodingKey { case coreWeights }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(_pesos, forKey: .coreWeights)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        self.init(try c.decode([Float].self, forKey: .coreWeights))
    }
}

public class BlendShapeWeightsMapping: Resource {
    /// (id da entrada, nomes dos pesos), na ordem do recurso
    internal let _entradas: [(String, [String])]

    public init(meshResource: MeshResource) {
        // o init do macOS não é do ator principal: lê o conteúdo (imutável depois de gerado) sem exigir a thread
        let ler: @MainActor () -> MeshResource.Contents = { meshResource.contents }
        let modelos = unsafeBitCast(ler, to: (() -> MeshResource.Contents).self)().models
        var e: [(String, [String])] = []
        var n = 0
        for m in modelos {
            for p in m.parts {
                let nomes = p.buffers.keys.filter(\.isBlendShape).map(\.name).sorted()
                guard !nomes.isEmpty else { continue }
                e.append(("\(m.id)/\(p.id)-\(n)", nomes))
                n += 1
            }
        }
        _entradas = e
    }

    public init(blendShapeName: String, weightNames: [String]) { _entradas = [(blendShapeName, weightNames)] }

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }
}

extension BlendShapeWeightsMapping: @unchecked Sendable {}

public struct BlendShapeWeightsData: Identifiable {
    public typealias ID = String

    internal var _id: String
    internal var _nomes: [String]
    internal var _pesos: BlendShapeWeights

    public init(id: BlendShapeWeightsData.ID, weights: [(String, BlendShapeWeights.Element)]) {
        _id = id
        _nomes = weights.map(\.0)
        _pesos = BlendShapeWeights(weights.map(\.1))
    }

    public var id: BlendShapeWeightsData.ID { _id }

    /// trocar os pesos mantém os nomes; a contagem tem de casar com a dos nomes para o peso valer na malha
    public var weights: BlendShapeWeights {
        get { _pesos }
        set { _pesos = newValue }
    }

    public var weightNames: [String] { _nomes }
}

public struct BlendShapeWeightsSet {
    public typealias Element = BlendShapeWeightsData

    internal var _dados: [BlendShapeWeightsData]

    public init() { _dados = [] }

    internal init(_dados: [BlendShapeWeightsData]) { self._dados = _dados }

    /// a entrada padrão é a primeira; atribuir troca a entrada de mesmo id
    public var `default`: BlendShapeWeightsSet.Element? {
        get { _dados.first }
        set { if let v = newValue { set(v) } }
    }

    public var count: Int { _dados.count }

    public var isEmpty: Bool { _dados.isEmpty }

    public subscript(blendShapeName: String) -> BlendShapeWeightsSet.Element? { _dados.first { $0.id == blendShapeName } }

    public func contains(_ blendShapeName: String) -> Bool { _dados.contains { $0.id == blendShapeName } }

    @discardableResult
    public mutating func set(_ newValue: BlendShapeWeightsSet.Element) -> BlendShapeWeightsSet.Element? {
        guard let i = _dados.firstIndex(where: { $0.id == newValue.id }) else { return nil }
        let velho = _dados[i]
        _dados[i] = newValue
        return velho
    }
}

extension BlendShapeWeightsSet: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[BlendShapeWeightsData]>

        public mutating func next() -> BlendShapeWeightsSet.Element? { _base.next() }

        public typealias Element = BlendShapeWeightsSet.Element
    }

    public func makeIterator() -> BlendShapeWeightsSet.Iterator { Iterator(_base: _dados.makeIterator()) }
}

extension BlendShapeWeightsSet: Collection {
    public typealias Index = Int

    public var startIndex: BlendShapeWeightsSet.Index { _dados.startIndex }

    public var endIndex: BlendShapeWeightsSet.Index { _dados.endIndex }

    public func index(of blendShapeName: String) -> BlendShapeWeightsSet.Index? { _dados.firstIndex { $0.id == blendShapeName } }

    /// a entrada no índice; atribuir troca só os pesos (o id e os nomes são os do mapeamento)
    public subscript(index: BlendShapeWeightsSet.Index) -> BlendShapeWeightsSet.Element {
        get { _dados[index] }
        set { _dados[index]._pesos = newValue._pesos }
    }

    public func index(after i: BlendShapeWeightsSet.Index) -> BlendShapeWeightsSet.Index { _dados.index(after: i) }

    public typealias Indices = DefaultIndices<BlendShapeWeightsSet>
    public typealias SubSequence = Slice<BlendShapeWeightsSet>
}

public struct BlendShapeWeightsComponent: Component {
    internal var _conjunto: BlendShapeWeightsSet

    /// uma entrada por grupo do mapeamento, com todos os pesos em 0
    public init(weightsMapping: BlendShapeWeightsMapping) {
        _conjunto = BlendShapeWeightsSet(_dados: weightsMapping._entradas.map { e in
            BlendShapeWeightsData(id: e.0, weights: e.1.map { ($0, Float(0)) })
        })
    }

    public var weightSet: BlendShapeWeightsSet {
        get { _conjunto }
        set { _conjunto = newValue }
    }
}

extension BlendShapeWeightsComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> BlendShapeWeightsComponent {
        _rkLerComponente(coreComponent, BlendShapeWeightsComponent.self)
    }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: BlendShapeWeightsComponent.self) }
}
