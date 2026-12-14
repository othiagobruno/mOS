// mOS — DeviceActivity (Swift): DeviceActivityData, os segmentos de atividade e o DeviceActivityFilter.
//
// Os dados de uso vêm do banco do Tempo de Uso, que o sistema só entrega ao app autorizado pelo FamilyControls (e,
// no iOS, só dentro da extensão DeviceActivityReport). O mOS não tem esse banco: activityData(filteredBy:using:)
// termina com DeviceActivityData.Error.unauthorized quando o app não está autorizado e com .unavailable quando está
// (DeviceActivityAuthorization.isOverridden), porque não há dado nenhum a ler. Os tipos de valor são completos.

import Foundation
import ManagedSettings

// MARK: - dados

public struct DeviceActivityData: Hashable {
    public var user: DeviceActivityData.User
    public var device: DeviceActivityData.Device
    public var segmentInterval: DeviceActivityFilter.SegmentInterval
    public var lastUpdatedDate: Date

    init(user: User, device: Device, segmentInterval: DeviceActivityFilter.SegmentInterval, lastUpdatedDate: Date) {
        self.user = user
        self.device = device
        self.segmentInterval = segmentInterval
        self.lastUpdatedDate = lastUpdatedDate
    }

    public static func == (lhs: DeviceActivityData, rhs: DeviceActivityData) -> Bool {
        lhs.user == rhs.user && lhs.device == rhs.device && lhs.segmentInterval == rhs.segmentInterval
            && lhs.lastUpdatedDate == rhs.lastUpdatedDate
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(user)
        hasher.combine(device)
        hasher.combine(segmentInterval)
        hasher.combine(lastUpdatedDate)
    }
}

extension DeviceActivityData {
    public enum Error: LocalizedError, Hashable {
        case unavailable
        case unauthorized
        case missingData

        public var errorDescription: String? {
            switch self {
            case .unavailable: return "Os dados de atividade do aparelho não estão disponíveis."
            case .unauthorized: return "O app não tem autorização para ler a atividade do aparelho."
            case .missingData: return "Faltam dados de atividade para o período pedido."
            }
        }
    }

    public enum Policy: Hashable {
        case cached
        case live
    }

    /// a sequência de dados de um filtro; termina com o erro do estado da autorização (ver o topo do arquivo)
    public static func activityData(filteredBy filter: DeviceActivityFilter = .init(),
                                    using policy: DeviceActivityData.Policy = .cached)
        -> some AsyncSequence<DeviceActivityData, any Swift.Error> {
        _MOSSequenciaDeDados(erro: DeviceActivityAuthorization.isAuthorized ? .unavailable : .unauthorized)
    }

    public struct ActivitySegment: Hashable {
        public var dateInterval: DateInterval
        public var totalActivityDuration: TimeInterval
        public var longestActivity: DateInterval?
        public var firstPickup: Date?
        public var totalPickupsWithoutApplicationActivity: Int
    }

    public struct ApplicationActivity: Hashable {
        public var application: Application
        public var totalActivityDuration: TimeInterval
        public var numberOfPickups: Int
        public var numberOfNotifications: Int
    }

    public struct CategoryActivity: Hashable {
        public var category: ActivityCategory
        public var totalActivityDuration: TimeInterval
    }

    public struct Device: Hashable {
        public enum Model: Int, Hashable {
            case iPhone
            case iPod
            case iPad
            case mac
        }

        public var name: String?
        public var model: DeviceActivityData.Device.Model
    }

    public struct User: Hashable {
        public enum FamilyRole: Int, Hashable {
            case individual
            case child
        }

        public var appleID: String?
        public var nameComponents: PersonNameComponents?
        public var role: DeviceActivityData.User.FamilyRole
    }

    public struct WebDomainActivity: Hashable {
        public var webDomain: WebDomain
        public var totalActivityDuration: TimeInterval
    }
}

/// a sequência que termina logo com o erro: não há banco de uso de onde tirar elementos
struct _MOSSequenciaDeDados: AsyncSequence {
    typealias Element = DeviceActivityData
    let erro: DeviceActivityData.Error

    struct AsyncIterator: AsyncIteratorProtocol {
        var erro: DeviceActivityData.Error?
        mutating func next() async throws -> DeviceActivityData? {
            if let e = erro {
                erro = nil
                throw e
            }
            return nil
        }
    }

    func makeAsyncIterator() -> AsyncIterator { AsyncIterator(erro: erro) }
}

// MARK: - filtro

public struct DeviceActivityFilter: Equatable {
    public enum SegmentInterval: Hashable {
        case hourly(during: DateInterval = DateInterval(
            start: Calendar.current.startOfDay(for: .now),
            end: .now
        ))
        case daily(during: DateInterval)
        case weekly(during: DateInterval)
    }

    public struct Users: Hashable {
        let _papel: Int
        public static let children = Users(_papel: 1)
        public static let all = Users(_papel: 0)
    }

    public struct Devices: Hashable {
        let _modelos: Set<DeviceActivityData.Device.Model>
        public static let all = Devices(Set([.iPhone, .iPod, .iPad, .mac]))
        public init(_ models: Set<DeviceActivityData.Device.Model>) { _modelos = models }
    }

    public var segmentInterval: DeviceActivityFilter.SegmentInterval
    public let users: DeviceActivityFilter.Users?
    public let devices: DeviceActivityFilter.Devices?
    public var applications: Set<ApplicationToken>
    public var categories: Set<ActivityCategoryToken>
    public var webDomains: Set<WebDomainToken>

    public init(segment segmentInterval: DeviceActivityFilter.SegmentInterval = .hourly(),
                users: DeviceActivityFilter.Users, devices: DeviceActivityFilter.Devices,
                applications: Set<ApplicationToken> = [], categories: Set<ActivityCategoryToken> = [],
                webDomains: Set<WebDomainToken> = []) {
        self.segmentInterval = segmentInterval
        self.users = users
        self.devices = devices
        self.applications = applications
        self.categories = categories
        self.webDomains = webDomains
    }

    /// sem usuários: só os dados do próprio usuário
    public init(segment segmentInterval: DeviceActivityFilter.SegmentInterval = .hourly(),
                devices: DeviceActivityFilter.Devices? = nil, applications: Set<ApplicationToken> = [],
                categories: Set<ActivityCategoryToken> = [], webDomains: Set<WebDomainToken> = []) {
        self.segmentInterval = segmentInterval
        self.users = nil
        self.devices = devices
        self.applications = applications
        self.categories = categories
        self.webDomains = webDomains
    }

    public static func == (a: DeviceActivityFilter, b: DeviceActivityFilter) -> Bool {
        a.segmentInterval == b.segmentInterval && a.users == b.users && a.devices == b.devices
            && a.applications == b.applications && a.categories == b.categories && a.webDomains == b.webDomains
    }
}
