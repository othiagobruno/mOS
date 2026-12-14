// ABI da fatia 5 (SwiftUICore): tipos públicos do swiftinterface do SDK que o OpenSwiftUI não traz.
// Os nomes e as assinaturas seguem o swiftinterface; os corpos são do mOS. Na Apple estes tipos moram no
// SwiftUICore com @_originallyDefinedIn SwiftUI, por isso o nome mangled é $s7SwiftUI... (o módulo usa
// -module-abi-name SwiftUI).
public import Foundation

// MARK: - ImagePaint

/// Pinta uma forma com uma imagem repetida (a área `sourceRect` é relativa, de 0 a 1, e `scale` amplia o ladrilho).
/// O mOS ainda não tem preenchimento com imagem no pacote de estilos: a forma resolve sem tinta própria e herda o
/// resultado padrão do ShapeStyle.
@frozen public struct ImagePaint: ShapeStyle {
    public var image: Image
    public var sourceRect: CGRect
    public var scale: CGFloat

    public init(image: Image, sourceRect: CGRect = CGRect(x: 0, y: 0, width: 1, height: 1), scale: CGFloat = 1) {
        self.image = image
        self.sourceRect = sourceRect
        self.scale = scale
    }

    public typealias Resolved = Never
}

// MARK: - _DrawingGroupEffect

/// O efeito de `drawingGroup()`: na Apple achata o conteúdo numa camada fora da tela antes de compor. O compositor
/// do mOS já rasteriza a árvore inteira de uma vez, então o efeito repassa o conteúdo sem mudar o resultado visual.
public struct _DrawingGroupEffect: ViewModifier, Equatable {
    public var isOpaque: Bool
    public var colorMode: ColorRenderingMode

    public init(opaque: Bool = false, colorMode: ColorRenderingMode = .nonLinear) {
        self.isOpaque = opaque
        self.colorMode = colorMode
    }

    public static func _makeView(modifier: _GraphValue<_DrawingGroupEffect>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        body(_Graph(), inputs)
    }

    public static func == (a: _DrawingGroupEffect, b: _DrawingGroupEffect) -> Bool {
        a.isOpaque == b.isOpaque && a.colorMode == b.colorMode
    }

    public typealias Body = Never
}

// MARK: - TextInputBorderShape

/// O contorno do campo de texto do sistema. `automatic` segue o macOS (retângulo de cantos arredondados pequenos).
public struct TextInputBorderShape: Sendable, Equatable {
    private enum Forma: Sendable, Equatable { case automatico, capsula, retangulo }
    private var forma: Forma

    private init(_ forma: Forma) { self.forma = forma }

    public static var automatic: TextInputBorderShape { TextInputBorderShape(.automatico) }
    public static var capsule: TextInputBorderShape { TextInputBorderShape(.capsula) }
    public static var roundedRectangle: TextInputBorderShape { TextInputBorderShape(.retangulo) }

    public static func == (a: TextInputBorderShape, b: TextInputBorderShape) -> Bool { a.forma == b.forma }

    fileprivate func caminho(_ rect: CGRect) -> Path {
        switch forma {
        case .capsula:
            return Capsule(style: .continuous).path(in: rect)
        case .automatico, .retangulo:
            let r = min(6, min(rect.width, rect.height) / 2)
            return RoundedRectangle(cornerRadius: r, style: .continuous).path(in: rect)
        }
    }
}

extension TextInputBorderShape: Shape {
    nonisolated public func path(in rect: CGRect) -> Path { caminho(rect) }
    public typealias AnimatableData = EmptyAnimatableData
}

extension TextInputBorderShape: InsettableShape {
    @inlinable nonisolated public func inset(by amount: CGFloat) -> some InsettableShape {
        return _Inset(base: self, amount: amount)
    }

    @usableFromInline
    @frozen internal struct _Inset: InsettableShape {
        @usableFromInline internal var base: TextInputBorderShape
        @usableFromInline internal var amount: CGFloat

        @inlinable internal init(base: TextInputBorderShape, amount: CGFloat) {
            (self.base, self.amount) = (base, amount)
        }

        @usableFromInline
        nonisolated internal func path(in rect: CGRect) -> Path {
            base.caminho(rect.insetBy(dx: amount, dy: amount))
        }

        @usableFromInline
        nonisolated internal var layoutDirectionBehavior: LayoutDirectionBehavior { .fixed }

        @usableFromInline
        internal var animatableData: CGFloat {
            get { amount }
            set { amount = newValue }
        }

        @inlinable nonisolated internal func inset(by amount: CGFloat) -> TextInputBorderShape._Inset {
            var copy = self
            copy.amount += amount
            return copy
        }
    }
}

// MARK: - AnimatableValues

/// Um vetor animável feito de vários valores animáveis (pacote de parâmetros).
@frozen public struct AnimatableValues<each Value>: VectorArithmetic where repeat each Value: VectorArithmetic {
    public var value: (repeat each Value)

    @inlinable public init(_ value: repeat each Value) {
        self.value = (repeat each value)
    }

    @_alwaysEmitIntoClient public init(_ _valueType: repeat (each Value).Type) {
        self.value = (repeat (each _valueType).zero)
    }

    @_transparent public static var zero: AnimatableValues<repeat each Value> {
        @_transparent get { .init(repeat (each Value).zero) }
    }

    @_transparent public static func += (lhs: inout AnimatableValues<repeat each Value>, rhs: AnimatableValues<repeat each Value>) {
        lhs = Self(repeat each lhs.value + each rhs.value)
    }

    @_transparent public static func -= (lhs: inout AnimatableValues<repeat each Value>, rhs: AnimatableValues<repeat each Value>) {
        lhs = Self(repeat each lhs.value - each rhs.value)
    }

    @_transparent public static func + (lhs: AnimatableValues<repeat each Value>, rhs: AnimatableValues<repeat each Value>) -> AnimatableValues<repeat each Value> {
        Self(repeat each lhs.value + each rhs.value)
    }

    @_transparent public static func - (lhs: AnimatableValues<repeat each Value>, rhs: AnimatableValues<repeat each Value>) -> AnimatableValues<repeat each Value> {
        Self(repeat each lhs.value - each rhs.value)
    }

    @_transparent public mutating func scale(by rhs: Double) {
        value = (repeat (each value).scaled(by: rhs))
    }

    @_transparent public var magnitudeSquared: Double {
        @_transparent get {
            var ret: Double = 0.0
            for v in repeat each value {
                ret += v.magnitudeSquared
            }
            return ret
        }
    }

    public static func == (lhs: AnimatableValues<repeat each Value>, rhs: AnimatableValues<repeat each Value>) -> Bool {
        for (a, b) in repeat (each lhs.value, each rhs.value) {
            if a != b { return false }
        }
        return true
    }
}

extension AnimatableValues: Sendable where repeat each Value: Sendable {}

// MARK: - Text: fala (VoiceOver) e LocalizedStringResource

extension Text {
    /// Pede que a leitura em voz alta diga a pontuação deste texto.
    public func speechAlwaysIncludesPunctuation(_ value: Bool = true) -> Text {
        modified(with: .anyTextModifier(SpeechModifier(AccessibilitySpeechAttributes(alwaysIncludesPunctuation: value))))
    }

    /// Pede que a leitura em voz alta soletre este texto, letra por letra.
    public func speechSpellsOutCharacters(_ value: Bool = true) -> Text {
        modified(with: .anyTextModifier(SpeechModifier(AccessibilitySpeechAttributes(spellsOutCharacters: value))))
    }

    /// O texto de um recurso localizado: resolve no idioma atual pelo Foundation e mostra a cadeia pronta.
    @_disfavoredOverload public init(_ resource: LocalizedStringResource) {
        self.init(verbatim: String(localized: resource))
    }
}
