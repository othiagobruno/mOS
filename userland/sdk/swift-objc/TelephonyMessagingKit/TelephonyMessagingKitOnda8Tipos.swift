// mOS — overlay Swift do TelephonyMessagingKit: os tipos de valor (serviços celulares, SMS, MMS, identificadores RCS,
// mensagens RCS e metadados de transferência). Assinaturas do TelephonyMessagingKit.swiftinterface do SDK; código do
// mOS. As descrições e a codificação JSON seguem o que o framework do macOS produz (conferido rodando o framework do
// Mac como Mac Catalyst).
import Foundation
import UniformTypeIdentifiers

// MARK: - Serviço celular

/// O identificador de um serviço celular (um chip físico ou eSIM).
public struct CellularServiceID: Codable, Sendable, Hashable {
    /// A posição do chip que o serviço usa.
    @_spi(mOS) public enum SimSlot: Codable, Sendable, Hashable, CustomStringConvertible {
        case none
        case one
        case two

        public var description: String {
            switch self {
            case .none: return "none"
            case .one: return "one"
            case .two: return "two"
            }
        }

        internal var _indice: UInt8 {
            switch self {
            case .none: return 0
            case .one: return 1
            case .two: return 2
            }
        }
    }

    @_spi(mOS) public let simSlot: CellularServiceID.SimSlot
    @_spi(mOS) public let labelUUID: UUID?

    @_spi(mOS) public init(simSlot: CellularServiceID.SimSlot) {
        self.simSlot = simSlot
        self.labelUUID = nil
    }

    @_spi(mOS) public init(simSlot: CellularServiceID.SimSlot, labelUUID: UUID) {
        self.simSlot = simSlot
        self.labelUUID = labelUUID
    }

    /// o serviço do primeiro e do segundo chip, e o de um rótulo de linha
    @_spi(mOS) public static var one: CellularServiceID { CellularServiceID(simSlot: .one) }
    @_spi(mOS) public static var two: CellularServiceID { CellularServiceID(simSlot: .two) }
    @_spi(mOS) public static func labelUUID(_ uuid: UUID) -> CellularServiceID {
        CellularServiceID(simSlot: .none, labelUUID: uuid)
    }

    public static func == (lhs: CellularServiceID, rhs: CellularServiceID) -> Bool {
        lhs.simSlot == rhs.simSlot && lhs.labelUUID == rhs.labelUUID
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(simSlot)
        hasher.combine(labelUUID)
    }

    /// o UUID que aparece na descrição: o rótulo do chip ou, sem ele, um UUID com o número da posição no fim
    internal var _uuidDescrito: UUID {
        if let labelUUID { return labelUUID }
        let n = simSlot._indice
        return UUID(uuid: (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, n))
    }
}

extension CellularServiceID: CustomStringConvertible {
    public var description: String { "CellularServiceID(\(_uuidDescrito.uuidString))" }
}

/// O estado de um serviço celular: o identificador e o rótulo que o usuário deu à linha.
public struct CellularServiceState: Identifiable, Codable, Hashable, Sendable {
    public let id: CellularServiceID
    public let label: String

    @_spi(mOS) public init(id: CellularServiceID, label: String) {
        self.id = id
        self.label = label
    }

    public typealias ID = CellularServiceID
}

// MARK: - SMS

/// O destino ou a origem de um SMS.
public struct SMSHandle: Codable, Sendable {
    public init(phoneNumber: String) { self.phoneNumber = phoneNumber }
    public let phoneNumber: String
}

/// O conteúdo de um SMS.
public struct SMSContent: Codable, Sendable {
    public init(body: String) { self.body = body }
    public let body: String
}

/// O identificador de um SMS.
public struct SMSMessageID: RawRepresentable, Codable, Sendable, Hashable, CustomStringConvertible {
    public init(rawValue: UInt32) { self.rawValue = rawValue }
    public let rawValue: UInt32
    public var description: String { "SMSMessageID(rawValue: \(rawValue))" }
    public typealias RawValue = UInt32
}

/// Um SMS enviado ou recebido.
public struct SMSMessage: Codable, Sendable {
    public let cellularServiceID: CellularServiceID
    public let handle: SMSHandle
    public let messageID: SMSMessageID
    public let content: SMSContent

    public init(cellularServiceID: CellularServiceID, handle: SMSHandle, messageID: SMSMessageID, content: SMSContent) {
        self.cellularServiceID = cellularServiceID
        self.handle = handle
        self.messageID = messageID
        self.content = content
    }
}

// MARK: - MMS

/// O destino ou a origem de um MMS.
public struct MMSHandle: Codable, Sendable {
    public init(phoneNumber: String) { self.phoneNumber = phoneNumber }
    public var phoneNumber: String
}

/// Uma parte (anexo ou texto) de um MMS.
public struct MMSPartContent: Codable, Sendable {
    public var data: Data
    public var disposition: MMSPartContent.MMSDispositionType
    public var filename: String
    public var contentID: String
    public var contentType: UTType?
    public var customHeaders: [MMSPartContent.MMSCustomHeader]

    public init(data: Data, contentType: UTType?, contentID: String, disposition: MMSPartContent.MMSDispositionType,
                fileName: String) {
        self.data = data
        self.disposition = disposition
        self.filename = fileName
        self.contentID = contentID
        self.contentType = contentType
        self.customHeaders = []
    }

    public mutating func addCustomHeader(_ header: MMSPartContent.MMSCustomHeader) {
        customHeaders.append(header)
    }
}

extension MMSPartContent {
    /// Como o destinatário apresenta a parte.
    public enum MMSDispositionType: Codable, Sendable {
        case attachment
        case inline
    }

    /// Um cabeçalho extra de uma parte (chave e valor).
    public struct MMSCustomHeader: Codable, Sendable {
        public let key: String
        public let value: String

        internal init(key: String, value: String) {
            self.key = key
            self.value = value
        }
    }
}

extension MMSPartContent.MMSDispositionType: Equatable {}
extension MMSPartContent.MMSDispositionType: Hashable {}

/// O conteúdo de um MMS: as partes, os destinatários, o assunto e, nos recebidos, a origem e os cabeçalhos.
public struct MMSContent: Codable, Sendable {
    public var parts: [MMSPartContent]
    public var recipients: [MMSHandle]
    public var subject: String?
    public var from: MMSHandle?
    public var headers: [String: String]

    public init() {
        self.parts = []
        self.recipients = []
        self.subject = nil
        self.from = nil
        self.headers = [:]
    }

    public init(parts: [MMSPartContent], recipients: [MMSHandle], subject: String? = nil) {
        self.parts = parts
        self.recipients = recipients
        self.subject = subject
        self.from = nil
        self.headers = [:]
    }
}

/// O identificador de um MMS.
public struct MMSMessageID: RawRepresentable, Codable, Sendable, Hashable, CustomStringConvertible {
    public init(rawValue: UInt32) { self.rawValue = rawValue }
    public let rawValue: UInt32
    public var description: String { "MMSMessageID(rawValue: \(rawValue))" }
    public typealias RawValue = UInt32
}

/// Um MMS enviado ou recebido.
public struct MMSMessage: Equatable, Codable, Sendable, CustomStringConvertible {
    public var cellularServiceID: CellularServiceID
    public var messageID: MMSMessageID
    public var content: MMSContent

    public init(cellularServiceID: CellularServiceID, messageID: MMSMessageID, content: MMSContent) {
        self.cellularServiceID = cellularServiceID
        self.messageID = messageID
        self.content = content
    }

    public var description: String {
        "MMSMessage(cellularServiceID: \(cellularServiceID), messageID: \(messageID), content: \(content))"
    }

    /// duas mensagens são a mesma quando têm o mesmo serviço e o mesmo identificador
    public static func == (lhs: MMSMessage, rhs: MMSMessage) -> Bool {
        lhs.cellularServiceID == rhs.cellularServiceID && lhs.messageID == rhs.messageID
    }

    /// O tamanho total das partes da mensagem.
    public var totalSize: Measurement<UnitInformationStorage> {
        let bytes = content.parts.reduce(0) { $0 + $1.data.count }
        return Measurement(value: Double(bytes), unit: UnitInformationStorage.bytes)
    }
}

// MARK: - Identificadores RCS

/// O destino de uma mensagem RCS: um URI (tel: ou sip:) ou um grupo.
public enum RCSHandle: Hashable, Codable, Sendable, CustomStringConvertible {
    case uri(RCSHandle.URI)
    case group(RCSHandle.Group)

    /// Um handle URI com o número de telefone (sem o prefixo tel: ou sip:). Como no framework do macOS, o número não
    /// é validado: vira o URI tel:<número>.
    public static func phoneNumber(_ phoneNumber: String) -> RCSHandle? {
        .uri(RCSHandle.URI(rawValue: "tel:" + phoneNumber))
    }

    // mesmo texto do framework do macOS (sem o parêntese final)
    public var description: String {
        switch self {
        case .uri(let u): return "RCSHandle(uri: <\(u.rawValue)>"
        case .group(let g): return "RCSHandle(group: <\(g.focus)>, <\(g.conversationID)>"
        }
    }
}

extension RCSHandle {
    /// Um URI RCS (tel: ou sip:).
    public struct URI: ExpressibleByStringLiteral, RawRepresentable, Hashable, Codable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public init(stringLiteral value: String) { self.rawValue = value }

        public typealias ExtendedGraphemeClusterLiteralType = String
        public typealias RawValue = String
        public typealias StringLiteralType = String
        public typealias UnicodeScalarLiteralType = String
    }

    /// Um grupo RCS: o foco (o servidor de conferência) e o identificador da conversa.
    public struct Group: Hashable, Codable, Sendable {
        public let focus: String
        public let conversationID: String

        @_spi(mOS) public init(focus: String, conversationID: String) {
            self.focus = focus
            self.conversationID = conversationID
        }
    }
}

/// O identificador de uma mensagem RCS.
public struct RCSMessageID: RawRepresentable, Codable, Sendable, Hashable, CustomStringConvertible {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public var description: String { "RCSMessageID(\(rawValue))" }
    public typealias RawValue = String
}

// MARK: - Mensagens RCS

/// Uma mensagem RCS recebida.
public struct RCSMessage: Identifiable, Equatable, Codable, Sendable {
    public let id: RCSMessageID
    public let cellularServiceID: CellularServiceID
    public let content: RCSMessage.Content
    public let handle: RCSHandle
    public let originalID: RCSMessageID?

    @_spi(mOS) public init(id: RCSMessageID, cellularServiceID: CellularServiceID, content: RCSMessage.Content,
                           handle: RCSHandle, originalID: RCSMessageID?) {
        self.id = id
        self.cellularServiceID = cellularServiceID
        self.content = content
        self.handle = handle
        self.originalID = originalID
    }

    public typealias ID = RCSMessageID
}

extension RCSMessage {
    /// Os tipos de conteúdo de uma mensagem RCS.
    public enum Content: Equatable, Codable, Sendable {
        case text(RCSMessage.Text)
        case fileTransfer(RCSMessage.FileTransfer)
        case geolocationPush(RCSMessage.GeolocationPush)
        case dispositionNotification(RCSMessage.DispositionNotification)
        case composingIndicator(RCSMessage.ComposingIndicator)
        case businessCard(RCSService.Business.Card)
        case businessCardCarousel(RCSService.Business.CardCarousel)
        case reply(RCSMessage.Reply)
        case reaction(RCSMessage.Reaction)
        case customReaction(RCSMessage.CustomReaction)
    }
}

extension RCSMessage {
    /// Texto.
    public struct Text: ExpressibleByStringLiteral, Equatable, Codable, Sendable {
        public var body: String
        public var isEndToEndEncrypted: Bool

        public init(body: String) {
            self.body = body
            self.isEndToEndEncrypted = false
        }

        public init(stringLiteral value: String) { self.init(body: value) }

        public typealias ExtendedGraphemeClusterLiteralType = String
        public typealias StringLiteralType = String
        public typealias UnicodeScalarLiteralType = String
    }

    /// Um arquivo (e a miniatura) já enviado ao servidor de transferência.
    public struct FileTransfer: Equatable, Codable, Sendable {
        public var fileMetadata: RCSFileTransferMetadata
        public var thumbnailMetadata: RCSFileTransferMetadata?
        public var isEndToEndEncrypted: Bool

        public init(fileMetadata: RCSFileTransferMetadata, thumbnailMetadata: RCSFileTransferMetadata? = nil) {
            self.fileMetadata = fileMetadata
            self.thumbnailMetadata = thumbnailMetadata
            self.isEndToEndEncrypted = false
        }
    }

    /// Uma posição geográfica.
    public struct GeolocationPush: Equatable, Codable, Sendable {
        public var latitude: Double
        public var longitude: Double
        public var description: String?
        public var isEndToEndEncrypted: Bool

        public init(latitude: Double, longitude: Double, description: String? = nil) {
            self.latitude = latitude
            self.longitude = longitude
            self.description = description
            self.isEndToEndEncrypted = false
        }
    }

    /// Um aviso de entrega ou de leitura de outra mensagem.
    public struct DispositionNotification: Equatable, Codable, Sendable {
        public let disposition: RCSMessage.Disposition
        public let disposedMessageID: RCSMessageID
        public var isEndToEndEncrypted: Bool

        public init(disposition: RCSMessage.Disposition, disposedMessageID: RCSMessageID) {
            self.disposition = disposition
            self.disposedMessageID = disposedMessageID
            self.isEndToEndEncrypted = false
        }
    }

    /// O indicador de "digitando".
    public struct ComposingIndicator: Equatable, Codable, Sendable {
        public enum State: Equatable, Codable, Sendable {
            case idle
            case active
        }

        public var state: RCSMessage.ComposingIndicator.State
        public var lastActive: Date?
        public var contentType: UTType?
        public var refreshInterval: Duration?
        public var isEndToEndEncrypted: Bool

        public init(state: RCSMessage.ComposingIndicator.State, lastActive: Date? = nil, contentType: UTType? = nil,
                    refreshInterval: Duration? = nil) {
            self.state = state
            self.lastActive = lastActive
            self.contentType = contentType
            self.refreshInterval = refreshInterval
            self.isEndToEndEncrypted = false
        }
    }

    /// O estado de entrega de uma mensagem.
    public enum Disposition: Equatable, Codable, Sendable {
        case delivered
        case deliveryFailed
        case displayed
        case interworkingDelivered
        case interworkingFailed
        case deliveryFailedDueToDecryptionFailure
    }

    /// Uma resposta a uma mensagem anterior.
    public struct Reply: Equatable, Codable, Sendable {
        public enum Content: Equatable, Codable, Sendable {
            case text(RCSMessage.Text)
            case fileTransfer(RCSMessage.FileTransfer)
            case geolocationPush(RCSMessage.GeolocationPush)
        }

        public var targetMessageID: RCSMessageID
        public var content: RCSMessage.Reply.Content

        public init(targetMessageID: RCSMessageID, content: RCSMessage.Reply.Content) {
            self.targetMessageID = targetMessageID
            self.content = content
        }
    }

    /// Uma reação com emoji a uma mensagem.
    public struct Reaction: Equatable, Codable, Sendable {
        public enum Operation: Equatable, Codable, Sendable {
            case addEmoji(String)
            case removeEmoji(String)
        }

        public var targetMessageID: RCSMessageID
        public var operation: RCSMessage.Reaction.Operation
        public var isEndToEndEncrypted: Bool

        public init(targetMessageID: RCSMessageID, operation: RCSMessage.Reaction.Operation) {
            self.init(targetMessageID: targetMessageID, operation: operation, isEndToEndEncrypted: false)
        }

        public init(targetMessageID: RCSMessageID, operation: RCSMessage.Reaction.Operation,
                    isEndToEndEncrypted: Bool) {
            self.targetMessageID = targetMessageID
            self.operation = operation
            self.isEndToEndEncrypted = isEndToEndEncrypted
        }
    }

    /// Uma reação com uma imagem própria (um arquivo já transferido).
    public struct CustomReaction: Equatable, Codable, Sendable {
        public enum Operation: Equatable, Codable, Sendable {
            case add(RCSFileTransferMetadata)
            case remove
        }

        public var targetMessageID: RCSMessageID
        public var operation: RCSMessage.CustomReaction.Operation
        public var isEndToEndEncrypted: Bool

        public init(targetMessageID: RCSMessageID, operation: RCSMessage.CustomReaction.Operation) {
            self.init(targetMessageID: targetMessageID, operation: operation, isEndToEndEncrypted: false)
        }

        public init(targetMessageID: RCSMessageID, operation: RCSMessage.CustomReaction.Operation,
                    isEndToEndEncrypted: Bool) {
            self.targetMessageID = targetMessageID
            self.operation = operation
            self.isEndToEndEncrypted = isEndToEndEncrypted
        }
    }

    /// O recibo de envio de uma mensagem cifrada de ponta a ponta.
    public struct SecureSendReceipt: Identifiable, Equatable, Codable, Sendable {
        public let id: UUID

        internal init(id: UUID) { self.id = id }

        public typealias ID = UUID
    }
}

extension RCSMessage.ComposingIndicator.State: Hashable {}
extension RCSMessage.Disposition: Hashable {}

// MARK: - Metadados de transferência e contexto de grupo

/// Os metadados de um arquivo no servidor de transferência RCS.
public struct RCSFileTransferMetadata: Equatable, Codable, Sendable {
    public enum Disposition: Equatable, Codable, Sendable {
        case attachment
        case render
    }

    public let url: URL
    public let fileName: String?
    public let fileSize: Int
    public let contentType: UTType?
    public let expirationDate: Date
    public var disposition: RCSFileTransferMetadata.Disposition?
    public var playbackLength: Duration?

    @_spi(mOS) public init(url: URL, fileName: String?, fileSize: Int, contentType: UTType?, expirationDate: Date,
                           disposition: RCSFileTransferMetadata.Disposition?, playbackLength: Duration?) {
        self.url = url
        self.fileName = fileName
        self.fileSize = fileSize
        self.contentType = contentType
        self.expirationDate = expirationDate
        self.disposition = disposition
        self.playbackLength = playbackLength
    }
}

extension RCSFileTransferMetadata.Disposition: Hashable {}

/// O grupo a que uma mensagem recebida pertence.
public struct RCSGroupContext: Equatable, Codable, Sendable {
    public let handle: RCSHandle.Group
    public let isEndToEndEncrypted: Bool

    @_spi(mOS) public init(handle: RCSHandle.Group, isEndToEndEncrypted: Bool) {
        self.handle = handle
        self.isEndToEndEncrypted = isEndToEndEncrypted
    }
}
