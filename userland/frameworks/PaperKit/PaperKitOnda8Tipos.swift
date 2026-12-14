// mOS — PaperKit (onda 8): os tipos de valor do framework (FeatureSet, ShapeConfiguration, MarkupInteractions,
// MarkupAutoresizing, MarkupError, RenderingOptions, MarkupID e o UTType do formato), com os nomes e o comportamento
// do PaperKit do macOS 26/27. Os valores das opções e dos conjuntos padrão são os do framework do macOS.
//
// Fica de fora o que depende do PencilKit em Swift (PKTool, PKDrawing, PKStroke, PKInkingTool.InkType,
// PKContentVersion): o mOS ainda não tem o módulo Swift do PencilKit, e os nomes mangled levam o módulo dele.

import Foundation
import CoreGraphics
import UniformTypeIdentifiers

// MARK: - UTType

extension UTType {
    /// O tipo dos arquivos do PaperKit (com.apple.paperkit, extensão .paperkit, conforme a public.data).
    @available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
    public static let paperkit: UTType = UTType(exportedAs: "com.apple.paperkit", conformingTo: .data)
}

// MARK: - MarkupError

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
public enum MarkupError: Error, Sendable {
    /// Os dados não são um documento do PaperKit.
    case incorrectFormat
    /// O documento tem o cabeçalho certo, mas o conteúdo está corrompido.
    case malformedData
    /// O documento foi gravado por uma versão mais nova do formato.
    case incompatibleFormatTooNew
}

// MARK: - RenderingOptions

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
public struct RenderingOptions: Equatable, Sendable {
    public var darkUserInterfaceStyle: Bool
    public var rightToLeftLayoutDirection: Bool

    public init(darkUserInterfaceStyle: Bool = false, layoutRightToLeft: Bool = false) {
        self.darkUserInterfaceStyle = darkUserInterfaceStyle
        self.rightToLeftLayoutDirection = layoutRightToLeft
    }
}

// MARK: - ShapeConfiguration

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
public struct ShapeConfiguration {
    public var type: ShapeConfiguration.Shape
    public var fillColor: CGColor?
    public var strokeColor: CGColor?
    public var lineWidth: CGFloat

    public init(type: ShapeConfiguration.Shape, fillColor: CGColor? = CGColor(srgbRed: 0, green: 0, blue: 0, alpha: 1),
                strokeColor: CGColor? = nil, lineWidth: CGFloat = 0) {
        self.type = type
        self.fillColor = fillColor
        self.strokeColor = strokeColor
        self.lineWidth = lineWidth
    }
}

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
extension ShapeConfiguration {
    public enum Shape: Hashable, CaseIterable, Sendable {
        case rectangle
        case ellipse
        case line
        case chatBubble
        case roundedRectangle
        case regularPolygon
        case star
        case arrowShape
    }
}

// MARK: - FeatureSet

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
public struct FeatureSet: Equatable, Sendable {
    public var contentVersion: FeatureSet.ContentVersion
    public var shapes: Set<ShapeConfiguration.Shape>

    public enum Feature: Hashable, CaseIterable, Sendable {
        case images
        case stickers
        case loupes
        case links
        case shapeFills
        case shapeStrokes
        case shapeOpacity
        case text
        case drawing
    }

    public var features: Set<FeatureSet.Feature>

    public func contains(_ feature: FeatureSet.Feature) -> Bool { features.contains(feature) }
    public mutating func insert(_ newFeature: FeatureSet.Feature) { features.insert(newFeature) }
    public mutating func remove(_ feature: FeatureSet.Feature) { features.remove(feature) }

    /// Onde as linhas podem ter marcadores (pontas de seta): sem nenhum, numa ponta só ou nas duas.
    public struct LineMarkerPositions: OptionSet, Sendable, Hashable {
        public let rawValue: Int
        public static let plain = LineMarkerPositions(rawValue: 1 << 0)
        public static let single = LineMarkerPositions(rawValue: 1 << 1)
        public static let double = LineMarkerPositions(rawValue: 1 << 2)
        public static let all: LineMarkerPositions = [.plain, .single, .double]
        public init(rawValue: Int) { self.rawValue = rawValue }
    }

    public var lineMarkerPositions: FeatureSet.LineMarkerPositions
    public var colorMaximumLinearExposure: CGFloat

    internal init(contentVersion: ContentVersion, shapes: Set<ShapeConfiguration.Shape>, features: Set<Feature>,
                  lineMarkerPositions: LineMarkerPositions, colorMaximumLinearExposure: CGFloat = 1.0) {
        self.contentVersion = contentVersion
        self.shapes = shapes
        self.features = features
        self.lineMarkerPositions = lineMarkerPositions
        self.colorMaximumLinearExposure = colorMaximumLinearExposure
    }

    /// Tudo o que a versão 1 do formato sabe guardar.
    public static var version1: FeatureSet {
        FeatureSet(contentVersion: .version1, shapes: Set(ShapeConfiguration.Shape.allCases),
                   features: Set(Feature.allCases), lineMarkerPositions: .all)
    }

    /// Tudo o que esta versão do framework sabe guardar (hoje, a versão 1).
    public static var latest: FeatureSet { version1 }

    /// Nenhum recurso: o conteúdo que sobra é só o que não depende de nenhum.
    public static var empty: FeatureSet {
        FeatureSet(contentVersion: .version1, shapes: [], features: [], lineMarkerPositions: [])
    }

    /// Verdadeiro quando tudo o que este conjunto pede o outro também tem.
    public func isSubset(of other: FeatureSet) -> Bool {
        contentVersion.rawValue <= other.contentVersion.rawValue
            && shapes.isSubset(of: other.shapes)
            && features.isSubset(of: other.features)
            && other.lineMarkerPositions.isSuperset(of: lineMarkerPositions)
            && colorMaximumLinearExposure <= other.colorMaximumLinearExposure
    }

    /// A união de dois conjuntos (o que um conteúdo com as duas partes pede).
    internal func union(_ other: FeatureSet) -> FeatureSet {
        FeatureSet(contentVersion: contentVersion.rawValue >= other.contentVersion.rawValue ? contentVersion : other.contentVersion,
                   shapes: shapes.union(other.shapes), features: features.union(other.features),
                   lineMarkerPositions: lineMarkerPositions.union(other.lineMarkerPositions),
                   colorMaximumLinearExposure: Swift.max(colorMaximumLinearExposure, other.colorMaximumLinearExposure))
    }
}

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
extension FeatureSet {
    public enum ContentVersion: Int, Sendable {
        case version1

        public static var latest: FeatureSet.ContentVersion { .version1 }
    }
}

// MARK: - MarkupInteractions / MarkupAutoresizing

public struct MarkupInteractions: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }

    public static let rotate = MarkupInteractions(rawValue: 1 << 0)
    public static let resize = MarkupInteractions(rawValue: 1 << 1)
    public static let delete = MarkupInteractions(rawValue: 1 << 2)
    public static let move = MarkupInteractions(rawValue: 1 << 3)
    public static let style = MarkupInteractions(rawValue: 1 << 4)
    public static let select = MarkupInteractions(rawValue: 1 << 5)
    public static let all: MarkupInteractions = [.rotate, .resize, .delete, .move, .style, .select]
    public static let readOnly: MarkupInteractions = []
}

public struct MarkupAutoresizing: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }

    public static let flexibleWidth = MarkupAutoresizing(rawValue: 1 << 0)
    public static let flexibleHeight = MarkupAutoresizing(rawValue: 1 << 1)
}

// MARK: - MarkupID

/// O identificador estável de um elemento. A forma binária (rawValue) tem 17 bytes, como no macOS: dois bytes de
/// cabeçalho (02 01) e 15 bytes únicos, aqui tirados de um UUID novo.
public struct MarkupID<Element>: Sendable, Hashable, RawRepresentable, Codable {
    internal var crId: Data

    public init() where Element: Markup {
        crId = MarkupID<Element>.novo()
    }

    internal init(bruto: Data) { crId = bruto }

    internal static func novo() -> Data {
        let u = UUID().uuid
        return Data([0x02, 0x01, u.0, u.1, u.2, u.3, u.4, u.5, u.6, u.7, u.8, u.9, u.10, u.11, u.12, u.13, u.14])
    }

    /// Aceita qualquer sequência de bytes, como o macOS (ela vira a chave do elemento).
    public init?(rawValue: Data) { crId = rawValue }

    public var rawValue: Data { crId }

    private enum CodingKeys: String, CodingKey { case crId }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(crId, forKey: .crId)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        crId = try c.decode(Data.self, forKey: .crId)
    }
}
