// mOS — overlay Swift do MusicKit: os itens de música (Album, Artist, Curator, Genre, MusicVideo, Playlist e
// Playlist.Entry, RadioShow, RecordLabel, Song, Station, Track e Playlist.Entry.Item), as propriedades que cada um
// carrega com with(_:), os protocolos de filtro e de ordenação e o Codable. As assinaturas são as do
// MusicKit.swiftinterface do SDK; o código é do mOS.
//
// Cada item é um recurso da Apple Music API (_MKRecurso): os acessores leem os atributos e as relações com os nomes
// do serviço (artistUrl, playParams, durationInMillis, isMasteredForItunes, dateAdded, music-videos, record-labels,
// appears-on...). Um item que não veio do serviço não existe aqui: só o decodificador e as respostas os criam.
import Foundation
import CoreGraphics

// MARK: - Nomes do serviço

/// O tipo Swift de cada tipo de recurso da Apple Music API.
internal func _mkItemQualquer(_ r: _MKRecurso) -> (any MusicItem)? {
    let t = r.tipo.hasPrefix("library-") ? String(r.tipo.dropFirst(8)) : r.tipo
    switch t {
    case "albums": return Album(_mk: r)
    case "artists": return Artist(_mk: r)
    case "curators": return Curator(_mk: r)
    case "apple-curators":
        // os programas de rádio são curadores da Apple com kind "Show"
        if (r.texto("kind") ?? "").lowercased() == "show" { return RadioShow(_mk: r) }
        return Curator(_mk: r)
    case "genres": return Genre(_mk: r)
    case "music-videos": return MusicVideo(_mk: r)
    case "playlists": return Playlist(_mk: r)
    case "record-labels": return RecordLabel(_mk: r)
    case "songs": return Song(_mk: r)
    case "stations": return Station(_mk: r)
    default: return nil
    }
}

internal func _mkDecodificarRecurso(_ decoder: any Decoder) throws -> _MKRecurso {
    try _MKRecurso(from: decoder)
}

// MARK: - Album

public struct Album: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var artistName: String { _r.texto("artistName") ?? "" }
    public var artistURL: URL? { _r.url("artistUrl") }
    public var audioVariants: [AudioVariant]? { _r.variantes }
    public var contentRating: ContentRating? { _r.classificacao }
    public var copyright: String? { _r.texto("copyright") }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var genreNames: [String] { _r.textos("genreNames") ?? [] }
    public var isAppleDigitalMaster: Bool? { _r.logico("isMasteredForItunes") }
    public var isCompilation: Bool? { _r.logico("isCompilation") }
    public var isComplete: Bool? { _r.logico("isComplete") }
    public var isSingle: Bool? { _r.logico("isSingle") }
    public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var playParameters: PlayParameters? { _r.parametros }
    public var recordLabelName: String? { _r.texto("recordLabel") }
    public var releaseDate: Date? { _r.data("releaseDate") }
    public var title: String { _r.nome }
    public var trackCount: Int { _r.inteiro("trackCount") ?? 0 }
    public var upc: String? { _r.texto("upc") }
    public var url: URL? { _r.url("url") }
    public var artists: MusicItemCollection<Artist>? { _r.colecao("artists") }
    public var genres: MusicItemCollection<Genre>? { _r.colecao("genres") }
    public var tracks: MusicItemCollection<Track>? { _r.colecao("tracks") }
    public var recordLabels: MusicItemCollection<RecordLabel>? { _r.colecao("record-labels") }
    public var appearsOn: MusicItemCollection<Playlist>? { _r.colecao("appears-on") }
    public var otherVersions: MusicItemCollection<Album>? { _r.colecao("other-versions") }
    public var relatedAlbums: MusicItemCollection<Album>? { _r.colecao("related-albums") }
    public var relatedVideos: MusicItemCollection<MusicVideo>? { _r.colecao("related-videos") }

    public static func == (a: Album, b: Album) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Album: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Album, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Album, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Album, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == Album {
    @_alwaysEmitIntoClient public static var artistURL: MusicExtendedAttributeProperty<Album, URL> {
        get {
            MusicExtendedAttributeProperty("artistUrl")
        }
    }
    public static var artists: MusicRelationshipProperty<Album, Artist> { MusicRelationshipProperty("artists") }
    public static var genres: MusicRelationshipProperty<Album, Genre> { MusicRelationshipProperty("genres") }
    public static var tracks: MusicRelationshipProperty<Album, Track> { MusicRelationshipProperty("tracks") }
    public static var recordLabels: MusicRelationshipProperty<Album, RecordLabel> { MusicRelationshipProperty("record-labels") }
    public static var appearsOn: MusicRelationshipProperty<Album, Playlist> { MusicRelationshipProperty("appears-on", kind: .association) }
    public static var otherVersions: MusicRelationshipProperty<Album, Album> { MusicRelationshipProperty("other-versions", kind: .association) }
    public static var relatedAlbums: MusicRelationshipProperty<Album, Album> { MusicRelationshipProperty("related-albums", kind: .association) }
    public static var relatedVideos: MusicRelationshipProperty<Album, MusicVideo> { MusicRelationshipProperty("related-videos", kind: .association) }
}

extension PartialMusicProperty where Root == Album {
    public static var audioVariants: MusicExtendedAttributeProperty<Album, [AudioVariant]> { MusicExtendedAttributeProperty("audioVariants") }
}

extension Album: PlayableMusicItem {}
extension Album: MusicCatalogChartRequestable {}
extension Album: MusicCatalogSearchable {}

public protocol AlbumFilter {
    var id: MusicItemID { get }
    var upc: String? { get }
}

extension Album: FilterableMusicItem {
    public typealias FilterType = AlbumFilter
}

extension Album: MusicLibraryAddable {}
extension Album: MusicPlaylistAddable {}

extension Album: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryAlbumFilter
    public typealias LibrarySortProperties = LibraryAlbumSortProperties
}

public protocol LibraryAlbumFilter {
    var id: MusicItemID { get }
    var isCompilation: Bool? { get }
    var artists: MusicItemCollection<Artist>? { get }
    var genres: MusicItemCollection<Genre>? { get }
    var title: String { get }
    var artistName: String { get }
}

public protocol LibraryAlbumSortProperties {
    var artistName: String { get }
    var releaseDate: Date? { get }
    var title: String { get }
    var trackCount: Int { get }
    var lastPlayedDate: Date? { get }
    var libraryAddedDate: Date? { get }
}

extension Album: MusicLibrarySectionRequestable {}
extension Album: MusicLibrarySearchable {}
extension Album: MusicPersonalRecommendationItem {}

extension Album: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Album: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Album", [("title", title), ("artistName", artistName)]) }
    public var debugDescription: String {
        _r.descricao("Album", [("title", title), ("artistName", artistName), ("upc", upc), ("url", url?.absoluteString)])
    }
}

extension Album: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "albums" }
}

// MARK: - Artist

public struct Artist: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    @_alwaysEmitIntoClient public var artwork: Artwork? {
        get {
            return try? self[property: .artwork]
        }
    }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var genreNames: [String]? { _r.textos("genreNames") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var name: String { _r.nome }
    public var url: URL? { _r.url("url") }
    public var albums: MusicItemCollection<Album>? { _r.colecao("albums") }
    public var genres: MusicItemCollection<Genre>? { _r.colecao("genres") }
    public var musicVideos: MusicItemCollection<MusicVideo>? { _r.colecao("music-videos") }
    public var playlists: MusicItemCollection<Playlist>? { _r.colecao("playlists") }
    public var station: Station? { _r.um("station") }
    public var appearsOnAlbums: MusicItemCollection<Album>? { _r.colecao("appears-on-albums") }
    public var compilationAlbums: MusicItemCollection<Album>? { _r.colecao("compilation-albums") }
    public var featuredAlbums: MusicItemCollection<Album>? { _r.colecao("featured-albums") }
    public var featuredPlaylists: MusicItemCollection<Playlist>? { _r.colecao("featured-playlists") }
    public var fullAlbums: MusicItemCollection<Album>? { _r.colecao("full-albums") }
    public var latestRelease: Album? { _r.um("latest-release") }
    public var liveAlbums: MusicItemCollection<Album>? { _r.colecao("live-albums") }
    public var similarArtists: MusicItemCollection<Artist>? { _r.colecao("similar-artists") }
    public var singles: MusicItemCollection<Album>? { _r.colecao("singles") }
    public var topMusicVideos: MusicItemCollection<MusicVideo>? { _r.colecao("top-music-videos") }
    public var topSongs: MusicItemCollection<Song>? { _r.colecao("top-songs") }

    public static func == (a: Artist, b: Artist) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Artist: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Artist, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Artist, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Artist, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == Artist {
    @_alwaysEmitIntoClient internal static var artwork: MusicAttributeProperty<Artist, Artwork> {
        get {
            MusicAttributeProperty("artwork")
        }
    }
    public static var albums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("albums") }
    public static var genres: MusicRelationshipProperty<Artist, Genre> { MusicRelationshipProperty("genres") }
    public static var musicVideos: MusicRelationshipProperty<Artist, MusicVideo> { MusicRelationshipProperty("music-videos") }
    public static var playlists: MusicRelationshipProperty<Artist, Playlist> { MusicRelationshipProperty("playlists") }
    public static var station: MusicRelationshipProperty<Artist, Station> { MusicRelationshipProperty("station") }
    public static var appearsOnAlbums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("appears-on-albums", kind: .association) }
    public static var compilationAlbums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("compilation-albums", kind: .association) }
    public static var featuredAlbums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("featured-albums", kind: .association) }
    public static var featuredPlaylists: MusicRelationshipProperty<Artist, Playlist> { MusicRelationshipProperty("featured-playlists", kind: .association) }
    public static var fullAlbums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("full-albums", kind: .association) }
    public static var latestRelease: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("latest-release", kind: .association) }
    public static var liveAlbums: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("live-albums", kind: .association) }
    public static var similarArtists: MusicRelationshipProperty<Artist, Artist> { MusicRelationshipProperty("similar-artists", kind: .association) }
    public static var singles: MusicRelationshipProperty<Artist, Album> { MusicRelationshipProperty("singles", kind: .association) }
    public static var topMusicVideos: MusicRelationshipProperty<Artist, MusicVideo> { MusicRelationshipProperty("top-music-videos", kind: .association) }
    public static var topSongs: MusicRelationshipProperty<Artist, Song> { MusicRelationshipProperty("top-songs", kind: .association) }
}

extension Artist: MusicCatalogSearchable {}

public protocol ArtistFilter {
    var id: MusicItemID { get }
}

extension Artist: FilterableMusicItem {
    public typealias FilterType = ArtistFilter
}

extension Artist: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryArtistFilter
    public typealias LibrarySortProperties = LibraryArtistSortProperties
}

public protocol LibraryArtistFilter {
    var id: MusicItemID { get }
    var genres: MusicItemCollection<Genre>? { get }
    var playlists: MusicItemCollection<Playlist>? { get }
    var name: String { get }
}

public protocol LibraryArtistSortProperties {
    var albumCount: Int? { get }
    var libraryAddedDate: Date? { get }
    var name: String { get }
}

extension Artist: MusicLibrarySectionRequestable {}
extension Artist: MusicLibrarySearchable {}

extension Artist: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Artist: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Artist", [("name", name)]) }
    public var debugDescription: String { _r.descricao("Artist", [("name", name), ("url", url?.absoluteString)]) }
}

extension Artist: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "artists" }
}

// MARK: - Curator

public struct Curator: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var editorialNotes: EditorialNotes? { _r.notas }
    /// "curators" são curadores externos; "apple-curators" são os editoriais da Apple
    public var kind: Curator.Kind { _r.tipo == "apple-curators" || (_r.texto("kind") ?? "").lowercased() == "editorial" ? .editorial : .external }
    public var name: String { _r.nome }
    public var url: URL? { _r.url("url") }
    public var playlists: MusicItemCollection<Playlist>? { _r.colecao("playlists") }

    public static func == (a: Curator, b: Curator) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Curator: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Curator, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Curator, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Curator, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == Curator {
    public static var playlists: MusicRelationshipProperty<Curator, Playlist> { MusicRelationshipProperty("playlists") }
}

extension Curator: MusicCatalogSearchable {}

public protocol CuratorFilter {
    var id: MusicItemID { get }
}

extension Curator: FilterableMusicItem {
    public typealias FilterType = CuratorFilter
}

extension Curator {
    public enum Kind: Codable, Equatable, Hashable, Sendable {
        case editorial
        case external

        public init(from decoder: any Decoder) throws {
            let c = try decoder.singleValueContainer()
            let s = try c.decode(String.self)
            switch s.lowercased() {
            case "editorial": self = .editorial
            case "external": self = .external
            default: throw DecodingError.dataCorruptedError(in: c, debugDescription: "tipo de curador desconhecido: \(s)")
            }
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(self == .editorial ? "editorial" : "external")
        }
    }
}

extension Curator: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Curator: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Curator", [("name", name)]) }
    public var debugDescription: String { _r.descricao("Curator", [("name", name), ("url", url?.absoluteString)]) }
}

extension Curator: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "curators" }
}

// MARK: - Genre

public struct Genre: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var name: String { _r.nome }
    /// o gênero pai: parentId e parentName dos atributos
    public var parent: Genre? {
        guard let pid = _r.texto("parentId") else { return nil }
        var o: [String: _MKJSON] = ["id": .str(pid), "type": .str("genres")]
        if let n = _r.texto("parentName") { o["attributes"] = .obj(["name": .str(n)]) }
        return Genre(_mk: _MKRecurso(o))
    }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }

    public static func == (a: Genre, b: Genre) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Genre: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Genre, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Genre, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Genre, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

public protocol GenreFilter {
    var id: MusicItemID { get }
}

extension Genre: FilterableMusicItem {
    public typealias FilterType = GenreFilter
}

extension Genre: MusicCatalogTopLevelResourceRequesting {}

extension Genre: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryGenreFilter
    public typealias LibrarySortProperties = LibraryGenreSortProperties
}

public protocol LibraryGenreFilter {
    var id: MusicItemID { get }
    var name: String { get }
}

public protocol LibraryGenreSortProperties {
    var libraryAddedDate: Date? { get }
    var name: String { get }
}

extension Genre: MusicLibrarySectionRequestable {}

extension Genre: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Genre: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Genre", [("name", name)]) }
    public var debugDescription: String { _r.descricao("Genre", [("name", name), ("parentId", _r.texto("parentId"))]) }
}

extension Genre: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "genres" }
}

// MARK: - MusicVideo

public struct MusicVideo: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var albumTitle: String? { _r.texto("albumName") }
    public var artistName: String { _r.texto("artistName") ?? "" }
    public var artistURL: URL? { _r.url("artistUrl") }
    public var contentRating: ContentRating? { _r.classificacao }
    public var duration: TimeInterval? { _r.duracao }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var endTime: TimeInterval? { _r.real("endTime") }
    public var genreNames: [String] { _r.textos("genreNames") ?? [] }
    public var has4K: Bool? { _r.logico("has4K") }
    public var hasHDR: Bool? { _r.logico("hasHDR") }
    public var isPreview: Bool { _r.logico("isPreview") ?? false }
    public var isrc: String? { _r.texto("isrc") }
    public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var playCount: Int? { _r.inteiro("playCount") }
    public var playParameters: PlayParameters? { _r.parametros }
    public var previewAssets: [PreviewAsset]? { _r.previews }
    public var releaseDate: Date? { _r.data("releaseDate") }
    public var startTime: TimeInterval? { _r.real("startTime") }
    public var title: String { _r.nome }
    public var trackNumber: Int? { _r.inteiro("trackNumber") }
    public var url: URL? { _r.url("url") }
    public var workName: String? { _r.texto("workName") }
    public var albums: MusicItemCollection<Album>? { _r.colecao("albums") }
    public var artists: MusicItemCollection<Artist>? { _r.colecao("artists") }
    public var genres: MusicItemCollection<Genre>? { _r.colecao("genres") }
    public var songs: MusicItemCollection<Song>? { _r.colecao("songs") }
    public var moreByArtist: MusicItemCollection<MusicVideo>? { _r.colecao("more-by-artist") }
    public var moreInGenre: MusicItemCollection<MusicVideo>? { _r.colecao("more-in-genre") }

    public static func == (a: MusicVideo, b: MusicVideo) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension MusicVideo: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<MusicVideo, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<MusicVideo, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<MusicVideo, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == MusicVideo {
    @_alwaysEmitIntoClient public static var artistURL: MusicExtendedAttributeProperty<MusicVideo, URL> {
        get {
            MusicExtendedAttributeProperty("artistUrl")
        }
    }
    public static var albums: MusicRelationshipProperty<MusicVideo, Album> { MusicRelationshipProperty("albums") }
    public static var artists: MusicRelationshipProperty<MusicVideo, Artist> { MusicRelationshipProperty("artists") }
    public static var genres: MusicRelationshipProperty<MusicVideo, Genre> { MusicRelationshipProperty("genres") }
    public static var songs: MusicRelationshipProperty<MusicVideo, Song> { MusicRelationshipProperty("songs") }
    public static var moreByArtist: MusicRelationshipProperty<MusicVideo, MusicVideo> { MusicRelationshipProperty("more-by-artist", kind: .association) }
    public static var moreInGenre: MusicRelationshipProperty<MusicVideo, MusicVideo> { MusicRelationshipProperty("more-in-genre", kind: .association) }
}

extension MusicVideo: MusicCatalogChartRequestable {}
extension MusicVideo: MusicCatalogSearchable {}

public protocol MusicVideoFilter {
    var id: MusicItemID { get }
    var isrc: String? { get }
}

extension MusicVideo: FilterableMusicItem {
    public typealias FilterType = MusicVideoFilter
}

extension MusicVideo: MusicLibraryAddable {}
extension MusicVideo: MusicPlaylistAddable {}

extension MusicVideo: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryMusicVideoFilter
    public typealias LibrarySortProperties = LibraryMusicVideoSortProperties
}

public protocol LibraryMusicVideoFilter {
    var id: MusicItemID { get }
    var albums: MusicItemCollection<Album>? { get }
    var artists: MusicItemCollection<Artist>? { get }
    var genres: MusicItemCollection<Genre>? { get }
    var albumTitle: String? { get }
    var artistName: String? { get }
    var title: String { get }
}

public protocol LibraryMusicVideoSortProperties {
    var albumTitle: String? { get }
    var artistName: String? { get }
    var duration: TimeInterval? { get }
    var lastPlayedDate: Date? { get }
    var libraryAddedDate: Date? { get }
    var playCount: Int? { get }
    var title: String { get }
    var trackNumber: Int? { get }
}

extension MusicVideo: MusicLibrarySearchable {}
extension MusicVideo: MusicRecentlyPlayedRequestable {}

extension MusicVideo: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicVideo: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("MusicVideo", [("title", title), ("artistName", artistName)]) }
    public var debugDescription: String {
        _r.descricao("MusicVideo", [("title", title), ("artistName", artistName), ("isrc", isrc), ("url", url?.absoluteString)])
    }
}

extension MusicVideo: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "music-videos" }
}

// MARK: - Playlist

public struct Playlist: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var curatorName: String? { _r.texto("curatorName") }
    public var isChart: Bool? { _r.logico("isChart") }
    public var kind: Playlist.Kind? { _r.texto("playlistType").flatMap { Playlist.Kind(_mk: $0) } }
    public var lastModifiedDate: Date? { _r.data("lastModifiedDate") }
    public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var name: String { _r.nome }
    public var playParameters: PlayParameters? { _r.parametros }
    public var shortDescription: String? { _r.descricaoCurta }
    public var standardDescription: String? { _r.descricaoPadrao }
    public var url: URL? { _r.url("url") }
    public var curator: Curator? { _r.um("curator") }
    public var entries: MusicItemCollection<Playlist.Entry>? {
        guard let j = _r.relacao("tracks") ?? _r.relacao("entries") else { return nil }
        let lista = j.comoLista ?? j["data"]?.comoLista ?? []
        var itens: [Playlist.Entry] = []
        for (i, e) in lista.enumerated() {
            if let o = e.comoObjeto, let x = Playlist.Entry(_mk: _MKRecurso(o), posicao: i) { itens.append(x) }
        }
        return MusicItemCollection(_itens: itens, proximo: j["next"]?.comoTexto)
    }
    public var radioShow: RadioShow? { _r.um("radio-show") }
    public var tracks: MusicItemCollection<Track>? { _r.colecao("tracks") }
    public var featuredArtists: MusicItemCollection<Artist>? { _r.colecao("featured-artists") }
    public var moreByCurator: MusicItemCollection<Playlist>? { _r.colecao("more-by-curator") }

    public static func == (a: Playlist, b: Playlist) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Playlist: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Playlist, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Playlist, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Playlist, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws {
            if property._nome == "entries", let e = entries { return e as? MusicItemCollection<RelatedMusicItemType> }
            return try _r.relacionados(RelatedMusicItemType.self, property._nome)
        }
    }
}

extension PartialMusicProperty where Root == Playlist {
    public static var tracks: MusicRelationshipProperty<Playlist, Track> { MusicRelationshipProperty("tracks") }
    public static var featuredArtists: MusicRelationshipProperty<Playlist, Artist> { MusicRelationshipProperty("featured-artists", kind: .association) }
    public static var moreByCurator: MusicRelationshipProperty<Playlist, Playlist> { MusicRelationshipProperty("more-by-curator", kind: .association) }
}

extension PartialMusicProperty where Root == Playlist {
    public static var curator: MusicRelationshipProperty<Playlist, Curator> { MusicRelationshipProperty("curator") }
    /// as entradas vêm da relação tracks do serviço
    public static var entries: MusicRelationshipProperty<Playlist, Playlist.Entry> { MusicRelationshipProperty("entries") }
    public static var radioShow: MusicRelationshipProperty<Playlist, RadioShow> { MusicRelationshipProperty("radio-show") }
}

extension Playlist: PlayableMusicItem {}
extension Playlist: MusicCatalogChartRequestable {}
extension Playlist: MusicCatalogSearchable {}

public protocol PlaylistFilter {
    var id: MusicItemID { get }
}

extension Playlist: FilterableMusicItem {
    public typealias FilterType = PlaylistFilter
}

extension Playlist: MusicLibraryAddable {}
extension Playlist: MusicPlaylistAddable {}

extension Playlist: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryPlaylistFilter
    public typealias LibrarySortProperties = LibraryPlaylistSortProperties
}

public protocol LibraryPlaylistFilter {
    var id: MusicItemID { get }
    var name: String { get }
}

public protocol LibraryPlaylistSortProperties {
    var lastPlayedDate: Date? { get }
    var libraryAddedDate: Date? { get }
    var name: String { get }
}

extension Playlist: MusicLibrarySectionRequestable {}
extension Playlist: MusicLibrarySearchable {}
extension Playlist: MusicPersonalRecommendationItem {}

extension Playlist {
    public enum Kind: Codable, Equatable, Hashable, Sendable {
        case editorial
        case external
        case personalMix
        case replay
        case userShared

        /// playlistType do serviço
        internal init?(_mk s: String) {
            switch s {
            case "editorial": self = .editorial
            case "external": self = .external
            case "personal-mix", "personalMix": self = .personalMix
            case "replay": self = .replay
            case "user-shared", "userShared": self = .userShared
            default: return nil
            }
        }
        internal var _mk: String {
            switch self {
            case .editorial: return "editorial"
            case .external: return "external"
            case .personalMix: return "personal-mix"
            case .replay: return "replay"
            case .userShared: return "user-shared"
            }
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.singleValueContainer()
            let s = try c.decode(String.self)
            guard let k = Playlist.Kind(_mk: s) else {
                throw DecodingError.dataCorruptedError(in: c, debugDescription: "tipo de playlist desconhecido: \(s)")
            }
            self = k
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(_mk)
        }
    }
}

extension Playlist: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Playlist: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Playlist", [("name", name), ("curatorName", curatorName)]) }
    public var debugDescription: String {
        _r.descricao("Playlist", [("name", name), ("curatorName", curatorName), ("kind", kind.map { "\($0)" }), ("url", url?.absoluteString)])
    }
}

extension Playlist: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "playlists" }
}

// MARK: - Playlist.Entry

extension Playlist {
    public struct Entry: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        public let id: MusicItemID
        internal var _r: _MKRecurso
        internal var _posicao: Int

        internal init?(_mk r: _MKRecurso, posicao: Int) {
            guard !r.id.isEmpty else { return nil }
            id = MusicItemID(r.id)
            _r = r
            _posicao = r.inteiro("position") ?? posicao
        }

        public var artwork: Artwork? { _r.artwork }
        public var albumTitle: String? { _r.texto("albumName") }
        public var artistName: String { _r.texto("artistName") ?? "" }
        public var artistURL: URL? { _r.url("artistUrl") }
        public var contentRating: ContentRating? { _r.classificacao }
        public var duration: TimeInterval? { _r.duracao }
        public var editorialNotes: EditorialNotes? { _r.notas }
        public var genreNames: [String] { _r.textos("genreNames") ?? [] }
        public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
        public var libraryAddedDate: Date? { _r.data("dateAdded") }
        public var playCount: Int? { _r.inteiro("playCount") }
        public var isrc: String? { _r.texto("isrc") }
        public var item: Playlist.Entry.Item? { Playlist.Entry.Item(_mk: _r) }
        public var playParameters: PlayParameters? { _r.parametros }
        public var position: Int { _posicao }
        public var previewAssets: [PreviewAsset]? { _r.previews }
        public var releaseDate: Date? { _r.data("releaseDate") }
        public var title: String { _r.nome }
        public var url: URL? { _r.url("url") }

        public static func == (a: Playlist.Entry, b: Playlist.Entry) -> Bool {
            a.id == b.id && a._posicao == b._posicao && a._r == b._r
        }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id); hasher.combine(_posicao) }
    }
}

extension Playlist.Entry: MusicPropertyContainer {}
extension Playlist.Entry: PlayableMusicItem {}
extension Playlist.Entry: MusicLibraryAddable, MusicPlaylistAddable {}

extension Playlist.Entry: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryPlaylistEntryFilter
    public typealias LibrarySortProperties = LibraryPlaylistEntrySortProperties
}

public protocol LibraryPlaylistEntryFilter {
    var id: MusicItemID { get }
}

public protocol LibraryPlaylistEntrySortProperties {}

extension Playlist.Entry: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
        _posicao = r.inteiro("position") ?? 0
    }
    public func encode(to encoder: any Encoder) throws {
        var r = _r
        if case .obj(var a)? = r.obj["attributes"] {
            a["position"] = .int(_posicao)
            r.obj["attributes"] = .obj(a)
        } else {
            r.obj["attributes"] = .obj(["position": .int(_posicao)])
        }
        try r.encode(to: encoder)
    }
}

extension Playlist.Entry: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Playlist.Entry", [("title", title), ("artistName", artistName)]) }
    public var debugDescription: String {
        _r.descricao("Playlist.Entry", [("title", title), ("artistName", artistName), ("position", String(_posicao))])
    }
}

extension Playlist.Entry: _MKItem {
    init?(_mk r: _MKRecurso) { self.init(_mk: r, posicao: 0) }
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "songs" }
    static var _mkTipoBiblioteca: String { "library-songs" }
}

// MARK: - RadioShow

public struct RadioShow: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var hostName: String? { _r.texto("hostName") }
    public var name: String { _r.nome }
    public var url: URL? { _r.url("url") }
    public var playlists: MusicItemCollection<Playlist>? { _r.colecao("playlists") }

    public static func == (a: RadioShow, b: RadioShow) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension RadioShow: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<RadioShow, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<RadioShow, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<RadioShow, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == RadioShow {
    public static var playlists: MusicRelationshipProperty<RadioShow, Playlist> { MusicRelationshipProperty("playlists") }
}

extension RadioShow: MusicCatalogSearchable {}

public protocol RadioShowFilter {
    var id: MusicItemID { get }
}

extension RadioShow: FilterableMusicItem {
    public typealias FilterType = RadioShowFilter
}

extension RadioShow: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension RadioShow: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("RadioShow", [("name", name), ("hostName", hostName)]) }
    public var debugDescription: String { _r.descricao("RadioShow", [("name", name), ("hostName", hostName), ("url", url?.absoluteString)]) }
}

extension RadioShow: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "apple-curators" }
}

// MARK: - RecordLabel

public struct RecordLabel: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var shortDescription: String? { _r.descricaoCurta }
    public var standardDescription: String? { _r.descricaoPadrao }
    public var name: String { _r.nome }
    public var url: URL? { _r.url("url") }
    public var latestReleases: MusicItemCollection<Album>? { _r.colecao("latest-releases") }
    public var topReleases: MusicItemCollection<Album>? { _r.colecao("top-releases") }

    public static func == (a: RecordLabel, b: RecordLabel) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension RecordLabel: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<RecordLabel, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<RecordLabel, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<RecordLabel, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == RecordLabel {
    @_alwaysEmitIntoClient public static var latestReleases: MusicRelationshipProperty<RecordLabel, Album> {
        get {
            MusicRelationshipProperty("latest-releases", kind: .association)
        }
    }
    @_alwaysEmitIntoClient public static var topReleases: MusicRelationshipProperty<RecordLabel, Album> {
        get {
            MusicRelationshipProperty("top-releases", kind: .association)
        }
    }
}

extension RecordLabel: MusicCatalogSearchable {}

public protocol RecordLabelFilter {
    var id: MusicItemID { get }
}

extension RecordLabel: FilterableMusicItem {
    public typealias FilterType = RecordLabelFilter
}

extension RecordLabel: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension RecordLabel: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("RecordLabel", [("name", name)]) }
    public var debugDescription: String { _r.descricao("RecordLabel", [("name", name), ("url", url?.absoluteString)]) }
}

extension RecordLabel: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "record-labels" }
}

// MARK: - Song

public struct Song: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var albumTitle: String? { _r.texto("albumName") }
    public var artistName: String { _r.texto("artistName") ?? "" }
    public var artistURL: URL? { _r.url("artistUrl") }
    public var attribution: String? { _r.texto("attribution") }
    public var audioVariants: [AudioVariant]? { _r.variantes }
    public var composerName: String? { _r.texto("composerName") }
    public var contentRating: ContentRating? { _r.classificacao }
    public var discNumber: Int? { _r.inteiro("discNumber") }
    public var duration: TimeInterval? { _r.duracao }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var endTime: TimeInterval? { _r.real("endTime") }
    public var genreNames: [String] { _r.textos("genreNames") ?? [] }
    public var hasLyrics: Bool { _r.logico("hasLyrics") ?? false }
    public var isAppleDigitalMaster: Bool? { _r.logico("isAppleDigitalMaster") ?? _r.logico("isMasteredForItunes") }
    public var isrc: String? { _r.texto("isrc") }
    public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var movementCount: Int? { _r.inteiro("movementCount") }
    public var movementName: String? { _r.texto("movementName") }
    public var movementNumber: Int? { _r.inteiro("movementNumber") }
    public var playCount: Int? { _r.inteiro("playCount") }
    public var playParameters: PlayParameters? { _r.parametros }
    public var previewAssets: [PreviewAsset]? { _r.previews }
    public var releaseDate: Date? { _r.data("releaseDate") }
    public var startTime: TimeInterval? { _r.real("startTime") }
    public var title: String { _r.nome }
    public var trackNumber: Int? { _r.inteiro("trackNumber") }
    public var url: URL? { _r.url("url") }
    public var workName: String? { _r.texto("workName") }
    public var albums: MusicItemCollection<Album>? { _r.colecao("albums") }
    public var artists: MusicItemCollection<Artist>? { _r.colecao("artists") }
    public var genres: MusicItemCollection<Genre>? { _r.colecao("genres") }
    public var station: Station? { _r.um("station") }
    public var composers: MusicItemCollection<Artist>? { _r.colecao("composers") }
    public var musicVideos: MusicItemCollection<MusicVideo>? { _r.colecao("music-videos") }

    public static func == (a: Song, b: Song) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Song: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Song, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Song, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Song, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension PartialMusicProperty where Root == Song {
    @_alwaysEmitIntoClient public static var artistURL: MusicExtendedAttributeProperty<Song, URL> {
        get {
            MusicExtendedAttributeProperty("artistUrl")
        }
    }
    public static var albums: MusicRelationshipProperty<Song, Album> { MusicRelationshipProperty("albums") }
    public static var artists: MusicRelationshipProperty<Song, Artist> { MusicRelationshipProperty("artists") }
    public static var genres: MusicRelationshipProperty<Song, Genre> { MusicRelationshipProperty("genres") }
    public static var station: MusicRelationshipProperty<Song, Station> { MusicRelationshipProperty("station") }
    public static var composers: MusicRelationshipProperty<Song, Artist> { MusicRelationshipProperty("composers") }
    public static var musicVideos: MusicRelationshipProperty<Song, MusicVideo> { MusicRelationshipProperty("music-videos") }
}

extension PartialMusicProperty where Root == Song {
    public static var audioVariants: MusicExtendedAttributeProperty<Song, [AudioVariant]> { MusicExtendedAttributeProperty("audioVariants") }
}

extension Song: PlayableMusicItem {}
extension Song: MusicCatalogChartRequestable {}
extension Song: MusicCatalogSearchable {}

public protocol SongFilter {
    var id: MusicItemID { get }
    var isrc: String? { get }
}

extension Song: FilterableMusicItem {
    public typealias FilterType = SongFilter
}

extension Song: MusicLibraryAddable {}
extension Song: MusicPlaylistAddable {}

extension Song: MusicLibraryRequestable {
    public typealias LibraryFilter = LibrarySongFilter
    public typealias LibrarySortProperties = LibrarySongSortProperties
}

public protocol LibrarySongFilter {
    var id: MusicItemID { get }
    var albums: MusicItemCollection<Album>? { get }
    var artists: MusicItemCollection<Artist>? { get }
    var genres: MusicItemCollection<Genre>? { get }
    var albumTitle: String? { get }
    var artistName: String? { get }
    var composerName: String? { get }
    var title: String { get }
}

public protocol LibrarySongSortProperties {
    var albumTitle: String? { get }
    var artistName: String? { get }
    var composerName: String? { get }
    var discNumber: Int? { get }
    var duration: TimeInterval? { get }
    var lastPlayedDate: Date? { get }
    var libraryAddedDate: Date? { get }
    var playCount: Int? { get }
    var title: String { get }
    var trackNumber: Int? { get }
}

extension Song: MusicLibrarySearchable {}
extension Song: MusicRecentlyPlayedRequestable {}

extension Song: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Song: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Song", [("title", title), ("artistName", artistName)]) }
    public var debugDescription: String {
        _r.descricao("Song", [("title", title), ("artistName", artistName), ("albumTitle", albumTitle), ("isrc", isrc), ("url", url?.absoluteString)])
    }
}

extension Song: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "songs" }
}

// MARK: - Station

public struct Station: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    public let id: MusicItemID
    internal var _r: _MKRecurso

    internal init?(_mk r: _MKRecurso) {
        guard !r.id.isEmpty else { return nil }
        id = MusicItemID(r.id)
        _r = r
    }

    public var artwork: Artwork? { _r.artwork }
    public var contentRating: ContentRating? { _r.classificacao }
    public var duration: TimeInterval? { _r.duracao }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var episodeNumber: Int? { _r.inteiro("episodeNumber") }
    public var isLive: Bool { _r.logico("isLive") ?? false }
    public var name: String { _r.nome }
    public var playParameters: PlayParameters? { _r.parametros }
    public var stationProviderName: String? { _r.texto("stationProviderName") }
    public var url: URL? { _r.url("url") }

    public static func == (a: Station, b: Station) -> Bool { a.id == b.id && a._r == b._r }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Station: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Station, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Station, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Station, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension Station: PlayableMusicItem {}
extension Station: MusicCatalogSearchable {}

public protocol StationFilter {
    var id: MusicItemID { get }
}

extension Station: FilterableMusicItem {
    public typealias FilterType = StationFilter
}

extension Station: MusicPersonalRecommendationItem {}
extension Station: MusicRecentlyPlayedRequestable {}

extension Station: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        id = MusicItemID(r.id)
        _r = r
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Station: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _r.descricao("Station", [("name", name)]) }
    public var debugDescription: String { _r.descricao("Station", [("name", name), ("url", url?.absoluteString)]) }
}

extension Station: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "stations" }
}

// MARK: - Playlist.Entry.Item

extension Playlist.Entry {
    public enum Item: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        case musicVideo(MusicVideo)
        case song(Song)

        internal init?(_mk r: _MKRecurso) {
            let x = _mkItemQualquer(r)
            if let v = x as? MusicVideo { self = .musicVideo(v) }
            else if let s = x as? Song { self = .song(s) }
            else { return nil }
        }
        internal var _r: _MKRecurso {
            switch self {
            case .musicVideo(let v): return v._r
            case .song(let s): return s._r
            }
        }

        public var id: MusicItemID { MusicItemID(_r.id) }
        public var artwork: Artwork? { _r.artwork }
        public var albumTitle: String? { _r.texto("albumName") }
        public var artistName: String { _r.texto("artistName") ?? "" }
        public var artistURL: URL? { _r.url("artistUrl") }
        public var contentRating: ContentRating? { _r.classificacao }
        public var duration: TimeInterval? { _r.duracao }
        public var editorialNotes: EditorialNotes? { _r.notas }
        public var genreNames: [String] { _r.textos("genreNames") ?? [] }
        public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
        public var libraryAddedDate: Date? { _r.data("dateAdded") }
        public var isrc: String? { _r.texto("isrc") }
        public var playCount: Int? { _r.inteiro("playCount") }
        public var playParameters: PlayParameters? { _r.parametros }
        public var previewAssets: [PreviewAsset]? { _r.previews }
        public var releaseDate: Date? { _r.data("releaseDate") }
        public var title: String { _r.nome }
        public var url: URL? { _r.url("url") }

        public static func == (a: Playlist.Entry.Item, b: Playlist.Entry.Item) -> Bool {
            switch (a, b) {
            case (.musicVideo(let x), .musicVideo(let y)): return x == y
            case (.song(let x), .song(let y)): return x == y
            default: return false
            }
        }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
}

extension Playlist.Entry.Item: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Playlist.Entry.Item, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Playlist.Entry.Item, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Playlist.Entry.Item, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension Playlist.Entry.Item: PlayableMusicItem {}

extension Playlist.Entry.Item: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = Playlist.Entry.Item(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                                              debugDescription: "recurso não é música nem videoclipe: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Playlist.Entry.Item: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .musicVideo(let v): return ".musicVideo(\(v))"
        case .song(let s): return ".song(\(s))"
        }
    }
    public var debugDescription: String {
        switch self {
        case .musicVideo(let v): return ".musicVideo(\(v.debugDescription))"
        case .song(let s): return ".song(\(s.debugDescription))"
        }
    }
}

extension Playlist.Entry.Item: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "songs" }
}

// MARK: - Track

public enum Track: MusicItem, Equatable, Hashable, Identifiable, Sendable {
    case song(Song)
    case musicVideo(MusicVideo)

    internal init?(_mk r: _MKRecurso) {
        let x = _mkItemQualquer(r)
        if let s = x as? Song { self = .song(s) }
        else if let v = x as? MusicVideo { self = .musicVideo(v) }
        else { return nil }
    }
    internal var _r: _MKRecurso {
        switch self {
        case .song(let s): return s._r
        case .musicVideo(let v): return v._r
        }
    }

    public var id: MusicItemID { MusicItemID(_r.id) }
    public var artwork: Artwork? { _r.artwork }
    public var albumTitle: String? { _r.texto("albumName") }
    public var artistName: String { _r.texto("artistName") ?? "" }
    public var artistURL: URL? { _r.url("artistUrl") }
    public var contentRating: ContentRating? { _r.classificacao }
    @_alwaysEmitIntoClient public var discNumber: Int? {
        get {
            let discNumber: Int?
            switch self {
                case .song(let song):
                    discNumber = song.discNumber
                case .musicVideo:
                    discNumber = nil
                default:
                    return nil
            }
            return discNumber
        }
    }
    public var duration: TimeInterval? { _r.duracao }
    public var editorialNotes: EditorialNotes? { _r.notas }
    public var endTime: TimeInterval? { _r.real("endTime") }
    public var genreNames: [String] { _r.textos("genreNames") ?? [] }
    public var lastPlayedDate: Date? { _r.data("lastPlayedDate") }
    public var libraryAddedDate: Date? { _r.data("dateAdded") }
    public var isrc: String? { _r.texto("isrc") }
    public var playCount: Int? { _r.inteiro("playCount") }
    public var playParameters: PlayParameters? { _r.parametros }
    public var previewAssets: [PreviewAsset]? { _r.previews }
    public var releaseDate: Date? { _r.data("releaseDate") }
    public var startTime: TimeInterval? { _r.real("startTime") }
    public var title: String { _r.nome }
    public var trackNumber: Int? { _r.inteiro("trackNumber") }
    public var url: URL? { _r.url("url") }
    public var workName: String? { _r.texto("workName") }
    public var albums: MusicItemCollection<Album>? { _r.colecao("albums") }
    public var artists: MusicItemCollection<Artist>? { _r.colecao("artists") }
    public var genres: MusicItemCollection<Genre>? { _r.colecao("genres") }

    public static func == (a: Track, b: Track) -> Bool {
        switch (a, b) {
        case (.song(let x), .song(let y)): return x == y
        case (.musicVideo(let x), .musicVideo(let y)): return x == y
        default: return false
        }
    }
    public typealias ID = MusicItemID
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

extension Track: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<Track, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<Track, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<Track, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension Track: PlayableMusicItem {}
extension Track: MusicLibraryAddable, MusicPlaylistAddable {}

extension Track: MusicLibraryRequestable {
    public typealias LibraryFilter = LibraryTrackFilter
    public typealias LibrarySortProperties = LibraryTrackSortProperties
}

public protocol LibraryTrackFilter {
    var id: MusicItemID { get }
    var albums: MusicItemCollection<Album>? { get }
    var artists: MusicItemCollection<Artist>? { get }
    var genres: MusicItemCollection<Genre>? { get }
    var albumTitle: String? { get }
    var artistName: String? { get }
    var title: String { get }
}

public protocol LibraryTrackSortProperties {
    var albumTitle: String? { get }
    var artistName: String? { get }
    var discNumber: Int? { get }
    var duration: TimeInterval? { get }
    var lastPlayedDate: Date? { get }
    var libraryAddedDate: Date? { get }
    var playCount: Int? { get }
    var title: String { get }
    var trackNumber: Int? { get }
}

extension Track: MusicRecentlyPlayedRequestable {}

extension Track: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = Track(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                                              debugDescription: "recurso não é música nem videoclipe: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension Track: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .song(let s): return ".song(\(s))"
        case .musicVideo(let v): return ".musicVideo(\(v))"
        }
    }
    public var debugDescription: String {
        switch self {
        case .song(let s): return ".song(\(s.debugDescription))"
        case .musicVideo(let v): return ".musicVideo(\(v.debugDescription))"
        }
    }
}

extension Track: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "songs" }
}
