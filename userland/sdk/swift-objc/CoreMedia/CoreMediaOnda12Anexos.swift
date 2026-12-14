// mOS — onda 12 da cobertura do SDK: os anexos do CoreMedia agora que o overlay importa o Foundation e o CoreVideo.
// CMAttachmentBearerProtocol e CMAttachmentBearerAttachments (CMSampleBuffer, CMBlockBuffer e CVBuffer), as definições
// tipadas de chave de CMSampleBuffer e CMBlockBuffer (sobre os CVAttachmentKeyDefinition do CoreVideo) e os valores
// tipados de anexo (CMDroppedFrameReason, CMCustomNotificationInfo, CMStillImageLensStabilization, CMTime e
// CMTimeRange), com as assinaturas do .swiftinterface da Apple.
// No sample buffer e no CVBuffer os anexos ficam no próprio objeto (CMGetAttachment/CMSetAttachment do libSystem); o
// CMBlockBuffer do libSystem não tem onde guardar anexos, então eles vão num par de dicionários associado ao objeto
// (objc_setAssociatedObject), com o mesmo comportamento de modo e de propagação.
// Fica de fora o CMCameraIntrinsicMatrix (matrix_float3x3): importar o simd aqui pede -D__CLANG_TGMATH_H no CoreMedia e
// em todo overlay que importa o CoreMedia.
import Foundation
import CoreVideo
import ObjectiveC

// ---------------------------------------------------------------- portador de anexos

public protocol CMAttachmentBearerProtocol {
    var attachments: CMAttachmentBearerAttachments { get }
    func propagateAttachments<T>(to destination: T) where T: CMAttachmentBearerProtocol
}

/// o objeto Objective-C de um valor Swift (texto, número, dicionário...), como a ponte do Foundation faria
internal func _cmObjeto(_ v: Any) -> AnyObject { _bridgeAnythingToObjectiveC(v) }

/// um NSDictionary lido do CoreMedia como [String: Any]
internal func _cmDicionarioQualquer(_ d: NSDictionary?) -> [String: Any] {
    guard let d else { return [:] }
    var r: [String: Any] = [:]
    for (k, v) in d { if let ks = k as? String { r[ks] = v } else if let ns = k as? NSString { r[ns as String] = v } }
    return r
}

/// onde os anexos de um CMBlockBuffer ficam: dois dicionários (propagados e não propagados) associados ao objeto
private final class _CMAnexosDeBloco {
    var propagados: [String: AnyObject] = [:]
    var naoPropagados: [String: AnyObject] = [:]
}
private var _cmChaveAnexosDeBloco: UInt8 = 0

private func _cmAnexosDeBloco(_ b: CMBlockBuffer, criar: Bool) -> _CMAnexosDeBloco? {
    let o = b as AnyObject
    if let a = objc_getAssociatedObject(o, &_cmChaveAnexosDeBloco) as? _CMAnexosDeBloco { return a }
    guard criar else { return nil }
    let a = _CMAnexosDeBloco()
    objc_setAssociatedObject(o, &_cmChaveAnexosDeBloco, a, .OBJC_ASSOCIATION_RETAIN)
    return a
}

/// leitura e gravação de um anexo em qualquer portador (o par chave/modo de CMGetAttachment)
internal enum _CMPortador {
    case amostra(CMSampleBuffer)
    case bloco(CMBlockBuffer)
    case imagem(CVBuffer)

    var _cf: CFTypeRef {
        switch self {
        case .amostra(let s): return s
        case .bloco(let b): return b
        case .imagem(let c): return c
        }
    }

    func ler(_ chave: String) -> (AnyObject, UInt32)? {
        switch self {
        case .bloco(let b):
            guard let a = _cmAnexosDeBloco(b, criar: false) else { return nil }
            if let o = a.propagados[chave] { return (o, 1) }
            if let o = a.naoPropagados[chave] { return (o, 0) }
            return nil
        default:
            var modo: UInt32 = 1
            guard let o = CMGetAttachment(_cf, chave as CFString, &modo) else { return nil }
            return (o as AnyObject, modo)
        }
    }

    func gravar(_ chave: String, _ valor: AnyObject?, _ modo: UInt32) {
        switch self {
        case .bloco(let b):
            guard let a = _cmAnexosDeBloco(b, criar: valor != nil) else { return }
            a.propagados[chave] = nil
            a.naoPropagados[chave] = nil
            if let valor { if modo == 0 { a.naoPropagados[chave] = valor } else { a.propagados[chave] = valor } }
        default:
            if let valor { CMSetAttachment(_cf, chave as CFString, valor as CFTypeRef, modo) }
            else { CMRemoveAttachment(_cf, chave as CFString) }
        }
    }

    func todos(_ modo: UInt32) -> [String: Any] {
        switch self {
        case .bloco(let b):
            guard let a = _cmAnexosDeBloco(b, criar: false) else { return [:] }
            return modo == 0 ? a.naoPropagados : a.propagados
        default:
            return _cmDicionarioQualquer(CMCopyDictionaryOfAttachments(nil, _cf, modo) as NSDictionary?)
        }
    }

    func apagarTudo() {
        switch self {
        case .bloco(let b):
            guard let a = _cmAnexosDeBloco(b, criar: false) else { return }
            a.propagados = [:]
            a.naoPropagados = [:]
        default:
            CMRemoveAllAttachments(_cf)
        }
    }
}

public struct CMAttachmentBearerAttachments {
    internal let _portador: _CMPortador

    internal init(_portador: _CMPortador) { self._portador = _portador }

    public enum Value {
        case shouldNotPropagate(Any)
        case shouldPropagate(Any)

        public var value: Any {
            switch self {
            case .shouldNotPropagate(let v), .shouldPropagate(let v): return v
            }
        }
        public var mode: CMAttachmentBearerAttachments.Mode {
            switch self {
            case .shouldNotPropagate: return .shouldNotPropagate
            case .shouldPropagate: return .shouldPropagate
            }
        }
    }

    public enum Mode: UInt32, Sendable {
        case shouldNotPropagate = 0
        case shouldPropagate = 1
    }

    public subscript(key: String) -> CMAttachmentBearerAttachments.Value? {
        get {
            guard let (o, m) = _portador.ler(key) else { return nil }
            return m == 0 ? .shouldNotPropagate(o) : .shouldPropagate(o)
        }
        nonmutating set {
            guard let newValue else { _portador.gravar(key, nil, 1); return }
            _portador.gravar(key, _cmObjeto(newValue.value), newValue.mode.rawValue)
        }
    }

    public subscript(key: CMSampleBuffer.AttachmentKey) -> CMAttachmentBearerAttachments.Value? {
        get { self[key.rawValue as String] }
        nonmutating set { self[key.rawValue as String] = newValue }
    }

    public func removeAll() { _portador.apagarTudo() }

    public var nonPropagated: [String: Any] { _portador.todos(0) }
    public var propagated: [String: Any] { _portador.todos(1) }

    public func merge(_ attachments: [String: Any], mode: CMAttachmentBearerAttachments.Mode) {
        for (k, v) in attachments { _portador.gravar(k, _cmObjeto(v), mode.rawValue) }
    }
}

extension CMAttachmentBearerAttachments: @unchecked Sendable {}
extension CMAttachmentBearerAttachments.Value: @unchecked Sendable {}

/// copia os anexos que propagam de um portador para outro (CMPropagateAttachments)
internal func _cmPropagar(_ origem: CMAttachmentBearerAttachments, _ destino: CMAttachmentBearerAttachments) {
    if case .bloco = origem._portador {} else if case .bloco = destino._portador {} else {
        CMPropagateAttachments(origem._portador._cf, destino._portador._cf)
        return
    }
    for (k, v) in origem.propagated { destino._portador.gravar(k, v as AnyObject, 1) }
}

extension CMBlockBuffer: CMAttachmentBearerProtocol {
    public var attachments: CMAttachmentBearerAttachments {
        get { CMAttachmentBearerAttachments(_portador: .bloco(self)) }
        set {}  // o valor descreve o próprio buffer: as mudanças já foram gravadas nele
    }
    public func propagateAttachments<T>(to destination: T) where T: CMAttachmentBearerProtocol {
        _cmPropagar(attachments, destination.attachments)
    }
}

extension CMSampleBuffer: CMAttachmentBearerProtocol {
    public var attachments: CMAttachmentBearerAttachments {
        get { CMAttachmentBearerAttachments(_portador: .amostra(self)) }
        set {}  // idem: a struct só aponta para o sample buffer
    }
    public func propagateAttachments<T>(to destination: T) where T: CMAttachmentBearerProtocol {
        _cmPropagar(attachments, destination.attachments)
    }
}

extension CVBuffer: CMAttachmentBearerProtocol {
    public var attachments: CMAttachmentBearerAttachments {
        get { CMAttachmentBearerAttachments(_portador: .imagem(self)) }
        set {}  // idem: a struct só aponta para o CVBuffer
    }
    public func propagateAttachments<T>(to destination: T) where T: CMAttachmentBearerProtocol {
        _cmPropagar(attachments, destination.attachments)
    }
}

// ---------------------------------------------------------------- nomes de tipo do CoreMedia para os do CoreVideo

public typealias CMAttachmentValueRepresentable = CVAttachmentValueRepresentable
public typealias CMAttachmentRawValue = CVAttachmentRawValue
public typealias CMAttachmentPropagationMode = CVAttachmentMode
public typealias CMAttachmentKeyDefinitions = CVAttachmentKeyDefinitions
public typealias CMAttachmentAccess = CVAttachmentAccess
public typealias CMAttachmentContainer = CVAttachmentContainer

// ---------------------------------------------------------------- CMTime e CMTimeRange como anexo

// o dicionário de CMTimeCopyAsDictionary: value, timescale, flags e epoch
extension CMTime: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CMTime? {
        guard let v = repr["value", as: Int64.self], let ts = repr["timescale", as: Int32.self],
              let fl = repr["flags", as: UInt32.self] else { return nil }
        return CMTime(value: v, timescale: ts, flags: CMTimeFlags(fl), epoch: repr["epoch", as: Int64.self] ?? 0)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["value": value, "timescale": timescale, "flags": UInt32(flags), "epoch": epoch]
    }
}

// o dicionário de CMTimeRangeCopyAsDictionary: start e duration
extension CMTimeRange: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CMTimeRange? {
        guard let s = repr["start", as: CMTime.self], let d = repr["duration", as: CMTime.self] else { return nil }
        return CMTimeRange(start: s, duration: d)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["start": start, "duration": duration]
    }
}

// ---------------------------------------------------------------- valores tipados de anexo

public enum CMDroppedFrameReason: String, Sendable, Hashable, CMAttachmentValueRepresentable {
    // kCMSampleBufferDroppedFrameReason_*
    case frameWasLate = "FrameWasLate"
    case outOfBuffers = "OutOfBuffers"
    case discontinuity = "Discontinuity"

    public enum Info: String, Sendable, Hashable, CMAttachmentValueRepresentable {
        // kCMSampleBufferDroppedFrameReasonInfo_CameraModeSwitch
        case cameraModeSwitch = "CameraModeSwitch"
    }
}

public enum CMStillImageLensStabilization: String, Sendable, Hashable, CMAttachmentValueRepresentable {
    // kCMSampleBufferLensStabilizationInfo_*
    case active = "Active"
    case outOfRange = "OutOfRange"
    case unavailable = "Unavailable"
    case off = "Off"
}

/// um valor de anexo qualquer, guardado como veio (para ler um dicionário heterogêneo pelo Dictionary do CoreVideo)
internal struct _CMValorBruto: CVAttachmentValueRepresentable {
    let bruto: CVAttachmentRawValue
    static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> _CMValorBruto? { _CMValorBruto(bruto: repr) }
    var rawAttachmentValueRepresentation: CVAttachmentRawValue { bruto }
}

/// o valor Swift de um anexo simples (o que a ponte do Foundation daria para o objeto CF): texto, dado, data, URL,
/// número, dicionário ou lista
internal func _cmValorSwift(_ r: CVAttachmentRawValue) -> (any Sendable)? {
    if let v = String.makeFromRawAttachmentValue(r) { return v }
    if let v = Data.makeFromRawAttachmentValue(r) { return v }
    if let v = Date.makeFromRawAttachmentValue(r) { return v }
    if let v = URL.makeFromRawAttachmentValue(r) { return v }
    // número: inteiro quando o valor é inteiro, senão Double (o CFBoolean chega como número)
    if let d = Double.makeFromRawAttachmentValue(r) {
        if let i = Int.makeFromRawAttachmentValue(r), Double(i) == d { return i }
        return d
    }
    if let v = [String: _CMValorBruto].makeFromRawAttachmentValue(r) {
        var d: [String: any Sendable] = [:]
        for (k, x) in v { if let s = _cmValorSwift(x.bruto) { d[k] = s } }
        return d
    }
    if let v = [_CMValorBruto].makeFromRawAttachmentValue(r) { return v.compactMap { _cmValorSwift($0.bruto) } }
    return nil
}

/// grava um valor Swift qualquer num valor bruto (só os que têm representação de anexo)
internal func _cmGravarBruto(_ r: inout CVAttachmentRawValue, _ k: String, _ v: any Sendable) {
    func abre<V: CVAttachmentValueRepresentable>(_ x: V) { r[k, as: V.self] = x }
    if let x = v as? any CVAttachmentValueRepresentable { abre(x) }
}

public struct CMCustomNotificationInfo: Sendable, ExpressibleByDictionaryLiteral, CMAttachmentValueRepresentable {
    public var userInfo: [String: any Sendable]

    public init(userInfo: [String: any Sendable]) { self.userInfo = userInfo }
    public init(dictionaryLiteral elements: (String, any Sendable)...) {
        var d: [String: any Sendable] = [:]
        for (k, v) in elements { d[k] = v }
        userInfo = d
    }

    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CMCustomNotificationInfo? {
        guard let d = [String: _CMValorBruto].makeFromRawAttachmentValue(repr) else { return nil }
        var u: [String: any Sendable] = [:]
        for (k, v) in d { if let s = _cmValorSwift(v.bruto) { u[k] = s } }
        return CMCustomNotificationInfo(userInfo: u)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        var r = CVAttachmentRawValue()
        for (k, v) in userInfo { _cmGravarBruto(&r, k, v) }
        return r
    }

    public typealias Key = String
    public typealias Value = any Sendable
}

// ---------------------------------------------------------------- definições de chave

public enum CMSampleBufferAttachmentKeyDefinitions: CMAttachmentKeyDefinitions {
    // os valores de kCMSampleBufferAttachmentKey_* (conferidos com o CoreMedia do macOS 27.2)
    public static let emptyMedia = CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("EmptyMedia", default: false)
    public static let permanentEmptyMedia =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("PermanentEmptyMedia", default: false)
    public static let displayEmptyMediaImmediately =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("DisplayEmptyMediaImmediately", default: false)
    public static let drainAfterDecoding =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("DrainAfterDecoding", default: false)
    public static let droppedFrameReason = CVAttachmentKeyDefinition<ShouldPropagate, CMDroppedFrameReason>("DroppedFrameReason")
    public static let droppedFrameReasonInfo =
        CVAttachmentKeyDefinition<ShouldPropagate, CMDroppedFrameReason.Info>("DroppedFrameReasonInfo")
    public static let endsPreviousSampleDuration =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("EndsPreviousSampleDuration", default: false)
    public static let fillDiscontinuitiesWithSilence =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("FillDiscontinuitiesWithSilence", default: false)
    public static let forceKeyFrame = CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("ForceKeyFrame", default: false)
    public static let gradualDecoderRefresh = CVAttachmentKeyDefinition<ShouldPropagate, Int16>("GradualDecoderRefresh")
    public static let postNotificationWhenConsumed =
        CVAttachmentKeyDefinition<ShouldPropagate, CMCustomNotificationInfo>("PostNotificationWhenConsumed")
    public static let resetDecoderBeforeDecoding =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("ResetDecoderBeforeDecoding", default: false)
    public static let resumeOutput = CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("ResumeOutput", default: false)
    public static let reverse = CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Bool>("Reverse", default: false)
    public static let speedMultiplier = CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Float>("SpeedMultiplier", default: 1)
    public static let stillImageLensStabilizationInfo =
        CVAttachmentKeyDefinition<ShouldPropagate, CMStillImageLensStabilization>("StillImageLensStabilizationInfo")
    public static let transitionID = CVAttachmentKeyDefinition<ShouldNotPropagate, Int>("TransitionID")
    public static let trimDurationAtEnd =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, CMTime>("TrimDurationAtEnd", default: .zero)
    public static let trimDurationAtStart =
        CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, CMTime>("TrimDurationAtStart", default: .zero)
}

/// o CMBlockBuffer não tem chaves de anexo públicas no SDK: o tipo só dá nome ao conjunto
public enum CMBlockBufferAttachmentKeyDefinitions: CMAttachmentKeyDefinitions {}
