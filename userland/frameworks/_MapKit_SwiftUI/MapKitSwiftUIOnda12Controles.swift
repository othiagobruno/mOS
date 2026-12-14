// mOS — _MapKit_SwiftUI: os controles do mapa (MapCompass, MapPitchToggle, MapPitchSlider, MapZoomStepper,
// MapScaleView, MapUserLocationButton, MapLocationCompass) e o LookAroundPreview. Dentro do mapControls eles agem no
// Map em volta; fora dele, no Map do mesmo escopo (Map(scope:) ou mapScope com o mesmo Namespace.ID). Sem mapa, não
// aparecem, como no MapKit.
public import Foundation
public import OpenSwiftUI
public import CoreGraphics
import Combine

// MARK: - o mapa de um controle

/// Acha o mapa do controle (o de volta ou o do escopo) e desenha o controle com ele.
internal struct _MKAlvo<V: View>: View {
    let escopo: Namespace.ID?
    let conteudo: (_MKEstadoMapa) -> V
    @Environment(\._mkAmbiente) private var amb

    init(escopo: Namespace.ID?, @ViewBuilder conteudo: @escaping (_MKEstadoMapa) -> V) {
        self.escopo = escopo
        self.conteudo = conteudo
    }

    var body: some View {
        if let e = amb.estadoMapa, escopo == nil || escopo == amb.escopo {
            _MKObservado(estado: e, conteudo: conteudo)
        } else if let id = escopo ?? amb.escopo {
            _MKPorEscopo(entrada: _MKRegistro.entrada(id), conteudo: conteudo)
        }
    }
}

internal struct _MKPorEscopo<V: View>: View {
    @ObservedObject var entrada: _MKEntradaEscopo
    let conteudo: (_MKEstadoMapa) -> V

    var body: some View {
        if let e = entrada.estado { _MKObservado(estado: e, conteudo: conteudo) }
    }
}

internal struct _MKObservado<V: View>: View {
    @ObservedObject var estado: _MKEstadoMapa
    let conteudo: (_MKEstadoMapa) -> V

    var body: some View { conteudo(estado) }
}

extension _MKEstadoMapa {
    var camera: MapCamera { cameraUsuario ?? cameraAtual }
}

/// O fundo dos controles: um quadro arredondado translúcido.
internal struct _MKFundoControle: ViewModifier {
    func body(content: Content) -> some View {
        content
            .background(RoundedRectangle(cornerRadius: 7).fill(.regularMaterial))
            .overlay(RoundedRectangle(cornerRadius: 7).stroke(Color.black.opacity(0.12), lineWidth: 0.5))
            .shadow(color: Color.black.opacity(0.12), radius: 2, y: 1)
    }
}

/// A rosa dos ventos girada pelo rumo (o norte em vermelho).
internal struct _MKRosa: View {
    let rumo: Double
    let tamanho: CGFloat

    var body: some View {
        ZStack {
            Circle().fill(.regularMaterial)
            Circle().stroke(Color.black.opacity(0.15), lineWidth: 0.5)
            VStack(spacing: 0) {
                _MKPonta().rotation(.degrees(180)).fill(Color.red).frame(width: tamanho * 0.22, height: tamanho * 0.32)
                _MKPonta().fill(Color.gray).frame(width: tamanho * 0.22, height: tamanho * 0.32)
            }
            Text("N").font(.system(size: tamanho * 0.2, weight: .bold)).foregroundStyle(Color.red)
                .offset(y: -tamanho * 0.36)
        }
        .frame(width: tamanho, height: tamanho)
        .rotationEffect(.degrees(-rumo))
        .shadow(color: Color.black.opacity(0.15), radius: 2, y: 1)
    }
}

// MARK: - MapCompass

/// A bússola: mostra o rumo do mapa e, clicada, volta o norte para cima. Com a visibilidade automática, some com o
/// norte para cima (como no MapKit).
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapCompass: View {
    internal let _escopo: Namespace.ID?
    @Environment(\._mkAmbiente) private var amb

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        let vis = amb.visibilidadeControles
        return _MKAlvo(escopo: _escopo) { e in
            let rumo = e.camera.heading
            if vis == .visible || abs(rumo) > 0.5 && abs(rumo - 360) > 0.5 {
                _MKRosa(rumo: rumo, tamanho: 36)
                    .onTapGesture {
                        var c = e.camera
                        c.heading = 0
                        e.mover(c, fim: true)
                    }
                    .accessibilityLabel(Text("Bússola"))
            }
        }
    }
}

// MARK: - MapLocationCompass

/// A bússola do rumo do usuário. Sem serviço de localização nem de rumo no mOS, ela mostra o rumo do mapa.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapLocationCompass: View {
    internal let _escopo: Namespace.ID?

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        _MKAlvo(escopo: _escopo) { e in
            _MKRosa(rumo: e.camera.heading, tamanho: 36)
                .accessibilityLabel(Text("Bússola"))
        }
    }
}

// MARK: - MapPitchToggle e MapPitchSlider

/// Alterna a câmera entre a vista de cima (2D) e a inclinada (3D). O desenho do mOS é sempre plano: a inclinação fica
/// na câmera (e no vínculo da posição), sem perspectiva.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapPitchToggle: View {
    internal let _escopo: Namespace.ID?

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        _MKAlvo(escopo: _escopo) { e in
            let inclinado = e.camera.pitch > 0
            Button {
                var c = e.camera
                c.pitch = inclinado ? 0 : 60
                e.mover(c, fim: true)
            } label: {
                Text(inclinado ? "2D" : "3D").font(.system(size: 12, weight: .semibold)).frame(width: 32, height: 28)
            }
            .buttonStyle(.plain)
            .disabled(!e.modos.contains(.pitch))
            .modifier(_MKFundoControle())
        }
    }
}

/// O controle deslizante da inclinação (0° a 80°).
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapPitchSlider: View {
    internal let _escopo: Namespace.ID?

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        _MKAlvo(escopo: _escopo) { e in
            Slider(value: Binding(get: { e.camera.pitch }, set: { v in
                var c = e.camera
                c.pitch = v
                e.mover(c, fim: false)
            }), in: 0...80) { fim in
                if !fim { e.mover(e.camera, fim: true) }
            }
            .frame(width: 100)
            .padding(.horizontal, 6)
            .disabled(!e.modos.contains(.pitch))
            .modifier(_MKFundoControle())
        }
    }
}

// MARK: - MapZoomStepper

/// Os botões − e + de zoom (cada clique muda a distância da câmera pela metade ou pelo dobro).
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapZoomStepper: View {
    internal let _escopo: Namespace.ID?

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        _MKAlvo(escopo: _escopo) { e in
            HStack(spacing: 0) {
                Button { e.ampliar(0.5) } label: {
                    Image(systemName: "minus").frame(width: 28, height: 26)
                }
                .buttonStyle(.plain)
                .accessibilityLabel(Text("Reduzir"))
                Rectangle().fill(Color.black.opacity(0.15)).frame(width: 0.5, height: 16)
                Button { e.ampliar(2) } label: {
                    Image(systemName: "plus").frame(width: 28, height: 26)
                }
                .buttonStyle(.plain)
                .accessibilityLabel(Text("Ampliar"))
            }
            .disabled(!e.modos.contains(.zoom))
            .modifier(_MKFundoControle())
        }
    }
}

// MARK: - MapScaleView

/// A escala do mapa: uma barra com uma distância redonda (em metros e quilômetros) no centro da vista.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapScaleView: View {
    internal let _alinhamento: HorizontalAlignment
    internal let _escopo: Namespace.ID?

    @_disfavoredOverload @MainActor @preconcurrency public init(anchorEdge: HorizontalEdge = .leading, scope: Namespace.ID? = nil) {
        _alinhamento = anchorEdge == .leading ? .leading : .trailing
        _escopo = scope
    }

    @MainActor @preconcurrency public init(alignment: HorizontalAlignment = .leading, scope: Namespace.ID? = nil) {
        _alinhamento = alignment
        _escopo = scope
    }

    /// a distância redonda que cabe em até `largura` pontos e a largura dela
    internal static func escala(metrosPorPonto: Double, largura: Double) -> (metros: Double, pontos: Double) {
        let maximo = metrosPorPonto * largura
        guard maximo.isFinite, maximo > 0 else { return (0, 0) }
        let p = pow(10, floor(log10(maximo)))
        let passo = [5.0, 2, 1].first { $0 * p <= maximo } ?? 1
        let m = passo * p
        return (m, m / metrosPorPonto)
    }

    internal static func texto(_ m: Double) -> String {
        if m >= 1000 {
            let km = m / 1000
            return km == km.rounded() ? "\(Int(km)) km" : String(format: "%.1f km", km)
        }
        return "\(Int(m.rounded())) m"
    }

    @MainActor @preconcurrency public var body: some View {
        let alinhamento = _alinhamento
        return _MKAlvo(escopo: _escopo) { e in
            let v = e.vista
            let lat = _MKProjecao.coordenada(v.centro).latitude
            let mpp = v.escala / _MKProjecao.pontosPorMetro(lat)
            let s = MapScaleView.escala(metrosPorPonto: mpp, largura: 100)
            VStack(alignment: alinhamento, spacing: 2) {
                Text(verbatim: MapScaleView.texto(s.metros)).font(.system(size: 10, weight: .medium))
                ZStack(alignment: .leading) {
                    Rectangle().fill(Color.white).frame(width: CGFloat(s.pontos) + 2, height: 5)
                    Rectangle().fill(Color.black.opacity(0.75)).frame(width: CGFloat(s.pontos), height: 3).offset(x: 1)
                }
            }
            .padding(4)
            .accessibilityLabel(Text(verbatim: MapScaleView.texto(s.metros)))
        }
    }
}

// MARK: - MapUserLocationButton

/// O botão de ir para a localização do usuário. O mOS não tem serviço de localização: o botão fica desativado, como no
/// MapKit com os serviços de localização desligados.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapUserLocationButton: View {
    internal let _escopo: Namespace.ID?

    @MainActor @preconcurrency public init(scope: Namespace.ID? = nil) { _escopo = scope }

    @MainActor @preconcurrency public var body: some View {
        _MKAlvo(escopo: _escopo) { _ in
            Button {} label: {
                Image(systemName: "location").frame(width: 30, height: 28)
            }
            .buttonStyle(.plain)
            .disabled(true)
            .modifier(_MKFundoControle())
            .accessibilityLabel(Text("Localização atual"))
        }
    }
}

// MARK: - LookAroundPreview

/// A prévia do Olhar ao Redor. O mOS não tem as imagens de rua (nem cria MKLookAroundScene): sem cena, a prévia mostra
/// o estado vazio do MapKit; com uma, avisa que as imagens não estão disponíveis. O selo fica na posição pedida.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct LookAroundPreview: View {
    internal let _cena: Binding<MKLookAroundScene?>
    internal let _navegacao: Bool
    internal let _rotulos: Bool
    internal let _pontos: PointOfInterestCategories
    internal let _selo: MKLookAroundBadgePosition

    @MainActor @preconcurrency public init(initialScene: MKLookAroundScene?, allowsNavigation: Bool = true, showsRoadLabels: Bool = true, pointsOfInterest: PointOfInterestCategories = .all, badgePosition: MKLookAroundBadgePosition = .topLeading) {
        _cena = .constant(initialScene)
        _navegacao = allowsNavigation
        _rotulos = showsRoadLabels
        _pontos = pointsOfInterest
        _selo = badgePosition
    }

    @MainActor @preconcurrency public init(scene: Binding<MKLookAroundScene?>, allowsNavigation: Bool = true, showsRoadLabels: Bool = true, pointsOfInterest: PointOfInterestCategories = .all, badgePosition: MKLookAroundBadgePosition = .topLeading) {
        _cena = scene
        _navegacao = allowsNavigation
        _rotulos = showsRoadLabels
        _pontos = pointsOfInterest
        _selo = badgePosition
    }

    @MainActor @preconcurrency public var body: some View {
        let alinhamento: Alignment
        switch _selo {
        case .topTrailing: alinhamento = .topTrailing
        case .bottomTrailing: alinhamento = .bottomTrailing
        default: alinhamento = .topLeading
        }
        let temCena = _cena.wrappedValue != nil
        return ZStack(alignment: alinhamento) {
            RoundedRectangle(cornerRadius: 8).fill(Color(white: 0.88))
            VStack(spacing: 6) {
                Image(systemName: "binoculars").font(.system(size: 22)).foregroundStyle(Color.secondary)
                Text(temCena ? "Imagens do Olhar ao Redor indisponíveis" : "Sem prévia do Olhar ao Redor")
                    .font(.caption).foregroundStyle(Color.secondary).multilineTextAlignment(.center)
            }
            .padding(8)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            Text("Olhar ao Redor").font(.system(size: 10, weight: .semibold)).foregroundStyle(Color.white)
                .padding(.horizontal, 6).padding(.vertical, 3)
                .background(Capsule().fill(Color.black.opacity(0.55)))
                .padding(6)
        }
        .clipShape(RoundedRectangle(cornerRadius: 8))
    }
}
