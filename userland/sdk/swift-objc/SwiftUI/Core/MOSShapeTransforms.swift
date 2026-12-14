// mOS — formas derivadas do SwiftUICore que o OpenSwiftUI ainda não tem: AnyShape (apagamento de tipo),
// OffsetShape, RotatedShape, ScaledShape, TransformedShape e _SizedShape, mais os métodos de Shape que as criam
// (offset, rotation, scale, transform, size). Mesma forma do SDK (macOS 26, SwiftUICore.swiftinterface): structs
// @frozen genéricas sobre a forma de dentro, o caminho calculado a partir do caminho dela e o animatableData como par
// (dados da forma, parâmetros da transformação).
public import Foundation
public import MOSFoundationExtras
package import OpenCoreGraphicsShims

// MARK: - AnyShape

/// Forma com o tipo apagado: guarda qualquer `Shape` numa caixa e repassa o caminho, o tamanho e a animação.
@available(OpenSwiftUI_v4_0, *)
@frozen
public struct AnyShape: Shape, @unchecked Sendable {
    @usableFromInline
    internal var storage: AnyShapeBox

    public init<S>(_ shape: S) where S: Shape {
        storage = _AnyShapeBoxBase<S>(shape)
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        storage.path(in: rect)
    }

    nonisolated public func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize {
        storage.sizeThatFits(proposal)
    }

    public typealias AnimatableData = _AnyAnimatableData

    nonisolated public var animatableData: AnimatableData {
        get { storage.animatableData }
        set {
            // a caixa é compartilhada entre cópias: muda numa caixa nova
            storage = storage.updating(newValue)
        }
    }
}

/// Caixa da AnyShape. A classe base é a do SDK (`@usableFromInline internal`); a subclasse genérica guarda a forma.
@available(OpenSwiftUI_v4_0, *)
@usableFromInline
internal class AnyShapeBox {
    init() {}

    func path(in rect: CGRect) -> Path { Path() }

    func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize { proposal.replacingUnspecifiedDimensions() }

    var animatableData: _AnyAnimatableData { .zero }

    func updating(_ data: _AnyAnimatableData) -> AnyShapeBox { self }

    @usableFromInline
    deinit {}
}

@available(OpenSwiftUI_v4_0, *)
private final class _AnyShapeBoxBase<S: Shape>: AnyShapeBox {
    let shape: S

    init(_ shape: S) {
        self.shape = shape
        super.init()
    }

    override func path(in rect: CGRect) -> Path { shape.path(in: rect) }

    override func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize { shape.sizeThatFits(proposal) }

    override var animatableData: _AnyAnimatableData { _AnyAnimatableData(shape) }

    override func updating(_ data: _AnyAnimatableData) -> AnyShapeBox {
        var s = shape
        data.update(&s)
        return _AnyShapeBoxBase(s)
    }
}

// MARK: - OffsetShape

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct OffsetShape<Content>: Shape where Content: Shape {
    public var shape: Content
    public var offset: CGSize

    @inlinable
    public init(shape: Content, offset: CGSize) {
        self.shape = shape
        self.offset = offset
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        shape.path(in: rect).offsetBy(dx: offset.width, dy: offset.height)
    }

    @available(OpenSwiftUI_v3_0, *)
    nonisolated public static var role: ShapeRole { Content.role }

    @available(OpenSwiftUI_v5_0, *)
    nonisolated public var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    public typealias AnimatableData = AnimatablePair<Content.AnimatableData, CGSize.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(shape.animatableData, offset.animatableData) }
        set {
            shape.animatableData = newValue.first
            offset.animatableData = newValue.second
        }
    }
}

@available(OpenSwiftUI_v1_0, *)
extension OffsetShape: InsettableShape where Content: InsettableShape {
    @inlinable
    nonisolated public func inset(by amount: CGFloat) -> OffsetShape<Content.InsetShape> {
        shape.inset(by: amount).offset(offset)
    }
}

// MARK: - RotatedShape

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct RotatedShape<Content>: Shape where Content: Shape {
    public var shape: Content
    public var angle: Angle
    public var anchor: UnitPoint

    @inlinable
    public init(shape: Content, angle: Angle, anchor: UnitPoint = .center) {
        self.shape = shape
        self.angle = angle
        self.anchor = anchor
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        let p = shape.path(in: rect)
        let ax = rect.origin.x + anchor.x * rect.size.width
        let ay = rect.origin.y + anchor.y * rect.size.height
        let t = CGAffineTransform(translationX: ax, y: ay)
            .rotated(by: CGFloat(angle.radians))
            .translatedBy(x: -ax, y: -ay)
        return p.applying(t)
    }

    @available(OpenSwiftUI_v3_0, *)
    nonisolated public static var role: ShapeRole { Content.role }

    @available(OpenSwiftUI_v5_0, *)
    nonisolated public var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    public typealias AnimatableData = AnimatablePair<Content.AnimatableData, AnimatablePair<Angle.AnimatableData, UnitPoint.AnimatableData>>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(shape.animatableData, AnimatablePair(angle.animatableData, anchor.animatableData)) }
        set {
            shape.animatableData = newValue.first
            angle.animatableData = newValue.second.first
            anchor.animatableData = newValue.second.second
        }
    }
}

@available(OpenSwiftUI_v1_0, *)
extension RotatedShape: InsettableShape where Content: InsettableShape {
    @inlinable
    nonisolated public func inset(by amount: CGFloat) -> RotatedShape<Content.InsetShape> {
        shape.inset(by: amount).rotation(angle, anchor: anchor)
    }
}

// MARK: - ScaledShape

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct ScaledShape<Content>: Shape where Content: Shape {
    public var shape: Content
    public var scale: CGSize
    public var anchor: UnitPoint

    @inlinable
    public init(shape: Content, scale: CGSize, anchor: UnitPoint = .center) {
        self.shape = shape
        self.scale = scale
        self.anchor = anchor
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        let p = shape.path(in: rect)
        let ax = rect.origin.x + anchor.x * rect.size.width
        let ay = rect.origin.y + anchor.y * rect.size.height
        let t = CGAffineTransform(translationX: ax, y: ay)
            .scaledBy(x: scale.width, y: scale.height)
            .translatedBy(x: -ax, y: -ay)
        return p.applying(t)
    }

    @available(OpenSwiftUI_v3_0, *)
    nonisolated public static var role: ShapeRole { Content.role }

    @available(OpenSwiftUI_v5_0, *)
    nonisolated public var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    public typealias AnimatableData = AnimatablePair<Content.AnimatableData, AnimatablePair<CGSize.AnimatableData, UnitPoint.AnimatableData>>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(shape.animatableData, AnimatablePair(scale.animatableData, anchor.animatableData)) }
        set {
            shape.animatableData = newValue.first
            scale.animatableData = newValue.second.first
            anchor.animatableData = newValue.second.second
        }
    }
}

// MARK: - TransformedShape

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct TransformedShape<Content>: Shape where Content: Shape {
    public var shape: Content
    public var transform: CGAffineTransform

    @inlinable
    public init(shape: Content, transform: CGAffineTransform) {
        self.shape = shape
        self.transform = transform
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        shape.path(in: rect).applying(transform)
    }

    @available(OpenSwiftUI_v3_0, *)
    nonisolated public static var role: ShapeRole { Content.role }

    @available(OpenSwiftUI_v5_0, *)
    nonisolated public var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    public typealias AnimatableData = Content.AnimatableData

    nonisolated public var animatableData: AnimatableData {
        get { shape.animatableData }
        set { shape.animatableData = newValue }
    }
}

// MARK: - _SizedShape

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _SizedShape<S>: Shape where S: Shape {
    public var shape: S
    public var size: CGSize

    @inlinable
    public init(shape: S, size: CGSize) {
        self.shape = shape
        self.size = size
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        shape.path(in: CGRect(origin: rect.origin, size: size))
    }

    @available(OpenSwiftUI_v3_0, *)
    nonisolated public static var role: ShapeRole { S.role }

    @available(OpenSwiftUI_v5_0, *)
    nonisolated public var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    public typealias AnimatableData = AnimatablePair<S.AnimatableData, CGSize.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(shape.animatableData, size.animatableData) }
        set {
            shape.animatableData = newValue.first
            size.animatableData = newValue.second
        }
    }
}

/// `size(_:anchor:)`: a forma com o tamanho dado, posicionada no retângulo pelo ponto de âncora.
@available(OpenSwiftUI_v5_0, *)
private struct MOSAnchoredSizedShape<S: Shape>: Shape {
    var shape: S
    var size: CGSize
    var anchor: UnitPoint

    func path(in rect: CGRect) -> Path {
        let origin = CGPoint(
            x: rect.origin.x + (rect.size.width - size.width) * anchor.x,
            y: rect.origin.y + (rect.size.height - size.height) * anchor.y
        )
        return shape.path(in: CGRect(origin: origin, size: size))
    }

    static var role: ShapeRole { S.role }

    var layoutDirectionBehavior: LayoutDirectionBehavior { shape.layoutDirectionBehavior }

    var animatableData: AnimatablePair<S.AnimatableData, AnimatablePair<CGSize.AnimatableData, UnitPoint.AnimatableData>> {
        get { AnimatablePair(shape.animatableData, AnimatablePair(size.animatableData, anchor.animatableData)) }
        set {
            shape.animatableData = newValue.first
            size.animatableData = newValue.second.first
            anchor.animatableData = newValue.second.second
        }
    }
}

// MARK: - Shape + transformações

@available(OpenSwiftUI_v1_0, *)
extension Shape {
    @inlinable
    nonisolated public func offset(_ offset: CGSize) -> OffsetShape<Self> {
        OffsetShape(shape: self, offset: offset)
    }

    @inlinable
    nonisolated public func offset(_ offset: CGPoint) -> OffsetShape<Self> {
        OffsetShape(shape: self, offset: CGSize(width: offset.x, height: offset.y))
    }

    @inlinable
    nonisolated public func offset(x: CGFloat = 0, y: CGFloat = 0) -> OffsetShape<Self> {
        OffsetShape(shape: self, offset: .init(width: x, height: y))
    }

    @inlinable
    nonisolated public func scale(x: CGFloat = 1, y: CGFloat = 1, anchor: UnitPoint = .center) -> ScaledShape<Self> {
        ScaledShape(shape: self, scale: CGSize(width: x, height: y), anchor: anchor)
    }

    @inlinable
    nonisolated public func scale(_ scale: CGFloat, anchor: UnitPoint = .center) -> ScaledShape<Self> {
        self.scale(x: scale, y: scale, anchor: anchor)
    }

    @inlinable
    nonisolated public func rotation(_ angle: Angle, anchor: UnitPoint = .center) -> RotatedShape<Self> {
        RotatedShape(shape: self, angle: angle, anchor: anchor)
    }

    @inlinable
    nonisolated public func transform(_ transform: CGAffineTransform) -> TransformedShape<Self> {
        TransformedShape(shape: self, transform: transform)
    }
}

@available(OpenSwiftUI_v1_0, *)
extension Shape {
    @inlinable
    nonisolated public func size(_ size: CGSize) -> some Shape {
        _SizedShape(shape: self, size: size)
    }

    @inlinable
    nonisolated public func size(width: CGFloat, height: CGFloat) -> some Shape {
        size(.init(width: width, height: height))
    }
}

@available(OpenSwiftUI_v5_0, *)
extension Shape {
    nonisolated public func size(_ size: CGSize, anchor: UnitPoint) -> some Shape {
        MOSAnchoredSizedShape(shape: self, size: size, anchor: anchor)
    }

    nonisolated public func size(width: CGFloat, height: CGFloat, anchor: UnitPoint) -> some Shape {
        MOSAnchoredSizedShape(shape: self, size: CGSize(width: width, height: height), anchor: anchor)
    }
}
