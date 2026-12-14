// mOS — overlay Swift do MusicKit: os pedidos e as respostas (catálogo, busca, sugestões, paradas, tocados
// recentemente, recomendações, biblioteca e MusicLibrary), com as assinaturas do MusicKit.swiftinterface do SDK; o
// código é do mOS.
//
// Todo pedido vira uma chamada à Apple Music API (api.music.apple.com) com os tokens de MusicDataRequest.tokenProvider.
// Sem autorização (o caso do mOS, que não tem conta Apple) o provedor padrão lança
// MusicTokenRequestError.permissionDenied e o pedido termina com esse erro, como no macOS sem acesso; os métodos de
// MusicLibrary trocam esse erro por MusicLibrary.Error.permissionDenied, o erro documentado deles. Filtros e ordenação
// da biblioteca que a API não aceita são aplicados aqui, sobre os itens que o serviço devolveu.
import Foundation

// MARK: - Campos dos filtros

/// O nome de cada propriedade dos protocolos de filtro e de ordenação, pelo key path.
internal let _mkCampos: [AnyKeyPath: String] = {
    var t: [AnyKeyPath: String] = [:]
    // catálogo
    t[\AlbumFilter.id] = "id"; t[\AlbumFilter.upc] = "upc"
    t[\ArtistFilter.id] = "id"
    t[\CuratorFilter.id] = "id"
    t[\GenreFilter.id] = "id"
    t[\MusicVideoFilter.id] = "id"; t[\MusicVideoFilter.isrc] = "isrc"
    t[\PlaylistFilter.id] = "id"
    t[\RadioShowFilter.id] = "id"
    t[\RecordLabelFilter.id] = "id"
    t[\SongFilter.id] = "id"; t[\SongFilter.isrc] = "isrc"
    t[\StationFilter.id] = "id"
    // biblioteca: filtros
    t[\LibraryAlbumFilter.id] = "id"; t[\LibraryAlbumFilter.isCompilation] = "isCompilation"
    t[\LibraryAlbumFilter.artists] = "artists"; t[\LibraryAlbumFilter.genres] = "genres"
    t[\LibraryAlbumFilter.title] = "title"; t[\LibraryAlbumFilter.artistName] = "artistName"
    t[\LibraryArtistFilter.id] = "id"; t[\LibraryArtistFilter.genres] = "genres"
    t[\LibraryArtistFilter.playlists] = "playlists"; t[\LibraryArtistFilter.name] = "name"
    t[\LibraryGenreFilter.id] = "id"; t[\LibraryGenreFilter.name] = "name"
    t[\LibraryMusicVideoFilter.id] = "id"; t[\LibraryMusicVideoFilter.albums] = "albums"
    t[\LibraryMusicVideoFilter.artists] = "artists"; t[\LibraryMusicVideoFilter.genres] = "genres"
    t[\LibraryMusicVideoFilter.albumTitle] = "albumTitle"; t[\LibraryMusicVideoFilter.artistName] = "artistName"
    t[\LibraryMusicVideoFilter.title] = "title"
    t[\LibraryPlaylistFilter.id] = "id"; t[\LibraryPlaylistFilter.name] = "name"
    t[\LibraryPlaylistEntryFilter.id] = "id"
    t[\LibrarySongFilter.id] = "id"; t[\LibrarySongFilter.albums] = "albums"
    t[\LibrarySongFilter.artists] = "artists"; t[\LibrarySongFilter.genres] = "genres"
    t[\LibrarySongFilter.albumTitle] = "albumTitle"; t[\LibrarySongFilter.artistName] = "artistName"
    t[\LibrarySongFilter.composerName] = "composerName"; t[\LibrarySongFilter.title] = "title"
    t[\LibraryTrackFilter.id] = "id"; t[\LibraryTrackFilter.albums] = "albums"
    t[\LibraryTrackFilter.artists] = "artists"; t[\LibraryTrackFilter.genres] = "genres"
    t[\LibraryTrackFilter.albumTitle] = "albumTitle"; t[\LibraryTrackFilter.artistName] = "artistName"
    t[\LibraryTrackFilter.title] = "title"
    // biblioteca: ordenação
    t[\LibraryAlbumSortProperties.artistName] = "artistName"; t[\LibraryAlbumSortProperties.releaseDate] = "releaseDate"
    t[\LibraryAlbumSortProperties.title] = "title"; t[\LibraryAlbumSortProperties.trackCount] = "trackCount"
    t[\LibraryAlbumSortProperties.lastPlayedDate] = "lastPlayedDate"; t[\LibraryAlbumSortProperties.libraryAddedDate] = "libraryAddedDate"
    t[\LibraryArtistSortProperties.albumCount] = "albumCount"; t[\LibraryArtistSortProperties.libraryAddedDate] = "libraryAddedDate"
    t[\LibraryArtistSortProperties.name] = "name"
    t[\LibraryGenreSortProperties.libraryAddedDate] = "libraryAddedDate"; t[\LibraryGenreSortProperties.name] = "name"
    t[\LibraryMusicVideoSortProperties.albumTitle] = "albumTitle"; t[\LibraryMusicVideoSortProperties.artistName] = "artistName"
    t[\LibraryMusicVideoSortProperties.duration] = "duration"; t[\LibraryMusicVideoSortProperties.lastPlayedDate] = "lastPlayedDate"
    t[\LibraryMusicVideoSortProperties.libraryAddedDate] = "libraryAddedDate"; t[\LibraryMusicVideoSortProperties.playCount] = "playCount"
    t[\LibraryMusicVideoSortProperties.title] = "title"; t[\LibraryMusicVideoSortProperties.trackNumber] = "trackNumber"
    t[\LibraryPlaylistSortProperties.lastPlayedDate] = "lastPlayedDate"; t[\LibraryPlaylistSortProperties.libraryAddedDate] = "libraryAddedDate"
    t[\LibraryPlaylistSortProperties.name] = "name"
    t[\LibrarySongSortProperties.albumTitle] = "albumTitle"; t[\LibrarySongSortProperties.artistName] = "artistName"
    t[\LibrarySongSortProperties.composerName] = "composerName"; t[\LibrarySongSortProperties.discNumber] = "discNumber"
    t[\LibrarySongSortProperties.duration] = "duration"; t[\LibrarySongSortProperties.lastPlayedDate] = "lastPlayedDate"
    t[\LibrarySongSortProperties.libraryAddedDate] = "libraryAddedDate"; t[\LibrarySongSortProperties.playCount] = "playCount"
    t[\LibrarySongSortProperties.title] = "title"; t[\LibrarySongSortProperties.trackNumber] = "trackNumber"
    t[\LibraryTrackSortProperties.albumTitle] = "albumTitle"; t[\LibraryTrackSortProperties.artistName] = "artistName"
    t[\LibraryTrackSortProperties.discNumber] = "discNumber"; t[\LibraryTrackSortProperties.duration] = "duration"
    t[\LibraryTrackSortProperties.lastPlayedDate] = "lastPlayedDate"; t[\LibraryTrackSortProperties.libraryAddedDate] = "libraryAddedDate"
    t[\LibraryTrackSortProperties.playCount] = "playCount"; t[\LibraryTrackSortProperties.title] = "title"
    t[\LibraryTrackSortProperties.trackNumber] = "trackNumber"
    return t
}()

/// O nome Swift da propriedade de um key path de filtro (pela tabela; senão pelo texto do key path).
internal func _mkRotulo(_ k: AnyKeyPath) -> String {
    if let n = _mkCampos[k] { return n }
    let s = String(describing: k)
    if let p = s.lastIndex(of: ".") { return String(s[s.index(after: p)...]) }
    return s
}

/// O nome do atributo na Apple Music API para o nome Swift da propriedade.
internal func _mkAtributo(_ rotulo: String) -> String {
    switch rotulo {
    case "title": return "name"
    case "albumTitle": return "albumName"
    case "libraryAddedDate": return "dateAdded"
    case "duration": return "durationInMillis"
    default: return rotulo
    }
}

internal let _mkRelacoes: Set<String> = ["artists", "genres", "albums", "playlists"]

/// Um valor de filtro (String, Bool, MusicItemID ou opcional deles) como texto do serviço.
internal func _mkValorFiltro(_ v: Any?) -> _MKJSON? {
    guard let v else { return nil }
    if let s = v as? String { return .str(s) }
    if let b = v as? Bool { return .bool(b) }
    if let i = v as? MusicItemID { return .str(i.rawValue) }
    if let i = v as? Int { return .int(i) }
    return .str(String(describing: v))
}

internal func _mkTexto(_ j: _MKJSON?) -> String? {
    guard let j else { return nil }
    if case .bool(let b) = j { return b ? "true" : "false" }
    return j.comoTexto
}

/// Uma condição de filtro da biblioteca.
internal enum _MKCondicao: Hashable, Sendable {
    case contem(String, String)
    case igual(String, _MKJSON?)
    case membro(String, [_MKJSON?])
    case relacao(String, String)
    case texto(String)

    func aceita(_ r: _MKRecurso) -> Bool {
        func campo(_ c: String) -> _MKJSON? { c == "id" ? .str(r.id) : r.atributo(_mkAtributo(c)) }
        switch self {
        case .contem(let c, let t):
            guard let v = _mkTexto(campo(c)) else { return false }
            return v.lowercased().contains(t.lowercased())
        case .igual(let c, let v):
            return _mkTexto(campo(c)) == _mkTexto(v)
        case .membro(let c, let vs):
            let v = _mkTexto(campo(c))
            return vs.contains { _mkTexto($0) == v }
        case .relacao(let c, let id):
            let lista = r.relacao(c)?.comoLista ?? r.relacao(c)?["data"]?.comoLista ?? []
            return lista.contains { $0["id"]?.comoTexto == id }
        case .texto(let t):
            let alvo = t.lowercased()
            for k in ["name", "artistName", "albumName", "composerName", "curatorName"] {
                if let v = r.texto(k), v.lowercased().contains(alvo) { return true }
            }
            return false
        }
    }

    var inclui: String? {
        if case .relacao(let c, _) = self { return c }
        return nil
    }
}

/// Ordem crescente entre dois valores JSON (números como números; o resto como texto sem caixa).
internal func _mkMenor(_ a: _MKJSON?, _ b: _MKJSON?) -> Bool {
    guard let a else { return b != nil }
    guard let b else { return false }
    switch (a, b) {
    case (.int, .int), (.int, .num), (.num, .int), (.num, .num):
        return (a.comoReal ?? 0) < (b.comoReal ?? 0)
    default:
        return (_mkTexto(a) ?? "").lowercased() < (_mkTexto(b) ?? "").lowercased()
    }
}

/// Os recursos da biblioteca que passam nas condições, na ordem pedida.
internal func _mkAplicar<T>(_ itens: [T], _ condicoes: [_MKCondicao], _ ordem: [(String, Bool)]) -> [T] {
    func recurso(_ x: T) -> _MKRecurso? { (x as? any _MKItem)?._mkRecurso }
    var saida = itens.filter { x in
        guard let r = recurso(x) else { return condicoes.isEmpty }
        return condicoes.allSatisfy { $0.aceita(r) }
    }
    if !ordem.isEmpty {
        saida.sort { p, q in
            guard let a = recurso(p), let b = recurso(q) else { return false }
            for (c, asc) in ordem {
                let va = c == "id" ? .str(a.id) : a.atributo(_mkAtributo(c))
                let vb = c == "id" ? .str(b.id) : b.atributo(_mkAtributo(c))
                if _mkMenor(va, vb) { return asc }
                if _mkMenor(vb, va) { return !asc }
            }
            return false
        }
    }
    return saida
}

/// O tipo de recurso do serviço para um tipo Swift de item.
internal func _mkTipoDe(_ t: Any.Type) -> String {
    (t as? any _MKItem.Type)?._mkTipo ?? ""
}

internal func _mkLerJSON(_ d: Data) throws -> _MKJSON { try JSONDecoder().decode(_MKJSON.self, from: d) }

/// O mesmo tipo (para comparar listas de tipos nos pedidos).
internal func _mkMesmosTipos(_ a: [Any.Type], _ b: [Any.Type]) -> Bool {
    a.map { ObjectIdentifier($0) } == b.map { ObjectIdentifier($0) }
}

// MARK: - Pedido da biblioteca (comum)

internal struct _MKPedidoBiblioteca: Hashable, Sendable {
    var condicoes: [_MKCondicao] = []
    var ordem: [String] = []
    var crescente: [Bool] = []

    mutating func ordenar(_ campo: String, _ asc: Bool) { ordem.append(campo); crescente.append(asc) }
    var pares: [(String, Bool)] { Array(zip(ordem, crescente)) }

    /// Busca na biblioteca do usuário (/v1/me/library/<tipo>) e aplica os filtros e a ordem.
    func buscar<T: MusicItem>(_ tipo: T.Type, limite: Int, deslocamento: Int, soBaixados: Bool, inclui extra: [String] = []) async throws -> MusicItemCollection<T> {
        try await _MKAPI.exigirTokens()
        // o conteúdo baixado fica no aparelho; o mOS não tem downloads do Apple Music
        if soBaixados { return MusicItemCollection<T>(_itens: []) }
        let t = (T.self as? any _MKItem.Type)?._mkTipoBiblioteca ?? ""
        guard t.hasPrefix("library-") else { throw MusicTokenRequestError.unknown }
        var consulta: [(String, String)] = []
        var ids: [String] = []
        for c in condicoes {
            if case .igual("id", let v) = c, let s = _mkTexto(v) { ids.append(s) }
            if case .membro("id", let vs) = c { ids += vs.compactMap { _mkTexto($0) } }
        }
        if !ids.isEmpty { consulta.append(("ids", ids.joined(separator: ","))) }
        let inclui = Array(Set(condicoes.compactMap { $0.inclui } + extra)).sorted()
        if !inclui.isEmpty { consulta.append(("include", inclui.joined(separator: ","))) }
        // a API entrega no máximo 100 por página; os filtros locais pedem a lista inteira
        let local = condicoes.contains { if case .igual("id", _) = $0 { return false }; if case .membro("id", _) = $0 { return false }; return true } || !ordem.isEmpty
        var todos: [T] = []
        var proximo: String? = "/v1/me/library/" + String(t.dropFirst(8))
        var primeira = true
        while let p = proximo {
            var q = consulta
            if primeira {
                q.append(("limit", String(local ? 100 : max(1, min(limite, 100)))))
                if !local && deslocamento > 0 { q.append(("offset", String(deslocamento))) }
            }
            let j = try _mkLerJSON(try await _MKAPI.obter(p, primeira ? q : []))
            let c = MusicItemCollection<T>(_mk: j)
            todos += c._itens
            proximo = c._proximo
            primeira = false
            if !local && todos.count >= limite { break }
        }
        var saida = local ? _mkAplicar(todos, condicoes, pares) : todos
        if local { saida = Array(saida.dropFirst(deslocamento)) }
        return MusicItemCollection<T>(_itens: Array(saida.prefix(limite)))
    }
}

// MARK: - MusicLibraryRequest

public struct TitledSection: Equatable, Hashable, Identifiable, Sendable {
    public let title: String
    public var id: MusicItemID { MusicItemID(title) }
    public static func == (a: TitledSection, b: TitledSection) -> Bool { a.title == b.title }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(title) }
}

extension TitledSection: MusicLibrarySectionRequestable {}

public struct MusicLibraryRequest<MusicItemType> where MusicItemType: MusicLibraryRequestable {
    internal var _p = _MKPedidoBiblioteca()

    public init() {}
    public var limit: Int = 100
    public var offset: Int = 0
    public var includeOnlyDownloadedContent: Bool = false

    public mutating func filter<RelatedMusicItemType>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, MusicItemCollection<RelatedMusicItemType>?>, contains relatedItem: RelatedMusicItemType) where RelatedMusicItemType: MusicItem {
        _p.condicoes.append(.relacao(_mkRotulo(keyPath), relatedItem.id.rawValue))
    }
    public mutating func filter(matching keyPath: KeyPath<MusicItemType.LibraryFilter, String>, contains text: String) {
        _p.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filter(matching keyPath: KeyPath<MusicItemType.LibraryFilter, String?>, contains text: String) {
        _p.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filter<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value>, equalTo value: Value) where Value: MusicLibraryRequestFilterValueEquatable {
        _p.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filter<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value?>, equalTo value: Value?) where Value: MusicLibraryRequestFilterValueEquatable {
        _p.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filter<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value>, memberOf values: [Value]) where Value: MusicLibraryRequestFilterValueMembershipComparable {
        _p.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filter<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value?>, memberOf values: [Value?]) where Value: MusicLibraryRequestFilterValueMembershipComparable {
        _p.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filter(text: String) {
        _p.condicoes.append(.texto(text))
    }
    public mutating func sort<Value>(by keyPath: KeyPath<MusicItemType.LibrarySortProperties, Value>, ascending: Bool) {
        _p.ordenar(_mkRotulo(keyPath), ascending)
    }

    public func response() async throws -> MusicLibraryResponse<MusicItemType> {
        let itens = try await _p.buscar(MusicItemType.self, limite: limit, deslocamento: offset, soBaixados: includeOnlyDownloadedContent)
        return MusicLibraryResponse(items: itens)
    }
}

public struct MusicLibraryResponse<MusicItemType> where MusicItemType: MusicItem {
    public let items: MusicItemCollection<MusicItemType>
}

extension MusicLibraryResponse: Equatable where MusicItemType: Equatable {
    public static func == (a: MusicLibraryResponse<MusicItemType>, b: MusicLibraryResponse<MusicItemType>) -> Bool { a.items == b.items }
}

extension MusicLibraryResponse: Hashable where MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(items) }
}

extension MusicLibraryResponse: Sendable {}

extension MusicLibraryResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicLibraryResponse<\(MusicItemType.self)>(items: \(items))" }
    public var debugDescription: String { "MusicLibraryResponse<\(MusicItemType.self)>(\n  items: \(items.debugDescription)\n)" }
}

// MARK: - Seções da biblioteca

@dynamicMemberLookup public struct MusicLibrarySection<SectionType, MusicItemType> where SectionType: MusicLibrarySectionRequestable, MusicItemType: MusicLibraryRequestable {
    internal let _secao: SectionType
    public let items: MusicItemCollection<MusicItemType>

    public subscript<T>(dynamicMember keyPath: KeyPath<SectionType, T>) -> T { _secao[keyPath: keyPath] }
}

extension MusicLibrarySection: Identifiable {
    public var id: MusicItemID {
        if let i = _secao as? any MusicItem { return i.id }
        if let t = _secao as? TitledSection { return t.id }
        return MusicItemID(String(describing: _secao))
    }
    public typealias ID = MusicItemID
}

extension MusicLibrarySection: Equatable where SectionType: Equatable, MusicItemType: Equatable {
    public static func == (a: MusicLibrarySection<SectionType, MusicItemType>, b: MusicLibrarySection<SectionType, MusicItemType>) -> Bool {
        a._secao == b._secao && a.items == b.items
    }
}

extension MusicLibrarySection: Hashable where SectionType: Hashable, MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_secao); hasher.combine(items) }
}

extension MusicLibrarySection: Sendable where SectionType: Sendable {}

extension MusicLibrarySection: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicLibrarySection<\(SectionType.self), \(MusicItemType.self)>(\(_secao), items: \(items))" }
    public var debugDescription: String {
        "MusicLibrarySection<\(SectionType.self), \(MusicItemType.self)>(\n  section: \(_secao),\n  items: \(items.debugDescription)\n)"
    }
}

public struct MusicLibrarySectionedRequest<SectionType, MusicItemType> where SectionType: MusicLibrarySectionRequestable, MusicItemType: MusicLibraryRequestable {
    internal var _itens = _MKPedidoBiblioteca()
    internal var _secoes = _MKPedidoBiblioteca()

    public init() {}
    public var limit: Int = 100
    public var offset: Int = 0
    public var includeOnlyDownloadedContent: Bool = false

    public mutating func filterItems<RelatedMusicItemType>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, MusicItemCollection<RelatedMusicItemType>?>, contains relatedItem: RelatedMusicItemType) where RelatedMusicItemType: MusicItem {
        _itens.condicoes.append(.relacao(_mkRotulo(keyPath), relatedItem.id.rawValue))
    }
    public mutating func filterItems(matching keyPath: KeyPath<MusicItemType.LibraryFilter, String>, contains text: String) {
        _itens.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filterItems(matching keyPath: KeyPath<MusicItemType.LibraryFilter, String?>, contains text: String) {
        _itens.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filterItems<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value>, equalTo value: Value) where Value: MusicLibraryRequestFilterValueEquatable {
        _itens.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filterItems<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value?>, equalTo value: Value?) where Value: MusicLibraryRequestFilterValueEquatable {
        _itens.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filterItems<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value>, memberOf values: [Value]) where Value: MusicLibraryRequestFilterValueMembershipComparable {
        _itens.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filterItems<Value>(matching keyPath: KeyPath<MusicItemType.LibraryFilter, Value?>, memberOf values: [Value?]) where Value: MusicLibraryRequestFilterValueMembershipComparable {
        _itens.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filterItems(text: String) {
        _itens.condicoes.append(.texto(text))
    }
    public mutating func sortItems<Value>(by keyPath: KeyPath<MusicItemType.LibrarySortProperties, Value>, ascending: Bool) {
        _itens.ordenar(_mkRotulo(keyPath), ascending)
    }
    public mutating func filterSections(matching keyPath: KeyPath<SectionType.LibraryFilter, String>, contains text: String) where SectionType: MusicLibraryRequestable {
        _secoes.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filterSections(matching keyPath: KeyPath<SectionType.LibraryFilter, String?>, contains text: String) where SectionType: MusicLibraryRequestable {
        _secoes.condicoes.append(.contem(_mkRotulo(keyPath), text))
    }
    public mutating func filterSections<Value>(matching keyPath: KeyPath<SectionType.LibraryFilter, Value>, equalTo value: Value) where SectionType: MusicLibraryRequestable, Value: MusicLibraryRequestFilterValueEquatable {
        _secoes.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filterSections<Value>(matching keyPath: KeyPath<SectionType.LibraryFilter, Value?>, equalTo value: Value?) where SectionType: MusicLibraryRequestable, Value: MusicLibraryRequestFilterValueEquatable {
        _secoes.condicoes.append(.igual(_mkRotulo(keyPath), _mkValorFiltro(value)))
    }
    public mutating func filterSections<Value>(matching keyPath: KeyPath<SectionType.LibraryFilter, Value>, memberOf values: [Value]) where SectionType: MusicLibraryRequestable, Value: MusicLibraryRequestFilterValueMembershipComparable {
        _secoes.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filterSections<Value>(matching keyPath: KeyPath<SectionType.LibraryFilter, Value?>, memberOf values: [Value?]) where SectionType: MusicLibraryRequestable, Value: MusicLibraryRequestFilterValueMembershipComparable {
        _secoes.condicoes.append(.membro(_mkRotulo(keyPath), values.map { _mkValorFiltro($0) }))
    }
    public mutating func filterSections(text: String) where SectionType: MusicLibraryRequestable {
        _secoes.condicoes.append(.texto(text))
    }
    public mutating func sortSections<Value>(by keyPath: KeyPath<SectionType.LibrarySortProperties, Value>, ascending: Bool) where SectionType: MusicLibraryRequestable {
        _secoes.ordenar(_mkRotulo(keyPath), ascending)
    }

    /// Seções que são itens da biblioteca (álbuns, artistas, gêneros, playlists): cada seção traz a relação com os
    /// itens pedidos. Seções com título (TitledSection): os itens agrupados pela inicial do título.
    public func response() async throws -> MusicLibrarySectionedResponse<SectionType, MusicItemType> {
        if SectionType.self == TitledSection.self {
            let todos = try await _itens.buscar(MusicItemType.self, limite: Int.max, deslocamento: 0, soBaixados: includeOnlyDownloadedContent)
            var ordem: [String] = []
            var grupos: [String: [MusicItemType]] = [:]
            for x in todos {
                let nome = (x as? any _MKItem)?._mkRecurso.nome ?? ""
                var inicial = nome.first.map { String($0).uppercased() } ?? "#"
                if let c = inicial.unicodeScalars.first, !(c.properties.isAlphabetic) { inicial = "#" }
                if grupos[inicial] == nil { ordem.append(inicial) }
                grupos[inicial, default: []].append(x)
            }
            ordem.sort { $0 == "#" ? false : ($1 == "#" ? true : $0 < $1) }
            var secoes: [MusicLibrarySection<SectionType, MusicItemType>] = []
            for t in ordem.dropFirst(offset).prefix(limit) {
                guard let s = TitledSection(title: t) as? SectionType else { continue }
                secoes.append(MusicLibrarySection(_secao: s, items: MusicItemCollection(_itens: grupos[t] ?? [])))
            }
            return MusicLibrarySectionedResponse(sections: secoes)
        }
        let relacao = MusicItemType.self == Track.self ? "tracks" : _mkTipoDe(MusicItemType.self)
        let lote = try await _secoes.buscar(_MKSecaoItem<SectionType>.self, limite: limit, deslocamento: offset,
                                            soBaixados: includeOnlyDownloadedContent, inclui: [relacao])
        var secoes: [MusicLibrarySection<SectionType, MusicItemType>] = []
        for s in lote._itens {
            let filhos = s._r.relacao(relacao).map { MusicItemCollection<MusicItemType>(_mk: $0)._itens } ?? []
            let itens = _mkAplicar(filhos, _itens.condicoes, _itens.pares)
            secoes.append(MusicLibrarySection(_secao: s.valor, items: MusicItemCollection(_itens: itens)))
        }
        return MusicLibrarySectionedResponse(sections: secoes)
    }
}

/// Uma seção da biblioteca que é um item (Album, Artist, Genre, Playlist), como item do mOS para a busca.
internal struct _MKSecaoItem<S>: _MKItem, @unchecked Sendable {
    let valor: S
    let _r: _MKRecurso
    var id: MusicItemID { MusicItemID(_r.id) }

    init?(_mk r: _MKRecurso) {
        guard let v = _mkItem(S.self, r) else { return nil }
        valor = v
        _r = r
    }
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { _mkTipoDe(S.self) }
}

public struct MusicLibrarySectionedResponse<SectionType, MusicItemType> where SectionType: MusicLibrarySectionRequestable, MusicItemType: MusicLibraryRequestable {
    public let sections: [MusicLibrarySection<SectionType, MusicItemType>]
}

extension MusicLibrarySectionedResponse: Equatable where SectionType: Equatable, MusicItemType: Equatable {
    public static func == (a: MusicLibrarySectionedResponse<SectionType, MusicItemType>, b: MusicLibrarySectionedResponse<SectionType, MusicItemType>) -> Bool {
        a.sections == b.sections
    }
}

extension MusicLibrarySectionedResponse: Hashable where SectionType: Hashable, MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(sections) }
}

extension MusicLibrarySectionedResponse: Sendable where SectionType: Sendable {}

extension MusicLibrarySectionedResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicLibrarySectionedResponse<\(SectionType.self), \(MusicItemType.self)>(\(sections.count) sections)" }
    public var debugDescription: String {
        var s = "MusicLibrarySectionedResponse<\(SectionType.self), \(MusicItemType.self)>(\n  sections: ["
        for x in sections { s += "\n    \(x)," }
        return s + "\n  ]\n)"
    }
}

// MARK: - Busca na biblioteca

public struct MusicLibrarySearchRequest: Equatable, Hashable, @unchecked Sendable {
    internal var _tipos: [any MusicLibrarySearchable.Type]

    public init(term: String, types: [any MusicLibrarySearchable.Type]) {
        self.term = term
        _tipos = types
    }
    public let term: String
    public var types: [any MusicLibrarySearchable.Type] { _tipos }
    public var includeTopResults: Bool = false
    public var limit: Int = 25

    /// /v1/me/library/search?term=&types=library-songs,...
    public func response() async throws -> MusicLibrarySearchResponse {
        let tipos = _tipos.map { (($0 as Any.Type) as? any _MKItem.Type)?._mkTipoBiblioteca ?? "" }.filter { !$0.isEmpty }
        var q: [(String, String)] = [("term", term), ("limit", String(max(1, min(limit, 25))))]
        if !tipos.isEmpty { q.append(("types", tipos.joined(separator: ","))) }
        if includeTopResults { q.append(("with", "topResults")) }
        let dados = try await _MKAPI.obter("/v1/me/library/search", q)
        return try JSONDecoder().decode(MusicLibrarySearchResponse.self, from: dados)
    }

    public static func == (a: MusicLibrarySearchRequest, b: MusicLibrarySearchRequest) -> Bool {
        a.term == b.term && a.includeTopResults == b.includeTopResults && a.limit == b.limit
            && _mkMesmosTipos(a._tipos.map { $0 as Any.Type }, b._tipos.map { $0 as Any.Type })
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(term); hasher.combine(includeTopResults); hasher.combine(limit)
        for t in _tipos { hasher.combine(ObjectIdentifier(t as Any.Type)) }
    }
}

public struct MusicLibrarySearchResponse: Equatable, Hashable, Sendable {
    public let albums: MusicItemCollection<Album>
    public let artists: MusicItemCollection<Artist>
    public let musicVideos: MusicItemCollection<MusicVideo>
    public let playlists: MusicItemCollection<Playlist>
    public let songs: MusicItemCollection<Song>
    public let topResults: MusicItemCollection<MusicLibrarySearchResponse.TopResult>

    public static func == (a: MusicLibrarySearchResponse, b: MusicLibrarySearchResponse) -> Bool {
        a.albums == b.albums && a.artists == b.artists && a.musicVideos == b.musicVideos && a.playlists == b.playlists
            && a.songs == b.songs && a.topResults == b.topResults
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(albums); hasher.combine(artists); hasher.combine(musicVideos)
        hasher.combine(playlists); hasher.combine(songs); hasher.combine(topResults)
    }
}

extension MusicLibrarySearchResponse {
    /// {"results": {"library-songs": {...}, ..., "top": {...}}}
    internal init(_mk j: _MKJSON) {
        let r = j["results"] ?? j
        func c<T: MusicItem>(_ k: String) -> MusicItemCollection<T> { r[k].map { MusicItemCollection<T>(_mk: $0) } ?? [] }
        albums = c("library-albums")
        artists = c("library-artists")
        musicVideos = c("library-music-videos")
        playlists = c("library-playlists")
        songs = c("library-songs")
        topResults = c("top")
    }
}

extension MusicLibrarySearchResponse: Codable {
    public init(from decoder: any Decoder) throws {
        self.init(_mk: try decoder.singleValueContainer().decode(_MKJSON.self))
    }
    public func encode(to encoder: any Encoder) throws {
        var r: [String: _MKJSON] = [:]
        r["library-albums"] = _mkJSON(albums)
        r["library-artists"] = _mkJSON(artists)
        r["library-music-videos"] = _mkJSON(musicVideos)
        r["library-playlists"] = _mkJSON(playlists)
        r["library-songs"] = _mkJSON(songs)
        r["top"] = _mkJSON(topResults)
        var c = encoder.singleValueContainer()
        try c.encode(_MKJSON.obj(["results": .obj(r)]))
    }
}

extension MusicLibrarySearchResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        "MusicLibrarySearchResponse(albums: \(albums.count), artists: \(artists.count), musicVideos: \(musicVideos.count), playlists: \(playlists.count), songs: \(songs.count), topResults: \(topResults.count))"
    }
    public var debugDescription: String {
        "MusicLibrarySearchResponse(\n  albums: \(albums.debugDescription),\n  artists: \(artists.debugDescription),\n  musicVideos: \(musicVideos.debugDescription),\n  playlists: \(playlists.debugDescription),\n  songs: \(songs.debugDescription),\n  topResults: \(topResults.debugDescription)\n)"
    }
}

extension MusicLibrarySearchResponse {
    public enum TopResult: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        case album(Album)
        case artist(Artist)
        case musicVideo(MusicVideo)
        case playlist(Playlist)
        case song(Song)

        internal init?(_mk r: _MKRecurso) {
            let x = _mkItemQualquer(r)
            if let v = x as? Album { self = .album(v) }
            else if let v = x as? Artist { self = .artist(v) }
            else if let v = x as? MusicVideo { self = .musicVideo(v) }
            else if let v = x as? Playlist { self = .playlist(v) }
            else if let v = x as? Song { self = .song(v) }
            else { return nil }
        }
        internal var _r: _MKRecurso {
            switch self {
            case .album(let v): return v._r
            case .artist(let v): return v._r
            case .musicVideo(let v): return v._r
            case .playlist(let v): return v._r
            case .song(let v): return v._r
            }
        }

        public var id: MusicItemID { MusicItemID(_r.id) }
        public var artwork: Artwork? { _r.artwork }
        public var title: String { _r.nome }

        public static func == (a: MusicLibrarySearchResponse.TopResult, b: MusicLibrarySearchResponse.TopResult) -> Bool {
            a.id == b.id && a._r == b._r
        }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
}

extension MusicLibrarySearchResponse.TopResult: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = MusicLibrarySearchResponse.TopResult(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath, debugDescription: "tipo de resultado desconhecido: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicLibrarySearchResponse.TopResult: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .album(let v): return ".album(\(v))"
        case .artist(let v): return ".artist(\(v))"
        case .musicVideo(let v): return ".musicVideo(\(v))"
        case .playlist(let v): return ".playlist(\(v))"
        case .song(let v): return ".song(\(v))"
        }
    }
    public var debugDescription: String { description }
}

extension MusicLibrarySearchResponse.TopResult: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
}

// MARK: - MusicLibrary

/// Converte o erro de um pedido à biblioteca no erro documentado de MusicLibrary.
internal func _mkNaBiblioteca<T>(_ falha: MusicLibrary.Error, _ f: () async throws -> T) async throws -> T {
    do {
        return try await f()
    } catch let e as MusicLibrary.Error {
        throw e
    } catch let e as MusicTokenRequestError {
        throw e == .permissionDenied || e == .privacyAcknowledgementRequired ? MusicLibrary.Error.permissionDenied : falha
    } catch let e as MusicDataRequest.Error {
        throw e.status == 409 && falha == .unableToAddItem ? MusicLibrary.Error.itemAlreadyAdded : falha
    } catch {
        throw falha
    }
}

/// {"id", "type"} de um item para os corpos de pedido da biblioteca.
internal func _mkReferencia(_ item: any MusicItem) -> _MKJSON {
    var tipo = (item as? any _MKItem)?._mkRecurso.tipo ?? ""
    if tipo.isEmpty { tipo = _mkTipoDe(type(of: item)) }
    return .obj(["id": .str(item.id.rawValue), "type": .str(tipo)])
}

public class MusicLibrary {
    public static let shared: MusicLibrary = MusicLibrary()
    internal init() {}

    /// POST /v1/me/library?ids[<tipo>]=<id>
    public func add<MusicItemType>(_ item: MusicItemType) async throws where MusicItemType: MusicLibraryAddable {
        try await _mkNaBiblioteca(.unableToAddItem) {
            let ref = _mkReferencia(item)
            let tipo = ref["type"]?.comoTexto ?? ""
            guard !tipo.isEmpty else { throw MusicLibrary.Error.unableToAddItem }
            _ = try await _MKAPI.enviar("POST", "/v1/me/library", [("ids[\(tipo)]", item.id.rawValue)], corpo: nil)
        }
    }

    /// POST /v1/me/library/playlists/<id>/tracks
    @discardableResult
    public func add<MusicItemType>(_ item: MusicItemType, to playlist: Playlist) async throws -> Playlist where MusicItemType: MusicPlaylistAddable {
        try await _mkNaBiblioteca(.addToPlaylistFailed) {
            guard playlist._r.ehBiblioteca else { throw MusicLibrary.Error.playlistNotInLibrary }
            let corpo = try JSONEncoder().encode(_MKJSON.obj(["data": .arr([_mkReferencia(item)])]))
            _ = try await _MKAPI.enviar("POST", "/v1/me/library/playlists/" + _mkEscapar(playlist.id.rawValue) + "/tracks", [], corpo: corpo)
            return await _mkPlaylistAtual(playlist)
        }
    }

    @discardableResult
    public func createPlaylist(name: String, description: String? = nil, authorDisplayName: String? = nil) async throws -> Playlist {
        try await createPlaylist(name: name, description: description, authorDisplayName: authorDisplayName, items: [Song]())
    }

    /// POST /v1/me/library/playlists
    @discardableResult
    public func createPlaylist<S, MusicPlaylistAddableType>(name: String, description: String? = nil, authorDisplayName: String? = nil, items: S) async throws -> Playlist
        where S: Sequence, MusicPlaylistAddableType: MusicPlaylistAddable, MusicPlaylistAddableType == S.Element {
        try await _mkNaBiblioteca(.createPlaylistFailed) {
            let corpo = try JSONEncoder().encode(_mkCorpoPlaylist(name, description, authorDisplayName, items.map { _mkReferencia($0) }))
            let dados = try await _MKAPI.enviar("POST", "/v1/me/library/playlists", [], corpo: corpo)
            let c = try JSONDecoder().decode(MusicItemCollection<Playlist>.self, from: dados)
            guard let p = c.first else { throw MusicLibrary.Error.createPlaylistFailed }
            return p
        }
    }

    @discardableResult
    public func edit(_ playlist: Playlist, name: String? = nil, description: String? = nil, authorDisplayName: String? = nil) async throws -> Playlist {
        try await _mkEditar(playlist, name, description, authorDisplayName, nil)
    }

    @discardableResult
    public func edit<S, MusicPlaylistAddableType>(_ playlist: Playlist, name: String? = nil, description: String? = nil, authorDisplayName: String? = nil, items: S) async throws -> Playlist
        where S: Sequence, MusicPlaylistAddableType: MusicPlaylistAddable, MusicPlaylistAddableType == S.Element {
        try await _mkEditar(playlist, name, description, authorDisplayName, items.map { _mkReferencia($0) })
    }

    /// PATCH /v1/me/library/playlists/<id>: só as playlists da biblioteca do usuário podem ser editadas.
    internal func _mkEditar(_ playlist: Playlist, _ nome: String?, _ descricao: String?, _ autor: String?, _ itens: [_MKJSON]?) async throws -> Playlist {
        try await _mkNaBiblioteca(.editPlaylistFailed) {
            guard playlist._r.ehBiblioteca else { throw MusicLibrary.Error.playlistNotInLibrary }
            let corpo = try JSONEncoder().encode(_mkCorpoPlaylist(nome, descricao, autor, itens))
            _ = try await _MKAPI.enviar("PATCH", "/v1/me/library/playlists/" + _mkEscapar(playlist.id.rawValue), [], corpo: corpo)
            return await _mkPlaylistAtual(playlist)
        }
    }
}

internal func _mkCorpoPlaylist(_ nome: String?, _ descricao: String?, _ autor: String?, _ itens: [_MKJSON]?) -> _MKJSON {
    var a: [String: _MKJSON] = [:]
    if let nome { a["name"] = .str(nome) }
    if let descricao { a["description"] = .str(descricao) }
    if let autor { a["authorDisplayName"] = .str(autor) }
    var o: [String: _MKJSON] = ["attributes": .obj(a)]
    if let itens { o["relationships"] = .obj(["tracks": .obj(["data": .arr(itens)])]) }
    return .obj(o)
}

/// A playlist como está no serviço depois de uma mudança (ou a que o app passou, se a leitura falhar).
internal func _mkPlaylistAtual(_ p: Playlist) async -> Playlist {
    guard let dados = try? await _MKAPI.obter("/v1/me/library/playlists/" + _mkEscapar(p.id.rawValue), [("include", "tracks")]),
          let c = try? JSONDecoder().decode(MusicItemCollection<Playlist>.self, from: dados), let n = c.first else { return p }
    return n
}

extension MusicLibrary {
    public enum Error: String, LocalizedError, Sendable, CustomStringConvertible {
        case unknown
        case permissionDenied
        case unableToAddItem
        case itemAlreadyAdded
        case playlistNotInLibrary
        case addToPlaylistFailed
        case createPlaylistFailed
        case editPlaylistFailed

        public var errorDescription: String? {
            switch self {
            case .unknown: return "Erro desconhecido na biblioteca de música."
            case .permissionDenied: return "O usuário não autorizou o acesso à biblioteca de música."
            case .unableToAddItem: return "Não foi possível adicionar o item à biblioteca."
            case .itemAlreadyAdded: return "O item já está na biblioteca."
            case .playlistNotInLibrary: return "A playlist não está na biblioteca do usuário."
            case .addToPlaylistFailed: return "Não foi possível adicionar o item à playlist."
            case .createPlaylistFailed: return "Não foi possível criar a playlist."
            case .editPlaylistFailed: return "Não foi possível editar a playlist."
            }
        }
        public var failureReason: String? { errorDescription }
        public var recoverySuggestion: String? {
            switch self {
            case .permissionDenied: return "Peça acesso com MusicAuthorization.request()."
            case .playlistNotInLibrary: return "Adicione a playlist à biblioteca antes de mudá-la."
            default: return nil
            }
        }
        public var helpAnchor: String? { nil }
        public var description: String { "MusicLibrary.Error.\(rawValue)" }
    }
}

// MARK: - Recurso do catálogo

public struct MusicCatalogResourceRequestOption: Equatable, Hashable, Sendable {
    internal let _nome: String
    public static let findEquivalents: MusicCatalogResourceRequestOption = MusicCatalogResourceRequestOption(_nome: "findEquivalents")
    public static func == (a: MusicCatalogResourceRequestOption, b: MusicCatalogResourceRequestOption) -> Bool { a._nome == b._nome }
    public func hash(into hasher: inout Hasher) { hasher.combine(_nome) }
}

extension MusicCatalogResourceRequestOption: CustomStringConvertible {
    public var description: String { "MusicCatalogResourceRequestOption.\(_nome)" }
}

public struct MusicCatalogResourceRequest<MusicItemType>: @unchecked Sendable where MusicItemType: MusicItem, MusicItemType: Decodable {
    internal var _campo: String?
    internal var _valores: [String] = []

    public init() where MusicItemType: MusicCatalogTopLevelResourceRequesting {}

    public init<Value>(matching keyPath: KeyPath<MusicItemType.FilterType, Value>, equalTo value: Value) where MusicItemType: FilterableMusicItem {
        _campo = _mkRotulo(keyPath)
        _valores = _mkTexto(_mkValorFiltro(value)).map { [$0] } ?? []
    }

    public init<Value>(matching keyPath: KeyPath<MusicItemType.FilterType, Value>, memberOf values: [Value]) where MusicItemType: FilterableMusicItem {
        _campo = _mkRotulo(keyPath)
        _valores = values.compactMap { _mkTexto(_mkValorFiltro($0)) }
    }

    public var limit: Int?
    public var properties: [PartialMusicAsyncProperty<MusicItemType>] = []
    public var options: [MusicCatalogResourceRequestOption] = []

    /// GET /v1/catalog/<loja>/<tipo>?ids= | filter[upc]= | filter[isrc]= | filter[equivalents]=, com include/views/extend.
    public func response() async throws -> MusicCatalogResourceResponse<MusicItemType> {
        let tipo = _mkTipoDe(MusicItemType.self)
        guard !tipo.isEmpty else { throw MusicTokenRequestError.unknown }
        let loja = try await _MKAPI.loja()
        var q: [(String, String)] = []
        if let c = _campo {
            let lista = _valores.joined(separator: ",")
            switch c {
            case "id": q.append((options.contains(.findEquivalents) ? "filter[equivalents]" : "ids", lista))
            default: q.append(("filter[\(c)]", lista))
            }
        }
        let inclui = properties.filter { $0._categoria == .relacao }.map { _mkNomeServico($0._nome) }
        let vistas = properties.filter { $0._categoria == .vista }.map { _mkNomeServico($0._nome) }
        let estende = properties.filter { $0._categoria == .estendido || $0._categoria == .atributo }.map { $0._nome }
        if !inclui.isEmpty { q.append(("include", inclui.joined(separator: ","))) }
        if !vistas.isEmpty { q.append(("views", vistas.joined(separator: ","))) }
        if !estende.isEmpty { q.append(("extend", estende.joined(separator: ","))) }
        if let limit { q.append(("limit", String(limit))) }
        let dados = try await _MKAPI.obter("/v1/catalog/" + loja + "/" + tipo, q)
        return try JSONDecoder().decode(MusicCatalogResourceResponse<MusicItemType>.self, from: dados)
    }
}

public struct MusicCatalogResourceResponse<MusicItemType> where MusicItemType: MusicItem {
    public let items: MusicItemCollection<MusicItemType>
    public func item(for id: MusicItemID) -> MusicItemType? { items.first { $0.id == id } }
}

extension MusicCatalogResourceResponse: Equatable where MusicItemType: Equatable {
    public static func == (a: MusicCatalogResourceResponse<MusicItemType>, b: MusicCatalogResourceResponse<MusicItemType>) -> Bool { a.items == b.items }
}

extension MusicCatalogResourceResponse: Hashable where MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(items) }
}

extension MusicCatalogResourceResponse: Sendable {}

extension MusicCatalogResourceResponse: Decodable where MusicItemType: Decodable {
    public init(from decoder: any Decoder) throws {
        items = try MusicItemCollection<MusicItemType>(from: decoder)
    }
}

extension MusicCatalogResourceResponse: Encodable where MusicItemType: Encodable {
    public func encode(to encoder: any Encoder) throws { try items.encode(to: encoder) }
}

extension MusicCatalogResourceResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicCatalogResourceResponse<\(MusicItemType.self)>(items: \(items))" }
    public var debugDescription: String { "MusicCatalogResourceResponse<\(MusicItemType.self)>(\n  items: \(items.debugDescription)\n)" }
}

// MARK: - Busca no catálogo

public struct MusicCatalogSearchRequest {
    internal var _tipos: [any MusicCatalogSearchable.Type]

    public init(term: String, types: [any MusicCatalogSearchable.Type]) {
        self.term = term
        _tipos = types
    }
    public let term: String
    public var types: [any MusicCatalogSearchable.Type] { _tipos }
    public var limit: Int?
    public var offset: Int?
    public var includeTopResults: Bool = false

    /// GET /v1/catalog/<loja>/search?term=&types=&limit=&offset=&with=topResults
    public func response() async throws -> MusicCatalogSearchResponse {
        let loja = try await _MKAPI.loja()
        let tipos = Array(Set(_tipos.map { _mkTipoDe($0 as Any.Type) }.filter { !$0.isEmpty })).sorted()
        var q: [(String, String)] = [("term", term)]
        if !tipos.isEmpty { q.append(("types", tipos.joined(separator: ","))) }
        if let limit { q.append(("limit", String(limit))) }
        if let offset { q.append(("offset", String(offset))) }
        if includeTopResults { q.append(("with", "topResults")) }
        let dados = try await _MKAPI.obter("/v1/catalog/" + loja + "/search", q)
        return try JSONDecoder().decode(MusicCatalogSearchResponse.self, from: dados)
    }
}

public struct MusicCatalogSearchResponse: Equatable, Hashable {
    public let albums: MusicItemCollection<Album>
    public let artists: MusicItemCollection<Artist>
    public let curators: MusicItemCollection<Curator>
    public let musicVideos: MusicItemCollection<MusicVideo>
    public let playlists: MusicItemCollection<Playlist>
    public let radioShows: MusicItemCollection<RadioShow>
    public let recordLabels: MusicItemCollection<RecordLabel>
    public let songs: MusicItemCollection<Song>
    public let stations: MusicItemCollection<Station>
    public let topResults: MusicItemCollection<MusicCatalogSearchResponse.TopResult>

    public static func == (a: MusicCatalogSearchResponse, b: MusicCatalogSearchResponse) -> Bool {
        a.albums == b.albums && a.artists == b.artists && a.curators == b.curators && a.musicVideos == b.musicVideos
            && a.playlists == b.playlists && a.radioShows == b.radioShows && a.recordLabels == b.recordLabels
            && a.songs == b.songs && a.stations == b.stations && a.topResults == b.topResults
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(albums); hasher.combine(artists); hasher.combine(curators); hasher.combine(musicVideos)
        hasher.combine(playlists); hasher.combine(radioShows); hasher.combine(recordLabels); hasher.combine(songs)
        hasher.combine(stations); hasher.combine(topResults)
    }
}

extension MusicCatalogSearchResponse {
    /// {"results": {"albums": {...}, "apple-curators": {...}, ..., "top": {...}}}
    internal init(_mk j: _MKJSON) {
        let r = j["results"] ?? j
        func c<T: MusicItem>(_ k: String) -> MusicItemCollection<T> { r[k].map { MusicItemCollection<T>(_mk: $0) } ?? [] }
        albums = c("albums")
        artists = c("artists")
        let cur: MusicItemCollection<Curator> = c("curators")
        let apple: MusicItemCollection<Curator> = c("apple-curators")
        // em apple-curators, kind "Show" é programa de rádio; o resto é curador editorial
        func show(_ r: _MKRecurso) -> Bool { (r.texto("kind") ?? "").lowercased() == "show" }
        curators = MusicItemCollection(_itens: cur._itens + apple._itens.filter { !show($0._r) }, proximo: cur._proximo ?? apple._proximo)
        musicVideos = c("music-videos")
        playlists = c("playlists")
        let programas: MusicItemCollection<RadioShow> = c("apple-curators")
        radioShows = MusicItemCollection(_itens: programas._itens.filter { show($0._r) }, proximo: programas._proximo)
        recordLabels = c("record-labels")
        songs = c("songs")
        stations = c("stations")
        topResults = c("top")
    }
}

extension MusicCatalogSearchResponse: Codable {
    public init(from decoder: any Decoder) throws {
        self.init(_mk: try decoder.singleValueContainer().decode(_MKJSON.self))
    }
    public func encode(to encoder: any Encoder) throws {
        var r: [String: _MKJSON] = [:]
        r["albums"] = _mkJSON(albums)
        r["artists"] = _mkJSON(artists)
        r["curators"] = _mkJSON(curators)
        r["music-videos"] = _mkJSON(musicVideos)
        r["playlists"] = _mkJSON(playlists)
        r["apple-curators"] = _mkJSON(radioShows)
        r["record-labels"] = _mkJSON(recordLabels)
        r["songs"] = _mkJSON(songs)
        r["stations"] = _mkJSON(stations)
        r["top"] = _mkJSON(topResults)
        var c = encoder.singleValueContainer()
        try c.encode(_MKJSON.obj(["results": .obj(r)]))
    }
}

extension MusicCatalogSearchResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        "MusicCatalogSearchResponse(albums: \(albums.count), artists: \(artists.count), curators: \(curators.count), musicVideos: \(musicVideos.count), playlists: \(playlists.count), radioShows: \(radioShows.count), recordLabels: \(recordLabels.count), songs: \(songs.count), stations: \(stations.count), topResults: \(topResults.count))"
    }
    public var debugDescription: String {
        "MusicCatalogSearchResponse(\n  albums: \(albums.debugDescription),\n  artists: \(artists.debugDescription),\n  curators: \(curators.debugDescription),\n  musicVideos: \(musicVideos.debugDescription),\n  playlists: \(playlists.debugDescription),\n  radioShows: \(radioShows.debugDescription),\n  recordLabels: \(recordLabels.debugDescription),\n  songs: \(songs.debugDescription),\n  stations: \(stations.debugDescription),\n  topResults: \(topResults.debugDescription)\n)"
    }
}

extension MusicCatalogSearchResponse {
    public enum TopResult: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        case album(Album)
        case artist(Artist)
        case curator(Curator)
        case musicVideo(MusicVideo)
        case playlist(Playlist)
        case radioShow(RadioShow)
        case recordLabel(RecordLabel)
        case song(Song)
        case station(Station)

        internal init?(_mk r: _MKRecurso) {
            let x = _mkItemQualquer(r)
            if let v = x as? Album { self = .album(v) }
            else if let v = x as? Artist { self = .artist(v) }
            else if let v = x as? Curator { self = .curator(v) }
            else if let v = x as? MusicVideo { self = .musicVideo(v) }
            else if let v = x as? Playlist { self = .playlist(v) }
            else if let v = x as? RadioShow { self = .radioShow(v) }
            else if let v = x as? RecordLabel { self = .recordLabel(v) }
            else if let v = x as? Song { self = .song(v) }
            else if let v = x as? Station { self = .station(v) }
            else { return nil }
        }
        internal var _r: _MKRecurso {
            switch self {
            case .album(let v): return v._r
            case .artist(let v): return v._r
            case .curator(let v): return v._r
            case .musicVideo(let v): return v._r
            case .playlist(let v): return v._r
            case .radioShow(let v): return v._r
            case .recordLabel(let v): return v._r
            case .song(let v): return v._r
            case .station(let v): return v._r
            }
        }

        public var id: MusicItemID { MusicItemID(_r.id) }
        public var artwork: Artwork? { _r.artwork }
        public var title: String { _r.nome }

        public static func == (a: MusicCatalogSearchResponse.TopResult, b: MusicCatalogSearchResponse.TopResult) -> Bool {
            a.id == b.id && a._r == b._r
        }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
}

extension MusicCatalogSearchResponse.TopResult: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = MusicCatalogSearchResponse.TopResult(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath, debugDescription: "tipo de resultado desconhecido: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicCatalogSearchResponse.TopResult: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .album(let v): return ".album(\(v))"
        case .artist(let v): return ".artist(\(v))"
        case .curator(let v): return ".curator(\(v))"
        case .musicVideo(let v): return ".musicVideo(\(v))"
        case .playlist(let v): return ".playlist(\(v))"
        case .radioShow(let v): return ".radioShow(\(v))"
        case .recordLabel(let v): return ".recordLabel(\(v))"
        case .song(let v): return ".song(\(v))"
        case .station(let v): return ".station(\(v))"
        }
    }
    public var debugDescription: String { description }
}

extension MusicCatalogSearchResponse.TopResult: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
}

// MARK: - Sugestões de busca

extension MusicCatalogSearchSuggestionsResponse {
    public struct Suggestion: Codable, Equatable, Hashable, Identifiable, Sendable {
        public var id: String { searchTerm }
        public let displayTerm: String
        public let searchTerm: String

        internal init(displayTerm: String, searchTerm: String) {
            self.displayTerm = displayTerm
            self.searchTerm = searchTerm
        }

        public static func == (a: MusicCatalogSearchSuggestionsResponse.Suggestion, b: MusicCatalogSearchSuggestionsResponse.Suggestion) -> Bool {
            a.displayTerm == b.displayTerm && a.searchTerm == b.searchTerm
        }
        public typealias ID = String
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _MKChave.self)
            try c.encode("terms", forKey: _MKChave("kind"))
            try c.encode(displayTerm, forKey: _MKChave("displayTerm"))
            try c.encode(searchTerm, forKey: _MKChave("searchTerm"))
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(displayTerm); hasher.combine(searchTerm) }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _MKChave.self)
            searchTerm = try c.decode(String.self, forKey: _MKChave("searchTerm"))
            displayTerm = try c.decodeIfPresent(String.self, forKey: _MKChave("displayTerm")) ?? searchTerm
        }
    }
}

extension MusicCatalogSearchSuggestionsResponse.Suggestion: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "Suggestion(displayTerm: \"\(displayTerm)\", searchTerm: \"\(searchTerm)\")" }
    public var debugDescription: String { description }
}

public struct MusicCatalogSearchSuggestionsRequest {
    internal var _tipos: [any MusicCatalogSearchable.Type]

    public init(term: String, includingTopResultsOfTypes types: [any MusicCatalogSearchable.Type] = []) {
        self.term = term
        _tipos = types
    }
    public let term: String
    public var typesForTopResults: [any MusicCatalogSearchable.Type] { _tipos }
    public var limit: Int?

    /// GET /v1/catalog/<loja>/search/suggestions?term=&kinds=terms[,topResults]&types=
    public func response() async throws -> MusicCatalogSearchSuggestionsResponse {
        let loja = try await _MKAPI.loja()
        let tipos = Array(Set(_tipos.map { _mkTipoDe($0 as Any.Type) }.filter { !$0.isEmpty })).sorted()
        var q: [(String, String)] = [("term", term), ("kinds", tipos.isEmpty ? "terms" : "terms,topResults")]
        if !tipos.isEmpty { q.append(("types", tipos.joined(separator: ","))) }
        if let limit { q.append(("limit", String(limit))) }
        let dados = try await _MKAPI.obter("/v1/catalog/" + loja + "/search/suggestions", q)
        return try JSONDecoder().decode(MusicCatalogSearchSuggestionsResponse.self, from: dados)
    }
}

public struct MusicCatalogSearchSuggestionsResponse: Equatable, Hashable, Sendable {
    public typealias TopResult = MusicCatalogSearchResponse.TopResult
    public let suggestions: [MusicCatalogSearchSuggestionsResponse.Suggestion]
    public let topResults: MusicItemCollection<MusicCatalogSearchSuggestionsResponse.TopResult>

    public static func == (a: MusicCatalogSearchSuggestionsResponse, b: MusicCatalogSearchSuggestionsResponse) -> Bool {
        a.suggestions == b.suggestions && a.topResults == b.topResults
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(suggestions); hasher.combine(topResults) }
}

extension MusicCatalogSearchSuggestionsResponse: Codable {
    /// {"results": {"suggestions": [{"kind": "terms", ...}, {"kind": "topResults", "content": {...}}]}}
    public init(from decoder: any Decoder) throws {
        let j = try decoder.singleValueContainer().decode(_MKJSON.self)
        let lista = (j["results"] ?? j)["suggestions"]?.comoLista ?? []
        var s: [Suggestion] = []
        var top: [TopResult] = []
        for e in lista {
            if e["kind"]?.comoTexto == "topResults" {
                if let o = e["content"]?.comoObjeto, let t = TopResult(_mk: _MKRecurso(o)) { top.append(t) }
            } else if let st = e["searchTerm"]?.comoTexto {
                s.append(Suggestion(displayTerm: e["displayTerm"]?.comoTexto ?? st, searchTerm: st))
            }
        }
        suggestions = s
        topResults = MusicItemCollection(_itens: top)
    }
    public func encode(to encoder: any Encoder) throws {
        var lista: [_MKJSON] = suggestions.map { .obj(["kind": .str("terms"), "displayTerm": .str($0.displayTerm), "searchTerm": .str($0.searchTerm)]) }
        for t in topResults { lista.append(.obj(["kind": .str("topResults"), "content": .obj(t._r.obj)])) }
        var c = encoder.singleValueContainer()
        try c.encode(_MKJSON.obj(["results": .obj(["suggestions": .arr(lista)])]))
    }
}

extension MusicCatalogSearchSuggestionsResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicCatalogSearchSuggestionsResponse(suggestions: \(suggestions.count), topResults: \(topResults.count))" }
    public var debugDescription: String {
        "MusicCatalogSearchSuggestionsResponse(\n  suggestions: \(suggestions),\n  topResults: \(topResults.debugDescription)\n)"
    }
}

// MARK: - Paradas

public enum MusicCatalogChartKind: CaseIterable, Equatable, Hashable, Sendable {
    case mostPlayed
    case cityTop
    case dailyGlobalTop

    internal var _mk: String {
        switch self {
        case .mostPlayed: return "most-played"
        case .cityTop: return "city-top"
        case .dailyGlobalTop: return "daily-global-top"
        }
    }
    internal init?(_mk s: String) {
        for k in MusicCatalogChartKind.allCases where k._mk == s { self = k; return }
        return nil
    }
}

extension MusicCatalogChartKind: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let s = try c.decode(String.self)
        guard let k = MusicCatalogChartKind(_mk: s) else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "tipo de parada desconhecido: \(s)")
        }
        self = k
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_mk)
    }
}

extension MusicCatalogChartKind: CustomStringConvertible {
    public var description: String {
        switch self {
        case .mostPlayed: return "mostPlayed"
        case .cityTop: return "cityTop"
        case .dailyGlobalTop: return "dailyGlobalTop"
        }
    }
}

public struct MusicCatalogChart<MusicItemType>: Identifiable where MusicItemType: MusicCatalogChartRequestable {
    public let id: String
    public let kind: MusicCatalogChartKind
    public let title: String
    public let items: MusicItemCollection<MusicItemType>
    public typealias ID = String

    /// {"chart": "most-played", "name": ..., "orderId": ..., "data": [...], "next": ...}
    internal init(_mk j: _MKJSON) {
        let k = j["chart"]?.comoTexto ?? ""
        kind = MusicCatalogChartKind(_mk: k) ?? .mostPlayed
        id = j["orderId"]?.comoTexto ?? j["id"]?.comoTexto ?? k
        title = j["name"]?.comoTexto ?? j["title"]?.comoTexto ?? ""
        items = MusicItemCollection<MusicItemType>(_mk: j)
    }
}

extension MusicCatalogChart: Equatable where MusicItemType: Equatable {
    public static func == (a: MusicCatalogChart<MusicItemType>, b: MusicCatalogChart<MusicItemType>) -> Bool {
        a.id == b.id && a.kind == b.kind && a.title == b.title && a.items == b.items
    }
}

extension MusicCatalogChart: Hashable where MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(id); hasher.combine(kind); hasher.combine(title); hasher.combine(items) }
}

extension MusicCatalogChart: Sendable {}

extension MusicCatalogChart: Decodable where MusicItemType: Decodable {
    public init(from decoder: any Decoder) throws {
        let j = try decoder.singleValueContainer().decode(_MKJSON.self)
        let k = j["chart"]?.comoTexto ?? ""
        kind = MusicCatalogChartKind(_mk: k) ?? .mostPlayed
        id = j["orderId"]?.comoTexto ?? j["id"]?.comoTexto ?? k
        title = j["name"]?.comoTexto ?? j["title"]?.comoTexto ?? ""
        items = try _mkDecodificar(MusicItemCollection<MusicItemType>.self, de: j)
    }
}

extension MusicCatalogChart: Encodable where MusicItemType: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var o = _mkJSON(items)?.comoObjeto ?? [:]
        o["chart"] = .str(kind._mk)
        o["orderId"] = .str(id)
        o["name"] = .str(title)
        var c = encoder.singleValueContainer()
        try c.encode(_MKJSON.obj(o))
    }
}

extension MusicCatalogChart: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicCatalogChart<\(MusicItemType.self)>(id: \"\(id)\", kind: \(kind), title: \"\(title)\", items: \(items))" }
    public var debugDescription: String {
        "MusicCatalogChart<\(MusicItemType.self)>(\n  id: \"\(id)\",\n  kind: \(kind),\n  title: \"\(title)\",\n  items: \(items.debugDescription)\n)"
    }
}

public struct MusicCatalogChartsRequest: Equatable, Hashable, @unchecked Sendable {
    internal var _genero: Genre?
    internal var _tipos: [any MusicCatalogChartRequestable.Type]
    internal var _kinds: [MusicCatalogChartKind]

    public init(genre: Genre? = nil, kinds: [MusicCatalogChartKind] = [.mostPlayed], types: [any MusicCatalogChartRequestable.Type]) {
        _genero = genre
        _kinds = kinds
        _tipos = types
    }
    public var genre: Genre? { _genero }
    public var kinds: [MusicCatalogChartKind] { _kinds }
    public var types: [any MusicCatalogChartRequestable.Type] { _tipos }
    public var limit: Int?
    public var offset: Int?

    /// GET /v1/catalog/<loja>/charts?types=&chart=&genre=&limit=&offset=
    public func response() async throws -> MusicCatalogChartsResponse {
        let loja = try await _MKAPI.loja()
        let tipos = Array(Set(_tipos.map { _mkTipoDe($0 as Any.Type) }.filter { !$0.isEmpty })).sorted()
        var q: [(String, String)] = [("types", tipos.joined(separator: ","))]
        if !_kinds.isEmpty { q.append(("chart", _kinds.map { $0._mk }.joined(separator: ","))) }
        if let g = _genero { q.append(("genre", g.id.rawValue)) }
        if let limit { q.append(("limit", String(limit))) }
        if let offset { q.append(("offset", String(offset))) }
        let dados = try await _MKAPI.obter("/v1/catalog/" + loja + "/charts", q)
        return try JSONDecoder().decode(MusicCatalogChartsResponse.self, from: dados)
    }

    public static func == (a: MusicCatalogChartsRequest, b: MusicCatalogChartsRequest) -> Bool {
        a._genero == b._genero && a._kinds == b._kinds && a.limit == b.limit && a.offset == b.offset
            && _mkMesmosTipos(a._tipos.map { $0 as Any.Type }, b._tipos.map { $0 as Any.Type })
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_genero); hasher.combine(_kinds); hasher.combine(limit); hasher.combine(offset)
        for t in _tipos { hasher.combine(ObjectIdentifier(t as Any.Type)) }
    }
}

public struct MusicCatalogChartsResponse: Equatable, Hashable, Sendable {
    public let albumCharts: [MusicCatalogChart<Album>]
    public let musicVideoCharts: [MusicCatalogChart<MusicVideo>]
    public let playlistCharts: [MusicCatalogChart<Playlist>]
    public let songCharts: [MusicCatalogChart<Song>]

    public static func == (a: MusicCatalogChartsResponse, b: MusicCatalogChartsResponse) -> Bool {
        a.albumCharts == b.albumCharts && a.musicVideoCharts == b.musicVideoCharts
            && a.playlistCharts == b.playlistCharts && a.songCharts == b.songCharts
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(albumCharts); hasher.combine(musicVideoCharts); hasher.combine(playlistCharts); hasher.combine(songCharts)
    }
}

extension MusicCatalogChartsResponse: Codable {
    /// {"results": {"albums": [<parada>...], "music-videos": [...], "playlists": [...], "songs": [...]}}
    public init(from decoder: any Decoder) throws {
        let j = try decoder.singleValueContainer().decode(_MKJSON.self)
        let r = j["results"] ?? j
        func p<T: MusicCatalogChartRequestable>(_ k: String) -> [MusicCatalogChart<T>] {
            (r[k]?.comoLista ?? []).map { MusicCatalogChart<T>(_mk: $0) }
        }
        albumCharts = p("albums")
        musicVideoCharts = p("music-videos")
        playlistCharts = p("playlists")
        songCharts = p("songs")
    }
    public func encode(to encoder: any Encoder) throws {
        var r: [String: _MKJSON] = [:]
        r["albums"] = _mkJSON(albumCharts)
        r["music-videos"] = _mkJSON(musicVideoCharts)
        r["playlists"] = _mkJSON(playlistCharts)
        r["songs"] = _mkJSON(songCharts)
        var c = encoder.singleValueContainer()
        try c.encode(_MKJSON.obj(["results": .obj(r)]))
    }
}

extension MusicCatalogChartsResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        "MusicCatalogChartsResponse(albumCharts: \(albumCharts.count), musicVideoCharts: \(musicVideoCharts.count), playlistCharts: \(playlistCharts.count), songCharts: \(songCharts.count))"
    }
    public var debugDescription: String {
        "MusicCatalogChartsResponse(\n  albumCharts: \(albumCharts),\n  musicVideoCharts: \(musicVideoCharts),\n  playlistCharts: \(playlistCharts),\n  songCharts: \(songCharts)\n)"
    }
}

// MARK: - Tocados recentemente

public typealias MusicRecentlyPlayedContainerRequest = MusicRecentlyPlayedRequest<RecentlyPlayedMusicItem>
public typealias MusicRecentlyPlayedContainerResponse = MusicRecentlyPlayedResponse<RecentlyPlayedMusicItem>

public struct MusicRecentlyPlayedRequest<MusicItemType> where MusicItemType: MusicRecentlyPlayedRequestable, MusicItemType: Decodable {
    public init() {}
    public var limit: Int?
    public var offset: Int?

    /// /v1/me/recent/played (álbuns, playlists, estações), /v1/me/recent/played/tracks (músicas e videoclipes) e
    /// /v1/me/recent/radio-stations (estações).
    public func response() async throws -> MusicRecentlyPlayedResponse<MusicItemType> {
        var caminho = "/v1/me/recent/played"
        var q: [(String, String)] = []
        if MusicItemType.self == Song.self { caminho += "/tracks"; q.append(("types", "songs")) }
        else if MusicItemType.self == MusicVideo.self { caminho += "/tracks"; q.append(("types", "music-videos")) }
        else if MusicItemType.self == Track.self { caminho += "/tracks" }
        else if MusicItemType.self == Station.self { caminho = "/v1/me/recent/radio-stations" }
        if let limit { q.append(("limit", String(limit))) }
        if let offset { q.append(("offset", String(offset))) }
        let dados = try await _MKAPI.obter(caminho, q)
        return try JSONDecoder().decode(MusicRecentlyPlayedResponse<MusicItemType>.self, from: dados)
    }
}

public struct MusicRecentlyPlayedResponse<MusicItemType> where MusicItemType: MusicRecentlyPlayedRequestable {
    public let items: MusicItemCollection<MusicItemType>
}

extension MusicRecentlyPlayedResponse: Equatable where MusicItemType: Equatable {
    public static func == (a: MusicRecentlyPlayedResponse<MusicItemType>, b: MusicRecentlyPlayedResponse<MusicItemType>) -> Bool { a.items == b.items }
}

extension MusicRecentlyPlayedResponse: Hashable where MusicItemType: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(items) }
}

extension MusicRecentlyPlayedResponse: Sendable {}

extension MusicRecentlyPlayedResponse: Decodable where MusicItemType: Decodable {
    public init(from decoder: any Decoder) throws {
        items = try MusicItemCollection<MusicItemType>(from: decoder)
    }
}

extension MusicRecentlyPlayedResponse: Encodable where MusicItemType: Encodable {
    public func encode(to encoder: any Encoder) throws { try items.encode(to: encoder) }
}

extension MusicRecentlyPlayedResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicRecentlyPlayedResponse<\(MusicItemType.self)>(items: \(items))" }
    public var debugDescription: String { "MusicRecentlyPlayedResponse<\(MusicItemType.self)>(\n  items: \(items.debugDescription)\n)" }
}

public enum RecentlyPlayedMusicItem: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    case album(Album)
    case playlist(Playlist)
    case station(Station)

    internal init?(_mk r: _MKRecurso) {
        let x = _mkItemQualquer(r)
        if let v = x as? Album { self = .album(v) }
        else if let v = x as? Playlist { self = .playlist(v) }
        else if let v = x as? Station { self = .station(v) }
        else { return nil }
    }
    internal var _r: _MKRecurso {
        switch self {
        case .album(let v): return v._r
        case .playlist(let v): return v._r
        case .station(let v): return v._r
        }
    }

    public var id: MusicItemID { MusicItemID(_r.id) }
    public var artwork: Artwork? { _r.artwork }
    public var playParameters: PlayParameters? { _r.parametros }
    public var title: String { _r.nome }
    public var subtitle: String? {
        switch self {
        case .album(let v): return v.artistName
        case .playlist(let v): return v.curatorName
        case .station(let v): return v.stationProviderName
        }
    }

    public static func == (a: RecentlyPlayedMusicItem, b: RecentlyPlayedMusicItem) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension RecentlyPlayedMusicItem: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = RecentlyPlayedMusicItem(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath, debugDescription: "tipo tocado recentemente desconhecido: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension RecentlyPlayedMusicItem: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .album(let v): return ".album(\(v))"
        case .playlist(let v): return ".playlist(\(v))"
        case .station(let v): return ".station(\(v))"
        }
    }
    public var debugDescription: String { description }
}

extension RecentlyPlayedMusicItem: PlayableMusicItem {}
extension RecentlyPlayedMusicItem: MusicRecentlyPlayedRequestable {}

extension RecentlyPlayedMusicItem: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
}

// MARK: - Recomendações

public struct MusicPersonalRecommendation: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal let _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    /// attributes.title.stringForDisplay
    public var title: String? { _r.objeto("title")?["stringForDisplay"]?.comoTexto ?? _r.texto("title") }
    public var reason: String? { _r.objeto("reason")?["stringForDisplay"]?.comoTexto ?? _r.texto("reason") }
    public var nextRefreshDate: Date? { _r.data("nextUpdateDate") }
    public var types: [any MusicPersonalRecommendationItem.Type] {
        var t: [any MusicPersonalRecommendationItem.Type] = []
        for s in _r.textos("resourceTypes") ?? [] {
            switch s {
            case "albums", "library-albums": t.append(Album.self)
            case "playlists", "library-playlists": t.append(Playlist.self)
            case "stations": t.append(Station.self)
            default: break
            }
        }
        return t
    }
    public var albums: MusicItemCollection<Album> { MusicItemCollection(_itens: items.compactMap { (x: Item) -> Album? in if case .album(let v) = x { return v }; return nil }) }
    public var playlists: MusicItemCollection<Playlist> { MusicItemCollection(_itens: items.compactMap { (x: Item) -> Playlist? in if case .playlist(let v) = x { return v }; return nil }) }
    public var stations: MusicItemCollection<Station> { MusicItemCollection(_itens: items.compactMap { (x: Item) -> Station? in if case .station(let v) = x { return v }; return nil }) }
    public var items: MusicItemCollection<MusicPersonalRecommendation.Item> {
        _r.relacao("contents").map { MusicItemCollection<Item>(_mk: $0) } ?? []
    }

    public static func == (a: MusicPersonalRecommendation, b: MusicPersonalRecommendation) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension MusicPersonalRecommendation: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicPersonalRecommendation: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("MusicPersonalRecommendation", [("title", title)]) }
    public var debugDescription: String {
        _r.descricao("MusicPersonalRecommendation", [("title", title), ("reason", reason)]) + " items: \(items.debugDescription)"
    }
}

extension MusicPersonalRecommendation: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "personal-recommendation" }
}

extension MusicPersonalRecommendation {
    public enum Item: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        case album(Album)
        case playlist(Playlist)
        case station(Station)

        internal init?(_mk r: _MKRecurso) {
            let x = _mkItemQualquer(r)
            if let v = x as? Album { self = .album(v) }
            else if let v = x as? Playlist { self = .playlist(v) }
            else if let v = x as? Station { self = .station(v) }
            else { return nil }
        }
        internal var _r: _MKRecurso {
            switch self {
            case .album(let v): return v._r
            case .playlist(let v): return v._r
            case .station(let v): return v._r
            }
        }

        public var id: MusicItemID { MusicItemID(_r.id) }
        public var artwork: Artwork? { _r.artwork }
        public var title: String { _r.nome }
        public var subtitle: String? {
            switch self {
            case .album(let v): return v.artistName
            case .playlist(let v): return v.curatorName
            case .station(let v): return v.stationProviderName
            }
        }

        public static func == (a: MusicPersonalRecommendation.Item, b: MusicPersonalRecommendation.Item) -> Bool { a.id == b.id && a._r == b._r }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
}

extension MusicPersonalRecommendation.Item: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = MusicPersonalRecommendation.Item(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath, debugDescription: "tipo de recomendação desconhecido: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicPersonalRecommendation.Item: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .album(let v): return ".album(\(v))"
        case .playlist(let v): return ".playlist(\(v))"
        case .station(let v): return ".station(\(v))"
        }
    }
    public var debugDescription: String { description }
}

extension MusicPersonalRecommendation.Item: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
}

public struct MusicPersonalRecommendationsRequest: Equatable, Hashable, Sendable {
    internal var _ids: [String] = []

    public init() {}
    public init<S>(refreshing recommendations: S) where S: Sequence, S.Element == MusicPersonalRecommendation {
        _ids = recommendations.map { $0.id.rawValue }
    }
    public var limit: Int?
    public var offset: Int?

    /// GET /v1/me/recommendations[?ids=]
    public func response() async throws -> MusicPersonalRecommendationsResponse {
        var q: [(String, String)] = []
        if !_ids.isEmpty { q.append(("ids", _ids.joined(separator: ","))) }
        if let limit { q.append(("limit", String(limit))) }
        if let offset { q.append(("offset", String(offset))) }
        let dados = try await _MKAPI.obter("/v1/me/recommendations", q)
        return try JSONDecoder().decode(MusicPersonalRecommendationsResponse.self, from: dados)
    }

    public static func == (a: MusicPersonalRecommendationsRequest, b: MusicPersonalRecommendationsRequest) -> Bool {
        a._ids == b._ids && a.limit == b.limit && a.offset == b.offset
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(_ids); hasher.combine(limit); hasher.combine(offset) }
}

public struct MusicPersonalRecommendationsResponse: Equatable, Hashable, Sendable {
    public let recommendations: MusicItemCollection<MusicPersonalRecommendation>

    public static func == (a: MusicPersonalRecommendationsResponse, b: MusicPersonalRecommendationsResponse) -> Bool {
        a.recommendations == b.recommendations
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(recommendations) }
}

extension MusicPersonalRecommendationsResponse: Codable {
    public init(from decoder: any Decoder) throws {
        recommendations = try MusicItemCollection<MusicPersonalRecommendation>(from: decoder)
    }
    public func encode(to encoder: any Encoder) throws { try recommendations.encode(to: encoder) }
}

extension MusicPersonalRecommendationsResponse: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "MusicPersonalRecommendationsResponse(recommendations: \(recommendations))" }
    public var debugDescription: String { "MusicPersonalRecommendationsResponse(\n  recommendations: \(recommendations.debugDescription)\n)" }
}
