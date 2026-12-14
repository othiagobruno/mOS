// mOS — PaperKit (onda 8): MarkupAdornment, os marcadores que o app põe por cima da anotação (um alfinete num ponto
// da tela, por exemplo), com a âncora, a imagem e a região onde podem ser arrastados. O Codable grava as mesmas chaves
// do macOS: {"id", "anchor": {"location": [x, y]}, "imageConfiguration": {"type": "systemImage" | "image", ...},
// "dragRegion": {"mode": {"canvas": {}} | {"fixed": {}}}, "scalesWithZoom"}.

import Foundation
import CoreGraphics
import AppKit

public struct MarkupAdornment: Equatable, Hashable, Identifiable, Sendable {
    public var id: UUID
    public var anchor: MarkupAdornment.Anchor
    public var imageConfiguration: MarkupAdornment.ImageConfiguration
    public var dragRegion: MarkupAdornment.DragRegion
    public var scalesWithZoom: Bool

    public init(id: UUID = UUID(), anchor: MarkupAdornment.Anchor, imageConfiguration: MarkupAdornment.ImageConfiguration = .default,
                dragRegion: MarkupAdornment.DragRegion = .canvas, scalesWithZoom: Bool = false) {
        self.id = id
        self.anchor = anchor
        self.imageConfiguration = imageConfiguration
        self.dragRegion = dragRegion
        self.scalesWithZoom = scalesWithZoom
    }

    public typealias ID = UUID
}

extension MarkupAdornment {
    /// Onde o adorno fica: um ponto fixo da área da anotação.
    public struct Anchor: Equatable, Hashable, Sendable, CustomStringConvertible {
        internal var local: CGPoint

        public static func canvas(location: CGPoint) -> MarkupAdornment.Anchor { Anchor(local: location) }

        /// O ponto da âncora na anotação (nil quando a âncora não cabe nela).
        public func location(in markup: PaperMarkup) -> CGPoint? {
            local.x.isFinite && local.y.isFinite ? local : nil
        }

        public var description: String { "Canvas Anchor at (\(local.x), \(local.y))" }
    }
}

extension MarkupAdornment {
    /// A imagem do adorno: um símbolo do sistema com cor e tamanho, ou uma imagem do app.
    public struct ImageConfiguration: Equatable, Hashable, Sendable {
        internal enum Conteudo: Equatable, Hashable, Sendable {
            case simbolo(nome: String, cor: [CGFloat], tamanho: CGSize?)
            case imagem(png: Data, escala: CGFloat)
        }

        internal var conteudo: Conteudo
        internal var ancoraDeAlinhamento: CGPoint

        /// O alfinete azul (pin.point.of.interest.fill, 48 × 48, com o alinhamento na ponta), como no macOS.
        public static let `default` = ImageConfiguration(
            conteudo: .simbolo(nome: "pin.point.of.interest.fill", cor: pkComponentesSRGB(NSColor.controlAccent),
                               tamanho: CGSize(width: 48, height: 48)),
            ancoraDeAlinhamento: CGPoint(x: 0, y: 22))

        public static func systemImage(_ name: String, tint: NSColor = .controlAccent, size: CGSize? = nil,
                                       alignmentAnchor: CGPoint = .zero) -> MarkupAdornment.ImageConfiguration {
            ImageConfiguration(conteudo: .simbolo(nome: name, cor: pkComponentesSRGB(tint),
                                                  tamanho: size ?? CGSize(width: 48, height: 48)),
                               ancoraDeAlinhamento: alignmentAnchor)
        }

        public static func image(_ image: NSImage, alignmentAnchor: CGPoint = .zero) -> MarkupAdornment.ImageConfiguration {
            let png = image.cgImage(forProposedRect: nil, context: nil, hints: nil).flatMap { pkPNG($0) } ?? Data()
            return ImageConfiguration(conteudo: .imagem(png: png, escala: 2), ancoraDeAlinhamento: alignmentAnchor)
        }
    }
}

/// Os componentes sRGB (r, g, b, a) de uma NSColor.
internal func pkComponentesSRGB(_ c: NSColor) -> [CGFloat] {
    let k = PKCor(c.cgColor)
    return [k.r, k.g, k.b, k.a]
}

extension MarkupAdornment {
    /// Onde o adorno pode ser arrastado: em qualquer ponto da área (canvas) ou em lugar nenhum (fixed).
    public struct DragRegion: Equatable, Hashable, Sendable {
        internal var arrastavel: Bool

        public static let fixed = DragRegion(arrastavel: false)
        public static let canvas = DragRegion(arrastavel: true)
    }
}

// MARK: - Codable

extension MarkupAdornment: Codable {
    private enum CodingKeys: String, CodingKey { case id, anchor, imageConfiguration, dragRegion, scalesWithZoom }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        id = try c.decode(UUID.self, forKey: .id)
        anchor = try c.decode(Anchor.self, forKey: .anchor)
        imageConfiguration = try c.decode(ImageConfiguration.self, forKey: .imageConfiguration)
        dragRegion = try c.decode(DragRegion.self, forKey: .dragRegion)
        scalesWithZoom = try c.decode(Bool.self, forKey: .scalesWithZoom)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(id, forKey: .id)
        try c.encode(anchor, forKey: .anchor)
        try c.encode(imageConfiguration, forKey: .imageConfiguration)
        try c.encode(dragRegion, forKey: .dragRegion)
        try c.encode(scalesWithZoom, forKey: .scalesWithZoom)
    }
}

extension MarkupAdornment.ImageConfiguration: Codable {
    private enum CodingKeys: String, CodingKey {
        case type, systemImageName, systemImageTint, systemImageSize, imageData, imageScale, alignmentAnchor
    }
    private struct Tinta: Codable { var red: CGFloat; var green: CGFloat; var blue: CGFloat; var alpha: CGFloat }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let ancora = try c.decode([CGFloat].self, forKey: .alignmentAnchor)
        ancoraDeAlinhamento = ancora.count == 2 ? CGPoint(x: ancora[0], y: ancora[1]) : .zero
        switch try c.decode(String.self, forKey: .type) {
        case "systemImage":
            let nome = try c.decode(String.self, forKey: .systemImageName)
            let t = try c.decode(Tinta.self, forKey: .systemImageTint)
            let tam = try c.decodeIfPresent([CGFloat].self, forKey: .systemImageSize)
            conteudo = .simbolo(nome: nome, cor: [t.red, t.green, t.blue, t.alpha],
                                tamanho: tam.flatMap { $0.count == 2 ? CGSize(width: $0[0], height: $0[1]) : nil })
        case "image":
            conteudo = .imagem(png: try c.decode(Data.self, forKey: .imageData),
                               escala: try c.decodeIfPresent(CGFloat.self, forKey: .imageScale) ?? 1)
        case let outro:
            throw DecodingError.dataCorruptedError(forKey: .type, in: c,
                                                   debugDescription: "Tipo de imagem de adorno desconhecido: \(outro)")
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode([ancoraDeAlinhamento.x, ancoraDeAlinhamento.y], forKey: .alignmentAnchor)
        switch conteudo {
        case .simbolo(let nome, let cor, let tamanho):
            try c.encode("systemImage", forKey: .type)
            try c.encode(nome, forKey: .systemImageName)
            try c.encode(Tinta(red: cor[0], green: cor[1], blue: cor[2], alpha: cor[3]), forKey: .systemImageTint)
            if let tamanho { try c.encode([tamanho.width, tamanho.height], forKey: .systemImageSize) }
        case .imagem(let png, let escala):
            try c.encode("image", forKey: .type)
            try c.encode(png, forKey: .imageData)
            try c.encode(escala, forKey: .imageScale)
        }
    }
}

extension MarkupAdornment.Anchor: Codable {
    private enum CodingKeys: String, CodingKey { case location }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode([local.x, local.y], forKey: .location)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let v = try c.decode([CGFloat].self, forKey: .location)
        guard v.count == 2 else {
            throw DecodingError.dataCorruptedError(forKey: .location, in: c, debugDescription: "Esperava [x, y].")
        }
        local = CGPoint(x: v[0], y: v[1])
    }
}

extension MarkupAdornment.DragRegion: Codable {
    private enum CodingKeys: String, CodingKey { case mode }
    private enum ModoKeys: String, CodingKey { case canvas, fixed }
    private struct Vazio: Codable {}

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        var m = c.nestedContainer(keyedBy: ModoKeys.self, forKey: .mode)
        try m.encode(Vazio(), forKey: arrastavel ? .canvas : .fixed)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let m = try c.nestedContainer(keyedBy: ModoKeys.self, forKey: .mode)
        if m.contains(.canvas) { arrastavel = true }
        else if m.contains(.fixed) { arrastavel = false }
        else {
            throw DecodingError.dataCorruptedError(forKey: .mode, in: c, debugDescription: "Modo de arraste desconhecido.")
        }
    }
}
