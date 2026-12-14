// mOS — ExtensionFoundation (Swift, macOS 26): a declaração de pontos de extensão pelo app hospedeiro
// (AppExtensionPoint.Definition com Name, Scope, UserInterface e EnhancedSecurity), o Identifier(host:name:), as
// capacidades (Capability, Capabilities), os erros, o Identifiable dos pontos e das identidades, o ConnectionHandler e o
// extensionPoint de uma extensão.
//
// No mOS não há o registro de pontos de extensão do pluginkit: um ponto declarado com Definition é o identificador
// "<bundle id do app>.<nome>", como o hospedeiro o publica no macOS, e os atributos (escopo, interface, segurança
// reforçada) ficam guardados no valor para quem os consulta; eles não mudam quem pode atender o ponto, porque a lista
// de extensões vem do disco (ExtensionFoundation_scan.m) e toda extensão instalada já vale como habilitada.
// Sem import da Foundation (o ExtensionKit importa este módulo): o bundle id sai do CFBundle do libSystem.

import Darwin

// MARK: - CFBundle do processo (libSystem, darwin.c)

@_silgen_name("CFBundleGetMainBundle") func _mosCFBundleGetMainBundle() -> UnsafeRawPointer?
@_silgen_name("CFBundleGetIdentifier") func _mosCFBundleGetIdentifier(_ b: UnsafeRawPointer?) -> UnsafeRawPointer?
@_silgen_name("CFStringGetCString")
func _mosCFStringGetCString(_ s: UnsafeRawPointer?, _ buf: UnsafeMutablePointer<CChar>, _ n: Int, _ enc: UInt32) -> UInt8

enum _MOSBundleDoProcesso {
    /// o CFBundleIdentifier do app (ou da extensão) que roda; nil se o processo não tem bundle
    static var identificador: String? {
        guard let b = _mosCFBundleGetMainBundle(), let s = _mosCFBundleGetIdentifier(b) else { return nil }
        var buf = [CChar](repeating: 0, count: 1024)
        guard _mosCFStringGetCString(s, &buf, buf.count, 0x0800_0100 /* kCFStringEncodingUTF8 */) != 0 else { return nil }
        let r = String(cString: buf)
        return r.isEmpty ? nil : r
    }
}

/// todas as extensões instaladas (de qualquer ponto), lidas do disco
enum _MOSExtensoesInstaladas {
    private final class Caixa { var itens: [(bid: String, ponto: String)] = [] }

    static var todas: [(bid: String, ponto: String)] {
        let caixa = Caixa()
        mos_ef_enumerate(Unmanaged.passUnretained(caixa).toOpaque()) { ctx, bid, _, ponto, _ in
            guard let ctx, let bid, let ponto else { return }
            Unmanaged<Caixa>.fromOpaque(ctx).takeUnretainedValue().itens.append((String(cString: bid), String(cString: ponto)))
        }
        var vistos = Set<String>()
        return caixa.itens.filter { vistos.insert($0.bid + "\u{0}" + $0.ponto).inserted }
    }
}

// MARK: - AppExtensionPoint: identidade, erros, atributos

extension AppExtensionPoint: Identifiable {
    public typealias ID = String
    /// o identificador do ponto de extensão
    public var id: String { identifier }

    init(_texto: String) { identifier = _texto }

    public enum Error: Swift.Error {
        case unspecifiedAppExtensionPointName
        case hostMustBeApplicationOrAppExtension
        case hostMustHaveBundleIdentifier
        case hostMustDefineAppExtensionPoint(String)
        case invalidAppExtensionPoint
        case onlyAppExtensionsCanBindToAppExtensionPoints
        case unknownAppExtensionPoint
    }

    /// um atributo da definição de um ponto de extensão (Scope, UserInterface, EnhancedSecurity)
    public protocol Attribute {}

    /// o nome do ponto, relativo ao bundle do app hospedeiro
    public struct Name {
        let _valor: String
        public init(_ value: StaticString) { _valor = value.description }
    }

    /// quem pode atender o ponto: só o app que o define (application) ou qualquer app (none)
    public struct Scope: AppExtensionPoint.Attribute {
        public enum Restriction {
            case application
            case none
        }

        let _restricao: Restriction
        public init(restriction: AppExtensionPoint.Scope.Restriction = .application) { _restricao = restriction }
    }

    /// se as extensões do ponto mostram interface (cenas do ExtensionKit)
    public struct UserInterface: AppExtensionPoint.Attribute {
        public let value: Bool
        public init(_ value: Bool = true) { self.value = value }
    }

    /// se as extensões do ponto rodam com a segurança reforçada
    public struct EnhancedSecurity: AppExtensionPoint.Attribute {
        let _valor: Bool
        public init(_ value: Bool = true) { _valor = value }
    }

    /// Construtor do `@AppExtensionPoint.Definition` do app hospedeiro: nome (ou identificador e escopo) e atributos.
    @resultBuilder
    public struct Definition {
        public static func buildBlock<each T>(_ name: AppExtensionPoint.Name, _ attributes: repeat each T)
            -> AppExtensionPoint where repeat each T: AppExtensionPoint.Attribute {
            // o ponto publicado é "<bundle id do hospedeiro>.<nome>"; sem bundle (ferramenta de linha de comando)
            // fica só o nome
            if let b = _MOSBundleDoProcesso.identificador { return AppExtensionPoint(_texto: b + "." + name._valor) }
            return AppExtensionPoint(_texto: name._valor)
        }

        public static func buildBlock<each T>(_ identifier: AppExtensionPoint.Identifier, _ scope: AppExtensionPoint.Scope,
                                              _ attributes: repeat each T)
            -> AppExtensionPoint where repeat each T: AppExtensionPoint.Attribute {
            AppExtensionPoint(_texto: identifier.rawValue)
        }
    }
}

extension AppExtensionPoint.Identifier {
    /// o identificador "<host>.<name>" de um ponto que outro app define
    public init(host bundleIdentifier: StaticString, name: StaticString) {
        rawValue = bundleIdentifier.description + "." + name.description
    }
}

/// um tipo que define um ponto de extensão (o próprio AppExtensionPoint)
public protocol ExtensionPointDefining {}

extension AppExtensionPoint: ExtensionPointDefining {}

// MARK: - capacidades

extension AppExtensionPoint {
    /// uma capacidade que uma extensão oferece ao hospedeiro, identificada por uma String
    public protocol Capability: Identifiable where ID == String {}

    /// o conjunto de capacidades de um ponto ou de uma extensão
    public struct Capabilities: @unchecked Sendable {
        let _ids: [String]

        init(_ids: [String]) { self._ids = _ids }

        public init(@AppExtensionPoint.Capabilities.Builder _ builder: () -> AppExtensionPoint.Capabilities) {
            self = builder()
        }

        @resultBuilder
        public struct Builder {
            public static func buildBlock<each T>(_ capabilities: repeat each T) -> AppExtensionPoint.Capabilities
                where repeat each T: AppExtensionPoint.Capability {
                var ids: [String] = []
                for c in repeat each capabilities { ids.append(c.id) }
                return AppExtensionPoint.Capabilities(_ids: ids)
            }
        }
    }
}

extension AppExtensionPoint.Bind {
    /// o ponto com as capacidades que a extensão implementa (o ponto é o mesmo do identificador)
    public static func buildBlock(_ identifier: AppExtensionPoint.Identifier,
                                  _ capabilities: AppExtensionPoint.Capabilities) -> AppExtensionPoint {
        AppExtensionPoint(_texto: identifier.rawValue)
    }
}

// MARK: - identidades

extension AppExtensionIdentity: Identifiable {
    public typealias ID = String
    /// o identificador da extensão: o bundle id e o ponto que ela atende (uma extensão por ponto)
    public var id: String { bundleIdentifier + "/" + extensionPointIdentifier }
}

extension AppExtensionIdentity.Availability: CustomStringConvertible {
    /// sem extensões desligadas nem por aprovar
    public init() { self.init(disabledCount: 0, unapprovedCount: 0) }

    /// as extensões instaladas e habilitadas: no mOS, todas as instaladas
    public var enabledCount: Int { _MOSExtensoesInstaladas.todas.count }

    public var totalCount: Int { enabledCount + disabledCount + unapprovedCount }

    public var description: String {
        "Availability(enabled: \(enabledCount), disabled: \(disabledCount), unapproved: \(unapprovedCount))"
    }
}

// MARK: - lado da extensão

/// A configuração de uma extensão que só aceita conexões XPC (sem cenas): cada conexão nova vai para o bloco.
public struct ConnectionHandler: AppExtensionConfiguration {
    let _aceita: @Sendable (NSXPCConnection) -> Bool

    public init(onConnection connectionHandler: @escaping @Sendable (NSXPCConnection) -> Bool) {
        _aceita = connectionHandler
    }

    public func accept(connection: NSXPCConnection) -> Bool { _aceita(connection) }
}

extension AppExtension {
    /// O ponto de extensão que a extensão atende: o EXExtensionPointIdentifier do Info.plist dela (lido da lista de
    /// extensões instaladas, pelo bundle id do processo). Fora de uma extensão instalada, o ponto é vazio.
    public var extensionPoint: AppExtensionPoint {
        guard let b = _MOSBundleDoProcesso.identificador,
              let e = _MOSExtensoesInstaladas.todas.first(where: { $0.bid == b }) else {
            return AppExtensionPoint(_texto: "")
        }
        return AppExtensionPoint(_texto: e.ponto)
    }
}
