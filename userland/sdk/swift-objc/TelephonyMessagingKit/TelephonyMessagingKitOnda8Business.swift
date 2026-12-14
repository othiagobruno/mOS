// mOS — overlay Swift do TelephonyMessagingKit: as informações de empresa do RCS (RCSService.Business): endereços,
// mídia, nomes, menu persistente, sugestões, ações, cartões e carrosséis. Assinaturas do
// TelephonyMessagingKit.swiftinterface do SDK; código do mOS. São tipos de valor que chegam decodificados do
// serviço RCS; os inicializadores memberwise ficam em @_spi(mOS).
import Foundation
import CoreGraphics
import UniformTypeIdentifiers

extension RCSService {
    /// As informações de uma empresa (chatbot) RCS.
    public struct Business: Codable, Sendable {
        public let communicationAddress: RCSService.Business.CommunicationAddress?
        public let mediaEntries: [RCSService.Business.MediaEntry]
        public let organizationNames: [RCSService.Business.OrganizationName]
        public let description: String?
        public let categoryNames: [String]
        public let version: String?
        public let providerName: String?
        public let emailAddress: String?
        public let backgroundImageURL: URL?
        public let websiteURL: URL?
        public let termsAndConditionsURL: URL?
        public let addressEntries: [RCSService.Business.AddressEntry]
        public let persistentMenu: RCSService.Business.Menu?
        public let styleSheetTemplateURL: URL?
        public let verificationDetails: RCSService.Business.VerificationDetails?
        private let themeColorBase64URLEncoded: String?
        public let capabilities: RCSService.Business.Capabilities?
        public let welcomeMessage: RCSService.Business.WelcomeMessage?

        @_spi(mOS) public init(communicationAddress: RCSService.Business.CommunicationAddress?,
                               mediaEntries: [RCSService.Business.MediaEntry],
                               organizationNames: [RCSService.Business.OrganizationName], description: String?,
                               categoryNames: [String], version: String?, providerName: String?,
                               emailAddress: String?, backgroundImageURL: URL?, websiteURL: URL?,
                               termsAndConditionsURL: URL?, addressEntries: [RCSService.Business.AddressEntry],
                               persistentMenu: RCSService.Business.Menu?, styleSheetTemplateURL: URL?,
                               verificationDetails: RCSService.Business.VerificationDetails?,
                               themeColorBase64URLEncoded: String?,
                               capabilities: RCSService.Business.Capabilities?,
                               welcomeMessage: RCSService.Business.WelcomeMessage?) {
            self.communicationAddress = communicationAddress
            self.mediaEntries = mediaEntries
            self.organizationNames = organizationNames
            self.description = description
            self.categoryNames = categoryNames
            self.version = version
            self.providerName = providerName
            self.emailAddress = emailAddress
            self.backgroundImageURL = backgroundImageURL
            self.websiteURL = websiteURL
            self.termsAndConditionsURL = termsAndConditionsURL
            self.addressEntries = addressEntries
            self.persistentMenu = persistentMenu
            self.styleSheetTemplateURL = styleSheetTemplateURL
            self.verificationDetails = verificationDetails
            self.themeColorBase64URLEncoded = themeColorBase64URLEncoded
            self.capabilities = capabilities
            self.welcomeMessage = welcomeMessage
        }

        /// A cor do tema da empresa. O serviço manda a cor em base64url: 3 bytes (RGB) ou 4 (RGBA); um texto
        /// "#RRGGBB"/"#RRGGBBAA" também é aceito. Sem cor válida, nil.
        public var themeColor: CGColor? {
            guard let texto = themeColorBase64URLEncoded, !texto.isEmpty else { return nil }
            if let c = Business._corHex(texto) { return c }
            var b64 = texto.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
            while b64.count % 4 != 0 { b64 += "=" }
            guard let dados = Data(base64Encoded: b64) else { return nil }
            let v = [UInt8](dados)
            if v.count == 3 || v.count == 4 {
                let a = v.count == 4 ? CGFloat(v[3]) / 255 : 1
                return Business._srgb(CGFloat(v[0]) / 255, CGFloat(v[1]) / 255, CGFloat(v[2]) / 255, a)
            }
            if let s = String(data: dados, encoding: .utf8) { return Business._corHex(s) }
            return nil
        }

        /// o CGColorCreateSRGB do libSystem devolve a cor com +1 (o cabeçalho do mOS não anota o retorno)
        private static func _srgb(_ r: CGFloat, _ g: CGFloat, _ b: CGFloat, _ a: CGFloat) -> CGColor {
            CGColorCreateSRGB(r, g, b, a).takeRetainedValue()
        }

        private static func _corHex(_ texto: String) -> CGColor? {
            var s = Substring(texto.trimmingCharacters(in: .whitespaces))
            guard s.first == "#" else { return nil }
            s = s.dropFirst()
            guard s.count == 6 || s.count == 8, let n = UInt32(s, radix: 16) else { return nil }
            let r, g, b, a: UInt32
            if s.count == 6 {
                r = (n >> 16) & 0xff; g = (n >> 8) & 0xff; b = n & 0xff; a = 0xff
            } else {
                r = (n >> 24) & 0xff; g = (n >> 16) & 0xff; b = (n >> 8) & 0xff; a = n & 0xff
            }
            return Business._srgb(CGFloat(r) / 255, CGFloat(g) / 255, CGFloat(b) / 255, CGFloat(a) / 255)
        }
    }
}

extension RCSService.Business {
    /// O telefone de contato da empresa.
    public struct TelephoneDetails: Codable, Equatable, Sendable {
        public let label: String
        public let phoneNumber: String
        public let phoneNumberType: String

        @_spi(mOS) public init(label: String, phoneNumber: String, phoneNumberType: String) {
            self.label = label
            self.phoneNumber = phoneNumber
            self.phoneNumberType = phoneNumberType
        }
    }

    /// Um URI de contato da empresa.
    public struct URIEntry: Codable, Equatable, Sendable {
        public enum URIType: Codable, Equatable, Sendable {
            case sip
            case other
        }

        public enum Label: Codable, Equatable, Sendable {
            case serviceID
            case sms
        }

        public let uri: URL
        public let type: RCSService.Business.URIEntry.URIType
        public let label: RCSService.Business.URIEntry.Label

        @_spi(mOS) public init(uri: URL, type: RCSService.Business.URIEntry.URIType,
                               label: RCSService.Business.URIEntry.Label) {
            self.uri = uri
            self.type = type
            self.label = label
        }
    }

    /// O endereço de comunicação: o telefone e os URIs.
    public struct CommunicationAddress: Codable, Equatable, Sendable {
        public let telephoneDetails: RCSService.Business.TelephoneDetails
        public let uriEntries: [RCSService.Business.URIEntry]

        @_spi(mOS) public init(telephoneDetails: RCSService.Business.TelephoneDetails,
                               uriEntries: [RCSService.Business.URIEntry]) {
            self.telephoneDetails = telephoneDetails
            self.uriEntries = uriEntries
        }
    }

    /// Uma mídia da empresa (URL e resumo SHA-256).
    public struct Media: Codable, Equatable, Sendable {
        public let url: URL
        public let sha256Digest: String?

        @_spi(mOS) public init(url: URL, sha256Digest: String?) {
            self.url = url
            self.sha256Digest = sha256Digest
        }
    }

    /// Uma entrada de mídia (o ícone/logo).
    public struct MediaEntry: Codable, Equatable, Sendable {
        public enum Label: Codable, Equatable, Sendable {
            case icon
        }

        public enum ContentType: Codable, Equatable, Sendable {
            case logo
            case other
        }

        public let label: RCSService.Business.MediaEntry.Label
        public let media: RCSService.Business.Media
        public let contentType: RCSService.Business.MediaEntry.ContentType

        @_spi(mOS) public init(label: RCSService.Business.MediaEntry.Label, media: RCSService.Business.Media,
                               contentType: RCSService.Business.MediaEntry.ContentType) {
            self.label = label
            self.media = media
            self.contentType = contentType
        }
    }

    /// Um nome da organização.
    public struct OrganizationName: Codable, Equatable, Sendable {
        public enum NameType: Codable, Equatable, Sendable {
            case officialName
        }

        public let displayName: String
        public let nameType: RCSService.Business.OrganizationName.NameType

        @_spi(mOS) public init(displayName: String, nameType: RCSService.Business.OrganizationName.NameType) {
            self.displayName = displayName
            self.nameType = nameType
        }
    }

    /// Um endereço postal da empresa.
    public struct AddressEntry: Codable, Equatable, Sendable {
        public let address: String
        public let label: String

        @_spi(mOS) public init(address: String, label: String) {
            self.address = address
            self.label = label
        }
    }

    /// A verificação da empresa.
    public struct VerificationDetails: Codable, Equatable, Sendable {
        public let isVerified: Bool
        public let verifiedBy: String?
        public let expirationDate: Date?

        @_spi(mOS) public init(isVerified: Bool, verifiedBy: String?, expirationDate: Date?) {
            self.isVerified = isVerified
            self.verifiedBy = verifiedBy
            self.expirationDate = expirationDate
        }
    }

    /// Os recursos que o chatbot da empresa aceita.
    public enum Feature: Codable, Equatable, Sendable {
        case business
        case businessStandalone
        case fileTransfer
        case chat
        case geoPush
        case reply
        case reaction
        case customReaction
    }

    /// A versão e os recursos do chatbot.
    public struct Capabilities: Codable, Equatable, Sendable {
        public let versionID: String
        public let supportedFeatures: [RCSService.Business.Feature]

        @_spi(mOS) public init(versionID: String, supportedFeatures: [RCSService.Business.Feature]) {
            self.versionID = versionID
            self.supportedFeatures = supportedFeatures
        }
    }

    /// A mensagem de boas-vindas da empresa.
    public struct WelcomeMessage: Codable, Equatable, Sendable {
        public enum Content: Codable, Equatable, Sendable {
            case prefilledText(String)
            case card(RCSService.Business.Card)
            case cardCarousel(RCSService.Business.CardCarousel)
        }

        public let content: RCSService.Business.WelcomeMessage.Content

        @_spi(mOS) public init(content: RCSService.Business.WelcomeMessage.Content) {
            self.content = content
        }
    }

    /// O menu persistente, com sugestões e submenus.
    public struct Menu: Codable, Equatable, Sendable {
        public enum Content: Codable, Equatable, Sendable {
            case suggestion(RCSService.Business.Suggestion)
            case submenu(RCSService.Business.Menu)
        }

        public let title: String?
        public let contents: [RCSService.Business.Menu.Content]

        @_spi(mOS) public init(title: String?, contents: [RCSService.Business.Menu.Content]) {
            self.title = title
            self.contents = contents
        }
    }

    /// Os dados que voltam à empresa quando o usuário escolhe uma sugestão.
    @_spi(mOS) public struct PostbackData: Codable, Equatable, Sendable {
        public let body: String
        public init(body: String) { self.body = body }
    }

    /// Uma resposta sugerida.
    public struct SuggestedReply: Codable, Equatable, Sendable {
        public let displayText: String
        @_spi(mOS) public let postbackData: RCSService.Business.PostbackData?

        @_spi(mOS) public init(displayText: String, postbackData: RCSService.Business.PostbackData?) {
            self.displayText = displayText
            self.postbackData = postbackData
        }
    }

    /// Abrir um URL.
    public struct OpenURLAction: Codable, Equatable, Sendable {
        public enum Detent: Codable, Sendable {
            case large
            case medium
            case mediumLarge
        }

        public enum Target: Codable, Equatable, Sendable {
            case defaultBrowser
            case inApp(detent: RCSService.Business.OpenURLAction.Detent)
        }

        public let url: URL
        public let target: RCSService.Business.OpenURLAction.Target

        @_spi(mOS) public init(url: URL, target: RCSService.Business.OpenURLAction.Target) {
            self.url = url
            self.target = target
        }
    }

    /// Discar um número.
    public struct DialPhoneNumberAction: Codable, Equatable, Sendable {
        public let phoneNumber: String
        public let fallbackURL: URL?

        @_spi(mOS) public init(phoneNumber: String, fallbackURL: URL?) {
            self.phoneNumber = phoneNumber
            self.fallbackURL = fallbackURL
        }
    }

    /// Mostrar um lugar no mapa.
    public struct ShowLocationAction: Codable, Equatable, Sendable {
        public enum Method: Sendable {
            case coordinates(CLLocationCoordinate2D)
            case query(String)
        }

        public let method: RCSService.Business.ShowLocationAction.Method
        public let label: String?
        public let fallbackURL: URL?

        @_spi(mOS) public init(method: RCSService.Business.ShowLocationAction.Method, label: String?,
                               fallbackURL: URL?) {
            self.method = method
            self.label = label
            self.fallbackURL = fallbackURL
        }
    }

    /// Criar um evento no calendário.
    public struct CreateCalendarEventAction: Codable, Equatable, Sendable {
        public let startTime: Date
        public let endTime: Date
        public let title: String
        public let description: String?
        public let fallbackURL: URL?

        @_spi(mOS) public init(startTime: Date, endTime: Date, title: String, description: String?,
                               fallbackURL: URL?) {
            self.startTime = startTime
            self.endTime = endTime
            self.title = title
            self.description = description
            self.fallbackURL = fallbackURL
        }
    }

    /// Escrever um texto para um número.
    public struct ComposeTextAction: Codable, Equatable, Sendable {
        public let phoneNumber: String
        public let text: String

        @_spi(mOS) public init(phoneNumber: String, text: String) {
            self.phoneNumber = phoneNumber
            self.text = text
        }
    }

    /// Gravar áudio ou vídeo para um número.
    public struct ComposeRecordingAction: Codable, Equatable, Sendable {
        public enum MediaType: Codable, Equatable, Sendable {
            case audio
            case video
        }

        public let phoneNumber: String
        public let mediaType: RCSService.Business.ComposeRecordingAction.MediaType

        @_spi(mOS) public init(phoneNumber: String, mediaType: RCSService.Business.ComposeRecordingAction.MediaType) {
            self.phoneNumber = phoneNumber
            self.mediaType = mediaType
        }
    }

    /// Uma ação sugerida.
    public struct SuggestedAction: Codable, Equatable, Sendable {
        public enum Action: Codable, Equatable, Sendable {
            case openURL(RCSService.Business.OpenURLAction)
            case dialPhoneNumber(RCSService.Business.DialPhoneNumberAction)
            case showLocation(RCSService.Business.ShowLocationAction)
            case sendLocation
            case createCalendarEvent(RCSService.Business.CreateCalendarEventAction)
            case composeRecording(RCSService.Business.ComposeRecordingAction)
            case composeText(RCSService.Business.ComposeTextAction)
            case sendDeviceSpecifics
            case enableDisplayedNotifications
        }

        public let displayText: String
        @_spi(mOS) public let postbackData: RCSService.Business.PostbackData?
        public let action: RCSService.Business.SuggestedAction.Action

        @_spi(mOS) public init(displayText: String, postbackData: RCSService.Business.PostbackData?,
                               action: RCSService.Business.SuggestedAction.Action) {
            self.displayText = displayText
            self.postbackData = postbackData
            self.action = action
        }
    }

    /// Um cartão rico.
    public struct Card: Codable, Equatable, Sendable {
        public let orientation: RCSService.Business.Card.Orientation
        public let titleFontStyle: RCSService.Business.Card.FontStyle
        public let descriptionFontStyle: RCSService.Business.Card.FontStyle
        public let styleSheetURL: URL?
        public let imageAlignment: RCSService.Business.Card.ImageAlignment?
        public let content: RCSService.Business.Card.Content

        @_spi(mOS) public init(orientation: RCSService.Business.Card.Orientation,
                               titleFontStyle: RCSService.Business.Card.FontStyle,
                               descriptionFontStyle: RCSService.Business.Card.FontStyle, styleSheetURL: URL?,
                               imageAlignment: RCSService.Business.Card.ImageAlignment?,
                               content: RCSService.Business.Card.Content) {
            self.orientation = orientation
            self.titleFontStyle = titleFontStyle
            self.descriptionFontStyle = descriptionFontStyle
            self.styleSheetURL = styleSheetURL
            self.imageAlignment = imageAlignment
            self.content = content
        }
    }

    /// Um carrossel de cartões.
    public struct CardCarousel: Codable, Equatable, Sendable {
        public let width: RCSService.Business.Card.Width
        public let titleFontStyle: RCSService.Business.Card.FontStyle
        public let descriptionFontStyle: RCSService.Business.Card.FontStyle
        public let styleSheetURL: URL?
        public let contents: [RCSService.Business.Card.Content]

        @_spi(mOS) public init(width: RCSService.Business.Card.Width,
                               titleFontStyle: RCSService.Business.Card.FontStyle,
                               descriptionFontStyle: RCSService.Business.Card.FontStyle, styleSheetURL: URL?,
                               contents: [RCSService.Business.Card.Content]) {
            self.width = width
            self.titleFontStyle = titleFontStyle
            self.descriptionFontStyle = descriptionFontStyle
            self.styleSheetURL = styleSheetURL
            self.contents = contents
        }
    }

    /// Uma sugestão: resposta ou ação.
    public enum Suggestion: Codable, Equatable, Sendable {
        case reply(RCSService.Business.SuggestedReply)
        case action(RCSService.Business.SuggestedAction)
    }
}

extension RCSService.Business.Card {
    public enum Orientation: Codable, Equatable, Sendable {
        case vertical
        case horizontal
    }

    /// O estilo da fonte (valores brutos do framework do macOS: itálico 1, negrito 2, sublinhado 4).
    public struct FontStyle: OptionSet, Codable, Equatable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }

        public static let italics = RCSService.Business.Card.FontStyle(rawValue: 1)
        public static let bold = RCSService.Business.Card.FontStyle(rawValue: 2)
        public static let underline = RCSService.Business.Card.FontStyle(rawValue: 4)

        public typealias ArrayLiteralElement = RCSService.Business.Card.FontStyle
        public typealias Element = RCSService.Business.Card.FontStyle
        public typealias RawValue = Int
    }

    /// A mídia do cartão.
    public struct Media: Codable, Equatable, Sendable {
        public enum Height: Codable, Equatable, Sendable {
            case short
            case medium
            case tall
        }

        public let url: URL
        public let contentType: UTType?
        public let fileSize: Measurement<UnitInformationStorage>
        public let thumbnailURL: URL?
        public let thumbnailContentType: UTType?
        public let thumbnailFileSize: Measurement<UnitInformationStorage>?
        public let displayHeight: RCSService.Business.Card.Media.Height
        public let description: String?

        @_spi(mOS) public init(url: URL, contentType: UTType?, fileSize: Measurement<UnitInformationStorage>,
                               thumbnailURL: URL?, thumbnailContentType: UTType?,
                               thumbnailFileSize: Measurement<UnitInformationStorage>?,
                               displayHeight: RCSService.Business.Card.Media.Height, description: String?) {
            self.url = url
            self.contentType = contentType
            self.fileSize = fileSize
            self.thumbnailURL = thumbnailURL
            self.thumbnailContentType = thumbnailContentType
            self.thumbnailFileSize = thumbnailFileSize
            self.displayHeight = displayHeight
            self.description = description
        }
    }

    public enum ImageAlignment: Codable, Equatable, Sendable {
        case left
        case right
    }

    /// O conteúdo de um cartão.
    public struct Content: Codable, Equatable, Sendable {
        public let media: RCSService.Business.Card.Media?
        public let title: String?
        public let description: String?
        public let suggestions: [RCSService.Business.Suggestion]

        @_spi(mOS) public init(media: RCSService.Business.Card.Media?, title: String?, description: String?,
                               suggestions: [RCSService.Business.Suggestion]) {
            self.media = media
            self.title = title
            self.description = description
            self.suggestions = suggestions
        }
    }

    public enum Width: Codable, Equatable, Sendable {
        case small
        case medium
    }
}

// o CLLocationCoordinate2D (struct C) não é Equatable nem Codable: comparação e codificação à mão
extension RCSService.Business.ShowLocationAction.Method: Equatable, Codable {
    private enum CodingKeys: String, CodingKey {
        case coordinates
        case query
    }

    private enum _ChavesCoordenada: String, CodingKey {
        case latitude
        case longitude
    }

    public static func == (lhs: RCSService.Business.ShowLocationAction.Method,
                           rhs: RCSService.Business.ShowLocationAction.Method) -> Bool {
        switch (lhs, rhs) {
        case let (.coordinates(a), .coordinates(b)): return a.latitude == b.latitude && a.longitude == b.longitude
        case let (.query(a), .query(b)): return a == b
        default: return false
        }
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        if c.contains(.coordinates) {
            let k = try c.nestedContainer(keyedBy: _ChavesCoordenada.self, forKey: .coordinates)
            self = .coordinates(CLLocationCoordinate2D(latitude: try k.decode(Double.self, forKey: .latitude),
                                                       longitude: try k.decode(Double.self, forKey: .longitude)))
        } else if c.contains(.query) {
            self = .query(try c.decode(String.self, forKey: .query))
        } else {
            throw DecodingError.dataCorrupted(DecodingError.Context(
                codingPath: c.codingPath, debugDescription: "Nenhum caso de ShowLocationAction.Method."))
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .coordinates(let p):
            var k = c.nestedContainer(keyedBy: _ChavesCoordenada.self, forKey: .coordinates)
            try k.encode(p.latitude, forKey: .latitude)
            try k.encode(p.longitude, forKey: .longitude)
        case .query(let q):
            try c.encode(q, forKey: .query)
        }
    }
}

extension RCSService.Business.URIEntry.URIType: Hashable {}
extension RCSService.Business.URIEntry.Label: Hashable {}
extension RCSService.Business.MediaEntry.Label: Hashable {}
extension RCSService.Business.MediaEntry.ContentType: Hashable {}
extension RCSService.Business.OrganizationName.NameType: Hashable {}
extension RCSService.Business.Feature: Hashable {}
extension RCSService.Business.OpenURLAction.Detent: Equatable {}
extension RCSService.Business.OpenURLAction.Detent: Hashable {}
extension RCSService.Business.ComposeRecordingAction.MediaType: Hashable {}
extension RCSService.Business.Card.Orientation: Hashable {}
extension RCSService.Business.Card.Media.Height: Hashable {}
extension RCSService.Business.Card.ImageAlignment: Hashable {}
extension RCSService.Business.Card.Width: Hashable {}
