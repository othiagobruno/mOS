// mOS — overlay Swift do AVFoundation (/usr/lib/swift/libswiftAVFoundation.dylib; tools/build-swift-overlays-sdk.sh).
// Assinaturas do overlay da Apple, para os nomes mangled ($s12AVFoundation15AVAsyncPropertyC...,
// $sSo29AVAsynchronousKeyValueLoadingP12AVFoundationE...) saírem iguais: as propriedades assíncronas do macOS 12+
// (try await asset.load(.duration)) sobre a API ObjC do libSystem (avfaudio.c): -statusOfValueForKey:error:,
// -loadValuesAsynchronouslyForKeys:completionHandler: e os getters de AVAsset/AVAssetTrack.
// O libSystem lê as propriedades na hora (o arquivo já foi aberto em +assetWithURL:), então um objeto que não tem os
// seletores de KVL (o AVAssetTrack) responde "carregado" com o valor do getter.
// Por enquanto: AVAsyncProperty, Status, load/status(of:)/value(of:) e as propriedades de AVAsset e AVAssetTrack que
// o libSystem atende. AVAudioSession/AVCaptureDevice em Swift e as demais propriedades ainda não.
@_exported import AVFoundation
import Foundation
import CoreMedia
import CoreGraphics
import _Concurrency

// ---------------------------------------------------------------- as classes das propriedades

public class AVAnyAsyncProperty: CustomStringConvertible, @unchecked Sendable {
    internal init() {}

    public var description: String { "AVAnyAsyncProperty" }
}

public class AVPartialAsyncProperty<Root>: AVAnyAsyncProperty {
    /// o nome KVC da propriedade ("duration", "formatDescriptions"...)
    @usableFromInline
    final internal let key: String

    internal init(key: String) {
        self.key = key
        super.init()
    }

    @usableFromInline
    internal var usableFromInlineKey: String { key }

    /// como na Apple: o último componente de "Classe.propriedade"
    @usableFromInline
    final internal var keyFromDescription: String {
        guard let s = description.split(separator: Character(".")).last else {
            fatalError("Could not extract property name from async property description (\(description))")
        }
        return String(s)
    }

    /// a chave que o código inline dos apps manda para -loadValuesAsynchronouslyForKeys:
    @usableFromInline
    final internal var backDeployedKey: String { usableFromInlineKey }

    override public var description: String { "\(Root.self).\(key)" }
}

public class AVAsyncProperty<Root, Value>: AVPartialAsyncProperty<Root> {
    /// lê o valor no objeto já carregado (o getter ObjC correspondente)
    internal let _reader: (Root) -> Value

    internal init(key: String, read: @escaping (Root) -> Value) {
        _reader = read
        super.init(key: key)
    }
}

extension AVAsyncProperty {
    @frozen public enum Status {
        case notYetLoaded
        case loading
        case loaded(Value)
        case failed(NSError)
    }
}

extension AVAsyncProperty.Status: Equatable where Value: Equatable {
    public static func == (lhs: AVAsyncProperty<Root, Value>.Status, rhs: AVAsyncProperty<Root, Value>.Status) -> Bool {
        switch (lhs, rhs) {
        case (.notYetLoaded, .notYetLoaded), (.loading, .loading):
            return true
        case let (.loaded(a), .loaded(b)):
            return a == b
        case let (.failed(a), .failed(b)):
            return a.isEqual(b)
        default:
            return false
        }
    }
}

extension AVAsyncProperty.Status: Sendable where Value: Sendable {}

extension AVAsyncProperty.Status: CustomStringConvertible {
    public var description: String {
        switch self {
        case .notYetLoaded: return "notYetLoaded"
        case .loading: return "loading"
        case .loaded(let v): return "loaded(\(v))"
        case .failed(let e): return "failed(\(e))"
        }
    }
}

// ---------------------------------------------------------------- carregar e ler

internal let _mosSelStatus = Selector("statusOfValueForKey:error:")
internal let _mosSelLoad = Selector("loadValuesAsynchronouslyForKeys:completionHandler:")

/// -loadValuesAsynchronouslyForKeys: e espera o completionHandler; sem o seletor não há o que esperar
internal func _mosLoadValues<T: AVAsynchronousKeyValueLoading>(_ obj: T, _ keys: [String]) async {
    guard obj.responds(to: _mosSelLoad) else { return }
    let nsKeys = keys.map { $0._bridgeToObjectiveC() }._bridgeToObjectiveC()
    await withCheckedContinuation { (c: CheckedContinuation<Void, Never>) in
        obj.loadValuesAsynchronously(forKeys: nsKeys, completionHandler: { c.resume() })
    }
}

extension AVAsynchronousKeyValueLoading {
    public func status<T>(of property: AVAsyncProperty<Self, T>) -> AVAsyncProperty<Self, T>.Status {
        guard responds(to: _mosSelStatus) else { return .loaded(property._reader(self)) }
        var err: NSError? = nil
        let s = statusOfValue(forKey: property.key._bridgeToObjectiveC(), error: &err)
        switch s {
        case .loaded:
            return .loaded(property._reader(self))
        case .loading:
            return .loading
        case .failed, .cancelled:
            return .failed(err ?? NSError(domain: "AVFoundationErrorDomain", code: -11800, userInfo: nil))
        default:
            return .notYetLoaded
        }
    }

    /// o símbolo antigo de load(_:) (SDK do macOS 12-14), que os apps desse tempo ainda importam
    @usableFromInline
    @_silgen_name("$sSo29AVAsynchronousKeyValueLoadingP12AVFoundationE4loadyqd__AC15AVAsyncPropertyCyxqd__GYaKlF")
    internal func __loadForABI<T>(_ property: AVAsyncProperty<Self, T>) async throws -> T {
        await _mosLoadValues(self, [property.backDeployedKey])
        return try value(of: property)
    }

    public func load<T>(_ property: AVAsyncProperty<Self, T>, isolation: isolated (any Actor)? = #isolation) async throws -> T {
        await _mosLoadValues(self, [property.backDeployedKey])
        return try value(of: property)
    }

    @usableFromInline
    internal func value<T>(of loadedProperty: AVAsyncProperty<Self, T>) throws -> T {
        let status = status(of: loadedProperty)
        switch status {
        case .loaded(let value):
            return value
        case .failed(let error):
            throw error
        default:
            fatalError("Unexpected status (\(status))")
        }
    }
}

// ---------------------------------------------------------------- AVAsset

extension AVPartialAsyncProperty where Root: AVAsset {
    public static var duration: AVAsyncProperty<Root, CMTime> {
        AVAsyncProperty(key: "duration") { $0.duration }
    }
}

extension AVPartialAsyncProperty where Root: AVAsset {
    public static var tracks: AVAsyncProperty<Root, [AVAssetTrack]> {
        AVAsyncProperty(key: "tracks") { [AVAssetTrack]._unconditionallyBridgeFromObjectiveC($0.tracks) }
    }
}

extension AVPartialAsyncProperty where Root: AVAsset {
    public static var isPlayable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "playable") { $0.isPlayable }
    }
}

// ---------------------------------------------------------------- AVAssetTrack

extension AVPartialAsyncProperty where Root: AVAssetTrack {
    /// o AVAssetTrack do libSystem ainda não tem -formatDescriptions: sem ele, a lista sai vazia
    public static var formatDescriptions: AVAsyncProperty<Root, [CMFormatDescription]> {
        AVAsyncProperty(key: "formatDescriptions") { t in
            guard t.responds(to: Selector("formatDescriptions")) else { return [] }
            return [AnyObject]._unconditionallyBridgeFromObjectiveC(t.formatDescriptions).map {
                unsafeBitCast($0, to: CMFormatDescription.self)
            }
        }
    }

    public static var isPlayable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "playable") { $0.isPlayable }
    }

    public static var isDecodable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "decodable") { $0.isDecodable }
    }

    public static var isEnabled: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "enabled") { $0.isEnabled }
    }

    public static var timeRange: AVAsyncProperty<Root, CMTimeRange> {
        AVAsyncProperty(key: "timeRange") { $0.timeRange }
    }

    public static var naturalTimeScale: AVAsyncProperty<Root, CMTimeScale> {
        AVAsyncProperty(key: "naturalTimeScale") { $0.naturalTimeScale }
    }

    public static var naturalSize: AVAsyncProperty<Root, CGSize> {
        AVAsyncProperty(key: "naturalSize") { $0.naturalSize }
    }

    public static var preferredTransform: AVAsyncProperty<Root, CGAffineTransform> {
        AVAsyncProperty(key: "preferredTransform") { $0.preferredTransform }
    }

    public static var nominalFrameRate: AVAsyncProperty<Root, Float> {
        AVAsyncProperty(key: "nominalFrameRate") { $0.nominalFrameRate }
    }
}
