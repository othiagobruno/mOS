// mOS — overlay Swift do CoreGraphics (onda 5 da cobertura do SDK): conformidades e membros da geometria que o
// .swiftinterface do SDK declara e que o overlay ainda não tinha. Mirror e quick look de CGPoint/CGSize/CGRect,
// dictionaryRepresentation e init?(dictionaryRepresentation:), Codable de CGVector e CGAffineTransform, Hashable de
// CGAffineTransform, debugDescription de CGVector e os x/y indisponíveis de CGRect. Os formatos (contêiner sem
// chave, a ordem dos campos, os filhos do Mirror) são os do overlay da Apple.

extension CGPoint {
    @_alwaysEmitIntoClient public var dictionaryRepresentation: CFDictionary { CGPointCreateDictionaryRepresentation(self).takeRetainedValue() }
    public init?(dictionaryRepresentation dict: CFDictionary) {
        var p = CGPoint()
        guard CGPointMakeWithDictionaryRepresentation(dict, &p) else { return nil }
        self = p
    }
}

extension CGSize {
    @_alwaysEmitIntoClient public var dictionaryRepresentation: CFDictionary { CGSizeCreateDictionaryRepresentation(self).takeRetainedValue() }
    public init?(dictionaryRepresentation dict: CFDictionary) {
        var s = CGSize()
        guard CGSizeMakeWithDictionaryRepresentation(dict, &s) else { return nil }
        self = s
    }
}

extension CGRect {
    @_alwaysEmitIntoClient public var dictionaryRepresentation: CFDictionary { CGRectCreateDictionaryRepresentation(self).takeRetainedValue() }
    @available(*, unavailable, renamed: "minX")
    public var x: CGFloat { CGRectGetMinX(self) }
    @available(*, unavailable, renamed: "minY")
    public var y: CGFloat { CGRectGetMinY(self) }
}

extension CGPoint: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["x": x, "y": y], displayStyle: .`struct`) }
}
extension CGPoint: _CustomPlaygroundQuickLookable {
    @available(*, deprecated, message: "CGPoint.customPlaygroundQuickLook will be removed in a future Swift version")
    public var customPlaygroundQuickLook: PlaygroundQuickLook { .point(Double(x), Double(y)) }
}

extension CGSize: CustomReflectable {
    public var customMirror: Mirror {
        Mirror(self, children: ["width": width, "height": height], displayStyle: .`struct`)
    }
}
extension CGSize: _CustomPlaygroundQuickLookable {
    @available(*, deprecated, message: "CGSize.customPlaygroundQuickLook will be removed in a future Swift version")
    public var customPlaygroundQuickLook: PlaygroundQuickLook { .size(Double(width), Double(height)) }
}

extension CGRect: CustomReflectable {
    public var customMirror: Mirror {
        Mirror(self, children: ["origin": origin, "size": size], displayStyle: .`struct`)
    }
}
extension CGRect: _CustomPlaygroundQuickLookable {
    @available(*, deprecated, message: "CGRect.customPlaygroundQuickLook will be removed in a future Swift version")
    public var customPlaygroundQuickLook: PlaygroundQuickLook {
        .rectangle(Double(origin.x), Double(origin.y), Double(size.width), Double(size.height))
    }
}

extension CGVector: CustomDebugStringConvertible {
    public var debugDescription: String { "(\(dx), \(dy))" }
}

extension CGVector: Codable {
    public init(from decoder: Decoder) throws {
        var c = try decoder.unkeyedContainer()
        self.init(dx: try c.decode(CGFloat.self), dy: try c.decode(CGFloat.self))
    }
    public func encode(to encoder: Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(dx)
        try c.encode(dy)
    }
}

extension CGAffineTransform: Codable {
    public init(from decoder: Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let a = try c.decode(CGFloat.self)
        let b = try c.decode(CGFloat.self)
        let cc = try c.decode(CGFloat.self)
        let d = try c.decode(CGFloat.self)
        let tx = try c.decode(CGFloat.self)
        let ty = try c.decode(CGFloat.self)
        self.init(a: a, b: b, c: cc, d: d, tx: tx, ty: ty)
    }
    public func encode(to encoder: Encoder) throws {
        var c = encoder.unkeyedContainer()
        try c.encode(a)
        try c.encode(b)
        try c.encode(self.c)
        try c.encode(d)
        try c.encode(tx)
        try c.encode(ty)
    }
}

extension CGAffineTransform {
    @_alwaysEmitIntoClient public func hash(into hasher: inout Hasher) {
        hasher.combine(a)
        hasher.combine(b)
        hasher.combine(c)
        hasher.combine(d)
        hasher.combine(tx)
        hasher.combine(ty)
    }
    @_alwaysEmitIntoClient public var hashValue: Int {
        var hasher = Hasher()
        hash(into: &hasher)
        return hasher.finalize()
    }
}
extension CGAffineTransform: Hashable {}
