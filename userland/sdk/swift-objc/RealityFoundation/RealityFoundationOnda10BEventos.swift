// mOS — RealityFoundation, onda 10 (grupo B): eventos de estado de ancoragem (macOS 26). O mOS não rastreia o mundo
// físico (sem ARKit), então nenhuma âncora chega a ancorar ou a falhar e estes eventos não são publicados, como o
// SceneEvents.AnchoredStateChanged; os tipos existem para o app assinar e compilar o mesmo código do macOS.
import Foundation

public enum AnchorStateEvents {
    public struct DidAnchor: Event {
        public enum Reason: Sendable, Equatable {
            case newAnchor
            case reanchor
        }

        public let entity: Entity
        public let reason: AnchorStateEvents.DidAnchor.Reason
    }

    public struct WillUnanchor: Event {
        public enum Reason: Sendable, Hashable {
            case anchorDisqualified
            case authorizationFailed
        }

        public let entity: Entity
        public let reason: AnchorStateEvents.WillUnanchor.Reason
    }

    public struct DidFailToAnchor: Event {
        public enum Reason: Sendable, Hashable {
            case addAnchorFailed
            case maximumLimitReached
            case anchorNotSupported
            case unspecified
        }

        public let entity: Entity
        public let reason: AnchorStateEvents.DidFailToAnchor.Reason
    }
}

extension AnchorStateEvents.DidAnchor.Reason: Hashable {}
