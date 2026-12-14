// mOS — overlay Swift do TelephonyMessagingKit: a TelephonyMessagingSession e os serviços SMSService, MMSService e
// RCSService, com os erros, as notificações, os eventos de grupo e os pedidos. Assinaturas do
// TelephonyMessagingKit.swiftinterface do SDK; código do mOS.
//
// Como num Mac: o mOS não tem modem, chip nem o serviço de mensagens da operadora. O framework do macOS (conferido
// rodando-o como Mac Catalyst) responde isConfiguredForCarrierMessaging = false e isViable = false, devolve as
// sequências de notificação sem nunca emitir nada, e toda operação que precisa do serviço lança erro. Aqui essas
// operações lançam TelephonyMessagingSession.Error.serviceUnavailable (o erro documentado para "serviço
// indisponível"); as sequências não emitem e terminam quando a tarefa que as percorre é cancelada.
import Foundation
import UniformTypeIdentifiers

/// o erro de toda operação que precisa do serviço de mensagens da operadora, que o mOS não tem
internal func _tmkSemServico() -> TelephonyMessagingSession.Error { .serviceUnavailable }

/// uma sequência que nunca emite: não há serviço celular que produza eventos
internal func _tmkSequenciaVazia<T>(_ tipo: T.Type) -> AsyncStream<T> {
    AsyncStream<T> { _ in }
}

// MARK: - TelephonyMessagingSession

/// A sessão de mensagens da operadora do app: a lista de serviços celulares e os serviços SMS, MMS e RCS.
public final class TelephonyMessagingSession: Identifiable, Sendable {
    /// Os erros da sessão.
    public enum Error: LocalizedError, Sendable {
        case serviceUnavailable
        case invalidSession
        case invalidArgument
        case internalError
    }

    public final let id: UUID
    public static let shared = TelephonyMessagingSession()

    private let _sms = SMSService()
    private let _mms = MMSService()
    private let _rcs = RCSService()

    private init() { self.id = UUID() }

    /// Os serviços celulares. Sem o serviço de mensagens da operadora, lança Error.serviceUnavailable.
    public final var cellularServices: [CellularServiceState] {
        get throws { throw _tmkSemServico() }
    }

    /// As mudanças de estado dos serviços celulares (nenhuma: não há serviço celular).
    public final var cellularServiceStateUpdates: some AsyncSequence<CellularServiceState, Never> {
        _tmkSequenciaVazia(CellularServiceState.self)
    }

    public final var smsService: SMSService { _sms }
    public final var mmsService: MMSService { _mms }
    public final var rcsService: RCSService { _rcs }

    /// Se o app é o app de mensagens da operadora configurado no sistema: não, num Mac.
    public final var isConfiguredForCarrierMessaging: Bool { false }

    public typealias ID = UUID
}

extension TelephonyMessagingSession.Error: Equatable {}
extension TelephonyMessagingSession.Error: Hashable {}
extension TelephonyMessagingSession.Error: Encodable {}
extension TelephonyMessagingSession.Error: Decodable {}

// MARK: - SMSService

/// O serviço de SMS.
public final class SMSService: Sendable {
    /// Os erros de SMS.
    public enum Error: LocalizedError, Codable, Sendable {
        case temporaryFailure
        case permanentFailure
        case notSupported
        case unknown
    }

    /// Um SMS recebido.
    public struct IncomingMessageNotification: Sendable {
        public let message: SMSMessage
    }

    /// Se o SMS está disponível para um serviço celular.
    public struct ViabilityNotification: Equatable, Sendable {
        public let cellularServiceID: CellularServiceID
        public let isViable: Bool
    }

    /// O estado de uma mensagem crítica (de emergência).
    public struct CriticalMessageStateNotification: Equatable, Sendable {
        public enum State: Equatable, Sendable {
            case sent
        }

        public let cellularServiceID: CellularServiceID
        public let messageID: SMSMessageID
        public let state: SMSService.CriticalMessageStateNotification.State
    }

    internal init() {}

    /// Se dá para mandar SMS agora: não, sem chip.
    public final func isViable(for cellularServiceID: CellularServiceID) -> Bool { false }

    public final var viabilityNotifications: some AsyncSequence<SMSService.ViabilityNotification, Never> {
        get throws { _tmkSequenciaVazia(SMSService.ViabilityNotification.self) }
    }

    public final func sendMessage(_ message: SMSMessage) async throws { throw _tmkSemServico() }

    public final func reportSpam(_ message: SMSMessage) async throws { throw _tmkSemServico() }

    public final var incomingMessageNotifications: some AsyncSequence<SMSService.IncomingMessageNotification, Never> {
        get throws { _tmkSequenciaVazia(SMSService.IncomingMessageNotification.self) }
    }

    public final var criticalMessageStateNotifications:
        some AsyncSequence<SMSService.CriticalMessageStateNotification, Never> {
        get throws { _tmkSequenciaVazia(SMSService.CriticalMessageStateNotification.self) }
    }
}

extension SMSService.Error: Equatable {}
extension SMSService.Error: Hashable {}
extension SMSService.CriticalMessageStateNotification.State: Hashable {}

// MARK: - MMSService

/// O serviço de MMS.
public final class MMSService: Sendable {
    /// Os erros de MMS.
    public enum Error: LocalizedError, Codable, Sendable {
        case unknown
        case notSupported
        case invalidRecipient
        case invalidMessageParts
        case internalError
        case mmsNotReady
        case mmsNotConfiguredForCarrier
        case maximumSizeExceeded
    }

    /// Um MMS recebido.
    public struct IncomingMessageNotification: Equatable, Sendable {
        internal let _message: MMSMessage

        @available(iOS, introduced: 26.0, deprecated: 26.1, message: "Use message.cellularServiceID instead.")
        public var cellularServiceID: CellularServiceID { _message.cellularServiceID }

        @available(iOS, introduced: 26.0, deprecated: 26.1, message: "Use message.messageID instead.")
        public var messageID: MMSMessageID { _message.messageID }

        public var message: MMSMessage { _message }

        public static func == (lhs: MMSService.IncomingMessageNotification,
                               rhs: MMSService.IncomingMessageNotification) -> Bool {
            lhs._message == rhs._message
        }
    }

    /// Se o MMS está disponível para um serviço celular.
    public struct ViabilityNotification: Equatable, Sendable {
        public let cellularServiceID: CellularServiceID
        public let isViable: Bool
    }

    internal init() {}

    public final func sendMessage(_ message: MMSMessage) async throws { throw _tmkSemServico() }

    /// Se dá para mandar MMS agora: não, sem chip.
    public final func isViable(for cellularServiceID: CellularServiceID) -> Bool { false }

    @available(iOS, introduced: 26.0, deprecated: 26.1, message: "Use IncomingMessageNotification.message instead.")
    public final func receiveMessage(using cellularServiceID: CellularServiceID,
                                     messageID: MMSMessageID) async throws -> MMSMessage {
        throw _tmkSemServico()
    }

    public final func reportSpam(_ message: MMSMessage) async throws { throw _tmkSemServico() }

    public final func configuration(for cellularServiceID: CellularServiceID) async throws -> MMSService.Configuration {
        throw _tmkSemServico()
    }

    public final var viabilityNotifications: some AsyncSequence<MMSService.ViabilityNotification, Never> {
        get throws { _tmkSequenciaVazia(MMSService.ViabilityNotification.self) }
    }

    public final var incomingMessageNotifications: some AsyncSequence<MMSService.IncomingMessageNotification, Never> {
        get throws { _tmkSequenciaVazia(MMSService.IncomingMessageNotification.self) }
    }
}

extension MMSService.Error: Equatable {}
extension MMSService.Error: Hashable {}

extension MMSService {
    /// Os limites de MMS da operadora.
    public struct Configuration: Codable, Sendable {
        public var maximumMessageSize: Measurement<UnitInformationStorage>?
        public var maximumRecipients: Int?
        public var maximumSubjectSize: Measurement<UnitInformationStorage>?
        public var maximumImageSize: Measurement<UnitInformationStorage>?
        public var smsSizeToBeSentAsMMSInstead: Measurement<UnitInformationStorage>?

        /// a operadora manda os limites em bytes (e a dimensão máxima da imagem, que vira o tamanho máximo dela)
        @_spi(mOS) public init(maxMessageSize: Int?, maxRecipients: Int?, maxSubjectLengthInBytes: Int?,
                               maxImageDimension: Int?, smsSizeInBytesSentAsMMSInstead: Int?) {
            func bytes(_ n: Int?) -> Measurement<UnitInformationStorage>? {
                n.map { Measurement(value: Double($0), unit: UnitInformationStorage.bytes) }
            }
            self.maximumMessageSize = bytes(maxMessageSize)
            self.maximumRecipients = maxRecipients
            self.maximumSubjectSize = bytes(maxSubjectLengthInBytes)
            self.maximumImageSize = bytes(maxImageDimension)
            self.smsSizeToBeSentAsMMSInstead = bytes(smsSizeInBytesSentAsMMSInstead)
        }
    }
}

// MARK: - RCSService

/// O serviço de RCS.
public final class RCSService: Sendable {
    /// Os erros de RCS.
    public enum Error: LocalizedError, Sendable, Codable {
        case serviceUnavailable
        case invalidArgument
        case decodingFailed
        case notSupported
        case unknown
        case temporaryError
        case permanentError
        case internalError
        case notFound
        case maximumSizeExceeded
        case endToEndEncryptionNotSupported
    }

    /// Uma mensagem RCS recebida.
    public struct IncomingMessageNotification: Equatable, Sendable {
        public let message: RCSMessage
        public let groupContext: RCSGroupContext?
        public let suggestions: [RCSService.Business.Suggestion]
        public let requestedDispositions: [RCSMessage.Disposition]
    }

    /// Se o RCS está disponível para um serviço celular.
    public struct ViabilityNotification: Equatable, Sendable {
        public let cellularServiceID: CellularServiceID
        public let isViable: Bool
    }

    /// Um evento de conversa em grupo.
    public enum GroupChatEvent: Sendable {
        case started(RCSService.GroupChatStartedEvent)
        case ended(RCSService.GroupChatEndedEvent)
        case participantsAdded(RCSService.GroupChatParticipantsAddedEvent)
        case participantsRemoved(RCSService.GroupChatParticipantsRemovedEvent)
        case subjectUpdated(RCSService.GroupChatSubjectUpdatedEvent)
        case subjectInvalidated(RCSService.GroupChatSubjectInvalidatedEvent)
    }

    /// Uma mudança no handle ou nas capacidades de um contato remoto.
    public struct RemoteHandleUpdate: Sendable {
        public let cellularServiceID: CellularServiceID
        public let handle: RCSHandle
        public let newHandle: RCSHandle?
        public let isBusinessHandle: Bool
        public let capabilities: RCSService.RemoteCapabilities?
    }

    internal init() {}

    /// Se dá para usar RCS agora: não, sem chip.
    public final func isViable(for cellularServiceID: CellularServiceID) -> Bool { false }

    public final var viabilityNotifications: some AsyncSequence<RCSService.ViabilityNotification, Never> {
        get throws { _tmkSequenciaVazia(RCSService.ViabilityNotification.self) }
    }

    public final func configuration(for cellularServiceID: CellularServiceID) throws -> RCSService.Configuration {
        throw _tmkSemServico()
    }

    public final func upload(_ uploadRequest: RCSService.FileUploadRequest) async throws
        -> RCSService.FileUploadRequest.Metadata {
        throw _tmkSemServico()
    }

    public final func download(_ downloadRequest: RCSService.FileDownloadRequest) async throws
        -> RCSService.FileDownloadRequest.Metadata {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.Text, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.FileTransfer, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.GeolocationPush, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.ComposingIndicator, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.DispositionNotification, to destination: RCSHandle.URI,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID,
                                  group: RCSHandle.Group? = nil) async throws {
        throw _tmkSemServico()
    }

    public final func sendEncryptedMessageRequest(_ request: RCSService.SendEncryptedMessageRequest) async throws
        -> RCSService.SendEncryptedMessageRequest.Result {
        throw _tmkSemServico()
    }

    public final func remoteCapabilities(for request: RCSService.RemoteCapabilitiesRequest) async throws
        -> RCSService.RemoteCapabilities? {
        throw _tmkSemServico()
    }

    public final var remoteHandleUpdates: some AsyncSequence<RCSService.RemoteHandleUpdate, Never> {
        get throws { _tmkSequenciaVazia(RCSService.RemoteHandleUpdate.self) }
    }

    public final func sendSuggestionResponse(_ response: RCSService.SuggestionResponse) async throws {
        throw _tmkSemServico()
    }

    public final func sendDeviceSpecifics(to destination: RCSHandle.URI, using cellularServiceID: CellularServiceID,
                                          messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func businessInformation(for request: RCSService.BusinessInformationRequest) async throws
        -> RCSService.Business? {
        throw _tmkSemServico()
    }

    public final func createGroupChat(_ request: RCSService.CreateGroupChatRequest) async throws
        -> RCSService.CreateGroupChatRequest.Result {
        throw _tmkSemServico()
    }

    public final func leaveGroupChat(_ request: RCSService.LeaveGroupChatRequest) async throws {
        throw _tmkSemServico()
    }

    public final func addGroupChatParticipants(_ request: RCSService.AddGroupChatParticipantsRequest) async throws
        -> RCSService.AddGroupChatParticipantsRequest.Result {
        throw _tmkSemServico()
    }

    public final func removeGroupChatParticipants(_ request: RCSService.RemoveGroupChatParticipantsRequest)
        async throws -> RCSService.RemoveGroupChatParticipantsRequest.Result {
        throw _tmkSemServico()
    }

    public final func changeGroupChatSubject(_ request: RCSService.ChangeGroupChatSubjectRequest) async throws {
        throw _tmkSemServico()
    }

    public final var incomingMessageNotifications: some AsyncSequence<RCSService.IncomingMessageNotification, Never> {
        get throws { _tmkSequenciaVazia(RCSService.IncomingMessageNotification.self) }
    }

    public final var groupChatEvents: some AsyncSequence<RCSService.GroupChatEvent, Never> {
        get throws { _tmkSequenciaVazia(RCSService.GroupChatEvent.self) }
    }

    public final func reportSpam(_ request: RCSService.ReportSpamRequest) async throws { throw _tmkSemServico() }

    public final func revokeMessage(_ request: RCSService.RevokeMessageRequest) async throws -> Bool {
        throw _tmkSemServico()
    }
}

extension RCSService {
    public final func sendMessage(_ content: RCSMessage.Reply, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.Reaction, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }

    public final func sendMessage(_ content: RCSMessage.CustomReaction, to destination: RCSHandle,
                                  using cellularServiceID: CellularServiceID, messageID: RCSMessageID) async throws {
        throw _tmkSemServico()
    }
}

extension RCSService.Error: Equatable {}
extension RCSService.Error: Hashable {}

// MARK: - Capacidades remotas, denúncia de spam e configuração

extension RCSService {
    /// O pedido das capacidades de um contato remoto.
    public struct RemoteCapabilitiesRequest: Sendable {
        public enum CachePolicy: Codable, Sendable, Equatable {
            case cacheOnly
            case cacheOrRemote
        }

        public var cellularServiceID: CellularServiceID
        public var handle: RCSHandle
        public var cachePolicy: RCSService.RemoteCapabilitiesRequest.CachePolicy

        public init(cellularServiceID: CellularServiceID, handle: RCSHandle,
                    cachePolicy: RCSService.RemoteCapabilitiesRequest.CachePolicy = .cacheOnly) {
            self.cellularServiceID = cellularServiceID
            self.handle = handle
            self.cachePolicy = cachePolicy
        }
    }

    /// As capacidades de um contato remoto.
    public struct RemoteCapabilities: Codable, Sendable, Equatable {
        public enum Availability: Codable, Sendable {
            case available
            case unavailable
        }

        public let alternativeHandles: [RCSHandle]
        public let supportsChat: Bool
        public let supportsFileTransfer: Bool
        public let supportsGeolocation: Bool
        public let isBusinessHandle: Bool
        public let validUntil: Date?
        public let availability: RCSService.RemoteCapabilities.Availability?
        public let supportsEndToEndEncryption: Bool
        public let supportsExtendedMessagingReply: Bool
        public let supportsExtendedMessagingReaction: Bool
        public let supportsExtendedMessagingCustomReaction: Bool

        @_spi(mOS) public init(alternativeHandles: [RCSHandle], supportsChat: Bool, supportsFileTransfer: Bool,
                               supportsGeolocation: Bool, isBusinessHandle: Bool, validUntil: Date?,
                               availability: RCSService.RemoteCapabilities.Availability?,
                               supportsEndToEndEncryption: Bool, supportsExtendedMessagingReply: Bool,
                               supportsExtendedMessagingReaction: Bool,
                               supportsExtendedMessagingCustomReaction: Bool) {
            self.alternativeHandles = alternativeHandles
            self.supportsChat = supportsChat
            self.supportsFileTransfer = supportsFileTransfer
            self.supportsGeolocation = supportsGeolocation
            self.isBusinessHandle = isBusinessHandle
            self.validUntil = validUntil
            self.availability = availability
            self.supportsEndToEndEncryption = supportsEndToEndEncryption
            self.supportsExtendedMessagingReply = supportsExtendedMessagingReply
            self.supportsExtendedMessagingReaction = supportsExtendedMessagingReaction
            self.supportsExtendedMessagingCustomReaction = supportsExtendedMessagingCustomReaction
        }
    }

    /// A denúncia de uma mensagem como spam.
    public struct ReportSpamRequest: Sendable {
        public enum Category: Codable, Equatable, Sendable {
            case invalid
            case spam
            case fraud
            case inappropriateContent
            case other
        }

        public var message: RCSMessage
        public var fileContent: Data?
        public var category: RCSService.ReportSpamRequest.Category?
        public var reason: String?

        public init(message: RCSMessage, fileContent: Data? = nil,
                    category: RCSService.ReportSpamRequest.Category? = nil, reason: String? = nil) {
            self.message = message
            self.fileContent = fileContent
            self.category = category
            self.reason = reason
        }
    }

    /// A configuração de RCS da operadora.
    public struct Configuration: Sendable {
        public let chatRevokeTimeout: Duration?
        internal let _maximumTextMessageSize: Measurement<UnitInformationStorage>?
        internal let _maximumGroupSize: Int?
        internal let _maximumFileTransferSize: Measurement<UnitInformationStorage>?
        public let fileTransferWarningSize: Measurement<UnitInformationStorage>?
        public let supportsEndToEndEncryption: Bool

        public var maximumTextMessageSize: Measurement<UnitInformationStorage>? { _maximumTextMessageSize }
        public var maximumGroupSize: Int? { _maximumGroupSize }
        public var maximumFileTransferSize: Measurement<UnitInformationStorage>? { _maximumFileTransferSize }

        @_spi(mOS) public init(chatRevokeTimeout: Duration?,
                               maximumTextMessageSize: Measurement<UnitInformationStorage>?,
                               maximumGroupSize: Int?, maximumFileTransferSize: Measurement<UnitInformationStorage>?,
                               fileTransferWarningSize: Measurement<UnitInformationStorage>?,
                               supportsEndToEndEncryption: Bool) {
            self.chatRevokeTimeout = chatRevokeTimeout
            self._maximumTextMessageSize = maximumTextMessageSize
            self._maximumGroupSize = maximumGroupSize
            self._maximumFileTransferSize = maximumFileTransferSize
            self.fileTransferWarningSize = fileTransferWarningSize
            self.supportsEndToEndEncryption = supportsEndToEndEncryption
        }
    }
}

extension RCSService.RemoteCapabilitiesRequest.CachePolicy: CustomStringConvertible {
    public var description: String {
        switch self {
        case .cacheOnly: return "cacheOnly"
        case .cacheOrRemote: return "cacheOrRemote"
        }
    }
}

extension RCSService.RemoteCapabilitiesRequest.CachePolicy: Hashable {}
extension RCSService.RemoteCapabilities.Availability: Equatable {}
extension RCSService.RemoteCapabilities.Availability: Hashable {}
extension RCSService.ReportSpamRequest.Category: Hashable {}

// MARK: - Transferência de arquivos

extension RCSService {
    /// O pedido de baixar um arquivo do servidor de transferência.
    public struct FileDownloadRequest: Sendable {
        public var cellularServiceID: CellularServiceID
        public var fileURL: URL
        public var destinationFileURL: URL
        /// os metadados de origem, quando o pedido nasce de um RCSFileTransferMetadata
        @_spi(mOS) public var fileMetadata: RCSFileTransferMetadata?

        public init(cellularServiceID: CellularServiceID, fileURL: URL, destinationFileURL: URL) {
            self.cellularServiceID = cellularServiceID
            self.fileURL = fileURL
            self.destinationFileURL = destinationFileURL
            self.fileMetadata = nil
        }

        public init(cellularServiceID: CellularServiceID, fileMetadata: RCSFileTransferMetadata,
                    destinationFileURL: URL) {
            self.init(cellularServiceID: cellularServiceID, fileURL: fileMetadata.url,
                      destinationFileURL: destinationFileURL)
            self.fileMetadata = fileMetadata
        }
    }

    /// O pedido de mandar um arquivo (e a miniatura) ao servidor de transferência.
    public struct FileUploadRequest: Sendable {
        public var cellularServiceID: CellularServiceID
        public var fileURL: URL
        public var contentType: UTType?
        public var thumbnailURL: URL?
        public var thumbnailContentType: UTType?
        public var isEndToEndEncrypted: Bool

        public init(cellularServiceID: CellularServiceID, fileURL: URL, contentType: UTType? = nil,
                    thumbnailURL: URL? = nil, thumbnailContentType: UTType? = nil) {
            self.cellularServiceID = cellularServiceID
            self.fileURL = fileURL
            self.contentType = contentType
            self.thumbnailURL = thumbnailURL
            self.thumbnailContentType = thumbnailContentType
            self.isEndToEndEncrypted = false
        }
    }
}

extension RCSService.FileDownloadRequest {
    /// O que o servidor informou do arquivo baixado.
    public struct Metadata: Sendable {
        public let suggestedFileName: String?
        public let contentType: UTType?

        @_spi(mOS) public init(suggestedFileName: String?, contentType: UTType?) {
            self.suggestedFileName = suggestedFileName
            self.contentType = contentType
        }
    }
}

extension RCSService.FileUploadRequest {
    /// Os metadados do arquivo enviado, para montar a RCSMessage.FileTransfer.
    public struct Metadata: Sendable {
        public let transactionID: UUID
        public let fileMetadata: RCSFileTransferMetadata
        public let thumbnailMetadata: RCSFileTransferMetadata?

        @_spi(mOS) public init(transactionID: UUID, fileMetadata: RCSFileTransferMetadata,
                               thumbnailMetadata: RCSFileTransferMetadata?) {
            self.transactionID = transactionID
            self.fileMetadata = fileMetadata
            self.thumbnailMetadata = thumbnailMetadata
        }
    }
}

// MARK: - Respostas a sugestões, informações de empresa e revogação

extension RCSService {
    /// A resposta do usuário a uma sugestão de uma empresa.
    public struct SuggestionResponse: Sendable {
        public var cellularServiceID: CellularServiceID
        public var destination: RCSHandle
        public var messageID: RCSMessageID
        public var originatingMessageID: RCSMessageID
        public var suggestion: RCSService.Business.Suggestion

        public init(cellularServiceID: CellularServiceID, destination: RCSHandle, messageID: RCSMessageID,
                    originatingMessageID: RCSMessageID, suggestion: RCSService.Business.Suggestion) {
            self.cellularServiceID = cellularServiceID
            self.destination = destination
            self.messageID = messageID
            self.originatingMessageID = originatingMessageID
            self.suggestion = suggestion
        }
    }

    /// O pedido das informações de uma empresa.
    public struct BusinessInformationRequest: Sendable {
        public enum CachePolicy: Codable, Sendable, Equatable {
            case cacheOnly
            case remoteOnly
            case cacheOrRemote
        }

        public var cellularServiceID: CellularServiceID
        public var handle: RCSHandle.URI
        public var cachePolicy: RCSService.BusinessInformationRequest.CachePolicy

        /// O identificador da mensagem de boas-vindas pedida e o contexto dela.
        public struct WelcomeMessageInformation: Sendable {
            public var identifier: String
            public var contextualInformation: String?

            public init(identifier: String, contextualInformation: String? = nil) {
                self.identifier = identifier
                self.contextualInformation = contextualInformation
            }
        }

        public var welcomeMessageInformation: RCSService.BusinessInformationRequest.WelcomeMessageInformation?

        public init(cellularServiceID: CellularServiceID, handle: RCSHandle.URI,
                    cachePolicy: RCSService.BusinessInformationRequest.CachePolicy = .cacheOrRemote) {
            self.cellularServiceID = cellularServiceID
            self.handle = handle
            self.cachePolicy = cachePolicy
            self.welcomeMessageInformation = nil
        }
    }

    /// O pedido de revogar (apagar no destino) uma mensagem enviada.
    public struct RevokeMessageRequest: Sendable {
        public var cellularServiceID: CellularServiceID
        public var handle: RCSHandle
        public var messageID: RCSMessageID

        public init(cellularServiceID: CellularServiceID, handle: RCSHandle, messageID: RCSMessageID) {
            self.cellularServiceID = cellularServiceID
            self.handle = handle
            self.messageID = messageID
        }
    }

    /// O pedido de mandar uma mensagem cifrada de ponta a ponta.
    public struct SendEncryptedMessageRequest: Sendable {
        /// O resultado: o recibo de envio seguro, quando houver.
        public struct Result: Sendable {
            public let secureSendReceipt: RCSMessage.SecureSendReceipt?
        }

        internal enum _Conteudo: Sendable {
            case text(RCSMessage.Text)
            case fileTransfer(RCSMessage.FileTransfer)
            case geolocationPush(RCSMessage.GeolocationPush)
            case reply(RCSMessage.Reply)
            case reaction(RCSMessage.Reaction)
            case customReaction(RCSMessage.CustomReaction)
        }

        internal var _conteudo: _Conteudo
        internal var _destino: RCSHandle
        internal var _servico: CellularServiceID
        internal var _id: RCSMessageID
        public var secureSendReceipt: RCSMessage.SecureSendReceipt?

        internal init(_ c: _Conteudo, _ destination: RCSHandle, _ cellularServiceID: CellularServiceID,
                      _ messageID: RCSMessageID) {
            self._conteudo = c
            self._destino = destination
            self._servico = cellularServiceID
            self._id = messageID
            self.secureSendReceipt = nil
        }

        public init(content: RCSMessage.Text, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.text(content), destination, cellularServiceID, messageID)
        }

        public init(content: RCSMessage.FileTransfer, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.fileTransfer(content), destination, cellularServiceID, messageID)
        }

        public init(content: RCSMessage.GeolocationPush, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.geolocationPush(content), destination, cellularServiceID, messageID)
        }

        public init(content: RCSMessage.Reply, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.reply(content), destination, cellularServiceID, messageID)
        }

        public init(content: RCSMessage.Reaction, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.reaction(content), destination, cellularServiceID, messageID)
        }

        public init(content: RCSMessage.CustomReaction, destination: RCSHandle, cellularServiceID: CellularServiceID,
                    messageID: RCSMessageID) {
            self.init(.customReaction(content), destination, cellularServiceID, messageID)
        }
    }
}

// MARK: - Conversas em grupo

extension RCSService {
    public struct AddGroupChatParticipantsRequest: Sendable {
        public struct Result: Sendable {
            public let added: [RCSHandle.URI]
        }

        public var cellularServiceID: CellularServiceID
        public var groupHandle: RCSHandle.Group
        public var participants: [RCSHandle.URI]
        public var isEndToEndEncrypted: Bool

        public init(cellularServiceID: CellularServiceID, groupHandle: RCSHandle.Group, participants: [RCSHandle.URI]) {
            self.cellularServiceID = cellularServiceID
            self.groupHandle = groupHandle
            self.participants = participants
            self.isEndToEndEncrypted = false
        }
    }

    public struct RemoveGroupChatParticipantsRequest: Sendable {
        public struct Result: Sendable {
            public let removed: [RCSHandle.URI]
        }

        public var cellularServiceID: CellularServiceID
        public var groupHandle: RCSHandle.Group
        public var participants: [RCSHandle.URI]
        public var isEndToEndEncrypted: Bool

        public init(cellularServiceID: CellularServiceID, groupHandle: RCSHandle.Group, participants: [RCSHandle.URI]) {
            self.cellularServiceID = cellularServiceID
            self.groupHandle = groupHandle
            self.participants = participants
            self.isEndToEndEncrypted = false
        }
    }

    public struct ChangeGroupChatSubjectRequest: Sendable {
        public var cellularServiceID: CellularServiceID
        public var groupHandle: RCSHandle.Group
        public var newSubject: String
        public var isEndToEndEncrypted: Bool

        public init(cellularServiceID: CellularServiceID, groupHandle: RCSHandle.Group, newSubject: String) {
            self.cellularServiceID = cellularServiceID
            self.groupHandle = groupHandle
            self.newSubject = newSubject
            self.isEndToEndEncrypted = false
        }
    }

    public struct LeaveGroupChatRequest: Sendable {
        public var cellularServiceID: CellularServiceID
        public var groupHandle: RCSHandle.Group

        public init(cellularServiceID: CellularServiceID, groupHandle: RCSHandle.Group) {
            self.cellularServiceID = cellularServiceID
            self.groupHandle = groupHandle
        }
    }

    public struct CreateGroupChatRequest: Sendable {
        public struct Result: Sendable {
            public let groupHandle: RCSHandle.Group
            public let participants: [RCSHandle.URI]
            public let subject: String?
            public let isEndToEndEncrypted: Bool
        }

        public var cellularServiceID: CellularServiceID
        public var participants: [RCSHandle.URI]
        public var subject: String
        public var isEndToEndEncrypted: Bool

        public init(cellularServiceID: CellularServiceID, participants: [RCSHandle.URI], subject: String) {
            self.cellularServiceID = cellularServiceID
            self.participants = participants
            self.subject = subject
            self.isEndToEndEncrypted = false
        }
    }

    public struct GroupChatEndedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
        public let endedBy: RCSHandle.URI
        public let isEndToEndEncrypted: Bool
    }

    public struct GroupChatParticipantsAddedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
        public let addedParticipants: [RCSHandle.URI]
        public let addedBy: RCSHandle.URI
        public let isEndToEndEncrypted: Bool
    }

    public struct GroupChatParticipantsRemovedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
        public let removedParticipants: [RCSHandle.URI]
        public let removedBy: RCSHandle.URI
        public let removedCurrentUser: Bool
        public let isEndToEndEncrypted: Bool
    }

    public struct GroupChatSubjectUpdatedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
        public let newSubject: String
        public let changedBy: RCSHandle.URI
        public let isEndToEndEncrypted: Bool
    }

    public struct GroupChatSubjectInvalidatedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
    }

    public struct GroupChatStartedEvent: Sendable {
        public let cellularServiceID: CellularServiceID
        public let groupHandle: RCSHandle.Group
        public let participants: [RCSHandle.URI]
        public let subject: String
        public let creator: RCSHandle.URI
        public let isEndToEndEncrypted: Bool
    }
}
