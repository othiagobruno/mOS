// mOS — PencilKit em Swift, parte 1: as tintas e as ferramentas (PKInk, PKTool, PKInkingTool, PKEraserTool,
// PKLassoTool) e o ponto do traço (PKStrokePoint), com a API do PencilKit.swiftinterface do MacOSX.sdk.
// Os valores de largura (padrão e faixa válida) e as versões de conteúdo de cada tinta são os que o PencilKit do macOS
// devolve (lidos dele no Mac, só os números). As classes ObjC por baixo (PKInk, PKInkingTool...) são as do libSystem.
import Foundation
import CoreGraphics
import AppKit

/// O que o PencilKit chama de ferramenta da tela: a tinta, a borracha e o laço.
public protocol PKTool {
}

public struct PKInkingTool: PKTool, Equatable, @unchecked Sendable {
    public enum InkType: String {
        case pen = "com.apple.ink.pen"
        case pencil = "com.apple.ink.pencil"
        case marker = "com.apple.ink.marker"
        case monoline = "com.apple.ink.monoline"
        case fountainPen = "com.apple.ink.fountainpen"
        case watercolor = "com.apple.ink.watercolor"
        case crayon = "com.apple.ink.crayon"
        case reed = "com.apple.ink.reedcalligraphy"

        /// A largura com que a ferramenta nasce quando ninguém escolhe uma.
        public var defaultWidth: CGFloat {
            switch self {
            case .pen: return 2.679940805277356
            case .pencil: return 2.4000000953674316
            case .marker: return 20.625
            case .monoline: return 0.5
            case .fountainPen: return 4.0
            case .watercolor: return 40.0
            case .crayon: return 30.0
            case .reed: return 29.0
            }
        }

        /// As larguras que a tinta aceita; uma largura fora da faixa é trazida para a borda mais próxima.
        public var validWidthRange: ClosedRange<CGFloat> {
            switch self {
            case .pen: return 0.8781664588318914...25.659259612471967
            case .pencil: return 2.4000000953674316...16.0
            case .marker: return 7.5...60.0
            case .monoline: return 0.5...4.0
            case .fountainPen: return 1.5...14.0
            case .watercolor: return 10.0...80.0
            case .crayon: return 10.0...50.0
            case .reed: return 5.0...40.0
            }
        }

        /// A versão do formato de desenho que introduziu a tinta: quem lê um desenho precisa entender essa versão.
        public var requiredContentVersion: PKContentVersion {
            switch self {
            case .pen, .pencil, .marker: return .version1
            case .monoline, .fountainPen, .watercolor, .crayon: return .version2
            case .reed: return .version4
            }
        }
    }

    public var color: NSColor
    public var width: CGFloat
    public var azimuth: CGFloat {
        get { _azimute }
        set { _azimute = newValue }
    }
    public var inkType: InkType
    @usableFromInline internal var _azimute: CGFloat

    public init(_ inkType: InkType, color: NSColor = NSColor.black, width: CGFloat? = nil) {
        self.inkType = inkType
        self.color = color
        self.width = _pkLimita(width ?? inkType.defaultWidth, inkType.validWidthRange)
        self._azimute = 0
    }

    public init(_ inkType: InkType, color: NSColor = NSColor.black, width: CGFloat? = nil, azimuth: CGFloat) {
        self.init(inkType, color: color, width: width)
        self._azimute = azimuth
    }

    public var requiredContentVersion: PKContentVersion { inkType.requiredContentVersion }

    public static func == (a: PKInkingTool, b: PKInkingTool) -> Bool {
        a.inkType == b.inkType && a.width == b.width && a._azimute == b._azimute && _pkMesmaCor(a.color, b.color)
    }
}

extension PKInkingTool {
    public init(ink: PKInk, width: CGFloat) {
        self.init(ink.inkType, color: ink.color, width: width)
    }

    public var ink: PKInk { PKInk(inkType, color: color) }
}

public struct PKInk: @unchecked Sendable {
    public typealias InkType = PKInkingTool.InkType

    public init(_ inkType: InkType, color: NSColor = NSColor.black) {
        self.inkType = inkType
        self.color = color
    }

    public var inkType: InkType
    public var color: NSColor

    public var requiredContentVersion: PKContentVersion { inkType.requiredContentVersion }
}

public struct PKEraserTool: PKTool, Equatable, Sendable {
    public enum EraserType {
        case vector
        case bitmap
        case fixedWidthBitmap

        /// A borracha de objeto e a de pixels não têm largura própria (seguem o traço); a de largura fixa tem.
        public var defaultWidth: CGFloat {
            switch self {
            case .vector, .bitmap: return 0
            case .fixedWidthBitmap: return 16.4
            }
        }

        public var validWidthRange: ClosedRange<CGFloat> {
            switch self {
            case .vector, .bitmap: return 0...0
            case .fixedWidthBitmap: return 16.4...80.4
            }
        }

        public static func == (a: EraserType, b: EraserType) -> Bool { a._codigo == b._codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }

        /// O PKEraserType do ObjC (PKEraserTypeVector = 0, Bitmap = 1, FixedWidthBitmap = 2).
        internal var _codigo: Int {
            switch self {
            case .vector: return 0
            case .bitmap: return 1
            case .fixedWidthBitmap: return 2
            }
        }

        internal init(_codigo: Int) {
            switch _codigo {
            case 1: self = .bitmap
            case 2: self = .fixedWidthBitmap
            default: self = .vector
            }
        }
    }

    public var eraserType: EraserType
    public var width: CGFloat {
        get { _largura }
        set { _largura = newValue }
    }
    internal var _largura: CGFloat

    public init(_ eraserType: EraserType) {
        self.eraserType = eraserType
        self._largura = eraserType.defaultWidth
    }

    public init(_ eraserType: EraserType, width: CGFloat) {
        self.eraserType = eraserType
        self._largura = _pkLimita(width, eraserType.validWidthRange)
    }

    public static func == (a: PKEraserTool, b: PKEraserTool) -> Bool {
        a.eraserType == b.eraserType && a._largura == b._largura
    }
}

extension PKEraserTool.EraserType: Equatable {}
extension PKEraserTool.EraserType: Hashable {}
extension PKEraserTool.EraserType: Sendable {}

public struct PKLassoTool: PKTool, Equatable, Sendable {
    public init() {}
    /// O laço não tem configuração: dois laços são sempre iguais.
    public static func == (a: PKLassoTool, b: PKLassoTool) -> Bool { true }
}

/// Um ponto de controle do traço: onde a ponta passou, quando, com que tamanho, opacidade, força e ângulos.
public struct PKStrokePoint: Sendable {
    public init(location: CGPoint, timeOffset: TimeInterval, size: CGSize, opacity: CGFloat, force: CGFloat,
                azimuth: CGFloat, altitude: CGFloat) {
        self.init(location: location, timeOffset: timeOffset, size: size, opacity: opacity, force: force,
                  azimuth: azimuth, altitude: altitude, secondaryScale: 1, threshold: 0, lateralJitter: 0)
    }

    public init(location: CGPoint, timeOffset: TimeInterval, size: CGSize, opacity: CGFloat, force: CGFloat,
                azimuth: CGFloat, altitude: CGFloat, secondaryScale: CGFloat) {
        self.init(location: location, timeOffset: timeOffset, size: size, opacity: opacity, force: force,
                  azimuth: azimuth, altitude: altitude, secondaryScale: secondaryScale, threshold: 0, lateralJitter: 0)
    }

    public init(location: CGPoint, timeOffset: TimeInterval, size: CGSize, opacity: CGFloat, force: CGFloat,
                azimuth: CGFloat, altitude: CGFloat, secondaryScale: CGFloat, threshold: CGFloat) {
        self.init(location: location, timeOffset: timeOffset, size: size, opacity: opacity, force: force,
                  azimuth: azimuth, altitude: altitude, secondaryScale: secondaryScale, threshold: threshold,
                  lateralJitter: 0)
    }

    public init(location: CGPoint, timeOffset: TimeInterval, size: CGSize, opacity: CGFloat, force: CGFloat,
                azimuth: CGFloat, altitude: CGFloat, secondaryScale: CGFloat, threshold: CGFloat, lateralJitter: CGFloat) {
        self.location = location
        self.timeOffset = timeOffset
        self.size = size
        self.opacity = opacity
        self.force = force
        self.azimuth = azimuth
        self.altitude = altitude
        self._escala = secondaryScale
        self._limiar = threshold
        self._tremor = lateralJitter
    }

    public let location: CGPoint
    public let timeOffset: TimeInterval
    public let size: CGSize
    public let opacity: CGFloat
    public let azimuth: CGFloat
    public let force: CGFloat
    public let altitude: CGFloat
    internal let _escala: CGFloat
    internal let _limiar: CGFloat
    internal let _tremor: CGFloat

    public var secondaryScale: CGFloat { _escala }
    public var threshold: CGFloat { _limiar }
    public var lateralJitter: CGFloat { _tremor }
}

// MARK: - auxiliares

@inline(__always)
internal func _pkLimita(_ v: CGFloat, _ faixa: ClosedRange<CGFloat>) -> CGFloat {
    min(max(v, faixa.lowerBound), faixa.upperBound)
}

/// Os componentes sRGB da cor (o NSColor do libSystem responde ao getRed:green:blue:alpha: em qualquer espaço).
internal func _pkRGBA(_ c: NSColor) -> (CGFloat, CGFloat, CGFloat, CGFloat) {
    var r: CGFloat = 0, g: CGFloat = 0, b: CGFloat = 0, a: CGFloat = 0
    c.getRed(&r, green: &g, blue: &b, alpha: &a)
    return (r, g, b, a)
}

internal func _pkMesmaCor(_ x: NSColor, _ y: NSColor) -> Bool {
    if x === y { return true }
    let a = _pkRGBA(x), b = _pkRGBA(y)
    return a.0 == b.0 && a.1 == b.1 && a.2 == b.2 && a.3 == b.3
}
