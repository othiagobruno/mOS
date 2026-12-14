// mOS — PencilKit em Swift, parte 5: as pontes com as classes ObjC (PKDrawing <-> PKDrawingReference...), como as do
// PencilKit do macOS. A ponte para o ObjC cria o objeto da classe do libSystem pelo init dela (quando o header tem um:
// PKDrawing initWithStrokes:, PKInk initWithInkType:color:, PKStrokePath initWithControlPoints:...) e associa a ele o
// valor Swift, para a volta não perder nada (as classes do libSystem guardam só o que o init recebe). Na volta de um
// objeto criado pelo código ObjC, sem valor associado, o valor sai das propriedades dele.
import Foundation
import CoreGraphics
import AppKit
import ObjectiveC

nonisolated(unsafe) private var _pkChaveValor: UInt8 = 0

private final class _PKCaixaValor: NSObject {
    let valor: Any
    init(_ v: Any) { self.valor = v }
}

private func _pkAssocia(_ o: NSObject, _ v: Any) {
    objc_setAssociatedObject(o, &_pkChaveValor, _PKCaixaValor(v), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

private func _pkAssociado<T>(_ o: NSObject?, _: T.Type) -> T? {
    guard let o else { return nil }
    return (objc_getAssociatedObject(o, &_pkChaveValor) as? _PKCaixaValor)?.valor as? T
}

private func _pkLista<T: NSObject>(_ a: NSArray?, _: T.Type) -> [T] {
    guard let a else { return [] }
    var out: [T] = []
    let n = Int(a.count)
    out.reserveCapacity(n)
    for i in 0..<n { if let x = a.object(at: i) as? T { out.append(x) } }
    return out
}

private func _pkNSArray(_ xs: [NSObject]) -> NSArray {
    let m = NSMutableArray()
    for x in xs { m.add(x) }
    return m
}

// MARK: - PKDrawing

extension PKDrawing: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKDrawingReference

    public func _bridgeToObjectiveC() -> PKDrawingReference {
        let o = PKDrawingReference(strokes: _pkNSArray(_tracos.map { $0._bridgeToObjectiveC() }))
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKDrawingReference, result: inout PKDrawing?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKDrawingReference, result: inout PKDrawing?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKDrawingReference?) -> PKDrawing {
        guard let source else { return PKDrawing() }
        if let v = _pkAssociado(source, PKDrawing.self) { return v }
        let tracos = _pkLista(source.strokes, PKStrokeReference.self).map { PKStroke._unconditionallyBridgeFromObjectiveC($0) }
        return PKDrawing(strokes: tracos)
    }
}

// MARK: - PKStroke

extension PKStroke: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKStrokeReference

    public func _bridgeToObjectiveC() -> PKStrokeReference {
        let o = PKStrokeReference()
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKStrokeReference, result: inout PKStroke?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKStrokeReference, result: inout PKStroke?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKStrokeReference?) -> PKStroke {
        if let v = _pkAssociado(source, PKStroke.self) { return v }
        let ink: PKInk = source.map { PKInk._unconditionallyBridgeFromObjectiveC($0.ink) } ?? PKInk(.pen)
        let caminho: PKStrokePath = source?.path.map { PKStrokePath._unconditionallyBridgeFromObjectiveC($0) } ?? PKStrokePath()
        var s = PKStroke(ink: ink, path: caminho, transform: .identity, mask: source?.mask,
                         randomSeed: source?.randomSeed ?? 0, id: UUID(), renderGroupID: nil, renderState: nil)
        if let src = source {
            if let u = src.strokeID as Any? as? UUID { s._id = u }
            if let u = src.renderGroupID as Any? as? UUID { s._grupo = u }
            if let e = src.renderState { s._estado = PKStroke.RenderState(e) }
        }
        return s
    }
}

// MARK: - PKInk

extension PKInk: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKInkReference

    public func _bridgeToObjectiveC() -> PKInkReference {
        let o = PKInkReference(inkType: _pkTipoObjC(inkType), color: color)
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKInkReference, result: inout PKInk?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKInkReference, result: inout PKInk?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKInkReference?) -> PKInk {
        if let v = _pkAssociado(source, PKInk.self) { return v }
        guard let source else { return PKInk(.pen) }
        let cor: NSColor? = source.color
        return PKInk(_pkTipoSwift(source.inkType), color: cor ?? NSColor.black)
    }
}

// MARK: - PKStrokePath e PKStrokePoint

extension PKStrokePath: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKStrokePathReference

    public func _bridgeToObjectiveC() -> PKStrokePathReference {
        let o = PKStrokePathReference(controlPoints: _pkNSArray(_pontos.map { $0._bridgeToObjectiveC() }),
                                      creationDate: _data as AnyObject, strokePathID: _id as AnyObject)
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKStrokePathReference, result: inout PKStrokePath?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKStrokePathReference, result: inout PKStrokePath?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKStrokePathReference?) -> PKStrokePath {
        if let v = _pkAssociado(source, PKStrokePath.self) { return v }
        guard let source else { return PKStrokePath() }
        let data = (source.creationDate as Any as? Date) ?? Date()
        let id = (source.strokePathID as Any as? UUID) ?? UUID()
        return PKStrokePath(controlPoints: [], creationDate: data, id: id)
    }
}

extension PKStrokePoint: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKStrokePointReference

    public func _bridgeToObjectiveC() -> PKStrokePointReference {
        let o = PKStrokePointReference()
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKStrokePointReference, result: inout PKStrokePoint?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKStrokePointReference, result: inout PKStrokePoint?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKStrokePointReference?) -> PKStrokePoint {
        if let v = _pkAssociado(source, PKStrokePoint.self) { return v }
        guard let s = source else {
            return PKStrokePoint(location: .zero, timeOffset: 0, size: .zero, opacity: 0, force: 0, azimuth: 0, altitude: 0)
        }
        return PKStrokePoint(location: s.location, timeOffset: s.timeOffset, size: s.size, opacity: s.opacity, force: s.force,
                             azimuth: s.azimuth, altitude: s.altitude, secondaryScale: s.secondaryScale, threshold: s.threshold,
                             lateralJitter: s.lateralJitter)
    }
}

// MARK: - ferramentas

extension PKInkingTool: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKInkingToolReference

    public func _bridgeToObjectiveC() -> PKInkingToolReference {
        let o = PKInkingToolReference(inkType: _pkTipoObjC(inkType), color: color, width: width, azimuth: _azimute)
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKInkingToolReference, result: inout PKInkingTool?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKInkingToolReference, result: inout PKInkingTool?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKInkingToolReference?) -> PKInkingTool {
        if let v = _pkAssociado(source, PKInkingTool.self) { return v }
        guard let s = source else { return PKInkingTool(.pen) }
        let cor: NSColor? = s.color
        let tipo = _pkTipoSwift(s.inkType)
        var t = PKInkingTool(tipo, color: cor ?? NSColor.black, width: s.width > 0 ? s.width : nil)
        t._azimute = s.azimuth
        return t
    }
}

extension PKEraserTool: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKEraserToolReference

    public func _bridgeToObjectiveC() -> PKEraserToolReference {
        let o = PKEraserToolReference(eraserType: __PKEraserType(rawValue: eraserType._codigo) ?? .vector, width: _largura)
        _pkAssocia(o, self)
        return o
    }

    public static func _forceBridgeFromObjectiveC(_ source: PKEraserToolReference, result: inout PKEraserTool?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKEraserToolReference, result: inout PKEraserTool?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(source)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKEraserToolReference?) -> PKEraserTool {
        if let v = _pkAssociado(source, PKEraserTool.self) { return v }
        guard let s = source else { return PKEraserTool(.vector) }
        let tipo = PKEraserTool.EraserType(_codigo: s.eraserType.rawValue)
        var t = PKEraserTool(tipo)
        if s.width > 0 { t._largura = _pkLimita(s.width, tipo.validWidthRange) }
        return t
    }
}

extension PKLassoTool: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = PKLassoToolReference

    public func _bridgeToObjectiveC() -> PKLassoToolReference { PKLassoToolReference() }

    public static func _forceBridgeFromObjectiveC(_ source: PKLassoToolReference, result: inout PKLassoTool?) {
        result = PKLassoTool()
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: PKLassoToolReference, result: inout PKLassoTool?) -> Bool {
        result = PKLassoTool()
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: PKLassoToolReference?) -> PKLassoTool { PKLassoTool() }
}

// MARK: - o PKInkType do ObjC (NSString com o identificador da tinta)

internal func _pkTipoObjC(_ t: PKInkingTool.InkType) -> __PKInkType { t.rawValue as NSString }

internal func _pkTipoSwift(_ s: __PKInkType?) -> PKInkingTool.InkType {
    guard let s else { return .pen }
    let txt = s as String
    return PKInkingTool.InkType(rawValue: txt) ?? .pen
}
