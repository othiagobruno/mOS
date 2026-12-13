// mOS — overlay Swift do ScreenCaptureKit (no SDK da Apple ele mora dentro do próprio framework, por isso sai em
// /System/Library/Frameworks/ScreenCaptureKit.framework/Versions/A/ScreenCaptureKit; tools/build-swift-overlays-sdk.sh).
// Assinaturas do overlay da Apple, para os nomes mangled saírem iguais; por baixo, as classes ObjC
// SCContentSharingPicker e SCContentSharingPickerConfiguration do libSystem (sck_picker_recording.c).
// Por enquanto: o struct SCContentSharingPickerConfiguration e a extensão de SCContentSharingPicker. SCStream,
// SCShareableContent e os demais tipos o app usa direto pela API ObjC.
@_exported import ScreenCaptureKit
import Foundation
import Dispatch

// ---------------------------------------------------------------- SCContentSharingPickerConfiguration

public struct SCContentSharingPickerConfiguration {
    public var allowedPickerModes: SCContentSharingPickerMode
    public var excludedWindowIDs: [Int]
    public var excludedBundleIDs: [String]
    public var allowsChangingSelectedContent: Bool
    /// só iOS na Apple; no mOS fica guardado e vai para o objeto ObjC, que o ignora
    public var showsMicrophoneControl: Bool
    public var showsCameraControl: Bool

    /// os valores padrão do objeto ObjC do libSystem (todos os modos, nada excluído, pode trocar o conteúdo)
    public init() {
        self.init(_objc: __SCContentSharingPickerConfiguration())
    }

    internal init(_objc o: __SCContentSharingPickerConfiguration) {
        allowedPickerModes = o.allowedPickerModes
        excludedWindowIDs = [NSNumber]._unconditionallyBridgeFromObjectiveC(o.excludedWindowIDs).map { $0.intValue }
        excludedBundleIDs = [NSString]._unconditionallyBridgeFromObjectiveC(o.excludedBundleIDs).map {
            String._unconditionallyBridgeFromObjectiveC($0)
        }
        allowsChangingSelectedContent = o.allowsChangingSelectedContent
        showsMicrophoneControl = o.showsMicrophoneControl
        showsCameraControl = o.showsCameraControl
    }

    /// objeto ObjC novo com estes valores (o picker do libSystem guarda uma cópia)
    internal var _objc: __SCContentSharingPickerConfiguration {
        let o = __SCContentSharingPickerConfiguration()
        o.allowedPickerModes = allowedPickerModes
        o.excludedWindowIDs = excludedWindowIDs.map { NSNumber(value: $0) }._bridgeToObjectiveC()
        o.excludedBundleIDs = excludedBundleIDs.map { $0._bridgeToObjectiveC() }._bridgeToObjectiveC()
        o.allowsChangingSelectedContent = allowsChangingSelectedContent
        o.showsMicrophoneControl = showsMicrophoneControl
        o.showsCameraControl = showsCameraControl
        return o
    }
}

// ---------------------------------------------------------------- SCContentSharingPicker

/// `configuration` só existe no Swift (não há propriedade ObjC com esse nome): fica aqui, uma por picker
internal let _mosPickerState = DispatchQueue(label: "mos.screencapturekit.picker")
internal var _mosPickerConfigurations: [ObjectIdentifier: SCContentSharingPickerConfiguration] = [:]

extension SCContentSharingPicker {
    /// a configuração que o app escolheu para o picker; nil = a padrão. Ao receber um valor ela vira também a
    /// defaultConfiguration do objeto ObjC, que é a que o picker do libSystem usa ao se apresentar.
    public var configuration: SCContentSharingPickerConfiguration? {
        get { _mosPickerState.sync { _mosPickerConfigurations[ObjectIdentifier(self)] } }
        set(newConfiguration) {
            _mosPickerState.sync { _mosPickerConfigurations[ObjectIdentifier(self)] = newConfiguration }
            if let c = newConfiguration { __defaultConfiguration = c._objc }
        }
    }

    public var defaultConfiguration: SCContentSharingPickerConfiguration {
        get { SCContentSharingPickerConfiguration(_objc: __defaultConfiguration) }
        set(newConfiguration) { __defaultConfiguration = newConfiguration._objc }
    }

    public var maximumStreamCount: Int? {
        get { __maximumStreamCount?.intValue }
        set(newMaxStreamCount) { __maximumStreamCount = newMaxStreamCount.map { NSNumber(value: $0) } }
    }

    public func setConfiguration(_ configuration: SCContentSharingPickerConfiguration?, for stream: SCStream) {
        __setConfiguration(configuration?._objc, for: stream)
    }
}
