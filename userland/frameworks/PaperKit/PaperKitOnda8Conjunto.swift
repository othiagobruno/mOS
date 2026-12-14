// mOS — PaperKit (onda 8): MarkupOrderedSet, a lista ordenada e sem repetição dos elementos de uma anotação (a ordem
// é a de desenho, de trás para a frente), e MarkupOrderedSet.ElementID, a chave de cada elemento. Dois elementos com o
// mesmo elementID são o mesmo elemento: append e insert não repetem, updateOrAppend troca no lugar.
//
// Os traços do PencilKit (PKStroke, removeStroke, subscript por UUID, strokes) ficam de fora: o mOS ainda não tem o
// módulo Swift do PencilKit. O caso .stroke(UUID) da chave existe, porque só leva o UUID.

import Foundation

public struct MarkupOrderedSet: Sendable {
    public typealias Element = any Markup

    internal var elementos: [any Markup] = []
    internal var posicoes: [ElementID: Int] = [:]

    public init() {}

    internal mutating func reindexar(aPartirDe inicio: Int = 0) {
        if inicio == 0 { posicoes.removeAll(keepingCapacity: true) }
        var i = inicio
        while i < elementos.count {
            posicoes[elementos[i].elementID] = i
            i += 1
        }
    }

    @discardableResult
    public mutating func append(_ item: MarkupOrderedSet.Element) -> (inserted: Bool, index: Int) {
        if let i = posicoes[item.elementID] { return (false, i) }
        elementos.append(item)
        posicoes[item.elementID] = elementos.count - 1
        return (true, elementos.count - 1)
    }

    public mutating func append(contentsOf elements: some Sequence<Element>) {
        for e in elements { append(e) }
    }

    @discardableResult
    public mutating func insert(_ item: MarkupOrderedSet.Element, at index: Int) -> (inserted: Bool, index: Int) {
        if let i = posicoes[item.elementID] { return (false, i) }
        precondition(index >= 0 && index <= elementos.count, "MarkupOrderedSet.insert: índice fora da lista")
        elementos.insert(item, at: index)
        reindexar(aPartirDe: index)
        return (true, index)
    }

    public func contains(_ element: MarkupOrderedSet.Element) -> Bool {
        posicoes[element.elementID] != nil
    }

    public func firstIndex(of element: MarkupOrderedSet.Element) -> Int? {
        posicoes[element.elementID]
    }

    @discardableResult
    public mutating func remove(_ member: MarkupOrderedSet.Element) -> MarkupOrderedSet.Element? {
        removeElement(for: member.elementID)
    }

    /// Troca o elemento de mesma chave (e devolve o antigo) ou, se não houver, põe no fim (e devolve nil).
    @discardableResult
    public mutating func updateOrAppend(_ item: MarkupOrderedSet.Element) -> MarkupOrderedSet.Element? {
        if let i = posicoes[item.elementID] {
            let antigo = elementos[i]
            elementos[i] = item
            return antigo
        }
        append(item)
        return nil
    }

    @discardableResult
    public mutating func removeElement(for id: MarkupOrderedSet.ElementID) -> MarkupOrderedSet.Element? {
        guard let i = posicoes[id] else { return nil }
        return remove(at: i)
    }

    @discardableResult
    public mutating func removeElement<T>(for id: MarkupID<T>) -> T? where T: Markup {
        removeElement(for: ElementID(id)) as? T
    }

    public subscript(id: MarkupOrderedSet.ElementID) -> MarkupOrderedSet.Element? {
        get { posicoes[id].map { elementos[$0] } }
        set {
            if let novo = newValue {
                if let i = posicoes[id] {
                    elementos[i] = novo
                    if novo.elementID != id { reindexar() }
                } else {
                    append(novo)
                }
            } else {
                removeElement(for: id)
            }
        }
    }

    public subscript<T>(id: MarkupID<T>) -> T? where T: Markup {
        get { self[ElementID(id)] as? T }
        set { self[ElementID(id)] = newValue }
    }

    public var count: Int { elementos.count }
}

extension MarkupOrderedSet: BidirectionalCollection, RandomAccessCollection {
    public struct Iterator: IteratorProtocol {
        internal let elementos: [any Markup]
        internal var posicao = 0

        public mutating func next() -> (any Markup)? {
            guard posicao < elementos.count else { return nil }
            defer { posicao += 1 }
            return elementos[posicao]
        }

        public typealias Element = any Markup
    }

    public func makeIterator() -> MarkupOrderedSet.Iterator { Iterator(elementos: elementos) }

    public typealias Indices = Range<MarkupOrderedSet.Index>
    public typealias SubSequence = Slice<MarkupOrderedSet>
}

extension MarkupOrderedSet {
    public typealias Index = Int

    public var startIndex: MarkupOrderedSet.Index { 0 }
    public var endIndex: MarkupOrderedSet.Index { elementos.count }
    public func index(after i: MarkupOrderedSet.Index) -> MarkupOrderedSet.Index { i + 1 }

    @discardableResult
    public mutating func remove(at index: Int) -> MarkupOrderedSet.Element {
        let e = elementos.remove(at: index)
        posicoes[e.elementID] = nil
        if index < elementos.count { reindexar(aPartirDe: index) }
        return e
    }

    public mutating func removeAll(where shouldBeRemoved: (MarkupOrderedSet.Element) throws -> Bool) rethrows {
        let antes = elementos.count
        try elementos.removeAll(where: shouldBeRemoved)
        if elementos.count != antes { reindexar() }
    }

    public subscript(index: Int) -> MarkupOrderedSet.Element {
        get { elementos[index] }
        set {
            let antigo = elementos[index].elementID
            elementos[index] = newValue
            if newValue.elementID != antigo { reindexar() }
        }
    }
}

extension MarkupOrderedSet {
    /// As chaves dos elementos, na mesma ordem.
    public struct ElementIDs: RandomAccessCollection {
        internal let chaves: [MarkupOrderedSet.ElementID]

        public typealias Element = MarkupOrderedSet.ElementID
        public typealias Index = Int

        public var startIndex: MarkupOrderedSet.ElementIDs.Index { 0 }
        public var endIndex: MarkupOrderedSet.ElementIDs.Index { chaves.count }
        public func index(after i: MarkupOrderedSet.ElementIDs.Index) -> MarkupOrderedSet.ElementIDs.Index { i + 1 }
        public subscript(position: MarkupOrderedSet.ElementIDs.Index) -> MarkupOrderedSet.ElementIDs.Element { chaves[position] }

        public typealias Indices = Range<MarkupOrderedSet.ElementIDs.Index>
        public typealias Iterator = IndexingIterator<MarkupOrderedSet.ElementIDs>
        public typealias SubSequence = Slice<MarkupOrderedSet.ElementIDs>
    }

    public var ids: MarkupOrderedSet.ElementIDs { ElementIDs(chaves: elementos.map { $0.elementID }) }
}

// MARK: - ElementID

extension MarkupOrderedSet {
    public enum ElementID: Sendable, Hashable, RawRepresentable, Codable {
        case shape(MarkupID<ShapeMarkup>)
        case image(MarkupID<ImageMarkup>)
        case link(MarkupID<LinkMarkup>)
        case loupe(MarkupID<LoupeMarkup>)
        case stroke(UUID)

        public init<T>(_ id: MarkupID<T>) where T: Markup {
            switch T.self {
            case is ImageMarkup.Type: self = .image(MarkupID<ImageMarkup>(bruto: id.rawValue))
            case is LinkMarkup.Type: self = .link(MarkupID<LinkMarkup>(bruto: id.rawValue))
            case is LoupeMarkup.Type: self = .loupe(MarkupID<LoupeMarkup>(bruto: id.rawValue))
            default: self = .shape(MarkupID<ShapeMarkup>(bruto: id.rawValue))
            }
        }

        public init(_ id: UUID) { self = .stroke(id) }

        // forma binária: um byte com o tipo (1 forma, 2 imagem, 3 link, 4 lupa, 5 traço) e os bytes da chave
        private var etiqueta: UInt8 {
            switch self {
            case .shape: return 1
            case .image: return 2
            case .link: return 3
            case .loupe: return 4
            case .stroke: return 5
            }
        }

        public init?(rawValue: Data) {
            guard let tipo = rawValue.first else { return nil }
            let resto = Data(rawValue.dropFirst())
            switch tipo {
            case 1: self = .shape(MarkupID(bruto: resto))
            case 2: self = .image(MarkupID(bruto: resto))
            case 3: self = .link(MarkupID(bruto: resto))
            case 4: self = .loupe(MarkupID(bruto: resto))
            case 5:
                guard resto.count == 16 else { return nil }
                let b = [UInt8](resto)
                self = .stroke(UUID(uuid: (b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11],
                                           b[12], b[13], b[14], b[15])))
            default: return nil
            }
        }

        public var rawValue: Data {
            var d = Data([etiqueta])
            switch self {
            case .shape(let i): d.append(i.rawValue)
            case .image(let i): d.append(i.rawValue)
            case .link(let i): d.append(i.rawValue)
            case .loupe(let i): d.append(i.rawValue)
            case .stroke(let u): withUnsafeBytes(of: u.uuid) { d.append(contentsOf: $0) }
            }
            return d
        }

        public typealias RawValue = Data

        // Codable como o do macOS: {"shape":{"_0":{"crId":...}}}, {"stroke":{"_0":"UUID"}}
        private enum CodingKeys: String, CodingKey { case shape, image, link, loupe, stroke }
        private enum ValorKeys: String, CodingKey { case _0 }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            switch self {
            case .shape(let i):
                var n = c.nestedContainer(keyedBy: ValorKeys.self, forKey: .shape); try n.encode(i, forKey: ._0)
            case .image(let i):
                var n = c.nestedContainer(keyedBy: ValorKeys.self, forKey: .image); try n.encode(i, forKey: ._0)
            case .link(let i):
                var n = c.nestedContainer(keyedBy: ValorKeys.self, forKey: .link); try n.encode(i, forKey: ._0)
            case .loupe(let i):
                var n = c.nestedContainer(keyedBy: ValorKeys.self, forKey: .loupe); try n.encode(i, forKey: ._0)
            case .stroke(let u):
                var n = c.nestedContainer(keyedBy: ValorKeys.self, forKey: .stroke); try n.encode(u, forKey: ._0)
            }
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            guard c.allKeys.count == 1, let chave = c.allKeys.first else {
                throw DecodingError.typeMismatch(ElementID.self, DecodingError.Context(
                    codingPath: c.codingPath, debugDescription: "Invalid number of keys found, expected one."))
            }
            let n = try c.nestedContainer(keyedBy: ValorKeys.self, forKey: chave)
            switch chave {
            case .shape: self = .shape(try n.decode(MarkupID<ShapeMarkup>.self, forKey: ._0))
            case .image: self = .image(try n.decode(MarkupID<ImageMarkup>.self, forKey: ._0))
            case .link: self = .link(try n.decode(MarkupID<LinkMarkup>.self, forKey: ._0))
            case .loupe: self = .loupe(try n.decode(MarkupID<LoupeMarkup>.self, forKey: ._0))
            case .stroke: self = .stroke(try n.decode(UUID.self, forKey: ._0))
            }
        }
    }
}
