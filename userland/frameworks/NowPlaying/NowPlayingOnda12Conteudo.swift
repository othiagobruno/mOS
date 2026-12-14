// mOS — NowPlaying.framework (Swift, macOS 27): o conteúdo que uma sessão de mídia descreve (música, livro, podcast,
// rádio, filme, série, mídia da casa e genérico), a arte (estática e animada), o tipo e a duração da mídia.
// A sessão primária publica esse conteúdo no "tocando agora" do sistema (NowPlayingOnda12Sessao.swift).
// tools/build-frameworks-objc.sh

import Foundation
import CoreGraphics

// MARK: - tipo e duração

public enum MediaType {
    case audio
    case video
}

public enum MediaDuration {
    case live
    case continuous
    case finite(_: TimeInterval)
}

// MARK: - arte

public struct ArtworkRepresentation {
    public enum ArtworkRepresentationError: Error {
        case noRepresentationAvailable
    }

    enum _Conteudo {
        case dados(Data)
        case imagem(CGImage)
    }
    let _conteudo: _Conteudo

    /// os bytes de uma imagem num formato que o sistema decodifica (PNG, JPEG, GIF, TIFF, HEIF/HEIC, WebP, BMP);
    /// outra coisa não tem representação
    public init(data: Data) throws {
        guard ArtworkRepresentation._formatoConhecido(data) else {
            throw ArtworkRepresentationError.noRepresentationAvailable
        }
        _conteudo = .dados(data)
    }

    public init(cgImage: CGImage) throws {
        guard cgImage.width > 0, cgImage.height > 0 else {
            throw ArtworkRepresentationError.noRepresentationAvailable
        }
        _conteudo = .imagem(cgImage)
    }

    static func _formatoConhecido(_ d: Data) -> Bool {
        let b = [UInt8](d.prefix(12))
        guard b.count >= 4 else { return false }
        if b.starts(with: [0x89, 0x50, 0x4E, 0x47]) { return true }                 // PNG
        if b.starts(with: [0xFF, 0xD8, 0xFF]) { return true }                       // JPEG
        if b.starts(with: [0x47, 0x49, 0x46, 0x38]) { return true }                 // GIF
        if b.starts(with: [0x49, 0x49, 0x2A, 0x00]) || b.starts(with: [0x4D, 0x4D, 0x00, 0x2A]) { return true } // TIFF
        if b.starts(with: [0x42, 0x4D]) { return true }                             // BMP
        if b.count >= 12 {
            if b[4...7] == [0x66, 0x74, 0x79, 0x70] { return true }                 // ISO BMFF: HEIF/HEIC/AVIF
            if b[0...3] == [0x52, 0x49, 0x46, 0x46] && b[8...11] == [0x57, 0x45, 0x42, 0x50] { return true } // WebP
        }
        return false
    }
}

public struct Artwork: Identifiable {
    public let id: String
    let _provedor: @Sendable (CGSize) async throws -> ArtworkRepresentation

    public init(id: String, artworkProvider: @escaping @Sendable (CGSize) async throws -> ArtworkRepresentation) {
        self.id = id
        self._provedor = artworkProvider
    }
}

public struct AnimatedArtwork: Identifiable {
    public enum AspectRatio: Sendable {
        case square
        case tall
    }

    public let id: String
    /// as proporções que o sistema exibe em vídeo; no Mac nenhuma (a arte animada cai na prévia estática)
    public static let compatibleAspectRatios: [AnimatedArtwork.AspectRatio] = []
    public let supportedAspectRatios: [AnimatedArtwork.AspectRatio]
    let _previa: @Sendable (CGSize, AnimatedArtwork.AspectRatio) async throws -> ArtworkRepresentation
    let _video: @Sendable (CGSize, AnimatedArtwork.AspectRatio) async throws -> URL

    public init(id: String, supportedAspectRatios: [AnimatedArtwork.AspectRatio] = [.square],
                preview previewProvider: @escaping @Sendable (CGSize, AnimatedArtwork.AspectRatio) async throws -> ArtworkRepresentation,
                video videoProvider: @escaping @Sendable (CGSize, AnimatedArtwork.AspectRatio) async throws -> URL) {
        self.id = id
        self.supportedAspectRatios = supportedAspectRatios
        self._previa = previewProvider
        self._video = videoProvider
    }
}

// MARK: - o protocolo do conteúdo

public protocol MediaContentRepresentable: Identifiable {
    var id: String { get }
    var type: MediaType { get }
    var duration: MediaDuration? { get }
    var artwork: Artwork? { get }
    var animatedArtwork: AnimatedArtwork? { get }
    var isExplicit: Bool? { get set }
    var isExcludedFromSuggestions: Bool? { get set }
    var genre: String? { get set }
}

// MARK: - os conteúdos

public struct BookContent: MediaContentRepresentable {
    public let id: String
    public let title: String
    public let authorName: String
    public let narratorName: String?
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?
    public var chapter: (current: Int, total: Int)?

    public init(id: String, title: String, authorName: String, narratorName: String? = nil, type: MediaType = .audio,
                duration: MediaDuration?, artwork: Artwork?) {
        self.id = id; self.title = title; self.authorName = authorName; self.narratorName = narratorName
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, title: String, authorName: String, narratorName: String? = nil, type: MediaType = .audio,
                duration: MediaDuration?, artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.title = title; self.authorName = authorName; self.narratorName = narratorName
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct GenericContent: MediaContentRepresentable {
    public let id: String
    public let title: String
    public let subtitle: String?
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, title: String, subtitle: String? = nil, type: MediaType, duration: MediaDuration?,
                artwork: Artwork?) {
        self.id = id; self.title = title; self.subtitle = subtitle; self.type = type; self.duration = duration
        self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, title: String, subtitle: String? = nil, type: MediaType, duration: MediaDuration?,
                artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.title = title; self.subtitle = subtitle; self.type = type; self.duration = duration
        self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct HomeMediaContent: MediaContentRepresentable {
    public let id: String
    public let sourceName: String
    public let contentDescription: String?
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, sourceName: String, contentDescription: String?, type: MediaType, duration: MediaDuration?,
                artwork: Artwork?) {
        self.id = id; self.sourceName = sourceName; self.contentDescription = contentDescription; self.type = type
        self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, sourceName: String, contentDescription: String?, type: MediaType, duration: MediaDuration?,
                artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.sourceName = sourceName; self.contentDescription = contentDescription; self.type = type
        self.duration = duration; self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct MovieContent: MediaContentRepresentable {
    public let id: String
    public let title: String
    /// filme é sempre vídeo
    public var type: MediaType { .video }
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, title: String, duration: MediaDuration?, artwork: Artwork?) {
        self.id = id; self.title = title; self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, title: String, duration: MediaDuration?, artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.title = title; self.duration = duration; self.artwork = artwork
        self.animatedArtwork = animatedArtwork
    }
}

public struct MusicContent: MediaContentRepresentable {
    public let id: String
    public let songTitle: String
    public let artistName: String
    public let albumName: String
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?
    public var composer: String?
    public var isrc: String?

    public init(id: String, songTitle: String, artistName: String, albumName: String, type: MediaType,
                duration: MediaDuration?, artwork: Artwork?) {
        self.id = id; self.songTitle = songTitle; self.artistName = artistName; self.albumName = albumName
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, songTitle: String, artistName: String, albumName: String, type: MediaType,
                duration: MediaDuration?, artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.songTitle = songTitle; self.artistName = artistName; self.albumName = albumName
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct PodcastContent: MediaContentRepresentable {
    public let id: String
    public let episodeTitle: String
    public let showName: String
    public let releaseDate: Date?
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, episodeTitle: String, showName: String, releaseDate: Date?, type: MediaType,
                duration: MediaDuration?, artwork: Artwork?) {
        self.id = id; self.episodeTitle = episodeTitle; self.showName = showName; self.releaseDate = releaseDate
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, episodeTitle: String, showName: String, releaseDate: Date?, type: MediaType,
                duration: MediaDuration?, artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.episodeTitle = episodeTitle; self.showName = showName; self.releaseDate = releaseDate
        self.type = type; self.duration = duration; self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct RadioContent: MediaContentRepresentable {
    public let id: String
    public let stationName: String
    public let programName: String?
    public let type: MediaType
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, stationName: String, programName: String? = nil, type: MediaType = .audio,
                duration: MediaDuration? = .live, artwork: Artwork?) {
        self.id = id; self.stationName = stationName; self.programName = programName; self.type = type
        self.duration = duration; self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, stationName: String, programName: String? = nil, type: MediaType = .audio,
                duration: MediaDuration? = .live, artwork: Artwork, animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.stationName = stationName; self.programName = programName; self.type = type
        self.duration = duration; self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}

public struct TVShowContent: MediaContentRepresentable {
    public let id: String
    public let episodeTitle: String
    public let showName: String
    /// episódio de série é sempre vídeo
    public var type: MediaType { .video }
    public let duration: MediaDuration?
    public let artwork: Artwork?
    public let animatedArtwork: AnimatedArtwork?
    public var isExplicit: Bool?
    public var isExcludedFromSuggestions: Bool?
    public var genre: String?

    public init(id: String, episodeTitle: String, showName: String, duration: MediaDuration?, artwork: Artwork?) {
        self.id = id; self.episodeTitle = episodeTitle; self.showName = showName; self.duration = duration
        self.artwork = artwork; self.animatedArtwork = nil
    }

    public init(id: String, episodeTitle: String, showName: String, duration: MediaDuration?, artwork: Artwork,
                animatedArtwork: AnimatedArtwork?) {
        self.id = id; self.episodeTitle = episodeTitle; self.showName = showName; self.duration = duration
        self.artwork = artwork; self.animatedArtwork = animatedArtwork
    }
}
