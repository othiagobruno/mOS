// mOS — overlay Swift do CoreTelephony: o CTSlicingManager (fatias de rede 5G por categoria de app). Assinaturas do
// CoreTelephony.swiftinterface do SDK; código do mOS.
//
// Como num aparelho sem fatiamento de rede: o mOS não tem modem nem rede celular, então não há fatia para ativar
// nem para listar. Toda operação assíncrona termina com POSIXError(.ENOTSUP), o erro que a documentação do SDK dá
// para "o fatiamento de rede não está disponível agora". As descrições e os valores brutos das categorias são os do
// framework do macOS (lidos do binário, só o valor).
import Foundation

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
public final class CTSlicingManager: Sendable {

    /// Uma fatia de rede ativa: a categoria de app, a classe de tráfego e a interface que leva o tráfego.
    public struct Slice: Sendable, Equatable {
        public let appCategory: CTSlicingManager.AppCategory
        public let trafficClass: CTSlicingManager.TrafficClass?
        public let networkInterfaceName: String

        internal init(appCategory: CTSlicingManager.AppCategory, trafficClass: CTSlicingManager.TrafficClass?,
                      networkInterfaceName: String) {
            self.appCategory = appCategory
            self.trafficClass = trafficClass
            self.networkInterfaceName = networkInterfaceName
        }

        public static func == (a: CTSlicingManager.Slice, b: CTSlicingManager.Slice) -> Bool {
            a.appCategory == b.appCategory && a.trafficClass == b.trafficClass
                && a.networkInterfaceName == b.networkInterfaceName
        }
    }

    /// As categorias de app que uma fatia pode otimizar.
    public enum AppCategory: Int, CaseIterable, Sendable {
        case gaming
        case communication
        case streaming
        @available(iOS 27.0, *)
        case missionCritical

        /// Todas as categorias da versão atual do sistema (o mOS se comporta como a mais nova: as quatro).
        public static var allCases: [CTSlicingManager.AppCategory] {
            [.gaming, .communication, .streaming, .missionCritical]
        }

        public var description: String {
            switch self {
            case .gaming: return "gaming"
            case .communication: return "communication"
            case .streaming: return "streaming"
            case .missionCritical: return "mission critical"
            }
        }

        // valores brutos do framework do macOS
        public init?(rawValue: Int) {
            switch rawValue {
            case 6014: self = .gaming
            case 9000: self = .communication
            case 9001: self = .streaming
            case 9500: self = .missionCritical
            default: return nil
            }
        }

        public var rawValue: Int {
            switch self {
            case .gaming: return 6014
            case .communication: return 9000
            case .streaming: return 9001
            case .missionCritical: return 9500
            }
        }
    }

    /// As classes de tráfego dentro de uma fatia.
    public enum TrafficClass: CaseIterable, Sendable {
        case any
        case background
        case responsiveData
        case avStreaming
        case responsiveAV
        case video
        case voice
        case signaling

        public var description: String {
            switch self {
            case .any: return "Any Traffic"
            case .background: return "Background"
            case .responsiveData: return "Responsive Data"
            case .avStreaming: return "Audio/Video Streaming"
            case .responsiveAV: return "Responsive Audio/Video"
            case .video: return "Video"
            case .voice: return "Voice"
            case .signaling: return "Signaling"
            }
        }
    }

    public static let shared = CTSlicingManager()

    private init() {}

    /// sem rede celular não há fatiamento: o erro documentado para "indisponível agora"
    private static func _semFatiamento() -> POSIXError { POSIXError(.ENOTSUP) }

    /// As categorias que a rede atual oferece. Sem rede celular, lança POSIXError.ENOTSUP.
    public final var availableSliceAppCategories: [CTSlicingManager.AppCategory] {
        get async throws { throw CTSlicingManager._semFatiamento() }
    }

    /// Pede à rede a fatia preferida para a categoria. Sem rede celular, lança POSIXError.ENOTSUP.
    public final func activatePreferredSliceForCategory(_ appCategory: CTSlicingManager.AppCategory) async throws {
        throw CTSlicingManager._semFatiamento()
    }

    /// Volta o tráfego do app para a rede padrão. Sem rede celular, lança POSIXError.ENOTSUP.
    public final func disableSlicing() async throws {
        throw CTSlicingManager._semFatiamento()
    }

    /// As fatias ativas do app. Sem rede celular, lança POSIXError.ENOTSUP.
    public final var activeSlices: [CTSlicingManager.Slice] {
        get async throws { throw CTSlicingManager._semFatiamento() }
    }
}

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension CTSlicingManager.AppCategory: Equatable {}

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension CTSlicingManager.AppCategory: Hashable {}

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension CTSlicingManager.AppCategory: RawRepresentable {}

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension CTSlicingManager.TrafficClass: Equatable {}

@available(iOS 26.3, *)
@available(watchOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension CTSlicingManager.TrafficClass: Hashable {}
