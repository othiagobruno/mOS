// mOS — overlay Swift do MusicKit: a base (MusicItemID, MusicItem e os protocolos de item, Artwork, EditorialNotes,
// PreviewAsset, PlayParameters, ContentRating, AudioVariant, as propriedades MusicAttributeProperty /
// MusicExtendedAttributeProperty / MusicRelationshipProperty, MusicItemCollection, MusicAuthorization,
// MusicSubscription, os provedores de token, MusicDataRequest / MusicDataResponse e os erros do framework), com as
// assinaturas do MusicKit.swiftinterface do SDK para os nomes mangled saírem iguais; o código é do mOS.
//
// Os itens guardam o recurso no formato JSON da Apple Music API (id, type, attributes, relationships, views), que é o
// formato do Codable deles no macOS: um app que decodifica MusicDataResponse.data em MusicItemCollection<Song> recebe
// os mesmos valores. O mOS não tem conta Apple nem o serviço do Apple Music: MusicAuthorization.currentStatus fica em
// .notDetermined até o app pedir acesso e, depois do pedido (que não tem a quem perguntar), em .denied. O provedor de
// token padrão lança MusicTokenRequestError.permissionDenied, o erro documentado para "sem permissão", e todo pedido
// que precisa do serviço falha com ele. Um app que instala o próprio MusicDataRequest.tokenProvider (com um token de
// desenvolvedor dele) faz o pedido HTTP de verdade em api.music.apple.com. Nada aqui fabrica música, conta ou resposta.
import Foundation
import Dispatch
import CoreGraphics

// MARK: - JSON interno

/// Um valor JSON da Apple Music API, guardado como veio (Hashable para os itens compararem por conteúdo).
internal enum _MKJSON: Hashable, Sendable {
    case nulo
    case bool(Bool)
    case int(Int)
    case num(Double)
    case str(String)
    case arr([_MKJSON])
    case obj([String: _MKJSON])
}

extension _MKJSON: Codable {
    init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .nulo; return }
        if let v = try? c.decode(Bool.self) { self = .bool(v); return }
        if let v = try? c.decode(Int.self) { self = .int(v); return }
        if let v = try? c.decode(Double.self) { self = .num(v); return }
        if let v = try? c.decode(String.self) { self = .str(v); return }
        if let v = try? c.decode([_MKJSON].self) { self = .arr(v); return }
        self = .obj(try c.decode([String: _MKJSON].self))
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        switch self {
        case .nulo: try c.encodeNil()
        case .bool(let v): try c.encode(v)
        case .int(let v): try c.encode(v)
        case .num(let v): try c.encode(v)
        case .str(let v): try c.encode(v)
        case .arr(let v): try c.encode(v)
        case .obj(let v): try c.encode(v)
        }
    }
}

extension _MKJSON {
    subscript(_ chave: String) -> _MKJSON? {
        if case .obj(let o) = self { return o[chave] }
        return nil
    }
    var comoTexto: String? {
        switch self {
        case .str(let s): return s
        case .int(let i): return String(i)
        case .num(let d): return String(d)
        case .bool(let b): return b ? "true" : "false"
        default: return nil
        }
    }
    var comoReal: Double? {
        switch self {
        case .int(let i): return Double(i)
        case .num(let d): return d
        case .str(let s): return Double(s)
        default: return nil
        }
    }
    var comoInt: Int? {
        switch self {
        case .int(let i): return i
        case .num(let d): return d == d.rounded() && abs(d) < 9.0e15 ? Int(d) : nil
        case .str(let s): return Int(s)
        default: return nil
        }
    }
    var comoBool: Bool? {
        switch self {
        case .bool(let b): return b
        case .int(let i): return i != 0
        case .str(let s): return s == "true" ? true : (s == "false" ? false : nil)
        default: return nil
        }
    }
    var comoLista: [_MKJSON]? {
        if case .arr(let a) = self { return a }
        return nil
    }
    var comoObjeto: [String: _MKJSON]? {
        if case .obj(let o) = self { return o }
        return nil
    }
}

/// Decodifica um valor qualquer a partir do JSON guardado (embrulhado numa lista: o JSONDecoder aceita qualquer
/// valor dentro dela, inclusive texto e número soltos).
internal func _mkDecodificar<T: Decodable>(_ tipo: T.Type, de j: _MKJSON) throws -> T {
    if T.self == Date.self, let s = j.comoTexto, let d = _mkData(s) { return d as! T }
    if T.self == URL.self, let s = j.comoTexto, let u = URL(string: s) { return u as! T }
    if T.self == String.self, let s = j.comoTexto { return s as! T }
    if T.self == TimeInterval.self, let d = j.comoReal { return d as! T }
    let dados = try JSONEncoder().encode([j])
    let lista = try JSONDecoder().decode([T].self, from: dados)
    guard let v = lista.first else {
        throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: [], debugDescription: "valor ausente"))
    }
    return v
}

/// Converte um valor codificável no JSON interno (para guardar dentro de um recurso).
internal func _mkJSON<T: Encodable>(_ v: T) -> _MKJSON? {
    guard let dados = try? JSONEncoder().encode([v]),
          let lista = try? JSONDecoder().decode([_MKJSON].self, from: dados) else { return nil }
    return lista.first
}

/// Datas da Apple Music API: "AAAA", "AAAA-MM", "AAAA-MM-DD" ou ISO 8601 com hora, fração e fuso.
internal func _mkData(_ s: String) -> Date? {
    let u = Array(s.utf8)
    func num(_ a: Int, _ n: Int) -> Int? {
        guard a >= 0, a + n <= u.count else { return nil }
        var v = 0
        for i in a..<(a + n) {
            let c = Int(u[i])
            guard c >= 48 && c <= 57 else { return nil }
            v = v * 10 + (c - 48)
        }
        return v
    }
    guard let ano = num(0, 4) else { return nil }
    var mes = 1, dia = 1, hora = 0, minuto = 0, desloc = 0
    var segundos = 0.0
    if u.count >= 7 {
        guard u[4] == 45, let m = num(5, 2), m >= 1, m <= 12 else { return nil }
        mes = m
    }
    if u.count >= 10 {
        guard u[7] == 45, let d = num(8, 2), d >= 1, d <= 31 else { return nil }
        dia = d
    }
    if u.count >= 16, u[10] == 84 || u[10] == 32 {
        guard let hh = num(11, 2), let mm = num(14, 2) else { return nil }
        hora = hh
        minuto = mm
        var i = 16
        if u.count >= 19, u[16] == 58, let ss = num(17, 2) {
            segundos = Double(ss)
            i = 19
            if i < u.count, u[i] == 46 {
                i += 1
                var f = 0.1
                while i < u.count, u[i] >= 48, u[i] <= 57 {
                    segundos += Double(Int(u[i]) - 48) * f
                    f /= 10
                    i += 1
                }
            }
        }
        if i < u.count, u[i] == 43 || u[i] == 45, let oh = num(i + 1, 2) {
            let om = (i + 3 < u.count && u[i + 3] == 58) ? (num(i + 4, 2) ?? 0) : (num(i + 3, 2) ?? 0)
            desloc = (oh * 3600 + om * 60) * (u[i] == 45 ? -1 : 1)
        }
    }
    // dias desde 1970-01-01 no calendário gregoriano proléptico (algoritmo dos dias civis)
    let y = mes <= 2 ? ano - 1 : ano
    let era = (y >= 0 ? y : y - 399) / 400
    let yoe = y - era * 400
    let mp = (mes + 9) % 12
    let doy = (153 * mp + 2) / 5 + dia - 1
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy
    let dias = era * 146097 + doe - 719468
    return Date(timeIntervalSince1970: Double(dias * 86400 + hora * 3600 + minuto * 60 - desloc) + segundos)
}

/// Cor "rrggbb" da Apple Music API (bgColor, textColor1...4) em sRGB.
internal func _mkCor(_ hex: String?) -> CGColor? {
    guard var s = hex else { return nil }
    if s.hasPrefix("#") { s.removeFirst() }
    guard s.utf8.count == 6, let v = UInt32(s, radix: 16) else { return nil }
    return CGColor(srgbRed: CGFloat((v >> 16) & 0xff) / 255, green: CGFloat((v >> 8) & 0xff) / 255,
                   blue: CGFloat(v & 0xff) / 255, alpha: 1)
}

/// Codificação percentual de um componente de consulta (só os caracteres não reservados ficam como estão).
internal func _mkEscapar(_ s: String) -> String {
    let hex = Array("0123456789ABCDEF".utf8)
    var saida: [UInt8] = []
    for b in s.utf8 {
        let livre = (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || (b >= 48 && b <= 57) || b == 45 || b == 46 || b == 95 || b == 126
        if livre { saida.append(b) } else { saida.append(37); saida.append(hex[Int(b >> 4)]); saida.append(hex[Int(b & 15)]) }
    }
    return String(decoding: saida, as: UTF8.self)
}

/// Chave de codificação dinâmica.
internal struct _MKChave: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init(_ s: String) { stringValue = s }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

// MARK: - Recurso

/// Um recurso da Apple Music API como veio do serviço: {"id", "type", "href", "attributes", "relationships", "views"}.
internal struct _MKRecurso: Hashable, Sendable {
    var obj: [String: _MKJSON]

    init(_ obj: [String: _MKJSON]) { self.obj = obj }
    init(id: String, tipo: String) { obj = ["id": .str(id), "type": .str(tipo)] }

    init(from decoder: any Decoder) throws {
        let o = try decoder.singleValueContainer().decode([String: _MKJSON].self)
        guard o["id"]?.comoTexto != nil else {
            throw DecodingError.keyNotFound(_MKChave("id"), DecodingError.Context(codingPath: decoder.codingPath,
                                            debugDescription: "recurso da Apple Music sem id"))
        }
        obj = o
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(obj)
    }

    var id: String { obj["id"]?.comoTexto ?? "" }
    var tipo: String { obj["type"]?.comoTexto ?? "" }
    var href: String? { obj["href"]?.comoTexto }
    var ehBiblioteca: Bool { tipo.hasPrefix("library-") || id.hasPrefix("l.") || id.hasPrefix("i.") || id.hasPrefix("p.") }

    func atributo(_ k: String) -> _MKJSON? { obj["attributes"]?[k] }
    func texto(_ k: String) -> String? { atributo(k)?.comoTexto }
    func inteiro(_ k: String) -> Int? { atributo(k)?.comoInt }
    func real(_ k: String) -> Double? { atributo(k)?.comoReal }
    func logico(_ k: String) -> Bool? { atributo(k)?.comoBool }
    func url(_ k: String) -> URL? { texto(k).flatMap { URL(string: $0) } }
    func data(_ k: String) -> Date? { texto(k).flatMap(_mkData) }
    func textos(_ k: String) -> [String]? { atributo(k)?.comoLista?.compactMap { $0.comoTexto } }
    func objeto(_ k: String) -> [String: _MKJSON]? { atributo(k)?.comoObjeto }

    var artwork: Artwork? { objeto("artwork").map { Artwork(_raw: $0) } }
    var notas: EditorialNotes? { objeto("editorialNotes").map { EditorialNotes(_mk: $0) } }
    var parametros: PlayParameters? { objeto("playParams").map { PlayParameters(_raw: $0) } }
    var classificacao: ContentRating? { texto("contentRating").flatMap { ContentRating(_mk: $0) } }
    var variantes: [AudioVariant]? { textos("audioVariants")?.compactMap { AudioVariant(_mk: $0) } }
    var previews: [PreviewAsset]? { atributo("previews")?.comoLista?.compactMap { $0.comoObjeto.map { PreviewAsset(_mk: $0) } } }
    /// durationInMillis em segundos
    var duracao: TimeInterval? { real("durationInMillis").map { $0 / 1000 } }
    /// "description": {"short", "standard"} (playlists e gravadoras)
    var descricaoCurta: String? { objeto("description")?["short"]?.comoTexto }
    var descricaoPadrao: String? { objeto("description")?["standard"]?.comoTexto }
    var nome: String { texto("name") ?? "" }

    /// Uma relação (relationships) ou vista (views) do recurso.
    func relacao(_ k: String) -> _MKJSON? { obj["relationships"]?[k] ?? obj["views"]?[k] }
    func colecao<T: MusicItem>(_ k: String) -> MusicItemCollection<T>? {
        guard let j = relacao(k) else { return nil }
        return MusicItemCollection<T>(_mk: j)
    }
    func um<T: MusicItem>(_ k: String) -> T? {
        let c: MusicItemCollection<T>? = colecao(k)
        return c?.first
    }

    /// O valor de uma propriedade pedida pelo nome (o subscript(property:) dos itens): atributo, atributo estendido ou
    /// relação. nil quando a propriedade não veio no recurso.
    func valor<V: Decodable>(_ tipo: V.Type, _ nome: String) throws -> V? {
        guard let j = atributo(nome) ?? relacao(nome), j != .nulo else { return nil }
        return try _mkDecodificar(V.self, de: j)
    }
    func relacionados<T: MusicItem & Decodable>(_ tipo: T.Type, _ nome: String) throws -> MusicItemCollection<T>? {
        guard let j = relacao(nome) else { return nil }
        return try _mkDecodificar(MusicItemCollection<T>.self, de: j)
    }

    /// Já veio no recurso? (with(_:) não precisa do serviço para o que já está carregado)
    func tem(_ nome: String) -> Bool { atributo(nome) != nil || relacao(nome) != nil }

    func descricao(_ tipoSwift: String, _ campos: [(String, String?)]) -> String {
        var s = "\(tipoSwift)(id: \"\(id)\""
        for (k, v) in campos { if let v { s += ", \(k): \"\(v)\"" } }
        return s + ")"
    }
}

/// O que os itens do mOS têm em comum: são um recurso da Apple Music API.
internal protocol _MKItem: MusicItem {
    init?(_mk r: _MKRecurso)
    var _mkRecurso: _MKRecurso { get }
    /// o tipo do recurso no catálogo ("albums", "songs"...)
    static var _mkTipo: String { get }
    /// o tipo do recurso na biblioteca ("library-albums"...)
    static var _mkTipoBiblioteca: String { get }
}

extension _MKItem {
    static var _mkTipo: String { "" }
    static var _mkTipoBiblioteca: String { _mkTipo.isEmpty ? "" : "library-" + _mkTipo }
}

/// O nome de uma propriedade no serviço: as entradas de uma playlist são a relação tracks.
internal func _mkNomeServico(_ n: String) -> String { n == "entries" ? "tracks" : n }

/// Reconstrói um item qualquer do mOS a partir de um recurso.
internal func _mkItem<T>(_ tipo: T.Type, _ r: _MKRecurso) -> T? {
    guard let t = T.self as? any _MKItem.Type, let v = t.init(_mk: r) else { return nil }
    return v as? T
}

// MARK: - MusicItemID

@frozen public struct MusicItemID: Equatable, Hashable, Sendable, RawRepresentable, ExpressibleByStringLiteral {
    public init(_ rawValue: String) { self.rawValue = rawValue }
    public init(rawValue: String) { self.rawValue = rawValue }
    public init(stringLiteral value: String) { self.rawValue = value }
    public let rawValue: String
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias RawValue = String
    public typealias StringLiteralType = String
    public typealias UnicodeScalarLiteralType = String
}

extension MusicItemID: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        if let s = try? c.decode(String.self) { self.init(s) }
        else { self.init(String(try c.decode(Int.self))) }
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }
}

extension MusicItemID: CustomStringConvertible {
    public var description: String { rawValue }
}

// MARK: - Protocolos de item

public protocol MusicItem: Sendable {
    var id: MusicItemID { get }
}

public protocol FilterableMusicItem: MusicItem {
    associatedtype FilterType
}

public protocol PlayableMusicItem: MusicItem {
    var playParameters: PlayParameters? { get }
}

public protocol MusicCatalogSearchable: MusicItem {}
public protocol MusicCatalogChartRequestable: MusicItem {}
public protocol MusicCatalogTopLevelResourceRequesting: MusicItem {}
public protocol MusicRecentlyPlayedRequestable: MusicItem {}
public protocol MusicPersonalRecommendationItem: MusicItem {}
public protocol MusicLibraryAddable: MusicItem {}
public protocol MusicPlaylistAddable: MusicItem {}
public protocol MusicLibrarySearchable: MusicItem {}

public protocol MusicLibraryRequestable: MusicItem {
    associatedtype LibraryFilter
    associatedtype LibrarySortProperties
}

public protocol MusicLibrarySectionRequestable {}

public protocol MusicLibraryRequestFilterValueEquatable {}
extension Bool: MusicLibraryRequestFilterValueEquatable {}
extension MusicItemID: MusicLibraryRequestFilterValueEquatable {}
extension String: MusicLibraryRequestFilterValueEquatable {}

public protocol MusicLibraryRequestFilterValueMembershipComparable {}
extension MusicItemID: MusicLibraryRequestFilterValueMembershipComparable {}

// MARK: - Artwork

public struct Artwork: Equatable, Hashable, Sendable {
    /// {"width", "height", "url" (modelo com {w} e {h}), "bgColor", "textColor1"..."textColor4"}
    internal let _raw: [String: _MKJSON]
    internal init(_raw: [String: _MKJSON]) { self._raw = _raw }

    public var maximumWidth: Int { _raw["width"]?.comoInt ?? 0 }
    public var maximumHeight: Int { _raw["height"]?.comoInt ?? 0 }
    public var alternateText: String? { _raw["alternateText"]?.comoTexto ?? _raw["alt"]?.comoTexto }
    public var backgroundColor: CGColor? { _mkCor(_raw["bgColor"]?.comoTexto) }
    public var primaryTextColor: CGColor? { _mkCor(_raw["textColor1"]?.comoTexto) }
    public var secondaryTextColor: CGColor? { _mkCor(_raw["textColor2"]?.comoTexto) }
    public var tertiaryTextColor: CGColor? { _mkCor(_raw["textColor3"]?.comoTexto) }
    public var quaternaryTextColor: CGColor? { _mkCor(_raw["textColor4"]?.comoTexto) }

    /// O endereço da imagem no tamanho pedido: o modelo do serviço com {w}x{h} trocados (e o formato/corte padrão).
    public func url(width: Int, height: Int) -> URL? {
        guard var t = _raw["url"]?.comoTexto, width > 0, height > 0 else { return nil }
        t = t.replacing("{w}", with: String(width))
        t = t.replacing("{h}", with: String(height))
        t = t.replacing("{c}", with: "bb")
        t = t.replacing("{f}", with: "jpg")
        return URL(string: t)
    }

    public static func == (a: Artwork, b: Artwork) -> Bool { a._raw == b._raw }
    public func hash(into hasher: inout Hasher) { hasher.combine(_raw) }
}

extension Artwork: Codable {
    public init(from decoder: any Decoder) throws {
        self.init(_raw: try decoder.singleValueContainer().decode([String: _MKJSON].self))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_raw)
    }
}

extension Artwork: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "Artwork(maximumWidth: \(maximumWidth), maximumHeight: \(maximumHeight))" }
    public var debugDescription: String {
        var s = "Artwork(maximumWidth: \(maximumWidth), maximumHeight: \(maximumHeight)"
        if let u = _raw["url"]?.comoTexto { s += ", urlFormat: \"\(u)\"" }
        if let a = alternateText { s += ", alternateText: \"\(a)\"" }
        return s + ")"
    }
}

// MARK: - EditorialNotes

public struct EditorialNotes: Equatable, Hashable, Sendable {
    public let short: String?
    public let standard: String?
    public let name: String?
    public let tagline: String?

    internal init(_mk o: [String: _MKJSON]) {
        short = o["short"]?.comoTexto
        standard = o["standard"]?.comoTexto
        name = o["name"]?.comoTexto
        tagline = o["tagline"]?.comoTexto
    }

    public static func == (a: EditorialNotes, b: EditorialNotes) -> Bool {
        a.short == b.short && a.standard == b.standard && a.name == b.name && a.tagline == b.tagline
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(short); hasher.combine(standard); hasher.combine(name); hasher.combine(tagline)
    }
}

extension EditorialNotes: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MKChave.self)
        short = try c.decodeIfPresent(String.self, forKey: _MKChave("short"))
        standard = try c.decodeIfPresent(String.self, forKey: _MKChave("standard"))
        name = try c.decodeIfPresent(String.self, forKey: _MKChave("name"))
        tagline = try c.decodeIfPresent(String.self, forKey: _MKChave("tagline"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MKChave.self)
        try c.encodeIfPresent(short, forKey: _MKChave("short"))
        try c.encodeIfPresent(standard, forKey: _MKChave("standard"))
        try c.encodeIfPresent(name, forKey: _MKChave("name"))
        try c.encodeIfPresent(tagline, forKey: _MKChave("tagline"))
    }
}

extension EditorialNotes: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        var p: [String] = []
        if let short { p.append("short: \"\(short)\"") }
        if let standard { p.append("standard: \"\(standard)\"") }
        if let name { p.append("name: \"\(name)\"") }
        if let tagline { p.append("tagline: \"\(tagline)\"") }
        return "EditorialNotes(" + p.joined(separator: ", ") + ")"
    }
    public var debugDescription: String { description }
}

// MARK: - PreviewAsset

public struct PreviewAsset: Equatable, Hashable, Sendable {
    public let artwork: Artwork?
    public let url: URL?
    public let hlsURL: URL?

    internal init(_mk o: [String: _MKJSON]) {
        artwork = o["artwork"]?.comoObjeto.map { Artwork(_raw: $0) }
        url = o["url"]?.comoTexto.flatMap { URL(string: $0) }
        hlsURL = (o["hlsUrl"] ?? o["hlsURL"])?.comoTexto.flatMap { URL(string: $0) }
    }

    public static func == (a: PreviewAsset, b: PreviewAsset) -> Bool {
        a.artwork == b.artwork && a.url == b.url && a.hlsURL == b.hlsURL
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(artwork); hasher.combine(url); hasher.combine(hlsURL) }
}

extension PreviewAsset: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MKChave.self)
        artwork = try c.decodeIfPresent(Artwork.self, forKey: _MKChave("artwork"))
        url = try c.decodeIfPresent(String.self, forKey: _MKChave("url")).flatMap { URL(string: $0) }
        let h = try c.decodeIfPresent(String.self, forKey: _MKChave("hlsUrl"))
        hlsURL = h.flatMap { URL(string: $0) }
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MKChave.self)
        try c.encodeIfPresent(artwork, forKey: _MKChave("artwork"))
        try c.encodeIfPresent(url?.absoluteString, forKey: _MKChave("url"))
        try c.encodeIfPresent(hlsURL?.absoluteString, forKey: _MKChave("hlsUrl"))
    }
}

extension PreviewAsset: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        var p: [String] = []
        if let url { p.append("url: \"\(url.absoluteString)\"") }
        if let hlsURL { p.append("hlsURL: \"\(hlsURL.absoluteString)\"") }
        return "PreviewAsset(" + p.joined(separator: ", ") + ")"
    }
    public var debugDescription: String {
        var s = description
        if let artwork { s.removeLast(); s += (s.hasSuffix("(") ? "" : ", ") + "artwork: \(artwork))" }
        return s
    }
}

// MARK: - PlayParameters

public struct PlayParameters: Equatable, Hashable, Sendable {
    /// {"id", "kind", "isLibrary", "catalogId", "globalId"...} como o serviço manda
    internal let _raw: [String: _MKJSON]
    internal init(_raw: [String: _MKJSON]) { self._raw = _raw }

    public static func == (a: PlayParameters, b: PlayParameters) -> Bool { a._raw == b._raw }
    public func hash(into hasher: inout Hasher) { hasher.combine(_raw) }
}

extension PlayParameters: Codable {
    public init(from decoder: any Decoder) throws {
        self.init(_raw: try decoder.singleValueContainer().decode([String: _MKJSON].self))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_raw)
    }
}

// MARK: - Enumerações de valor

public enum ContentRating: Codable, Equatable, Hashable, Sendable {
    case clean
    case explicit

    internal init?(_mk s: String) {
        switch s.lowercased() {
        case "clean": self = .clean
        case "explicit": self = .explicit
        default: return nil
        }
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let s = try c.decode(String.self)
        guard let v = ContentRating(_mk: s) else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "classificação desconhecida: \(s)")
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(self == .clean ? "clean" : "explicit")
    }
}

public enum AudioVariant: CaseIterable, Equatable, Hashable, Sendable {
    case dolbyAtmos
    case dolbyAudio
    case lossless
    case highResolutionLossless
    case lossyStereo
    case spatialAudio

    /// o nome no serviço
    internal var _mk: String {
        switch self {
        case .dolbyAtmos: return "dolby-atmos"
        case .dolbyAudio: return "dolby-audio"
        case .lossless: return "lossless"
        case .highResolutionLossless: return "hi-res-lossless"
        case .lossyStereo: return "lossy-stereo"
        case .spatialAudio: return "spatial"
        }
    }
    internal init?(_mk s: String) {
        for c in AudioVariant.allCases where c._mk == s || "\(c)" == s { self = c; return }
        return nil
    }
}

extension AudioVariant: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let s = try c.decode(String.self)
        guard let v = AudioVariant(_mk: s) else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "variante de áudio desconhecida: \(s)")
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_mk)
    }
}

extension AudioVariant: CustomStringConvertible {
    public var description: String {
        switch self {
        case .dolbyAtmos: return "dolbyAtmos"
        case .dolbyAudio: return "dolbyAudio"
        case .lossless: return "lossless"
        case .highResolutionLossless: return "highResolutionLossless"
        case .lossyStereo: return "lossyStereo"
        case .spatialAudio: return "spatialAudio"
        }
    }
}

public enum MusicPropertySource: CaseIterable, Codable, Equatable, Hashable, Sendable {
    case catalog
    case library

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let s = try c.decode(String.self)
        switch s {
        case "catalog": self = .catalog
        case "library": self = .library
        default: throw DecodingError.dataCorruptedError(in: c, debugDescription: "origem desconhecida: \(s)")
        }
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(self == .catalog ? "catalog" : "library")
    }
}

// MARK: - Propriedades

@usableFromInline
internal enum MusicRelationshipPropertyKind: Sendable {
    case model
    case association
}

/// o que a propriedade é no serviço: atributo, atributo estendido (extend=), relação (include=) ou vista (views=)
internal enum _MKCategoria: Sendable {
    case atributo, estendido, relacao, vista
}

public class AnyMusicProperty: Equatable, Hashable, @unchecked Sendable {
    internal let _nome: String
    internal let _fontes: [MusicPropertySource]
    internal let _categoria: _MKCategoria

    internal init(_nome: String, fontes: [MusicPropertySource], categoria: _MKCategoria) {
        self._nome = _nome
        self._fontes = fontes
        self._categoria = categoria
    }

    internal static var _fontesPadrao: [MusicPropertySource] { [.catalog, .library] }

    public static func == (left: AnyMusicProperty, right: AnyMusicProperty) -> Bool {
        left._nome == right._nome && left._categoria == right._categoria
            && ObjectIdentifier(type(of: left)) == ObjectIdentifier(type(of: right))
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(_nome) }
}

public class PartialMusicProperty<Root>: AnyMusicProperty {}

public class PartialMusicAsyncProperty<Root>: PartialMusicProperty<Root> {}

public class MusicAttributeProperty<Root, Value>: PartialMusicProperty<Root>, CustomStringConvertible where Value: Decodable {
    @usableFromInline
    internal init(_ name: String) {
        super.init(_nome: name, fontes: AnyMusicProperty._fontesPadrao, categoria: .atributo)
    }
    public var description: String { "MusicAttributeProperty<\(Root.self), \(Value.self)>(\"\(_nome)\")" }
}

public class MusicExtendedAttributeProperty<Root, Value>: PartialMusicAsyncProperty<Root>, CustomStringConvertible where Value: Decodable {
    @usableFromInline
    internal init(_ name: String) {
        super.init(_nome: name, fontes: AnyMusicProperty._fontesPadrao, categoria: .estendido)
    }
    @usableFromInline
    internal init(_ name: String, supportedSources: [MusicPropertySource]) {
        super.init(_nome: name, fontes: supportedSources, categoria: .estendido)
    }
    public var description: String { "MusicExtendedAttributeProperty<\(Root.self), \(Value.self)>(\"\(_nome)\")" }
}

public class MusicRelationshipProperty<Root, RelatedMusicItemType>: PartialMusicAsyncProperty<Root>, CustomStringConvertible
    where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
    @usableFromInline
    internal init(_ name: String, kind: MusicRelationshipPropertyKind = .model) {
        self.kind = kind
        super.init(_nome: name, fontes: AnyMusicProperty._fontesPadrao, categoria: kind == .model ? .relacao : .vista)
    }
    @usableFromInline
    internal init(_ name: String, kind: MusicRelationshipPropertyKind = .model, supportedSources: [MusicPropertySource]) {
        self.kind = kind
        super.init(_nome: name, fontes: supportedSources, categoria: kind == .model ? .relacao : .vista)
    }
    @usableFromInline
    final internal let kind: MusicRelationshipPropertyKind
    public var description: String { "MusicRelationshipProperty<\(Root.self), \(RelatedMusicItemType.self)>(\"\(_nome)\")" }
}

public protocol MusicPropertyContainer {
    func with(_ properties: [PartialMusicAsyncProperty<Self>]) async throws -> Self
    func with(_ properties: [PartialMusicAsyncProperty<Self>], preferredSource: MusicPropertySource) async throws -> Self
    func with(_ properties: PartialMusicAsyncProperty<Self>..., preferredSource: MusicPropertySource) async throws -> Self
}

extension MusicPropertyContainer {
    @_alwaysEmitIntoClient public func with(_ properties: PartialMusicAsyncProperty<Self>...) async throws -> Self {
        let arrayOfProperties: [PartialMusicAsyncProperty<Self>] = properties
        return try await self.with(arrayOfProperties)
    }
}

extension MusicItem where Self: MusicPropertyContainer, Self: Decodable {
    public func with(_ properties: [PartialMusicAsyncProperty<Self>]) async throws -> Self {
        try await with(properties, preferredSource: id.rawValue.hasPrefix("l.") || id.rawValue.hasPrefix("i.") || id.rawValue.hasPrefix("p.") ? .library : .catalog)
    }

    /// Carrega as propriedades pedidas: o que já veio no recurso volta sem ir ao serviço; o resto é pedido à Apple
    /// Music API (include=, views= e extend=) e decodificado no tipo do item.
    public func with(_ properties: [PartialMusicAsyncProperty<Self>], preferredSource: MusicPropertySource) async throws -> Self {
        guard let item = self as? any _MKItem else { return self }
        let r = item._mkRecurso
        let faltam = properties.filter { !r.tem(_mkNomeServico($0._nome)) }
        if faltam.isEmpty { return self }
        let tipoItem = type(of: item)
        let biblioteca = preferredSource == .library || r.ehBiblioteca
        let tipo = r.tipo.isEmpty ? (biblioteca ? tipoItem._mkTipoBiblioteca : tipoItem._mkTipo) : r.tipo
        guard !tipo.isEmpty, !r.id.isEmpty else { throw MusicTokenRequestError.unknown }
        let caminho: String
        if tipo.hasPrefix("library-") {
            caminho = "/v1/me/library/" + String(tipo.dropFirst(8)) + "/" + _mkEscapar(r.id)
        } else {
            caminho = "/v1/catalog/" + (try await _MKAPI.loja()) + "/" + tipo + "/" + _mkEscapar(r.id)
        }
        var consulta: [(String, String)] = []
        let inclui = faltam.filter { $0._categoria == .relacao }.map { _mkNomeServico($0._nome) }
        let vistas = faltam.filter { $0._categoria == .vista }.map { _mkNomeServico($0._nome) }
        let estende = faltam.filter { $0._categoria == .estendido || $0._categoria == .atributo }.map { $0._nome }
        if !inclui.isEmpty { consulta.append(("include", inclui.joined(separator: ","))) }
        if !vistas.isEmpty { consulta.append(("views", vistas.joined(separator: ","))) }
        if !estende.isEmpty { consulta.append(("extend", estende.joined(separator: ","))) }
        let dados = try await _MKAPI.obter(caminho, consulta)
        let colecao = try JSONDecoder().decode(MusicItemCollection<Self>.self, from: dados)
        guard let novo = colecao.first else { throw MusicTokenRequestError.unknown }
        return novo
    }

    public func with(_ properties: PartialMusicAsyncProperty<Self>..., preferredSource: MusicPropertySource) async throws -> Self {
        let lista: [PartialMusicAsyncProperty<Self>] = properties
        return try await with(lista, preferredSource: preferredSource)
    }
}

// MARK: - MusicItemCollection

public struct MusicItemCollection<MusicItemType> where MusicItemType: MusicItem {
    internal var _itens: [MusicItemType]
    internal var _titulo: String?
    /// o href do próximo lote ("next" da Apple Music API)
    internal var _proximo: String?

    internal init(_itens: [MusicItemType], titulo: String? = nil, proximo: String? = nil) {
        self._itens = _itens
        self._titulo = titulo
        self._proximo = proximo
    }

    /// A coleção de uma relação da Apple Music API ({"data": [...], "next": ...}) ou de uma lista solta de recursos.
    internal init(_mk j: _MKJSON) {
        let lista = j.comoLista ?? j["data"]?.comoLista ?? []
        var itens: [MusicItemType] = []
        for e in lista {
            if let o = e.comoObjeto, let x = _mkItem(MusicItemType.self, _MKRecurso(o)) { itens.append(x) }
        }
        let titulo = j["attributes"]?["title"]?.comoTexto ?? j["title"]?.comoTexto
        self.init(_itens: itens, titulo: titulo, proximo: j["next"]?.comoTexto)
    }

    public var title: String? { _titulo }

    public static func += (collection: inout MusicItemCollection<MusicItemType>, nextBatchCollection: MusicItemCollection<MusicItemType>) {
        collection._itens += nextBatchCollection._itens
        collection._proximo = nextBatchCollection._proximo
    }
}

extension MusicItemCollection {
    public var hasNextBatch: Bool { _proximo != nil }

    /// O próximo lote: o href "next" que o serviço mandou, pedido à Apple Music API.
    public func nextBatch(limit: Int? = nil) async throws -> MusicItemCollection<MusicItemType>? {
        guard let p = _proximo else { return nil }
        let dados = try await _MKAPI.obter(_MKAPI.comLimite(p, limit), [])
        let j = try JSONDecoder().decode(_MKJSON.self, from: dados)
        var c = MusicItemCollection<MusicItemType>(_mk: j)
        if c._titulo == nil { c._titulo = _titulo }
        return c
    }

    public func nextBatch(limit: Int? = nil) async throws -> MusicItemCollection<MusicItemType>? where MusicItemType: Decodable {
        guard let p = _proximo else { return nil }
        let dados = try await _MKAPI.obter(_MKAPI.comLimite(p, limit), [])
        var c = try JSONDecoder().decode(MusicItemCollection<MusicItemType>.self, from: dados)
        if c._titulo == nil { c._titulo = _titulo }
        return c
    }
}

extension MusicItemCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral items: MusicItemType...) { self.init(_itens: items) }
    public typealias ArrayLiteralElement = MusicItemType
}

extension MusicItemCollection {
    public init<S>(_ elements: S) where MusicItemType == S.Element, S: Sequence { self.init(_itens: Array(elements)) }
}

extension MusicItemCollection: RandomAccessCollection {
    public typealias Element = MusicItemType
    public typealias Index = Array<MusicItemType>.Index
    public typealias SubSequence = Array<MusicItemType>.SubSequence
    public typealias Indices = Array<MusicItemType>.Indices
    public var indices: MusicItemCollection<MusicItemType>.Indices { _itens.indices }
    public subscript(bounds: Range<MusicItemCollection<MusicItemType>.Index>) -> MusicItemCollection<MusicItemType>.SubSequence {
        _itens[bounds]
    }
    public subscript(position: MusicItemCollection<MusicItemType>.Index) -> MusicItemCollection<MusicItemType>.Element {
        _itens[position]
    }
    public var startIndex: MusicItemCollection<MusicItemType>.Index { _itens.startIndex }
    public var endIndex: MusicItemCollection<MusicItemType>.Index { _itens.endIndex }
    public func index(before i: MusicItemCollection<MusicItemType>.Index) -> MusicItemCollection<MusicItemType>.Index { i - 1 }
    public func formIndex(before i: inout MusicItemCollection<MusicItemType>.Index) { i -= 1 }
    public func index(after i: MusicItemCollection<MusicItemType>.Index) -> MusicItemCollection<MusicItemType>.Index { i + 1 }
    public func formIndex(after i: inout MusicItemCollection<MusicItemType>.Index) { i += 1 }
    public func index(_ i: MusicItemCollection<MusicItemType>.Index, offsetBy distance: Int) -> MusicItemCollection<MusicItemType>.Index {
        i + distance
    }
    public func index(_ i: MusicItemCollection<MusicItemType>.Index, offsetBy distance: Int,
                      limitedBy limit: MusicItemCollection<MusicItemType>.Index) -> MusicItemCollection<MusicItemType>.Index? {
        _itens.index(i, offsetBy: distance, limitedBy: limit)
    }
    public func distance(from start: MusicItemCollection<MusicItemType>.Index, to end: MusicItemCollection<MusicItemType>.Index) -> Int {
        end - start
    }
    public typealias Iterator = IndexingIterator<MusicItemCollection<MusicItemType>>
}

extension MusicItemCollection: Equatable where MusicItemType: Equatable {
    public static func == (left: MusicItemCollection<MusicItemType>, right: MusicItemCollection<MusicItemType>) -> Bool {
        left._itens == right._itens && left._titulo == right._titulo && left._proximo == right._proximo
    }
}

extension MusicItemCollection: Hashable where MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_itens)
        hasher.combine(_titulo)
    }
}

extension MusicItemCollection: Sendable {}

extension MusicItemCollection: Decodable where MusicItemType: Decodable {
    /// {"data": [...], "next": "...", "attributes": {"title": ...}} da Apple Music API, ou uma lista solta.
    public init(from decoder: any Decoder) throws {
        if let c = try? decoder.container(keyedBy: _MKChave.self) {
            let itens = try c.decodeIfPresent([MusicItemType].self, forKey: _MKChave("data")) ?? []
            let proximo = try? c.decodeIfPresent(String.self, forKey: _MKChave("next"))
            var titulo: String? = nil
            if let a = try? c.nestedContainer(keyedBy: _MKChave.self, forKey: _MKChave("attributes")) {
                titulo = (try? a.decodeIfPresent(String.self, forKey: _MKChave("title"))) ?? nil
            }
            if titulo == nil { titulo = (try? c.decodeIfPresent(String.self, forKey: _MKChave("title"))) ?? nil }
            self.init(_itens: itens, titulo: titulo, proximo: proximo ?? nil)
        } else {
            self.init(_itens: try decoder.singleValueContainer().decode([MusicItemType].self))
        }
    }
}

extension MusicItemCollection: Encodable where MusicItemType: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MKChave.self)
        try c.encode(_itens, forKey: _MKChave("data"))
        try c.encodeIfPresent(_proximo, forKey: _MKChave("next"))
        if let t = _titulo {
            var a = c.nestedContainer(keyedBy: _MKChave.self, forKey: _MKChave("attributes"))
            try a.encode(t, forKey: _MKChave("title"))
        }
    }
}

extension MusicItemCollection: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        var s = "MusicItemCollection<\(MusicItemType.self)>("
        if let t = _titulo { s += "title: \"\(t)\", " }
        s += "\(_itens.count) item" + (_itens.count == 1 ? "" : "s")
        if hasNextBatch { s += ", hasNextBatch: true" }
        return s + ")"
    }
    public var debugDescription: String {
        var s = "MusicItemCollection<\(MusicItemType.self)>("
        if let t = _titulo { s += "\n  title: \"\(t)\"," }
        s += "\n  items: ["
        for i in _itens { s += "\n    \(i)," }
        s += "\n  ]"
        if hasNextBatch { s += ",\n  hasNextBatch: true" }
        return s + "\n)"
    }
}

// MARK: - MusicAuthorization

public struct MusicAuthorization {
    /// Sem conta Apple e sem o serviço do Apple Music no mOS, ninguém concede o acesso: o estado sai de
    /// .notDetermined para .denied quando o app pede.
    public static var currentStatus: MusicAuthorization.Status { _MKEstado.compartilhado.status }

    public static func request() async -> MusicAuthorization.Status { _MKEstado.compartilhado.pedir() }
}

extension MusicAuthorization {
    public enum Status: String, Sendable {
        case notDetermined
        case denied
        case restricted
        case authorized
    }
}

extension MusicAuthorization.Status: CustomStringConvertible {
    public var description: String { "MusicAuthorization.Status.\(rawValue)" }
}

/// o estado de autorização do processo (o macOS guarda o do app no TCC; aqui vale enquanto o processo vive)
internal final class _MKEstado: @unchecked Sendable {
    static let compartilhado = _MKEstado()
    private let fila = DispatchQueue(label: "mos.musickit.autorizacao")
    private var _status: MusicAuthorization.Status = .notDetermined

    var status: MusicAuthorization.Status { fila.sync { _status } }

    func pedir() -> MusicAuthorization.Status {
        fila.sync {
            if _status == .notDetermined { _status = .denied }
            return _status
        }
    }
}

// MARK: - Erros

public enum MusicTokenRequestError: String, LocalizedError, Sendable, CustomStringConvertible {
    case unknown
    case permissionDenied
    case userTokenRevoked
    case userNotSignedIn
    case privacyAcknowledgementRequired
    case developerTokenRequestFailed
    case userTokenRequestFailed

    public var errorDescription: String? {
        switch self {
        case .unknown: return "Erro desconhecido ao pedir o token do Apple Music."
        case .permissionDenied: return "O usuário não autorizou o acesso ao Apple Music."
        case .userTokenRevoked: return "O token de usuário do Apple Music foi revogado."
        case .userNotSignedIn: return "Não há uma conta Apple com sessão iniciada."
        case .privacyAcknowledgementRequired: return "O usuário precisa aceitar a política de privacidade do Apple Music."
        case .developerTokenRequestFailed: return "Não foi possível obter o token de desenvolvedor."
        case .userTokenRequestFailed: return "Não foi possível obter o token de usuário."
        }
    }
    public var failureReason: String? {
        switch self {
        case .permissionDenied: return "O acesso ao Apple Music não foi concedido a este app."
        case .userNotSignedIn: return "Nenhuma conta Apple está conectada."
        default: return errorDescription
        }
    }
    public var recoverySuggestion: String? {
        switch self {
        case .permissionDenied: return "Peça acesso com MusicAuthorization.request()."
        case .userNotSignedIn: return "Inicie a sessão com uma conta Apple."
        case .privacyAcknowledgementRequired: return "Abra o app Música e aceite a política de privacidade."
        default: return nil
        }
    }
    public var helpAnchor: String? { nil }
    public var description: String { "MusicTokenRequestError.\(rawValue)" }
}

extension MusicDataRequest {
    public struct Error: Swift.Error, @unchecked Sendable {
        public let status: Int
        public let code: Int
        public let title: String
        public let detailText: String
        public let id: String
        public let source: MusicDataRequest.Error.Source?
        public let originalResponse: MusicDataResponse

        public enum Source: Equatable, Sendable {
            case parameter(String)
            public static func == (a: MusicDataRequest.Error.Source, b: MusicDataRequest.Error.Source) -> Bool {
                switch (a, b) {
                case (.parameter(let x), .parameter(let y)): return x == y
                }
            }
        }
    }
}

extension MusicDataRequest.Error: CustomStringConvertible {
    public var description: String {
        var s = "MusicDataRequest.Error(status: \(status), code: \(code), title: \"\(title)\", detailText: \"\(detailText)\", id: \"\(id)\""
        if let source { s += ", source: \(source)" }
        return s + ")"
    }
}

extension MusicDataRequest.Error.Source: CustomStringConvertible {
    public var description: String {
        switch self {
        case .parameter(let p): return "parameter(\"\(p)\")"
        }
    }
}

// MARK: - Tokens

open class MusicUserTokenProvider {
    public init() {}

    /// O token de usuário vem da conta Apple do aparelho; no mOS não há conta, então o pedido falha com o erro do
    /// estado de autorização (sem permissão) ou, autorizado, com "sem sessão iniciada".
    public func userToken(for developerToken: String, options: MusicTokenRequestOptions) async throws -> String {
        guard MusicAuthorization.currentStatus == .authorized else { throw MusicTokenRequestError.permissionDenied }
        throw MusicTokenRequestError.userNotSignedIn
    }
}

public struct MusicTokenRequestOptions: OptionSet, Sendable {
    public init(rawValue: Int) { self.rawValue = rawValue }
    public let rawValue: Int
    public static let ignoreCache = MusicTokenRequestOptions(rawValue: 1)
    public typealias ArrayLiteralElement = MusicTokenRequestOptions
    public typealias Element = MusicTokenRequestOptions
    public typealias RawValue = Int
}

public protocol MusicDeveloperTokenProvider: Sendable {
    func developerToken(options: MusicTokenRequestOptions) async throws -> String
}

public typealias MusicTokenProvider = MusicUserTokenProvider & MusicDeveloperTokenProvider

public class DefaultMusicTokenProvider: MusicTokenProvider, @unchecked Sendable {
    /// O token de desenvolvedor automático é emitido pelo serviço do MusicKit para o app autorizado; sem ele (e sem
    /// autorização) o pedido falha como no macOS sem acesso.
    public func developerToken(options: MusicTokenRequestOptions) async throws -> String {
        guard MusicAuthorization.currentStatus == .authorized else { throw MusicTokenRequestError.permissionDenied }
        throw MusicTokenRequestError.developerTokenRequestFailed
    }
    override public init() { super.init() }
}


// MARK: - MusicDataRequest / MusicDataResponse

public struct MusicDataRequest: Equatable, Hashable, @unchecked Sendable {
    // No corpo do tipo (e não numa extensão) para emitir o descritor de propriedade que o SDK exporta.
    public static var tokenProvider: any MusicUserTokenProvider & MusicDeveloperTokenProvider = DefaultMusicTokenProvider()
    public init(urlRequest: URLRequest) { self.urlRequest = urlRequest }
    public let urlRequest: URLRequest

    /// Faz o pedido com os tokens do provedor (MusicDataRequest.tokenProvider): Authorization: Bearer <token de
    /// desenvolvedor> e, nos caminhos /v1/me, Music-User-Token.
    public func response() async throws -> MusicDataResponse { try await _MKAPI.executar(urlRequest) }

    /// O país da loja do usuário (/v1/me/storefront) ou, sem conta, o da região do sistema.
    public static var currentCountryCode: String {
        get async throws { try await _MKAPI.loja() }
    }

    public static func == (a: MusicDataRequest, b: MusicDataRequest) -> Bool { a.urlRequest == b.urlRequest }
    public func hash(into hasher: inout Hasher) { hasher.combine(urlRequest) }
}

extension MusicDataRequest: CustomStringConvertible {
    public var description: String {
        "MusicDataRequest(urlRequest: \(urlRequest.httpMethod ?? "GET") \(urlRequest.url?.absoluteString ?? ""))"
    }
}

public struct MusicDataResponse: Equatable, Hashable, @unchecked Sendable {
    public let data: Data
    public let urlResponse: HTTPURLResponse

    public static func == (a: MusicDataResponse, b: MusicDataResponse) -> Bool {
        a.data == b.data && a.urlResponse === b.urlResponse
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(data) }
}

extension MusicDataResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicDataResponse(status: \(urlResponse.statusCode), data: \(data.count) bytes)" }
    public var debugDescription: String {
        var s = description
        if let texto = String(data: data, encoding: .utf8) { s.removeLast(); s += ", body: \(texto))" }
        return s
    }
}

// MARK: - Apple Music API

internal enum _MKAPI {
    static let base = "https://api.music.apple.com"

    /// Monta "caminho?consulta" sobre a base da API.
    static func url(_ caminho: String, _ consulta: [(String, String)]) -> URL? {
        var s = caminho.hasPrefix("http") ? caminho : base + caminho
        if !consulta.isEmpty {
            s += (s.contains("?") ? "&" : "?") + consulta.map { _mkEscapar($0.0) + "=" + _mkEscapar($0.1) }.joined(separator: "&")
        }
        return URL(string: s)
    }

    static func comLimite(_ caminho: String, _ limite: Int?) -> String {
        guard let limite else { return caminho }
        return caminho + (caminho.contains("?") ? "&" : "?") + "limit=\(limite)"
    }

    static func executar(_ pedido: URLRequest) async throws -> MusicDataResponse {
        let provedor = MusicDataRequest.tokenProvider
        let dev = try await provedor.developerToken(options: [])
        var req = pedido
        req.setValue("Bearer " + dev, forHTTPHeaderField: "Authorization")
        if let caminho = req.url?.path, caminho.hasPrefix("/v1/me") {
            let usuario = try await provedor.userToken(for: dev, options: [])
            req.setValue(usuario, forHTTPHeaderField: "Music-User-Token")
        }
        let (dados, resposta) = try await URLSession.shared.data(for: req)
        guard let http = resposta as? HTTPURLResponse else { throw MusicTokenRequestError.unknown }
        let r = MusicDataResponse(data: dados, urlResponse: http)
        if http.statusCode >= 400 { throw erro(r) }
        return r
    }

    /// {"errors": [{"id", "title", "detail", "status", "code", "source": {"parameter"}}]}
    static func erro(_ r: MusicDataResponse) -> MusicDataRequest.Error {
        let j = (try? JSONDecoder().decode(_MKJSON.self, from: r.data))?["errors"]?.comoLista?.first
        let fonte = j?["source"]?["parameter"]?.comoTexto.map { MusicDataRequest.Error.Source.parameter($0) }
        return MusicDataRequest.Error(status: j?["status"]?.comoInt ?? r.urlResponse.statusCode,
                                      code: j?["code"]?.comoInt ?? r.urlResponse.statusCode * 100,
                                      title: j?["title"]?.comoTexto ?? "",
                                      detailText: j?["detail"]?.comoTexto ?? "",
                                      id: j?["id"]?.comoTexto ?? "",
                                      source: fonte,
                                      originalResponse: r)
    }

    /// Os dois tokens (desenvolvedor e usuário) que a biblioteca do usuário exige, sem pedido HTTP.
    static func exigirTokens() async throws {
        let provedor = MusicDataRequest.tokenProvider
        let dev = try await provedor.developerToken(options: [])
        _ = try await provedor.userToken(for: dev, options: [])
    }

    static func obter(_ caminho: String, _ consulta: [(String, String)]) async throws -> Data {
        guard let u = url(caminho, consulta) else { throw MusicTokenRequestError.unknown }
        return try await executar(URLRequest(url: u)).data
    }

    static func enviar(_ metodo: String, _ caminho: String, _ consulta: [(String, String)], corpo: Data?) async throws -> Data {
        guard let u = url(caminho, consulta) else { throw MusicTokenRequestError.unknown }
        var req = URLRequest(url: u)
        req.httpMethod = metodo
        if let corpo {
            req.httpBody = corpo
            req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        }
        return try await executar(req).data
    }

    /// A loja (storefront) do usuário: /v1/me/storefront; sem conta, o país da região do sistema.
    static func loja() async throws -> String {
        let provedor = MusicDataRequest.tokenProvider
        let dev = try await provedor.developerToken(options: [])
        if (try? await provedor.userToken(for: dev, options: [])) != nil,
           let dados = try? await obter("/v1/me/storefront", []),
           let id = (try? JSONDecoder().decode(_MKJSON.self, from: dados))?["data"]?.comoLista?.first?["id"]?.comoTexto {
            return id
        }
        let ident = Locale.current.identifier
        if let sep = ident.lastIndex(where: { $0 == "_" || $0 == "-" }) {
            let pais = ident[ident.index(after: sep)...].prefix(2).lowercased()
            if pais.count == 2, pais.allSatisfy({ $0.isLetter }) { return pais }
        }
        return "us"
    }
}

// MARK: - MusicSubscription

public struct MusicSubscription: Equatable, Hashable, Sendable, CustomStringConvertible {
    public let canPlayCatalogContent: Bool
    public let canBecomeSubscriber: Bool
    public let hasCloudLibraryEnabled: Bool

    /// A assinatura da conta Apple do aparelho. Sem autorização o pedido falha com .permissionDenied; autorizado, o
    /// mOS não tem conta nem loja: nada toca o catálogo, ninguém assina e não há biblioteca na nuvem.
    public static var current: MusicSubscription {
        get async throws {
            guard MusicAuthorization.currentStatus == .authorized else { throw MusicSubscription.Error.permissionDenied }
            return MusicSubscription(canPlayCatalogContent: false, canBecomeSubscriber: false, hasCloudLibraryEnabled: false)
        }
    }

    public var description: String {
        "MusicSubscription(canPlayCatalogContent: \(canPlayCatalogContent), canBecomeSubscriber: \(canBecomeSubscriber), hasCloudLibraryEnabled: \(hasCloudLibraryEnabled))"
    }
}

extension MusicSubscription {
    public struct Updates: AsyncSequence {
        public struct Iterator: AsyncIteratorProtocol {
            internal var _entregue = false

            /// O estado atual (quando há autorização) e depois as mudanças; a conta do mOS não muda, então o iterador
            /// espera até a tarefa ser cancelada e termina.
            public mutating func next() async -> MusicSubscription? {
                if !_entregue {
                    _entregue = true
                    if let atual = try? await MusicSubscription.current { return atual }
                }
                while !Task.isCancelled {
                    do { try await Task.sleep(nanoseconds: 3_600_000_000_000) } catch { break }
                }
                return nil
            }
            public typealias Element = MusicSubscription
        }
        public typealias Element = MusicSubscription
        public func makeAsyncIterator() -> MusicSubscription.Updates.Iterator { Iterator() }
        public typealias AsyncIterator = MusicSubscription.Updates.Iterator
    }

    public static var subscriptionUpdates: MusicSubscription.Updates { Updates() }
}

extension MusicSubscription.Updates.Iterator: @unchecked Sendable {}
extension MusicSubscription.Updates: @unchecked Sendable {}

extension MusicSubscription {
    public enum Error: String, LocalizedError, Sendable {
        case unknown
        case permissionDenied
        case privacyAcknowledgementRequired

        public var errorDescription: String? {
            switch self {
            case .unknown: return "Erro desconhecido ao consultar a assinatura do Apple Music."
            case .permissionDenied: return "O usuário não autorizou o acesso ao Apple Music."
            case .privacyAcknowledgementRequired: return "O usuário precisa aceitar a política de privacidade do Apple Music."
            }
        }
        public var failureReason: String? { errorDescription }
        public var recoverySuggestion: String? {
            self == .permissionDenied ? "Peça acesso com MusicAuthorization.request()." : nil
        }
        public var helpAnchor: String? { nil }
    }
}

extension MusicSubscription.Error: CustomStringConvertible {
    public var description: String { "MusicSubscription.Error.\(rawValue)" }
}
