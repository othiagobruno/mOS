// USDKit (onda 10, parte B): conformidades dos tipos escalares do Swift aos protocolos de valor do USD.
// Gerado a partir das assinaturas do USDKit.swiftinterface; os corpos usam o armazenamento comum de _MOSV
// (USDKitOnda10BValor.swift). Float16 só existe no arm64 (no x86_64 do macOS o Swift não tem Float16).

import Foundation

extension Bool: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Bool {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Bool> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Bool>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Bool>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Bool>, at index: Int) -> Bool {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Bool>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Bool>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Bool>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Bool>?) -> USDArray<Bool> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Bool>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Bool>?) -> USDArray<Bool> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Bool>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.bool.array }
}

extension Bool: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Bool?) -> Bool {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Bool?) -> Bool {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.bool }
}

extension Bool: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Bool? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Bool) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Bool? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Bool) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Bool? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Bool) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Bool? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Bool) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Int: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Int {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Int> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Int>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Int>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Int>, at index: Int) -> Int {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Int>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Int>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Int>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Int>?) -> USDArray<Int> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Int>?) -> USDArray<Int> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int64.array }
}

extension Int: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Int? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Int?) -> Int {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Int?) -> Int {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int64 }
}

extension Int: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Int? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Int) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Int? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Int) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Int? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Int) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Int? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Int) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Int32: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Int32 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Int32> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Int32>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Int32>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Int32>, at index: Int) -> Int32 {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Int32>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Int32>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Int32>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Int32>?) -> USDArray<Int32> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int32>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Int32>?) -> USDArray<Int32> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int32>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int32.array }
}

extension Int32: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Int32? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Int32?) -> Int32 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Int32?) -> Int32 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int32 }
}

extension Int32: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Int32? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Int32) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Int32? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Int32) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Int32? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Int32) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Int32? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Int32) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Int64: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Int64 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Int64> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Int64>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Int64>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Int64>, at index: Int) -> Int64 {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Int64>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Int64>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Int64>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Int64>?) -> USDArray<Int64> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int64>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Int64>?) -> USDArray<Int64> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Int64>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int64.array }
}

extension Int64: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Int64? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Int64?) -> Int64 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Int64?) -> Int64 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.int64 }
}

extension Int64: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Int64? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Int64) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Int64? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Int64) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Int64? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Int64) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Int64? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Int64) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension UInt: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> UInt {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<UInt> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<UInt>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<UInt>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<UInt>, at index: Int) -> UInt {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<UInt>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<UInt>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<UInt>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<UInt>?) -> USDArray<UInt> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<UInt>?) -> USDArray<UInt> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint64.array }
}

extension UInt: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> UInt? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: UInt?) -> UInt {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: UInt?) -> UInt {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint64 }
}

extension UInt: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> UInt? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: UInt) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> UInt? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: UInt) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> UInt? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: UInt) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> UInt? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: UInt) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension UInt32: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> UInt32 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<UInt32> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<UInt32>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<UInt32>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<UInt32>, at index: Int) -> UInt32 {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<UInt32>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<UInt32>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<UInt32>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<UInt32>?) -> USDArray<UInt32> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt32>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<UInt32>?) -> USDArray<UInt32> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt32>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint32.array }
}

extension UInt32: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> UInt32? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: UInt32?) -> UInt32 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: UInt32?) -> UInt32 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint32 }
}

extension UInt32: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> UInt32? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: UInt32) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> UInt32? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: UInt32) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> UInt32? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: UInt32) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> UInt32? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: UInt32) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension UInt64: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> UInt64 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<UInt64> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<UInt64>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<UInt64>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<UInt64>, at index: Int) -> UInt64 {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<UInt64>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<UInt64>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<UInt64>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<UInt64>?) -> USDArray<UInt64> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt64>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<UInt64>?) -> USDArray<UInt64> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<UInt64>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint64.array }
}

extension UInt64: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> UInt64? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: UInt64?) -> UInt64 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: UInt64?) -> UInt64 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uint64 }
}

extension UInt64: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> UInt64? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: UInt64) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> UInt64? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: UInt64) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> UInt64? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: UInt64) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> UInt64? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: UInt64) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Float: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Float {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Float> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Float>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Float>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Float>, at index: Int) -> Float {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Float>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Float>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Float>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Float>?) -> USDArray<Float> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Float>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Float>?) -> USDArray<Float> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Float>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float.array }
}

extension Float: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Float? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Float?) -> Float {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Float?) -> Float {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.float }
}

extension Float: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Float? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Float) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Float? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Float) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Float? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Float) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Float? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Float) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Double: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Double {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Double> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Double>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Double>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Double>, at index: Int) -> Double {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Double>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Double>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Double>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Double>?) -> USDArray<Double> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Double>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Double>?) -> USDArray<Double> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Double>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double.array }
}

extension Double: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Double? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Double?) -> Double {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Double?) -> Double {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.double }
}

extension Double: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Double? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Double) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Double? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Double) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Double? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Double) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Double? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Double) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension String: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> String {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<String> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<String>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<String>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<String>, at index: Int) -> String {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<String>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<String>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<String>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<String>?) -> USDArray<String> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<String>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<String>?) -> USDArray<String> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<String>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.string.array }
}

extension String: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> String? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: String?) -> String {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: String?) -> String {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.string }
}

extension String: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> String? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: String) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> String? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: String) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> String? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: String) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> String? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: String) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension USDToken: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> USDToken {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<USDToken> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<USDToken>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<USDToken>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<USDToken>, at index: Int) -> USDToken {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDToken>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDToken>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<USDToken>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDToken>?) -> USDArray<USDToken> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDToken>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDToken>?) -> USDArray<USDToken> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<USDToken>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.token.array }
}

extension USDToken: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDToken? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDToken?) -> USDToken {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDToken?) -> USDToken {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.token }
}

extension USDToken: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> USDToken? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: USDToken) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> USDToken? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: USDToken) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> USDToken? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: USDToken) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> USDToken? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: USDToken) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

extension Int8: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Int8 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<CChar> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<CChar>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<CChar>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<CChar>, at index: Int) -> CChar {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<CChar>) -> Int {
        array._mosElementos.count
    }
}

extension UInt8: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> UInt8 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<CUnsignedChar> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<CUnsignedChar>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<CUnsignedChar>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<CUnsignedChar>, at index: Int) -> CUnsignedChar {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<CUnsignedChar>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<CUnsignedChar>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<CUnsignedChar>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<CUnsignedChar>?) -> USDArray<CUnsignedChar> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<CUnsignedChar>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<CUnsignedChar>?) -> USDArray<CUnsignedChar> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<CUnsignedChar>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uchar.array }
}

extension UInt8: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> UInt8? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: UInt8?) -> UInt8 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: UInt8?) -> UInt8 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.uchar }
}

extension UInt8: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> UInt8? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: UInt8) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> UInt8? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: UInt8) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> UInt8? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: UInt8) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> UInt8? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: UInt8) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}

#if arch(arm64)
extension Float16: USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool {
        _MOSV.segura(value, Self.self)
    }
    public static func _get(_ value: USDValue) -> Float16 {
        _MOSV.obter(value)
    }
    public func _set() -> USDValue {
        _MOSV.empacotar(self)
    }
    public static func _makeArray() -> USDArray<Float16> {
        USDArray(_mosElementos: [])
    }
    public func _appendTo(_ array: inout USDArray<Float16>) {
        array._mosElementos.append(self)
    }
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Float16>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }
    public static func _getElement(from array: USDArray<Float16>, at index: Int) -> Float16 {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<Float16>) -> Int {
        array._mosElementos.count
    }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Float16>? {
        _MOSV.lerArray(attribute, time)
    }
    public static func _writeArray(_ array: USDArray<Float16>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Float16>?) -> USDArray<Float16> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Float16>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Float16>?) -> USDArray<Float16> {
        _MOSV.lerArray(spec, name, defaultValue)
    }
    public static func _writeArray(_ array: USDArray<Float16>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half.array }
}
#endif

#if arch(arm64)
extension Float16: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Float16? {
        _MOSV.ler(attribute, time)
    }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        _MOSV.gravar(self, attribute, time)
    }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Float16?) -> Float16 {
        _MOSV.ler(layer, path, fieldName, defaultValue)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Float16?) -> Float16 {
        _MOSV.ler(spec, name, defaultValue)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravar(self, spec, name)
    }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravar(self, layer, path, fieldName)
    }
    public static var valueType: USDPrim.Attribute.ValueType { USDPrim.Attribute.ValueType.half }
}
#endif

#if arch(arm64)
extension Float16: USDStage.Object.MetadataValue {
    public static func _get(object: USDStage.Object, key: USDToken) -> Float16? {
        _MOSV.meta(object, key, nil)
    }
    public static func _set(object: USDStage.Object, key: USDToken, value: Float16) -> Bool {
        _MOSV.definirMeta(object, key, nil, value)
    }
    public static func _get(stage: USDStage, key: USDToken) -> Float16? {
        _MOSV.meta(stage, key, nil)
    }
    public static func _set(stage: USDStage, key: USDToken, value: Float16) -> Bool {
        _MOSV.definirMeta(stage, key, nil, value)
    }
    public static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Float16? {
        _MOSV.meta(object, key, keyPath)
    }
    public static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Float16) -> Bool {
        _MOSV.definirMeta(object, key, keyPath, value)
    }
    public static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Float16? {
        _MOSV.meta(stage, key, keyPath)
    }
    public static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Float16) -> Bool {
        _MOSV.definirMeta(stage, key, keyPath, value)
    }
}
#endif

extension Bool: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { false }
    static var _mosNomeUSD: String { "bool" }
}

extension Int: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "int64" }
}

extension Int32: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "int" }
}

extension Int64: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "int64" }
}

extension UInt: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "uint64" }
}

extension UInt32: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "uint" }
}

extension UInt64: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "uint64" }
}

extension Float: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "float" }
}

extension Double: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "double" }
}

extension String: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { "" }
    static var _mosNomeUSD: String { "string" }
}

extension Int8: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "char" }
}

extension UInt8: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "uchar" }
}

#if arch(arm64)
extension Float16: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: Self { 0 }
    static var _mosNomeUSD: String { "half" }
}
#endif
