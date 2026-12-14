// USDKit (onda 10, parte B): USDValue.Vec2/3/4 em d (Double), f (Float), i (Int32) e h (Float16, só arm64).
// O armazenamento é o do GfVec: os componentes em ordem, sem preenchimento. A descrição segue o operator<< do Gf:
// "(1, 2.5, 3)". Gerado a partir das assinaturas do USDKit.swiftinterface.

import Foundation

extension USDValue {
    @frozen public struct Vec3d: Sendable {
        internal var _storage: InlineArray<3, Double>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Double, _ y: Double, _ z: Double) { _storage = [x, y, z] }
        public init(_ simd: SIMD3<Double>) { _storage = [simd[0], simd[1], simd[2]] }
        public var x: Double {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Double {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Double {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var simd: SIMD3<Double> { SIMD3(_storage[0], _storage[1], _storage[2]) }
        public subscript(index: Int) -> Double {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec3d: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: Double...) {
        precondition(elements.count == 3, "USDValue.Vec3d: o literal precisa de 3 componentes")
        self.init(elements[0], elements[1], elements[2])
    }
}

extension USDValue.Vec3d: Equatable {
    public static func == (lhs: USDValue.Vec3d, rhs: USDValue.Vec3d) -> Bool {
        for i in 0..<3 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec3d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<3 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec3d: BitwiseCopyable {}

extension USDValue.Vec3d: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2])]) }
}

extension USDValue {
    @frozen public struct Vec3f: Sendable {
        internal var _storage: InlineArray<3, Float>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float, _ y: Float, _ z: Float) { _storage = [x, y, z] }
        public init(_ simd: SIMD3<Float>) { _storage = [simd[0], simd[1], simd[2]] }
        public var x: Float {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Float {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var simd: SIMD3<Float> { SIMD3(_storage[0], _storage[1], _storage[2]) }
        public subscript(index: Int) -> Float {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec3f: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: Float...) {
        precondition(elements.count == 3, "USDValue.Vec3f: o literal precisa de 3 componentes")
        self.init(elements[0], elements[1], elements[2])
    }
}

extension USDValue.Vec3f: Equatable {
    public static func == (lhs: USDValue.Vec3f, rhs: USDValue.Vec3f) -> Bool {
        for i in 0..<3 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec3f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<3 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec3f: BitwiseCopyable {}

extension USDValue.Vec3f: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2])]) }
}

extension USDValue {
    @frozen public struct Vec3i: Sendable {
        internal var _storage: InlineArray<3, Int32>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Int, _ y: Int, _ z: Int) {
            _storage = [Int32(truncatingIfNeeded: x), Int32(truncatingIfNeeded: y), Int32(truncatingIfNeeded: z)]
        }
        @_disfavoredOverload public init(_ x: Int32, _ y: Int32, _ z: Int32) { _storage = [x, y, z] }
        public init(_ simd: SIMD3<Int32>) { _storage = [simd[0], simd[1], simd[2]] }
        public var x: Int32 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Int32 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Int32 {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var simd: SIMD3<Int32> { SIMD3(_storage[0], _storage[1], _storage[2]) }
        public subscript(index: Int) -> Int32 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec3i: Equatable {
    public static func == (lhs: USDValue.Vec3i, rhs: USDValue.Vec3i) -> Bool {
        for i in 0..<3 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec3i: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<3 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec3i: BitwiseCopyable {}

extension USDValue.Vec3i: CustomStringConvertible {
    public var description: String { _MOSV.tupla([String(_storage[0]), String(_storage[1]), String(_storage[2])]) }
}

extension USDValue {
    @frozen public struct Vec2d: Sendable {
        internal var _storage: InlineArray<2, Double>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Double, _ y: Double) { _storage = [x, y] }
        public init(_ simd: SIMD2<Double>) { _storage = [simd[0], simd[1]] }
        public var x: Double {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Double {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var simd: SIMD2<Double> { SIMD2(_storage[0], _storage[1]) }
        public subscript(index: Int) -> Double {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec2d: Equatable {
    public static func == (lhs: USDValue.Vec2d, rhs: USDValue.Vec2d) -> Bool {
        for i in 0..<2 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec2d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<2 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec2d: BitwiseCopyable {}

extension USDValue.Vec2d: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1])]) }
}

extension USDValue {
    @frozen public struct Vec2f: Sendable {
        internal var _storage: InlineArray<2, Float>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float, _ y: Float) { _storage = [x, y] }
        public init(_ simd: SIMD2<Float>) { _storage = [simd[0], simd[1]] }
        public var x: Float {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var simd: SIMD2<Float> { SIMD2(_storage[0], _storage[1]) }
        public subscript(index: Int) -> Float {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec2f: Equatable {
    public static func == (lhs: USDValue.Vec2f, rhs: USDValue.Vec2f) -> Bool {
        for i in 0..<2 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec2f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<2 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec2f: BitwiseCopyable {}

extension USDValue.Vec2f: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1])]) }
}

extension USDValue {
    @frozen public struct Vec2i: Sendable {
        internal var _storage: InlineArray<2, Int32>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Int, _ y: Int) {
            _storage = [Int32(truncatingIfNeeded: x), Int32(truncatingIfNeeded: y)]
        }
        @_disfavoredOverload public init(_ x: Int32, _ y: Int32) { _storage = [x, y] }
        public init(_ simd: SIMD2<Int32>) { _storage = [simd[0], simd[1]] }
        public var x: Int32 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Int32 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var simd: SIMD2<Int32> { SIMD2(_storage[0], _storage[1]) }
        public subscript(index: Int) -> Int32 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec2i: Equatable {
    public static func == (lhs: USDValue.Vec2i, rhs: USDValue.Vec2i) -> Bool {
        for i in 0..<2 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec2i: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<2 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec2i: BitwiseCopyable {}

extension USDValue.Vec2i: CustomStringConvertible {
    public var description: String { _MOSV.tupla([String(_storage[0]), String(_storage[1])]) }
}

extension USDValue {
    @frozen public struct Vec4d: Sendable {
        internal var _storage: InlineArray<4, Double>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Double, _ y: Double, _ z: Double, _ w: Double) { _storage = [x, y, z, w] }
        public init(_ simd: SIMD4<Double>) { _storage = [simd[0], simd[1], simd[2], simd[3]] }
        public var x: Double {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Double {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Double {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var w: Double {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var simd: SIMD4<Double> { SIMD4(_storage[0], _storage[1], _storage[2], _storage[3]) }
        public subscript(index: Int) -> Double {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec4d: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: Double...) {
        precondition(elements.count == 4, "USDValue.Vec4d: o literal precisa de 4 componentes")
        self.init(elements[0], elements[1], elements[2], elements[3])
    }
}

extension USDValue.Vec4d: Equatable {
    public static func == (lhs: USDValue.Vec4d, rhs: USDValue.Vec4d) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec4d: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec4d: BitwiseCopyable {}

extension USDValue.Vec4d: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2]), _MOSV.numero(_storage[3])]) }
}

extension USDValue {
    @frozen public struct Vec4f: Sendable {
        internal var _storage: InlineArray<4, Float>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float, _ y: Float, _ z: Float, _ w: Float) { _storage = [x, y, z, w] }
        public init(_ simd: SIMD4<Float>) { _storage = [simd[0], simd[1], simd[2], simd[3]] }
        public var x: Float {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Float {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var w: Float {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var simd: SIMD4<Float> { SIMD4(_storage[0], _storage[1], _storage[2], _storage[3]) }
        public subscript(index: Int) -> Float {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec4f: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: Float...) {
        precondition(elements.count == 4, "USDValue.Vec4f: o literal precisa de 4 componentes")
        self.init(elements[0], elements[1], elements[2], elements[3])
    }
}

extension USDValue.Vec4f: Equatable {
    public static func == (lhs: USDValue.Vec4f, rhs: USDValue.Vec4f) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec4f: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec4f: BitwiseCopyable {}

extension USDValue.Vec4f: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(_storage[0]), _MOSV.numero(_storage[1]), _MOSV.numero(_storage[2]), _MOSV.numero(_storage[3])]) }
}

extension USDValue {
    @frozen public struct Vec4i: Sendable {
        internal var _storage: InlineArray<4, Int32>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Int, _ y: Int, _ z: Int, _ w: Int) {
            _storage = [Int32(truncatingIfNeeded: x), Int32(truncatingIfNeeded: y), Int32(truncatingIfNeeded: z), Int32(truncatingIfNeeded: w)]
        }
        @_disfavoredOverload public init(_ x: Int32, _ y: Int32, _ z: Int32, _ w: Int32) { _storage = [x, y, z, w] }
        public init(_ simd: SIMD4<Int32>) { _storage = [simd[0], simd[1], simd[2], simd[3]] }
        public var x: Int32 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Int32 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Int32 {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var w: Int32 {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var simd: SIMD4<Int32> { SIMD4(_storage[0], _storage[1], _storage[2], _storage[3]) }
        public subscript(index: Int) -> Int32 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec4i: Equatable {
    public static func == (lhs: USDValue.Vec4i, rhs: USDValue.Vec4i) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec4i: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(_storage[i]) }
    }
}

extension USDValue.Vec4i: BitwiseCopyable {}

extension USDValue.Vec4i: CustomStringConvertible {
    public var description: String { _MOSV.tupla([String(_storage[0]), String(_storage[1]), String(_storage[2]), String(_storage[3])]) }
}

#if arch(arm64)
extension USDValue {
    @frozen public struct Vec2h: Sendable {
        internal var _storage: InlineArray<2, Float16>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float16, _ y: Float16) { _storage = [x, y] }
        public var x: Float16 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float16 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var simd: SIMD2<Float16> { SIMD2(_storage[0], _storage[1]) }
        public subscript(index: Int) -> Float16 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec2h: Equatable {
    public static func == (lhs: USDValue.Vec2h, rhs: USDValue.Vec2h) -> Bool {
        for i in 0..<2 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec2h: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<2 { hasher.combine(Float(_storage[i])) }
    }
}

extension USDValue.Vec2h: BitwiseCopyable {}

extension USDValue.Vec2h: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(Float(_storage[0])), _MOSV.numero(Float(_storage[1]))]) }
}
#endif

#if arch(arm64)
extension USDValue {
    @frozen public struct Vec3h: Sendable {
        internal var _storage: InlineArray<3, Float16>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float16, _ y: Float16, _ z: Float16) { _storage = [x, y, z] }
        public var x: Float16 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float16 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Float16 {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var simd: SIMD3<Float16> { SIMD3(_storage[0], _storage[1], _storage[2]) }
        public subscript(index: Int) -> Float16 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec3h: Equatable {
    public static func == (lhs: USDValue.Vec3h, rhs: USDValue.Vec3h) -> Bool {
        for i in 0..<3 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec3h: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<3 { hasher.combine(Float(_storage[i])) }
    }
}

extension USDValue.Vec3h: BitwiseCopyable {}

extension USDValue.Vec3h: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(Float(_storage[0])), _MOSV.numero(Float(_storage[1])), _MOSV.numero(Float(_storage[2]))]) }
}
#endif

#if arch(arm64)
extension USDValue {
    @frozen public struct Vec4h: Sendable {
        internal var _storage: InlineArray<4, Float16>

        public init() { _storage = InlineArray(repeating: 0) }
        public init(_ x: Float16, _ y: Float16, _ z: Float16, _ w: Float16) { _storage = [x, y, z, w] }
        public var x: Float16 {
            get { _storage[0] }
            set { _storage[0] = newValue }
        }
        public var y: Float16 {
            get { _storage[1] }
            set { _storage[1] = newValue }
        }
        public var z: Float16 {
            get { _storage[2] }
            set { _storage[2] = newValue }
        }
        public var w: Float16 {
            get { _storage[3] }
            set { _storage[3] = newValue }
        }
        public var simd: SIMD4<Float16> { SIMD4(_storage[0], _storage[1], _storage[2], _storage[3]) }
        public subscript(index: Int) -> Float16 {
            get { _storage[index] }
            set { _storage[index] = newValue }
        }
    }
}

extension USDValue.Vec4h: Equatable {
    public static func == (lhs: USDValue.Vec4h, rhs: USDValue.Vec4h) -> Bool {
        for i in 0..<4 where lhs._storage[i] != rhs._storage[i] { return false }
        return true
    }
}

extension USDValue.Vec4h: Hashable {
    public func hash(into hasher: inout Hasher) {
        for i in 0..<4 { hasher.combine(Float(_storage[i])) }
    }
}

extension USDValue.Vec4h: BitwiseCopyable {}

extension USDValue.Vec4h: CustomStringConvertible {
    public var description: String { _MOSV.tupla([_MOSV.numero(Float(_storage[0])), _MOSV.numero(Float(_storage[1])), _MOSV.numero(Float(_storage[2])), _MOSV.numero(Float(_storage[3]))]) }
}
#endif

extension USDValue.Vec3d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec3d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec3d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec3d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec3d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec3d>, at index: Int) -> USDValue.Vec3d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec3d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec3d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec3d>?) -> USDArray<USDValue.Vec3d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec3d>?) -> USDArray<USDValue.Vec3d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double3.array }
}

extension USDValue.Vec3d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec3d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec3d?) -> USDValue.Vec3d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec3d?) -> USDValue.Vec3d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double3 }
}

extension USDValue.Vec3d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec3d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec3d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec3d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec3d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec3d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec3d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec3d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec3d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec3f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec3f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec3f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec3f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec3f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec3f>, at index: Int) -> USDValue.Vec3f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec3f>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec3f>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3f>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec3f>?) -> USDArray<USDValue.Vec3f> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3f>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec3f>?) -> USDArray<USDValue.Vec3f> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3f>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float3.array }
}

extension USDValue.Vec3f: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec3f? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec3f?) -> USDValue.Vec3f {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec3f?) -> USDValue.Vec3f {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float3 }
}

extension USDValue.Vec3f: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec3f? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec3f) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec3f? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec3f) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec3f? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec3f) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec3f? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec3f) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec3i: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec3i {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec3i> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec3i>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec3i>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec3i>, at index: Int) -> USDValue.Vec3i {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec3i>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec3i>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3i>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec3i>?) -> USDArray<USDValue.Vec3i> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3i>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec3i>?) -> USDArray<USDValue.Vec3i> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3i>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int3.array }
}

extension USDValue.Vec3i: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec3i? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec3i?) -> USDValue.Vec3i {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec3i?) -> USDValue.Vec3i {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int3 }
}

extension USDValue.Vec3i: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec3i? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec3i) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec3i? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec3i) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec3i? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec3i) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec3i? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec3i) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec2d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec2d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec2d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec2d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec2d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec2d>, at index: Int) -> USDValue.Vec2d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec2d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec2d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec2d>?) -> USDArray<USDValue.Vec2d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec2d>?) -> USDArray<USDValue.Vec2d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double2.array }
}

extension USDValue.Vec2d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec2d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec2d?) -> USDValue.Vec2d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec2d?) -> USDValue.Vec2d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double2 }
}

extension USDValue.Vec2d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec2d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec2d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec2d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec2d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec2d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec2d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec2d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec2d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec2f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec2f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec2f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec2f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec2f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec2f>, at index: Int) -> USDValue.Vec2f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec2f>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec2f>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2f>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec2f>?) -> USDArray<USDValue.Vec2f> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2f>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec2f>?) -> USDArray<USDValue.Vec2f> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2f>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float2.array }
}

extension USDValue.Vec2f: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec2f? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec2f?) -> USDValue.Vec2f {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec2f?) -> USDValue.Vec2f {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float2 }
}

extension USDValue.Vec2f: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec2f? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec2f) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec2f? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec2f) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec2f? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec2f) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec2f? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec2f) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec2i: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec2i {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec2i> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec2i>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec2i>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec2i>, at index: Int) -> USDValue.Vec2i {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec2i>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec2i>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2i>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec2i>?) -> USDArray<USDValue.Vec2i> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2i>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec2i>?) -> USDArray<USDValue.Vec2i> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2i>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int2.array }
}

extension USDValue.Vec2i: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec2i? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec2i?) -> USDValue.Vec2i {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec2i?) -> USDValue.Vec2i {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int2 }
}

extension USDValue.Vec2i: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec2i? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec2i) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec2i? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec2i) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec2i? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec2i) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec2i? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec2i) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec4d: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec4d {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec4d> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec4d>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec4d>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec4d>, at index: Int) -> USDValue.Vec4d {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec4d>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec4d>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4d>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec4d>?) -> USDArray<USDValue.Vec4d> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4d>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec4d>?) -> USDArray<USDValue.Vec4d> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4d>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double4.array }
}

extension USDValue.Vec4d: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec4d? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec4d?) -> USDValue.Vec4d {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec4d?) -> USDValue.Vec4d {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double4 }
}

extension USDValue.Vec4d: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec4d? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec4d) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec4d? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec4d) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec4d? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec4d) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec4d? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec4d) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec4f: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec4f {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec4f> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec4f>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec4f>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec4f>, at index: Int) -> USDValue.Vec4f {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec4f>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec4f>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4f>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec4f>?) -> USDArray<USDValue.Vec4f> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4f>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec4f>?) -> USDArray<USDValue.Vec4f> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4f>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float4.array }
}

extension USDValue.Vec4f: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec4f? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec4f?) -> USDValue.Vec4f {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec4f?) -> USDValue.Vec4f {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float4 }
}

extension USDValue.Vec4f: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec4f? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec4f) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec4f? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec4f) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec4f? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec4f) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec4f? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec4f) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDValue.Vec4i: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec4i {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec4i> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec4i>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec4i>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec4i>, at index: Int) -> USDValue.Vec4i {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec4i>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec4i>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4i>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec4i>?) -> USDArray<USDValue.Vec4i> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4i>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec4i>?) -> USDArray<USDValue.Vec4i> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4i>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int4.array }
}

extension USDValue.Vec4i: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec4i? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec4i?) -> USDValue.Vec4i {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec4i?) -> USDValue.Vec4i {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int4 }
}

extension USDValue.Vec4i: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec4i? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec4i) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec4i? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec4i) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec4i? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec4i) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec4i? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec4i) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

#if arch(arm64)
extension USDValue.Vec2h: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec2h {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec2h> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec2h>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec2h>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec2h>, at index: Int) -> USDValue.Vec2h {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec2h>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec2h>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2h>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec2h>?) -> USDArray<USDValue.Vec2h> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2h>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec2h>?) -> USDArray<USDValue.Vec2h> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec2h>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half2.array }
}
#endif

#if arch(arm64)
extension USDValue.Vec2h: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec2h? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec2h?) -> USDValue.Vec2h {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec2h?) -> USDValue.Vec2h {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half2 }
}
#endif

#if arch(arm64)
extension USDValue.Vec2h: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec2h? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec2h) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec2h? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec2h) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec2h? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec2h) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec2h? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec2h) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}
#endif

#if arch(arm64)
extension USDValue.Vec3h: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec3h {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec3h> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec3h>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec3h>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec3h>, at index: Int) -> USDValue.Vec3h {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec3h>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec3h>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3h>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec3h>?) -> USDArray<USDValue.Vec3h> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3h>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec3h>?) -> USDArray<USDValue.Vec3h> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec3h>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half3.array }
}
#endif

#if arch(arm64)
extension USDValue.Vec3h: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec3h? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec3h?) -> USDValue.Vec3h {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec3h?) -> USDValue.Vec3h {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half3 }
}
#endif

#if arch(arm64)
extension USDValue.Vec3h: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec3h? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec3h) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec3h? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec3h) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec3h? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec3h) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec3h? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec3h) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}
#endif

#if arch(arm64)
extension USDValue.Vec4h: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDValue.Vec4h {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDValue.Vec4h> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDValue.Vec4h>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDValue.Vec4h>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDValue.Vec4h>, at index: Int) -> USDValue.Vec4h {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDValue.Vec4h>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDValue.Vec4h>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4h>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDValue.Vec4h>?) -> USDArray<USDValue.Vec4h> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4h>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDValue.Vec4h>?) -> USDArray<USDValue.Vec4h> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDValue.Vec4h>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half4.array }
}
#endif

#if arch(arm64)
extension USDValue.Vec4h: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDValue.Vec4h? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDValue.Vec4h?) -> USDValue.Vec4h {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDValue.Vec4h?) -> USDValue.Vec4h {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half4 }
}
#endif

#if arch(arm64)
extension USDValue.Vec4h: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDValue.Vec4h? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDValue.Vec4h) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDValue.Vec4h? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDValue.Vec4h) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDValue.Vec4h? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDValue.Vec4h) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDValue.Vec4h? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDValue.Vec4h) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}
#endif

extension USDValue.Vec3d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "double3" }
}

extension USDValue.Vec3f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "float3" }
}

extension USDValue.Vec3i: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "int3" }
}

extension USDValue.Vec2d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "double2" }
}

extension USDValue.Vec2f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "float2" }
}

extension USDValue.Vec2i: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "int2" }
}

extension USDValue.Vec4d: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "double4" }
}

extension USDValue.Vec4f: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "float4" }
}

extension USDValue.Vec4i: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "int4" }
}

#if arch(arm64)
extension USDValue.Vec2h: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "half2" }
}
#endif

#if arch(arm64)
extension USDValue.Vec3h: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "half3" }
}
#endif

#if arch(arm64)
extension USDValue.Vec4h: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { Self() }
    static var _mosNomeUSD: String { "half4" }
}
#endif
