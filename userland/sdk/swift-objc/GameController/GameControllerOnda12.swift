// mOS — overlay Swift do GameController, onda 12: o que o .swiftinterface do SDK publica.
//  * GCPhysicalInputElementCollection<T>: a coleção dos elementos de um GCDevicePhysicalInputState, por cima da
//    classe ObjC de mesmo nome (__GCPhysicalInputElementCollection, gamecontroller_onda12.c). A ordem é a do
//    elementEnumerator e o subscript por nome procura o alias, como no framework.
//  * Os nomes tipados (GCPhysicalInputElementName, GCButtonElementName, GCAxisElementName, GCDirectionPadElementName,
//    GCSwitchElementName) com os valores do framework do macOS, conferidos num Mac (rawValue de cada um, incluindo
//    "Back Left Button n" e "Arcade Button r, c").
//  * GCControllerHomeButtonSettingsManager (macOS 27): a classe Swift por cima da classe ObjC do libSystem. Sem o painel
//    de ajustes do botão Home, a ação do sistema é .other sem personalização, a ação no app falha com o erro do domínio
//    "GCControllerHomeButtonSettings" e o pedido de abrir os ajustes falha com o mesmo domínio.
//  Ficam de fora as mensagens tipadas (DidConnectMessage... : NotificationCenter.MainActorMessage): o Foundation do
//  mOS ainda não tem o NotificationCenter tipado do swift-foundation.
@_exported import GameController
import Foundation
import Darwin

// ---------------------------------------------------------------- GCPhysicalInputElementCollection

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCPhysicalInputElementCollection<T>: Collection where T: GCPhysicalInputElement {
    internal let _colecao: __GCPhysicalInputElementCollection?
    internal let _elementos: [T]

    internal init(_ colecao: __GCPhysicalInputElementCollection?) {
        _colecao = colecao
        var lista: [T] = []
        if let colecao {
            let e = colecao.elementEnumerator()
            while let x = e.nextObject() { if let el = x as? T { lista.append(el) } }
        }
        _elementos = lista
    }

    /// O elemento que tem esse nome entre os aliases (ou o nome localizado).
    public subscript(elementName: String) -> T? {
        guard let x = _colecao?.element(forAlias: elementName as NSString) else { return nil }
        return x as? T
    }

    public typealias Element = T

    public struct Index: Comparable {
        internal let _posicao: Int
        internal init(_ p: Int) { _posicao = p }
        public static func == (lhs: GCPhysicalInputElementCollection<T>.Index, rhs: GCPhysicalInputElementCollection<T>.Index) -> Bool {
            lhs._posicao == rhs._posicao
        }
        public static func < (lhs: GCPhysicalInputElementCollection<T>.Index, rhs: GCPhysicalInputElementCollection<T>.Index) -> Bool {
            lhs._posicao < rhs._posicao
        }
    }

    public subscript(position: GCPhysicalInputElementCollection<T>.Index) -> GCPhysicalInputElementCollection<T>.Element {
        _elementos[position._posicao]
    }
    public var startIndex: GCPhysicalInputElementCollection<T>.Index { Index(0) }
    public var endIndex: GCPhysicalInputElementCollection<T>.Index { Index(_elementos.count) }
    public func index(after i: GCPhysicalInputElementCollection<T>.Index) -> GCPhysicalInputElementCollection<T>.Index {
        Index(i._posicao + 1)
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public protocol GCPhysicalInputElementTypedName: Hashable, RawRepresentable, Sendable where Self.RawValue == String {
    associatedtype PhysicalInputElement: GCPhysicalInputElement
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCPhysicalInputElementCollection {
    public subscript<Name>(elementName: Name) -> Name.PhysicalInputElement? where Name: GCPhysicalInputElementTypedName {
        guard let x = _colecao?.element(forAlias: elementName.rawValue as NSString) else { return nil }
        return x as? Name.PhysicalInputElement
    }
    public subscript<Name>(elementName: Name) -> (any GCPhysicalInputElement)? where T == any GCPhysicalInputElement, Name: GCPhysicalInputElementTypedName {
        guard let x = _colecao?.element(forAlias: elementName.rawValue as NSString) else { return nil }
        return x as? any GCPhysicalInputElement
    }
}

// ---------------------------------------------------------------- nomes tipados

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCPhysicalInputElementName: RawRepresentable, Hashable, Sendable {
    public init(rawValue: String) { _rawValue = rawValue }
    internal let _rawValue: String
    public var rawValue: String { _rawValue }
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let shifter = GCPhysicalInputElementName(rawValue: "Shifter")
    public typealias RawValue = String
}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCPhysicalInputElementName: GCPhysicalInputElementTypedName {
    public typealias PhysicalInputElement = GCPhysicalInputElement
}
@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
extension GCPhysicalInputElementCollection where T == any GCPhysicalInputElement {
    public subscript(elementName: GCPhysicalInputElementName) -> T? { self[elementName.rawValue] }
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCAxisElementName: RawRepresentable, Hashable, Sendable {
    public init(rawValue: String) { _rawValue = rawValue }
    internal let _rawValue: String
    public var rawValue: String { _rawValue }
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let steeringWheel = GCAxisElementName(rawValue: "Steering Wheel")
    public typealias RawValue = String
}
@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
extension GCPhysicalInputElementCollection where T == any GCAxisElement {
    public subscript(elementName: GCAxisElementName) -> T? { self[elementName.rawValue] }
}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCAxisElementName: GCPhysicalInputElementTypedName {
    public typealias PhysicalInputElement = GCAxisElement
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCDirectionPadElementName: RawRepresentable, Hashable, Sendable {
    public init(rawValue: String) { _rawValue = rawValue }
    internal let _rawValue: String
    public var rawValue: String { _rawValue }
    public static let directionPad = GCDirectionPadElementName(rawValue: "Direction Pad")
    @available(macOS 26.0, iOS 26.0, tvOS 26.0, visionOS 26.0, *)
    public static let thumbstick = GCDirectionPadElementName(rawValue: "Thumbstick")
    public static let leftThumbstick = GCDirectionPadElementName(rawValue: "Left Thumbstick")
    public static let rightThumbstick = GCDirectionPadElementName(rawValue: "Right Thumbstick")
    public typealias RawValue = String
}
@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
extension GCPhysicalInputElementCollection where T == any GCDirectionPadElement {
    public subscript(elementName: GCDirectionPadElementName) -> T? { self[elementName.rawValue] }
}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCDirectionPadElementName: GCPhysicalInputElementTypedName {
    public typealias PhysicalInputElement = GCDirectionPadElement
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCSwitchElementName: RawRepresentable, Hashable, Sendable {
    public init(rawValue: String) { _rawValue = rawValue }
    internal let _rawValue: String
    public var rawValue: String { _rawValue }
    public typealias RawValue = String
}
@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
extension GCPhysicalInputElementCollection where T == any GCSwitchElement {
    public subscript(elementName: GCSwitchElementName) -> T? { self[elementName.rawValue] }
}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCSwitchElementName: GCPhysicalInputElementTypedName {
    public typealias PhysicalInputElement = GCSwitchElement
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
public struct GCButtonElementName: RawRepresentable, Hashable, Sendable {
    public init(rawValue: String) { _rawValue = rawValue }
    internal let _rawValue: String
    public var rawValue: String { _rawValue }
    public static let a = GCButtonElementName(rawValue: "Button A")
    public static let b = GCButtonElementName(rawValue: "Button B")
    public static let x = GCButtonElementName(rawValue: "Button X")
    public static let y = GCButtonElementName(rawValue: "Button Y")
    @available(macOS 26.0, iOS 26.0, tvOS 26.0, visionOS 26.0, *)
    public static let grip = GCButtonElementName(rawValue: "Grip")
    public static let leftShoulder = GCButtonElementName(rawValue: "Left Shoulder")
    public static let rightShoulder = GCButtonElementName(rawValue: "Right Shoulder")
    @available(macOS 14.4, iOS 17.4, tvOS 17.4, visionOS 1.1, *)
    public static let leftBumper = GCButtonElementName(rawValue: "Left Bumper")
    @available(macOS 14.4, iOS 17.4, tvOS 17.4, visionOS 1.1, *)
    public static let rightBumper = GCButtonElementName(rawValue: "Right Bumper")
    @available(macOS 26.0, iOS 26.0, tvOS 26.0, visionOS 26.0, *)
    public static let trigger = GCButtonElementName(rawValue: "Trigger")
    public static let leftTrigger = GCButtonElementName(rawValue: "Left Trigger")
    public static let rightTrigger = GCButtonElementName(rawValue: "Right Trigger")
    @available(macOS 26.4, iOS 26.4, tvOS 26.4, visionOS 26.4, *)
    public static let leftSideButton = GCButtonElementName(rawValue: "Left Side Button")
    @available(macOS 26.4, iOS 26.4, tvOS 26.4, visionOS 26.4, *)
    public static let rightSideButton = GCButtonElementName(rawValue: "Right Side Button")
    @available(macOS 26.0, iOS 26.0, tvOS 26.0, visionOS 26.0, *)
    public static let thumbstickButton = GCButtonElementName(rawValue: "Thumbstick Button")
    public static let leftThumbstickButton = GCButtonElementName(rawValue: "Left Thumbstick Button")
    public static let rightThumbstickButton = GCButtonElementName(rawValue: "Right Thumbstick Button")
    /// "Back Left Button n" (GCInputBackLeftButton)
    @available(macOS 14.4, iOS 17.4, tvOS 17.4, visionOS 1.1, *)
    public static func backLeftButton(position: Int) -> GCButtonElementName {
        GCButtonElementName(rawValue: "Back Left Button \(position)")
    }
    /// "Back Right Button n" (GCInputBackRightButton)
    @available(macOS 14.4, iOS 17.4, tvOS 17.4, visionOS 1.1, *)
    public static func backRightButton(position: Int) -> GCButtonElementName {
        GCButtonElementName(rawValue: "Back Right Button \(position)")
    }
    public static let home = GCButtonElementName(rawValue: "Button Home")
    public static let menu = GCButtonElementName(rawValue: "Button Menu")
    public static let options = GCButtonElementName(rawValue: "Button Options")
    public static let share = GCButtonElementName(rawValue: "Button Share")
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let pedalAccelerator = GCButtonElementName(rawValue: "Accelerator Pedal")
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let pedalBrake = GCButtonElementName(rawValue: "Brake Pedal")
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let pedalClutch = GCButtonElementName(rawValue: "Clutch Pedal")
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let leftPaddle = GCButtonElementName(rawValue: "Left Paddle")
    @available(macOS 13.0, macCatalyst 16.0, *)
    public static let rightPaddle = GCButtonElementName(rawValue: "Right Paddle")
    /// "Arcade Button r, c" (GCInputArcadeButtonName)
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
    public static func arcadeButton(row: Int, column: Int) -> GCButtonElementName {
        GCButtonElementName(rawValue: "Arcade Button \(row), \(column)")
    }
    // os três da caneta: o SDK os marca só para o visionOS, mas o binário do macOS os exporta
    public static let stylusTip = GCButtonElementName(rawValue: "Tip")
    public static let stylusPrimaryButton = GCButtonElementName(rawValue: "Primary Button")
    public static let stylusSecondaryButton = GCButtonElementName(rawValue: "Secondary Button")
    public typealias RawValue = String
}
@available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
extension GCPhysicalInputElementCollection where T == any GCButtonElement {
    public subscript(elementName: GCButtonElementName) -> T? { self[elementName.rawValue] }
}
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension GCButtonElementName: GCPhysicalInputElementTypedName {
    public typealias PhysicalInputElement = GCButtonElement
}

// ---------------------------------------------------------------- GCControllerHomeButtonSettingsManager

/// Os assinantes de settingsUpdates: o settingsDidChangeHandler do objeto ObjC acorda todos.
internal final class _GCHomeButtonAssinantes: @unchecked Sendable {
    private let _trava: UnsafeMutablePointer<os_unfair_lock> = {
        let p = UnsafeMutablePointer<os_unfair_lock>.allocate(capacity: 1)
        p.initialize(to: os_unfair_lock())
        return p
    }()
    private var trava: _Trava { _Trava(p: _trava) }
    struct _Trava {
        let p: UnsafeMutablePointer<os_unfair_lock>
        func lock() { os_unfair_lock_lock(p) }
        func unlock() { os_unfair_lock_unlock(p) }
    }
    deinit { _trava.deinitialize(count: 1); _trava.deallocate() }
    private var lista: [UUID: AsyncStream<Void>.Continuation] = [:]
    func adiciona(_ c: AsyncStream<Void>.Continuation) -> UUID {
        let id = UUID()
        trava.lock(); lista[id] = c; trava.unlock()
        return id
    }
    func remove(_ id: UUID) { trava.lock(); lista[id] = nil; trava.unlock() }
    func avisa() {
        trava.lock(); let cs = Array(lista.values); trava.unlock()
        for c in cs { c.yield(()) }
    }
    func encerra() {
        trava.lock(); let cs = Array(lista.values); lista = [:]; trava.unlock()
        for c in cs { c.finish() }
    }
}

@available(macOS 27.0, iOS 27.0, visionOS 27.0, *)
@available(tvOS, unavailable)
public class GCControllerHomeButtonSettingsManager {
    public typealias SystemAction = GCControllerHomeButtonSettingSystemAction
    public typealias InAppAction = GCControllerHomeButtonSettingInAppAction
    public typealias SettingCustomizationStatus = GCControllerHomeButtonSettingCustomizationStatus
    public typealias SettingsCustomizationActivity = GCControllerHomeButtonSettingsCustomizationActivity

    internal let _objc: __GCControllerHomeButtonSettingsManager
    internal let _assinantes = _GCHomeButtonAssinantes()

    @_disfavoredOverload @MainActor public init() {
        _objc = __GCControllerHomeButtonSettingsManager(queue: nil)
        _liga()
    }
    public init(_ isolation: isolated any Actor = #isolation) {
        _objc = __GCControllerHomeButtonSettingsManager(queue: nil)
        _liga()
    }
    private func _liga() {
        let a = _assinantes
        _objc.settingsDidChangeHandler = { _ in a.avisa() }
    }
    deinit {
        _objc.settingsDidChangeHandler = nil
        _assinantes.encerra()
    }

    /// Um elemento a cada mudança dos ajustes do botão Home.
    public var settingsUpdates: some AsyncSequence<(), Never> {
        let a = _assinantes
        return AsyncStream<Void> { c in
            let id = a.adiciona(c)
            c.onTermination = { _ in a.remove(id) }
        }
    }

    public func openControllerHomeButtonSettings(for activity: GCControllerHomeButtonSettingsManager.SettingsCustomizationActivity) throws {
        try _objc.openControllerHomeButtonSettings(for: activity)
    }

    public var controllerHomeButtonSystemAction: (action: GCControllerHomeButtonSettingsManager.SystemAction, customized: GCControllerHomeButtonSettingsManager.SettingCustomizationStatus) {
        get throws {
            var status = GCControllerHomeButtonSettingCustomizationStatus.systemDefault
            var erro: NSError?
            let acao = _objc.readControllerHomeButtonSystemAction(&status, withError: &erro)
            if let erro { throw erro }
            return (acao, status)
        }
    }

    public var controllerHomeButtonInAppAction: (action: GCControllerHomeButtonSettingsManager.InAppAction, customized: GCControllerHomeButtonSettingsManager.SettingCustomizationStatus) {
        get throws {
            var status = GCControllerHomeButtonSettingCustomizationStatus.systemDefault
            var erro: NSError?
            let acao = _objc.readControllerHomeButton(inAppAction: &status, withError: &erro)
            if let erro { throw erro }
            return (acao, status)
        }
    }
}
