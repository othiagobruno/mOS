// mOS — PaperKit (onda 8): ShapeMarkup.Shape, as formas geométricas das anotações. Cada forma tem o caminho no
// quadrado unitário (0...1 nos dois eixos), que o elemento estica até o próprio quadro, como no PaperKit do macOS:
// o polígono e a estrela partem do vértice de cima (0.5, 0) e seguem no sentido anti-horário, o balão é um círculo
// aberto na direção da ponta, a seta é o contorno de sete pontos a partir do canto informado.

import Foundation
import CoreGraphics

extension ShapeMarkup {
    public enum Shape: Sendable, Hashable {
        case rectangle(ShapeMarkup.Shape.Rectangle)
        case ellipse(ShapeMarkup.Shape.Ellipse)
        case line(ShapeMarkup.Shape.Line)
        case chatBubble(ShapeMarkup.Shape.ChatBubble)
        case regularPolygon(ShapeMarkup.Shape.RegularPolygon)
        case star(ShapeMarkup.Shape.Star)
        case arrowShape(ShapeMarkup.Shape.ArrowShape)

        /// O tipo de forma da barra de ferramentas que corresponde a esta forma.
        public var configurationType: ShapeConfiguration.Shape {
            switch self {
            case .rectangle(let r): return r.cornerRadius == nil ? .rectangle : .roundedRectangle
            case .ellipse: return .ellipse
            case .line: return .line
            case .chatBubble: return .chatBubble
            case .regularPolygon: return .regularPolygon
            case .star: return .star
            case .arrowShape: return .arrowShape
            }
        }

        /// A forma padrão de cada tipo da barra de ferramentas (os mesmos parâmetros do macOS).
        public init(configurationType: ShapeConfiguration.Shape) {
            switch configurationType {
            case .rectangle: self = .rectangle(Rectangle())
            case .roundedRectangle: self = .rectangle(Rectangle(cornerRadius: 0.1))
            case .ellipse: self = .ellipse(Ellipse())
            case .line: self = .line(Line(start: CGPoint(x: 0, y: 1), end: CGPoint(x: 1, y: 0)))
            case .chatBubble: self = .chatBubble(ChatBubble(tailLocation: CGPoint(x: 0, y: 1.2), tailAngle: 0.5))
            case .regularPolygon: self = .regularPolygon(RegularPolygon(sides: 6))
            case .star: self = .star(Star(points: 5, innerRadius: Star.raioInternoPadrao))
            case .arrowShape: self = .arrowShape(ArrowShape(cornerPoint: CGPoint(x: 0.36, y: 0.33)))
            }
        }

        public static var rectangle: ShapeMarkup.Shape { .rectangle(Rectangle()) }

        public static func roundedRectangle(cornerRadius: CGFloat) -> ShapeMarkup.Shape {
            .rectangle(Rectangle(cornerRadius: cornerRadius))
        }

        public static var ellipse: ShapeMarkup.Shape { .ellipse(Ellipse()) }

        public static func line(start: CGPoint, control: CGPoint? = nil, end: CGPoint) -> ShapeMarkup.Shape {
            .line(Line(start: start, control: control, end: end))
        }

        public static func chatBubble(tailLocation: CGPoint, tailAngle: CGFloat) -> ShapeMarkup.Shape {
            .chatBubble(ChatBubble(tailLocation: tailLocation, tailAngle: tailAngle))
        }

        public static func regularPolygon(sides: Int) -> ShapeMarkup.Shape {
            .regularPolygon(RegularPolygon(sides: sides))
        }

        public static var star: ShapeMarkup.Shape { .star(Star(points: 5, innerRadius: Star.raioInternoPadrao)) }

        public static func star(points: Int, innerRadius: CGFloat) -> ShapeMarkup.Shape {
            .star(Star(points: points, innerRadius: innerRadius))
        }

        public static func arrowShape(cornerPoint: CGPoint) -> ShapeMarkup.Shape {
            .arrowShape(ArrowShape(cornerPoint: cornerPoint))
        }

        /// O caminho da forma no quadrado unitário.
        public var path: CGPath {
            switch self {
            case .rectangle(let r): return r.path
            case .ellipse(let e): return e.path
            case .line(let l): return l.path
            case .chatBubble(let b): return b.path
            case .regularPolygon(let p): return p.path
            case .star(let s): return s.path
            case .arrowShape(let a): return a.path
            }
        }

        /// Só as linhas aceitam marcadores (pontas de seta).
        public var supportsLineMarkers: Bool {
            if case .line = self { return true }
            return false
        }

        public struct Ellipse: Sendable, Hashable {
            public init() {}

            public var path: CGPath {
                let p = CGMutablePath()
                p.addEllipse(in: CGRect(x: 0, y: 0, width: 1, height: 1))
                return p
            }
        }

        public struct Rectangle: Sendable, Hashable {
            /// O raio dos cantos, na mesma escala do caminho (nil: cantos retos).
            public var cornerRadius: CGFloat?

            public init(cornerRadius: CGFloat? = nil) { self.cornerRadius = cornerRadius }

            public var path: CGPath {
                let p = CGMutablePath()
                let r = CGRect(x: 0, y: 0, width: 1, height: 1)
                if let raio = cornerRadius, raio > 0 {
                    let c = Swift.min(raio, 0.5)
                    p.addRoundedRect(in: r, cornerWidth: c, cornerHeight: c)
                } else {
                    p.addRect(r)
                }
                return p
            }
        }

        public struct Line: Sendable, Hashable {
            public var start: CGPoint
            /// O ponto de controle da curva (nil: a linha é reta, com o controle no meio).
            public var control: CGPoint?
            public var end: CGPoint

            public init(start: CGPoint, control: CGPoint? = nil, end: CGPoint) {
                self.start = start
                self.control = control
                self.end = end
            }

            internal var controleEfetivo: CGPoint {
                control ?? CGPoint(x: (start.x + end.x) / 2, y: (start.y + end.y) / 2)
            }

            public var path: CGPath {
                let p = CGMutablePath()
                p.move(to: start)
                p.addQuadCurve(to: end, control: controleEfetivo)
                return p
            }
        }

        public struct ChatBubble: Sendable, Hashable {
            /// Onde fica a ponta do balão (fora do círculo, na escala do caminho).
            public var tailLocation: CGPoint
            /// A abertura do círculo na base da ponta, em radianos.
            public var tailAngle: CGFloat

            public init(tailLocation: CGPoint, tailAngle: CGFloat) {
                self.tailLocation = tailLocation
                self.tailAngle = tailAngle
            }

            public var path: CGPath {
                let p = CGMutablePath()
                let centro = CGPoint(x: 0.5, y: 0.5)
                let direcao = CGFloat(atan2(Double(tailLocation.y - centro.y), Double(tailLocation.x - centro.x)))
                let meia = tailAngle / 2
                let inicio = direcao - meia
                let fim = direcao + meia
                p.move(to: CGPoint(x: centro.x + 0.5 * CGFloat(cos(Double(inicio))), y: centro.y + 0.5 * CGFloat(sin(Double(inicio)))))
                // o arco longo, do lado oposto à ponta
                p.addArc(center: centro, radius: 0.5, startAngle: inicio, endAngle: fim, clockwise: true)
                p.addLine(to: tailLocation)
                p.closeSubpath()
                return p
            }
        }

        public struct RegularPolygon: Sendable, Hashable {
            public var sides: Int

            public init(sides: Int) { self.sides = sides }

            public var path: CGPath {
                let n = Swift.max(sides, 3)
                return ShapeMarkup.Shape.contornoRadial(pontas: n, raios: [0.5])
            }
        }

        public struct Star: Sendable, Hashable {
            public var points: Int
            /// O raio dos vértices internos em relação ao externo (0...1).
            public var innerRadius: CGFloat

            /// (3 − √5) / 2: a estrela de cinco pontas regular, o padrão do macOS.
            internal static let raioInternoPadrao: CGFloat = 0.3819660112501051

            public init(points: Int, innerRadius: CGFloat) {
                self.points = points
                self.innerRadius = innerRadius
            }

            public var path: CGPath {
                let n = Swift.max(points, 2)
                return ShapeMarkup.Shape.contornoRadial(pontas: n * 2, raios: [0.5, 0.5 * innerRadius])
            }
        }

        public struct ArrowShape: Sendable, Hashable {
            /// O canto onde a haste encontra a cabeça da seta (na metade de cima do quadrado unitário).
            public var cornerPoint: CGPoint

            public init(cornerPoint: CGPoint) { self.cornerPoint = cornerPoint }

            public var path: CGPath {
                let x = cornerPoint.x, y = cornerPoint.y
                let p = CGMutablePath()
                p.move(to: CGPoint(x: x, y: 1 - y))
                p.addLine(to: CGPoint(x: x, y: 1))
                p.addLine(to: CGPoint(x: 1, y: 0.5))
                p.addLine(to: CGPoint(x: x, y: 0))
                p.addLine(to: CGPoint(x: x, y: y))
                p.addLine(to: CGPoint(x: 0, y: y))
                p.addLine(to: CGPoint(x: 0, y: 1 - y))
                p.closeSubpath()
                return p
            }
        }

        /// Um contorno de vértices em volta de (0.5, 0.5), a partir de cima e no sentido anti-horário, com os raios
        /// alternados (um raio: polígono regular; dois: estrela).
        internal static func contornoRadial(pontas: Int, raios: [CGFloat]) -> CGPath {
            let p = CGMutablePath()
            for i in 0...pontas {
                let ang = -Double.pi / 2 - Double(i) * 2 * Double.pi / Double(pontas)
                let r = raios[i % raios.count]
                let pt = CGPoint(x: 0.5 + r * CGFloat(cos(ang)), y: 0.5 + r * CGFloat(sin(ang)))
                if i == 0 { p.move(to: pt) } else { p.addLine(to: pt) }
            }
            p.closeSubpath()
            return p
        }

        /// A forma em pontos (shapeScaled): as medidas multiplicadas pelo menor lado do quadro, como no macOS.
        internal func escalada(por fator: CGFloat) -> ShapeMarkup.Shape {
            func e(_ p: CGPoint) -> CGPoint { CGPoint(x: p.x * fator, y: p.y * fator) }
            switch self {
            case .rectangle(let r): return .rectangle(Rectangle(cornerRadius: r.cornerRadius.map { $0 * fator }))
            case .ellipse: return self
            case .line(let l): return .line(Line(start: e(l.start), control: e(l.controleEfetivo), end: e(l.end)))
            case .chatBubble(let b): return .chatBubble(ChatBubble(tailLocation: e(b.tailLocation), tailAngle: b.tailAngle))
            case .regularPolygon: return self
            case .star(let s): return .star(Star(points: s.points, innerRadius: s.innerRadius * fator))
            case .arrowShape(let a): return .arrowShape(ArrowShape(cornerPoint: e(a.cornerPoint)))
            }
        }
    }
}
