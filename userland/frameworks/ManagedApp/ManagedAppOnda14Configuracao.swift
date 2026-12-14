// mOS — ManagedApp (macOS 27): a configuração gerenciada que a organização entrega ao app, os erros do framework e
// os códigos de erro de decodificação.
//
// De onde vem a configuração: o mOS não tem gerenciamento de dispositivos (MDM). A configuração do app é o dicionário
// da chave com.apple.configuration.managed nas preferências do app (a chave da configuração gerenciada de apps no
// macOS e no iOS), lido pelo NSUserDefaults do libSystem. configurations(_:) entrega logo o valor atual (nil sem
// configuração ou quando o dicionário não decodifica no tipo pedido) e um valor novo a cada mudança dessa chave
// (NSUserDefaultsDidChangeNotification). A sequência não termina sozinha, como no macOS.

import Foundation
import Darwin

/// Os erros do ManagedApp.
@available(macOS 27.0, *)
public enum ManagedAppError: Error, LocalizedError {
    /// O identificador não é de nenhum item que a organização entregou ao app.
    case invalidIdentifier
    case serverError
    case internalError
}

/// Lê a configuração gerenciada do app, decodificada num tipo do app.
@available(macOS 27.0, *)
public class ManagedAppConfigurationProvider {
    public init() {}

    /// A configuração atual e as seguintes, decodificadas em Configuration (nil quando não há ou não decodifica).
    public func configurations<Configuration>(_ t: Configuration.Type) async -> some AsyncSequence<Configuration?, Never>
        where Configuration: Decodable {
        AsyncStream<Configuration?> { cont in
            let tarefa = Task {
                var ultimo = _MOSConfiguracaoGerenciada.dados()
                cont.yield(_MOSConfiguracaoGerenciada.decodificar(t, ultimo))
                for await _ in NotificationCenter.default.notifications(named: _MOSConfiguracaoGerenciada.mudou) {
                    if Task.isCancelled { break }
                    let novo = _MOSConfiguracaoGerenciada.dados()
                    if novo == ultimo { continue }
                    ultimo = novo
                    cont.yield(_MOSConfiguracaoGerenciada.decodificar(t, novo))
                }
            }
            cont.onTermination = { _ in tarefa.cancel() }
        }
    }
}

/// Um erro de decodificação da configuração que o app devolve à organização (código e mensagem).
@available(macOS 27.0, *)
public protocol ManagedAppConfigurationDecodingError: Decodable, Encodable, Error {
    var code: ManagedAppConfigurationDecodingErrorCode { get set }
    var message: String { get set }
}

/// O código de um erro de decodificação da configuração gerenciada. Os valores do sistema começam em firstReserved
/// (0x70000000, como no macOS 27.2); abaixo dele os códigos são do app.
@available(macOS 27.0, *)
public struct ManagedAppConfigurationDecodingErrorCode: RawRepresentable, Hashable, Codable, Sendable {
    public let rawValue: Int
    /// Todo inteiro é um código (o macOS aceita qualquer valor).
    public init?(rawValue: Int) { self.rawValue = rawValue }

    public static let firstReserved: Int = 0x7000_0000
    public static let generic: Int = 0x7000_0000
    public static let dataCorrupted: Int = 0x7000_0001
    public static let keyNotFound: Int = 0x7000_0002
    public static let typeMismatch: Int = 0x7000_0003
    public static let valueNotFound: Int = 0x7000_0004
    public static let timeout: Int = 0x7000_0005

    public init(from decoder: any Decoder) throws {
        rawValue = try decoder.singleValueContainer().decode(Int.self)
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }
}

// MARK: - Leitura das preferências do app pelo libSystem (NSUserDefaults e NSPropertyListSerialization)

internal enum _MOSConfiguracaoGerenciada {
    static let chave = "com.apple.configuration.managed"
    static let mudou = Notification.Name("NSUserDefaultsDidChangeNotification")

    private static let rtld = UnsafeMutableRawPointer(bitPattern: -2)   // RTLD_DEFAULT
    private typealias GetClass = @convention(c) (UnsafePointer<CChar>) -> AnyObject?
    private typealias RegSel = @convention(c) (UnsafePointer<CChar>) -> OpaquePointer?
    private typealias Msg0 = @convention(c) (AnyObject, OpaquePointer?) -> Unmanaged<AnyObject>?
    private typealias Msg1 = @convention(c) (AnyObject, OpaquePointer?, AnyObject?) -> Unmanaged<AnyObject>?
    private typealias MsgBool = @convention(c) (AnyObject, OpaquePointer?, AnyObject?) -> Bool
    private typealias MsgPtr = @convention(c) (AnyObject, OpaquePointer?) -> UnsafeRawPointer?
    private typealias MsgLen = @convention(c) (AnyObject, OpaquePointer?) -> UInt
    private typealias MsgPlist = @convention(c) (AnyObject, OpaquePointer?, AnyObject, UInt, UInt,
                                                 UnsafeMutableRawPointer?) -> Unmanaged<AnyObject>?

    private static func sym(_ n: String) -> UnsafeMutableRawPointer? { dlsym(rtld, n) }
    private static func cls(_ n: String) -> AnyObject? {
        guard let p = sym("objc_getClass") else { return nil }
        return n.withCString { unsafeBitCast(p, to: GetClass.self)($0) }
    }
    private static func sel(_ n: String) -> OpaquePointer? {
        guard let p = sym("sel_registerName") else { return nil }
        return n.withCString { unsafeBitCast(p, to: RegSel.self)($0) }
    }

    /// O dicionário da configuração gerenciada, em plist XML; nil quando o app não tem configuração.
    static func dados() -> Data? {
        guard let envio = sym("objc_msgSend"), let ud = cls("NSUserDefaults"), let dicCls = cls("NSDictionary"),
              let pls = cls("NSPropertyListSerialization"),
              let padrao = unsafeBitCast(envio, to: Msg0.self)(ud, sel("standardUserDefaults"))?.takeUnretainedValue(),
              let valor = unsafeBitCast(envio, to: Msg1.self)(padrao, sel("objectForKey:"), NSString(string: chave))?
                .takeUnretainedValue(),
              unsafeBitCast(envio, to: MsgBool.self)(valor, sel("isKindOfClass:"), dicCls)
        else { return nil }
        // 100 = NSPropertyListXMLFormat_v1_0
        guard let nsdata = unsafeBitCast(envio, to: MsgPlist.self)(pls, sel("dataWithPropertyList:format:options:error:"),
                                                                    valor, 100, 0, nil)?.takeUnretainedValue()
        else { return nil }
        let n = Int(unsafeBitCast(envio, to: MsgLen.self)(nsdata, sel("length")))
        guard n > 0, let p = unsafeBitCast(envio, to: MsgPtr.self)(nsdata, sel("bytes")) else { return nil }
        return Data(bytes: p, count: n)
    }

    static func decodificar<C: Decodable>(_ t: C.Type, _ d: Data?) -> C? {
        guard let d else { return nil }
        return try? PropertyListDecoder().decode(t, from: d)
    }
}
