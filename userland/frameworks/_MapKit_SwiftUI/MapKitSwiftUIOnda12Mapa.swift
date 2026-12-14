// mOS — _MapKit_SwiftUI: o Map e as vistas dele (MapContentView, MapSelectableContentView, _DefaultMapContent,
// _DefaultAnnotatedMapContent), o MapReader e o MapProxy, e os modificadores de View do mapa (mapStyle, mapControls,
// mapControlVisibility, onMapCameraChange, mapScope, mapCameraKeyframeAnimator, mapFeatureSelection*,
// mapItemDetailSheet/Popover).
//
// O desenho: o MKMapSnapshotter do libSystem do mOS não tem ladrilhos (sem rede, devolve erro em MKErrorDomain), então o
// mapa é desenhado pelo próprio mOS num Canvas, na projeção de Mercator do MapKit: o fundo do estilo (padrão, imagens ou
// híbrido), a grade de latitude e longitude com os rótulos, as sobreposições (MapPolyline, MapPolygon, MapCircle) nos
// dois níveis do MKOverlayLevel, e por cima os marcadores e as anotações como vistas. Arrastar move o mapa, pinçar e o
// clique duplo ampliam, o giro de dois dedos muda o rumo (cada um conforme os MapInteractionModes); clicar num
// marcador o seleciona.
public import Foundation
public import OpenSwiftUI
public import CoreGraphics
import Combine

// MARK: - ambiente

/// O que os modificadores de View do mapa deixam para o Map e para os controles.
internal struct _MKAmbiente {
    var estilo: MapStyle = .standard
    var controles: AnyView? = nil
    var visibilidadeControles: Visibility = .automatic
    var aoMudarCamera: [(continua: Bool, acao: (MapCameraUpdateContext) -> Void)] = []
    var animador: _MKPedidoAnimacao? = nil
    var leitor: _MKLeitor? = nil
    var escopo: Namespace.ID? = nil
    /// o mapa em volta (para os controles dentro do mapControls)
    var estadoMapa: _MKEstadoMapa? = nil
    var selecaoElementoDesativada: ((MapFeature) -> Bool)? = nil
    var conteudoSelecaoElemento: ((MapFeature) -> AnyMapContent)? = nil
}

internal struct _MKChaveAmbiente: EnvironmentKey {
    nonisolated(unsafe) static let defaultValue = _MKAmbiente()
}

extension EnvironmentValues {
    internal var _mkAmbiente: _MKAmbiente {
        get { self[_MKChaveAmbiente.self] }
        set { self[_MKChaveAmbiente.self] = newValue }
    }
}

/// Um pedido de animação da câmera por quadros-chave (mapCameraKeyframeAnimator).
internal struct _MKPedidoAnimacao {
    var contador: Int
    var linhaDoTempo: (MapCamera) -> KeyframeTimeline<MapCamera>
}

// MARK: - estado de um mapa

/// O estado vivo de um Map: a câmera que o usuário deixou (gesto, controle ou animação), o tamanho e a moldura da vista,
/// e o que fazer quando a câmera muda (repassado pelo Map a cada desenho).
internal final class _MKEstadoMapa: ObservableObject {
    @Published var cameraUsuario: MapCamera? = nil
    @Published var folhaItem: MKMapItem? = nil
    var cameraAtual = MapCamera(centerCoordinate: CLLocationCoordinate2D(latitude: 0, longitude: 0), distance: 2.0e7)
    var tamanho = CGSize(width: 1, height: 1)
    var moldura = CGRect.zero
    var modos: MapInteractionModes = .all
    var ultimaEscrita: MapCameraPosition? = nil
    var inicioArrasto: MapCamera? = nil
    var inicioZoom: MapCamera? = nil
    var inicioGiro: MapCamera? = nil
    var ultimoToque: (Date, CGPoint)? = nil
    var animacao: Task<Void, Never>? = nil
    /// muda a câmera (fim: o movimento parou), com os limites, o vínculo e os avisos do Map
    var aoMover: ((MapCamera, Bool) -> Void)? = nil

    func mover(_ c: MapCamera, fim: Bool) {
        if let f = aoMover {
            f(c, fim)
        } else {
            cameraUsuario = c
        }
    }

    var vista: _MKVista { _MKProjecao.vista(cameraUsuario ?? cameraAtual, tamanho) }

    func ampliar(_ fator: Double) {
        var c = cameraUsuario ?? cameraAtual
        c.distance = c.distance / fator
        mover(c, fim: true)
    }
}

/// Os mapas com escopo (Map(scope:), mapScope): os controles de fora acham o mapa pelo Namespace.ID.
internal final class _MKEntradaEscopo: ObservableObject {
    @Published var estado: _MKEstadoMapa? = nil
}

internal enum _MKRegistro {
    nonisolated(unsafe) static var tabela: [Namespace.ID: _MKEntradaEscopo] = [:]

    static func entrada(_ id: Namespace.ID) -> _MKEntradaEscopo {
        if let e = tabela[id] { return e }
        let e = _MKEntradaEscopo()
        tabela[id] = e
        return e
    }
}

// MARK: - a fonte da posição

internal enum _MKFonte {
    case inicial(MapCameraPosition)
    case vinculo(Binding<MapCameraPosition>)
    case regiao(Binding<MKCoordinateRegion>)
    case retangulo(Binding<MKMapRect>)

    var posicao: MapCameraPosition {
        switch self {
        case let .inicial(p): return p
        case let .vinculo(b): return b.wrappedValue
        case let .regiao(b): return .region(b.wrappedValue)
        case let .retangulo(b): return .rect(b.wrappedValue)
        }
    }
}

/// O que um Map desenha e como ele responde.
internal struct _MKConfig {
    var elementos: [_MKElemento]
    var fonte: _MKFonte
    var limites: MapCameraBounds? = nil
    var modos: MapInteractionModes = .all
    var escopo: Namespace.ID? = nil
    var corresponde: ((AnyHashable) -> Bool)? = nil
    var selecionar: ((AnyHashable?) -> Void)? = nil
    var mostraControles = true
}

// MARK: - a paleta do estilo

internal struct _MKPaleta {
    var fundo: Color
    var borda: Color
    var grade: Color
    var gradeForte: Color
    var rotulo: Color

    init(_ s: MapStyle) {
        switch s._base {
        case .padrao:
            if s._enfase._suave {
                fundo = Color(red: 0.93, green: 0.93, blue: 0.92)
                grade = Color(white: 0.55).opacity(0.25)
                gradeForte = Color(white: 0.45).opacity(0.4)
            } else {
                fundo = Color(red: 0.96, green: 0.94, blue: 0.89)
                grade = Color(red: 0.45, green: 0.6, blue: 0.75).opacity(0.3)
                gradeForte = Color(red: 0.35, green: 0.5, blue: 0.7).opacity(0.5)
            }
            borda = Color(red: 0.67, green: 0.8, blue: 0.93)
            rotulo = Color(white: 0.35)
        case .imagens, .hibrido:
            fundo = Color(red: 0.13, green: 0.2, blue: 0.17)
            borda = Color(red: 0.07, green: 0.12, blue: 0.2)
            grade = Color.white.opacity(s._base == .hibrido ? 0.22 : 0.08)
            gradeForte = Color.white.opacity(s._base == .hibrido ? 0.4 : 0.14)
            rotulo = Color.white.opacity(0.85)
        }
    }

    var mostraRotulos: Bool { true }
}

// MARK: - o mapa

/// A vista que desenha um mapa (o motor comum do Map novo e do antigo).
internal struct _MKMapa: View {
    let config: _MKConfig
    @StateObject private var estado = _MKEstadoMapa()
    @Environment(\._mkAmbiente) private var amb

    init(config: _MKConfig) { self.config = config }

    var body: some View {
        GeometryReader { g in
            conteudo(g.size, g.frame(in: .global))
        }
        .clipped()
    }

    // MARK: câmera

    private func enquadrarConteudo(_ tam: CGSize) -> MapCamera {
        var x0 = Double.infinity, y0 = Double.infinity, x1 = -Double.infinity, y1 = -Double.infinity
        func inclui(_ p: MKMapPoint) {
            x0 = min(x0, p.x); y0 = min(y0, p.y); x1 = max(x1, p.x); y1 = max(y1, p.y)
        }
        for e in config.elementos {
            switch e.tipo {
            case .usuario: continue
            case .linha, .poligono: e.pontos.forEach(inclui)
            case .circulo:
                let c = _MKProjecao.ponto(e.coordenada)
                let r = e.raio * _MKProjecao.pontosPorMetro(e.coordenada.latitude)
                inclui(MKMapPoint(x: c.x - r, y: c.y - r))
                inclui(MKMapPoint(x: c.x + r, y: c.y + r))
            default: inclui(_MKProjecao.ponto(e.coordenada))
            }
        }
        guard x0.isFinite else {
            // sem conteúdo: o mundo inteiro
            return MapCamera(centerCoordinate: CLLocationCoordinate2D(latitude: 20, longitude: 0), distance: 2.4e7)
        }
        // um só ponto: uns 2 km em volta
        let minimo = 2000 * _MKProjecao.pontosPorMetro(_MKProjecao.coordenada(MKMapPoint(x: (x0 + x1) / 2, y: (y0 + y1) / 2)).latitude)
        var w = max(x1 - x0, minimo), h = max(y1 - y0, minimo)
        w *= 1.3; h *= 1.3
        let r = MKMapRect(origin: MKMapPoint(x: (x0 + x1) / 2 - w / 2, y: (y0 + y1) / 2 - h / 2), size: MKMapSize(width: w, height: h))
        return _MKProjecao.camera(enquadrando: r, tamanho: tam)
    }

    private func resolver(_ p: MapCameraPosition, _ tam: CGSize) -> MapCamera {
        switch p._fonte {
        case .automatica: return enquadrarConteudo(tam)
        case let .camera(c): return c
        case let .regiao(r): return _MKProjecao.camera(enquadrando: _MKProjecao.retangulo(r), tamanho: tam)
        case let .retangulo(r): return _MKProjecao.camera(enquadrando: r, tamanho: tam)
        case let .item(i, _): return MapCamera(centerCoordinate: _mkCoordenada(i), distance: 1500)
        // sem serviço de localização no mOS: a reserva
        case let .usuario(_, reserva): return resolver(reserva, tam)
        case let .doUsuario(c): return c
        }
    }

    private func prender(_ c: MapCamera) -> MapCamera {
        var r = config.limites?.prender(c) ?? c
        r.distance = min(max(r.distance, 20), 4.0e7)
        r.centerCoordinate.latitude = min(max(r.centerCoordinate.latitude, -_MKProjecao.latMax), _MKProjecao.latMax)
        var lon = r.centerCoordinate.longitude
        while lon > 180 { lon -= 360 }
        while lon < -180 { lon += 360 }
        r.centerCoordinate.longitude = lon
        r.heading = r.heading.truncatingRemainder(dividingBy: 360)
        if r.heading < 0 { r.heading += 360 }
        r.pitch = min(max(r.pitch, 0), 80)
        return r
    }

    private func contexto(_ c: MapCamera, _ tam: CGSize) -> MapCameraUpdateContext {
        let v = _MKProjecao.vista(c, tam)
        return MapCameraUpdateContext(camera: c, region: v.regiao, rect: v.retangulo)
    }

    private func avisar(_ c: MapCamera, _ tam: CGSize, fim: Bool) {
        let hs = amb.aoMudarCamera
        guard !hs.isEmpty else { return }
        let ctx = contexto(c, tam)
        for h in hs where h.continua || fim { h.acao(ctx) }
    }

    /// o que o mapa faz quando a câmera muda: guarda, escreve no vínculo e avisa
    private func instalarMovimento(_ tam: CGSize) {
        let fonte = config.fonte
        let est = estado
        let limitesPrender = { (c: MapCamera) in self.prender(c) }
        let avisar = { (c: MapCamera, fim: Bool) in self.avisar(c, tam, fim: fim) }
        est.aoMover = { c, fim in
            let p = limitesPrender(c)
            est.cameraUsuario = p
            est.cameraAtual = p
            switch fonte {
            case .inicial: break
            case let .vinculo(b):
                if fim {
                    let nova = MapCameraPosition(_fonte: .doUsuario(p))
                    est.ultimaEscrita = nova
                    b.wrappedValue = nova
                }
            case let .regiao(b):
                let r = _MKProjecao.vista(p, tam).regiao
                est.ultimaEscrita = .region(r)
                b.wrappedValue = r
            case let .retangulo(b):
                let r = _MKProjecao.vista(p, tam).retangulo
                est.ultimaEscrita = .rect(r)
                b.wrappedValue = r
            }
            avisar(p, fim)
        }
    }

    // MARK: desenho

    @ViewBuilder
    private func conteudo(_ tam: CGSize, _ moldura: CGRect) -> some View {
        let posicao = config.fonte.posicao
        let cam = prender(estado.cameraUsuario ?? resolver(posicao, tam))
        let _ = {
            estado.cameraAtual = cam
            estado.tamanho = tam
            estado.moldura = moldura
            estado.modos = config.modos
            amb.leitor?.estado = estado
            instalarMovimento(tam)
        }()
        let v = _MKProjecao.vista(cam, tam)
        let paleta = _MKPaleta(amb.estilo)
        let pontuais = config.elementos.filter { !$0.ehSobreposicao && $0.tipo != .usuario }
        ZStack(alignment: .topLeading) {
            Canvas { ctx, size in
                _MKDesenho.desenhar(&ctx, size, v, paleta, amb.estilo, config.elementos)
            }
            .frame(width: tam.width, height: tam.height)
            .contentShape(Rectangle())
            .gesture(arrasto(tam))
            .simultaneousGesture(pinca())
            .simultaneousGesture(giro())

            ForEach(pontuais.indices, id: \.self) { i in
                let e = pontuais[i]
                elementoView(e, v)
            }

            if config.mostraControles && amb.visibilidadeControles != .hidden {
                VStack(alignment: .trailing, spacing: 8) {
                    if let c = amb.controles {
                        c
                    } else {
                        MapCompass()
                        MapZoomStepper()
                    }
                }
                .padding(10)
                .frame(width: tam.width, height: tam.height, alignment: .topTrailing)
                .transformEnvironment(\._mkAmbiente) { $0.estadoMapa = estado }
            }
        }
        .frame(width: tam.width, height: tam.height)
        .sheet(isPresented: Binding(get: { estado.folhaItem != nil }, set: { if !$0 { estado.folhaItem = nil } })) {
            if let i = estado.folhaItem { _MKDetalheItem(item: i, mostraMapa: true) }
        }
        .onAppear {
            estado.ultimaEscrita = posicao
            if let id = config.escopo ?? amb.escopo { _MKRegistro.entrada(id).estado = estado }
            avisar(cam, tam, fim: true)
        }
        .onDisappear {
            estado.animacao?.cancel()
            if let id = config.escopo ?? amb.escopo, _MKRegistro.tabela[id]?.estado === estado {
                _MKRegistro.tabela[id]?.estado = nil
            }
        }
        .onChange(of: posicao) { _, nova in
            // a posição mudou por fora (não foi o próprio mapa que a escreveu): ela vale de novo
            if nova != estado.ultimaEscrita {
                estado.ultimaEscrita = nova
                estado.cameraUsuario = nil
                avisar(prender(resolver(nova, tam)), tam, fim: true)
            }
        }
        .onChange(of: amb.animador?.contador ?? 0) { _, _ in animar() }
    }

    private func animar() {
        guard let pedido = amb.animador else { return }
        let est = estado
        let linha = pedido.linhaDoTempo(est.cameraUsuario ?? est.cameraAtual)
        est.animacao?.cancel()
        est.animacao = Task { @MainActor in
            let inicio = Date()
            let total = linha.duration
            while !Task.isCancelled {
                let t = Date().timeIntervalSince(inicio)
                if t >= total {
                    est.mover(linha.value(time: total), fim: true)
                    break
                }
                est.mover(linha.value(time: t), fim: false)
                try? await Task.sleep(nanoseconds: 16_000_000)
            }
        }
    }

    // MARK: gestos

    private func arrasto(_ tam: CGSize) -> some Gesture {
        DragGesture(minimumDistance: 0)
            .onChanged { g in
                let est = estado
                if est.inicioArrasto == nil { est.inicioArrasto = est.cameraUsuario ?? est.cameraAtual }
                guard let ini = est.inicioArrasto, config.modos.contains(.pan) else { return }
                let d = hypot(Double(g.translation.width), Double(g.translation.height))
                guard d > 3 else { return }
                let vi = _MKProjecao.vista(ini, tam)
                let alvo = vi.mapa(CGPoint(x: tam.width / 2 - g.translation.width, y: tam.height / 2 - g.translation.height))
                var c = ini
                c.centerCoordinate = _MKProjecao.coordenada(alvo)
                est.mover(c, fim: false)
            }
            .onEnded { g in
                let est = estado
                est.inicioArrasto = nil
                let d = hypot(Double(g.translation.width), Double(g.translation.height))
                if d <= 3 {
                    toque(em: g.location, tam)
                } else if config.modos.contains(.pan) {
                    est.mover(est.cameraUsuario ?? est.cameraAtual, fim: true)
                }
            }
    }

    /// um clique no fundo: tira a seleção; dois seguidos no mesmo lugar ampliam ali
    private func toque(em p: CGPoint, _ tam: CGSize) {
        let est = estado
        let agora = Date()
        if let (t, q) = est.ultimoToque, agora.timeIntervalSince(t) < 0.35, hypot(Double(p.x - q.x), Double(p.y - q.y)) < 12 {
            est.ultimoToque = nil
            guard config.modos.contains(.zoom) else { return }
            var c = est.cameraUsuario ?? est.cameraAtual
            c.centerCoordinate = _MKProjecao.coordenada(est.vista.mapa(p))
            c.distance /= 2
            est.mover(c, fim: true)
            return
        }
        est.ultimoToque = (agora, p)
        config.selecionar?(nil)
    }

    private func pinca() -> some Gesture {
        MagnifyGesture()
            .onChanged { g in
                let est = estado
                guard config.modos.contains(.zoom) else { return }
                if est.inicioZoom == nil { est.inicioZoom = est.cameraUsuario ?? est.cameraAtual }
                guard let ini = est.inicioZoom else { return }
                var c = ini
                c.distance = ini.distance / max(Double(g.magnification), 0.01)
                est.mover(c, fim: false)
            }
            .onEnded { _ in
                let est = estado
                guard est.inicioZoom != nil else { return }
                est.inicioZoom = nil
                est.mover(est.cameraUsuario ?? est.cameraAtual, fim: true)
            }
    }

    private func giro() -> some Gesture {
        RotateGesture()
            .onChanged { g in
                let est = estado
                guard config.modos.contains(.rotate) else { return }
                if est.inicioGiro == nil { est.inicioGiro = est.cameraUsuario ?? est.cameraAtual }
                guard let ini = est.inicioGiro else { return }
                var c = ini
                c.heading = ini.heading - g.rotation.degrees
                est.mover(c, fim: false)
            }
            .onEnded { _ in
                let est = estado
                guard est.inicioGiro != nil else { return }
                est.inicioGiro = nil
                est.mover(est.cameraUsuario ?? est.cameraAtual, fim: true)
            }
    }

    // MARK: marcadores e anotações

    private func selecionado(_ e: _MKElemento) -> Bool {
        if e.selecionadoSempre { return true }
        guard let t = e.etiqueta, let f = config.corresponde else { return false }
        return f(t)
    }

    private func clicar(_ e: _MKElemento) {
        guard let t = e.etiqueta, let s = config.selecionar else { return }
        s(t)
        if let i = e.item, e.estado.temAcessorio, let a = e.estado.acessorio, case .folha = a._tipo {
            estado.folhaItem = i
        }
    }

    @ViewBuilder
    private func elementoView(_ e: _MKElemento, _ v: _MKVista) -> some View {
        let p = v.tela(_MKProjecao.ponto(e.coordenada))
        let sel = selecionado(e)
        let visivel = p.x > -200 && p.y > -200 && p.x < v.tamanho.width + 200 && p.y < v.tamanho.height + 200
        if visivel {
            switch e.tipo {
            case .marcador:
                _MKMarcadorView(elemento: e, selecionado: sel)
                    .alignmentGuide(HorizontalAlignment.center) { d in d.width / 2 }
                    .alignmentGuide(VerticalAlignment.center) { _ in sel ? _MKMarcadorView.alturaBalaoSel : _MKMarcadorView.alturaBalao }
                    .frame(width: 0, height: 0)
                    .position(x: p.x, y: p.y)
                    .onTapGesture { clicar(e) }
            case .alfinete:
                _MKAlfineteView(cor: e.corFixa ?? .red)
                    .alignmentGuide(HorizontalAlignment.center) { d in d.width / 2 }
                    .alignmentGuide(VerticalAlignment.center) { d in d.height }
                    .frame(width: 0, height: 0)
                    .position(x: p.x, y: p.y)
            case .anotacao:
                _MKAnotacaoView(elemento: e, selecionado: sel)
                    .alignmentGuide(HorizontalAlignment.center) { d in d.width * e.ancora.x }
                    .alignmentGuide(VerticalAlignment.center) { d in d.height * e.ancora.y }
                    .frame(width: 0, height: 0)
                    .position(x: p.x, y: p.y)
                    .simultaneousGesture(TapGesture().onEnded { clicar(e) })
            default:
                EmptyView()
            }
        }
    }
}

/// O balão de um Marker: o símbolo dentro, a ponta na coordenada e o título embaixo.
internal struct _MKMarcadorView: View {
    let elemento: _MKElemento
    let selecionado: Bool
    static let alturaBalao: CGFloat = 34
    static let alturaBalaoSel: CGFloat = 50

    var body: some View {
        let e = elemento
        let d: CGFloat = selecionado ? 40 : 26
        let cor = e.corFixa.map { AnyShapeStyle($0) } ?? e.estado.tinta ?? AnyShapeStyle(Color.red)
        VStack(spacing: 1) {
            ZStack {
                Circle().fill(cor).frame(width: d, height: d)
                Circle().stroke(Color.white, lineWidth: 1.5).frame(width: d, height: d)
                glifo(e.glifo, d)
            }
            .frame(width: d, height: d)
            _MKPonta().fill(cor).frame(width: d * 0.36, height: (selecionado ? _MKMarcadorView.alturaBalaoSel : _MKMarcadorView.alturaBalao) - d - 1)
            if e.estado.titulos != .hidden {
                if let t = e.titulo {
                    t.font(.caption.weight(.semibold)).foregroundStyle(Color.primary)
                        .shadow(color: .white, radius: 1).lineLimit(2).fixedSize()
                } else if let r = e.rotulo {
                    r.font(.caption.weight(.semibold)).fixedSize()
                }
            }
            if selecionado, e.estado.temAcessorio, let i = e.item {
                _MKAcessorio(item: i, estilo: e.estado.acessorio)
            }
        }
        .shadow(color: Color.black.opacity(0.2), radius: 1.5, y: 1)
        .accessibilityElement(children: .combine)
    }

    @ViewBuilder
    private func glifo(_ g: _MKGlifo, _ d: CGFloat) -> some View {
        switch g {
        case .padrao: Image(systemName: "mappin").font(.system(size: d * 0.5, weight: .bold)).foregroundStyle(Color.white)
        case let .sistema(n): Image(systemName: n).font(.system(size: d * 0.48, weight: .semibold)).foregroundStyle(Color.white)
        case let .imagem(n): Image(n).resizable().scaledToFit().frame(width: d * 0.55, height: d * 0.55).foregroundStyle(Color.white)
        case let .monograma(t): t.font(.system(size: d * 0.42, weight: .bold)).foregroundStyle(Color.white).lineLimit(1).minimumScaleFactor(0.5)
        }
    }
}

/// A ponta do balão (um triângulo para baixo).
internal struct _MKPonta: Shape {
    func path(in r: CGRect) -> Path {
        var p = Path()
        p.move(to: CGPoint(x: r.minX, y: r.minY))
        p.addLine(to: CGPoint(x: r.maxX, y: r.minY))
        p.addLine(to: CGPoint(x: r.midX, y: r.maxY))
        p.closeSubpath()
        return p
    }
}

/// O alfinete da API antiga (MapPin).
internal struct _MKAlfineteView: View {
    let cor: Color

    var body: some View {
        VStack(spacing: 0) {
            Circle().fill(cor).frame(width: 14, height: 14).overlay(Circle().stroke(Color.white.opacity(0.8), lineWidth: 1))
            Rectangle().fill(Color(white: 0.45)).frame(width: 2, height: 14)
        }
        .shadow(color: Color.black.opacity(0.25), radius: 1, y: 1)
    }
}

/// Uma Annotation: o conteúdo do app na âncora e o rótulo embaixo, fora do leiaute (a âncora vale só para o conteúdo).
internal struct _MKAnotacaoView: View {
    let elemento: _MKElemento
    let selecionado: Bool

    var body: some View {
        let e = elemento
        (e.conteudo ?? AnyView(EmptyView()))
            .scaleEffect(selecionado ? 1.15 : 1)
            .overlay(alignment: .bottom) {
                if e.estado.titulos != .hidden {
                    Group {
                        if let t = e.titulo {
                            AnyView(t.font(.caption.weight(.semibold)).shadow(color: .white, radius: 1))
                        } else if let r = e.rotulo {
                            AnyView(r.font(.caption.weight(.semibold)))
                        } else {
                            AnyView(EmptyView())
                        }
                    }
                    .fixedSize()
                    .alignmentGuide(.bottom) { d in d[.top] - 2 }
                }
            }
    }
}

/// O acessório de detalhes do marcador selecionado (balão ou legenda com o nome e o lugar do item).
internal struct _MKAcessorio: View {
    let item: MKMapItem
    let estilo: MapItemDetailSelectionAccessoryStyle?

    var body: some View {
        let nome = _mkNome(item) ?? ""
        let lugar = _mkLugar(item)
        switch estilo?._tipo ?? .automatico {
        case .legenda:
            Text(verbatim: lugar.isEmpty ? nome : "\(nome) · \(lugar)").font(.caption2).foregroundStyle(Color.secondary).fixedSize()
        case .folha:
            EmptyView()
        default:
            VStack(alignment: .leading, spacing: 2) {
                Text(verbatim: nome).font(.callout.weight(.semibold))
                if !lugar.isEmpty { Text(verbatim: lugar).font(.caption).foregroundStyle(Color.secondary) }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 6)
            .background(RoundedRectangle(cornerRadius: 8).fill(Color(white: 0.98)))
            .overlay(RoundedRectangle(cornerRadius: 8).stroke(Color.black.opacity(0.12), lineWidth: 0.5))
            .fixedSize()
        }
    }
}

internal func _mkLugar(_ item: MKMapItem) -> String {
    guard item.responds(to: #selector(getter: MKMapItem.placemark)), let p = item.placemark else { return "" }
    var partes: [String] = []
    if p.responds(to: #selector(getter: MKPlacemark.locality)), let l = p.locality, !l.isEmpty { partes.append(l) }
    if p.responds(to: #selector(getter: MKPlacemark.country)), let c = p.country, !c.isEmpty { partes.append(c) }
    return partes.joined(separator: ", ")
}

/// A ficha de um MKMapItem (mapItemDetailSheet/Popover e o acessório .sheet): nome, lugar, telefone, coordenada e,
/// com displaysMap, o mapa com o marcador do item.
internal struct _MKDetalheItem: View {
    let item: MKMapItem
    let mostraMapa: Bool
    @Environment(\.dismiss) private var fechar

    var body: some View {
        let c = _mkCoordenada(item)
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text(verbatim: _mkNome(item) ?? "Local").font(.title3.weight(.semibold))
                Spacer()
                Button("OK") { fechar() }
            }
            let lugar = _mkLugar(item)
            if !lugar.isEmpty { Text(verbatim: lugar).foregroundStyle(Color.secondary) }
            if item.responds(to: #selector(getter: MKMapItem.phoneNumber)), let t = item.phoneNumber, !t.isEmpty {
                Text(verbatim: t)
            }
            Text(verbatim: _mkFormatar(c)).font(.caption).foregroundStyle(Color.secondary)
            if mostraMapa {
                var e = _MKElemento(.marcador)
                let _ = {
                    e.coordenada = c
                    e.titulo = Text(verbatim: _mkNome(item) ?? "")
                    e.ancora = .bottom
                }()
                _MKMapa(config: _MKConfig(elementos: [e], fonte: .inicial(.item(item)), modos: [.pan, .zoom], mostraControles: false))
                    .frame(minHeight: 160, maxHeight: 220)
                    .clipShape(RoundedRectangle(cornerRadius: 8))
            }
        }
        .padding(16)
        .frame(minWidth: 280)
    }
}

internal func _mkFormatar(_ c: CLLocationCoordinate2D) -> String {
    func g(_ v: Double, _ pos: String, _ neg: String) -> String {
        let a = abs(v)
        let gr = Int(a)
        let mi = Int((a - Double(gr)) * 60)
        let se = Int(((a - Double(gr)) * 60 - Double(mi)) * 60)
        return "\(gr)° \(mi)′ \(se)″ \(v < 0 ? neg : pos)"
    }
    return g(c.latitude, "N", "S") + ", " + g(c.longitude, "L", "O")
}

// MARK: - o desenho do Canvas

internal enum _MKDesenho {
    static func desenhar(_ ctx: inout GraphicsContext, _ size: CGSize, _ v: _MKVista, _ paleta: _MKPaleta,
                         _ estilo: MapStyle, _ elementos: [_MKElemento]) {
        let tudo = Path(CGRect(origin: .zero, size: size))
        ctx.fill(tudo, with: .color(paleta.borda))
        // o mundo (de -85° a 85° de latitude): fora dele, a cor da borda
        let topo = v.tela(MKMapPoint(x: v.centro.x, y: 0)).y
        let base = v.tela(MKMapPoint(x: v.centro.x, y: _MKProjecao.mundo)).y
        if v.heading == 0 {
            ctx.fill(Path(CGRect(x: 0, y: max(0, topo), width: size.width, height: max(0, min(size.height, base) - max(0, topo)))),
                     with: .color(paleta.fundo))
        } else {
            ctx.fill(tudo, with: .color(paleta.fundo))
        }
        let passo = passoGrade(v)
        grade(&ctx, size, v, paleta, passo)
        let ordem = elementos.filter { $0.ehSobreposicao }
        for e in ordem where e.estado.nivel == .aboveRoads { sobreposicao(&ctx, size, v, e) }
        if paleta.mostraRotulos { rotulos(&ctx, size, v, paleta, passo) }
        for e in ordem where e.estado.nivel == .aboveLabels { sobreposicao(&ctx, size, v, e) }
    }

    /// o passo da grade em graus: umas 4 a 10 linhas na vista
    static func passoGrade(_ v: _MKVista) -> Double {
        let span = max(v.regiao.span.longitudeDelta, 1e-6)
        let passos = [30.0, 15, 10, 5, 2, 1, 0.5, 0.25, 0.1, 0.05, 0.02, 0.01, 0.005, 0.002, 0.001, 0.0005, 0.0002, 0.0001]
        for p in passos where span / p >= 4 { return p }
        return passos.last!
    }

    private static func limites(_ v: _MKVista) -> (lat0: Double, lat1: Double, lon0: Double, lon1: Double) {
        // os cantos da vista (com o rumo, a caixa que os contém)
        let cantos = [CGPoint.zero, CGPoint(x: v.tamanho.width, y: 0), CGPoint(x: 0, y: v.tamanho.height),
                      CGPoint(x: v.tamanho.width, y: v.tamanho.height)].map { _MKProjecao.coordenada(v.mapa($0)) }
        let centro = _MKProjecao.coordenada(v.centro)
        var lon0 = 1e9, lon1 = -1e9
        for c in cantos {
            var l = c.longitude
            while l - centro.longitude > 180 { l -= 360 }
            while l - centro.longitude < -180 { l += 360 }
            lon0 = min(lon0, l); lon1 = max(lon1, l)
        }
        let lat0 = cantos.map(\.latitude).min() ?? -85, lat1 = cantos.map(\.latitude).max() ?? 85
        return (max(lat0, -_MKProjecao.latMax), min(lat1, _MKProjecao.latMax), lon0, lon1)
    }

    static func grade(_ ctx: inout GraphicsContext, _ size: CGSize, _ v: _MKVista, _ paleta: _MKPaleta, _ passo: Double) {
        let l = limites(v)
        var fina = Path(), forte = Path()
        var lon = (l.lon0 / passo).rounded(.down) * passo
        var n = 0
        while lon <= l.lon1 && n < 400 {
            let a = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: l.lat0, longitude: lon)))
            let b = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: l.lat1, longitude: lon)))
            let ehForte = abs(lon.truncatingRemainder(dividingBy: 360)) < passo / 2
            if ehForte { forte.move(to: a); forte.addLine(to: b) } else { fina.move(to: a); fina.addLine(to: b) }
            lon += passo; n += 1
        }
        var lat = (l.lat0 / passo).rounded(.down) * passo
        n = 0
        while lat <= l.lat1 && n < 400 {
            if lat >= -_MKProjecao.latMax {
                let a = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: lat, longitude: l.lon0)))
                let b = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: lat, longitude: l.lon1)))
                if abs(lat) < passo / 2 { forte.move(to: a); forte.addLine(to: b) } else { fina.move(to: a); fina.addLine(to: b) }
            }
            lat += passo; n += 1
        }
        ctx.stroke(fina, with: .color(paleta.grade), lineWidth: 0.6)
        ctx.stroke(forte, with: .color(paleta.gradeForte), lineWidth: 1.2)
    }

    static func rotulos(_ ctx: inout GraphicsContext, _ size: CGSize, _ v: _MKVista, _ paleta: _MKPaleta, _ passo: Double) {
        guard v.heading == 0 else { return }
        let l = limites(v)
        func fmt(_ x: Double, _ pos: String, _ neg: String) -> String {
            let a = abs(x)
            let s = passo >= 1 ? String(Int(a.rounded())) : String(format: passo >= 0.1 ? "%.1f" : (passo >= 0.01 ? "%.2f" : "%.4f"), a)
            return x == 0 ? "0°" : "\(s)°\(x < 0 ? neg : pos)"
        }
        var lon = (l.lon0 / passo).rounded(.up) * passo
        var n = 0
        while lon <= l.lon1 && n < 60 {
            var nl = lon
            while nl > 180 { nl -= 360 }
            while nl < -180 { nl += 360 }
            let p = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: 0, longitude: lon)))
            ctx.draw(Text(verbatim: fmt(nl, "L", "O")).font(.system(size: 9)).foregroundStyle(paleta.rotulo),
                     at: CGPoint(x: p.x + 2, y: size.height - 8), anchor: .leading)
            lon += passo; n += 1
        }
        var lat = (l.lat0 / passo).rounded(.up) * passo
        n = 0
        while lat <= l.lat1 && n < 60 {
            let p = v.tela(_MKProjecao.ponto(CLLocationCoordinate2D(latitude: lat, longitude: l.lon0)))
            ctx.draw(Text(verbatim: fmt(lat, "N", "S")).font(.system(size: 9)).foregroundStyle(paleta.rotulo),
                     at: CGPoint(x: 4, y: p.y - 6), anchor: .leading)
            lat += passo; n += 1
        }
    }

    /// o caminho de uma linha na tela, cortado onde ela pula de um lado do mundo para o outro
    private static func caminho(_ pts: [MKMapPoint], _ v: _MKVista, fechar: Bool) -> Path {
        var p = Path()
        var ant: CGPoint? = nil
        let salto = Double(max(v.tamanho.width, v.tamanho.height)) * 4
        for (i, m) in pts.enumerated() {
            let t = v.tela(m)
            if i == 0 || ant.map({ abs(Double(t.x - $0.x)) > salto && abs(Double(t.x - $0.x)) * v.escala > _MKProjecao.mundo / 3 }) == true {
                p.move(to: t)
            } else {
                p.addLine(to: t)
            }
            ant = t
        }
        if fechar { p.closeSubpath() }
        return p
    }

    static func sobreposicao(_ ctx: inout GraphicsContext, _ size: CGSize, _ v: _MKVista, _ e: _MKElemento) {
        let s = e.estado
        let tinta = s.tinta ?? AnyShapeStyle(Color.blue)
        switch e.tipo {
        case .linha:
            guard e.pontos.count > 1 else { return }
            let estilo = s.tracoEstilo ?? s.estilo ?? tinta
            ctx.stroke(caminho(e.pontos, v, fechar: false), with: .style(estilo),
                       style: s.traco ?? StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
        case .poligono:
            guard e.pontos.count > 2 else { return }
            let p = caminho(e.pontos, v, fechar: true)
            ctx.fill(p, with: .style(s.estilo ?? AnyShapeStyle(Color.blue.opacity(0.3))))
            if s.tracoEstilo != nil || s.traco != nil {
                ctx.stroke(p, with: .style(s.tracoEstilo ?? tinta), style: s.traco ?? StrokeStyle(lineWidth: 1))
            }
        case .circulo:
            let c = v.tela(_MKProjecao.ponto(e.coordenada))
            let r = CGFloat(e.raio * _MKProjecao.pontosPorMetro(e.coordenada.latitude) / v.escala)
            guard r > 0.2 else { return }
            let p = Path(ellipseIn: CGRect(x: c.x - r, y: c.y - r, width: 2 * r, height: 2 * r))
            ctx.fill(p, with: .style(s.estilo ?? AnyShapeStyle(Color.blue.opacity(0.3))))
            if s.tracoEstilo != nil || s.traco != nil {
                ctx.stroke(p, with: .style(s.tracoEstilo ?? tinta), style: s.traco ?? StrokeStyle(lineWidth: 1))
            }
        default:
            break
        }
    }
}

// MARK: - Map

@available(macOS 11.0, iOS 14.0, *)
@preconcurrency @MainActor public struct Map<Content>: View where Content: View {
    internal let _conteudo: Content

    internal init(_conteudo: Content) { self._conteudo = _conteudo }

    @available(macOS, introduced: 11.0, deprecated: 100000.0)
    @MainActor @preconcurrency public init<Items, Annotation>(mapRect: Binding<MKMapRect>, interactionModes: MapInteractionModes = .all, showsUserLocation: Bool = false, userTrackingMode: Binding<MapUserTrackingMode>? = nil, annotationItems: Items, annotationContent: @escaping (Items.Element) -> Annotation) where Content == _DefaultAnnotatedMapContent<Items>, Items: RandomAccessCollection, Annotation: MapAnnotationProtocol, Items.Element: Identifiable {
        _conteudo = _DefaultAnnotatedMapContent(_base: _DefaultMapContent(_fonte: .retangulo(mapRect), _modos: interactionModes,
                                                                         _mostraUsuario: showsUserLocation, _rastreio: userTrackingMode),
                                                _itens: annotationItems, _anotacao: { annotationContent($0)._annotationData })
    }

    @available(macOS, introduced: 11.0, deprecated: 100000.0)
    @MainActor @preconcurrency public init<Items, Annotation>(coordinateRegion: Binding<MKCoordinateRegion>, interactionModes: MapInteractionModes = .all, showsUserLocation: Bool = false, userTrackingMode: Binding<MapUserTrackingMode>? = nil, annotationItems: Items, annotationContent: @escaping (Items.Element) -> Annotation) where Content == _DefaultAnnotatedMapContent<Items>, Items: RandomAccessCollection, Annotation: MapAnnotationProtocol, Items.Element: Identifiable {
        _conteudo = _DefaultAnnotatedMapContent(_base: _DefaultMapContent(_fonte: .regiao(coordinateRegion), _modos: interactionModes,
                                                                         _mostraUsuario: showsUserLocation, _rastreio: userTrackingMode),
                                                _itens: annotationItems, _anotacao: { annotationContent($0)._annotationData })
    }

    @available(macOS, introduced: 11.0, deprecated: 100000.0)
    @MainActor @preconcurrency public init(mapRect: Binding<MKMapRect>, interactionModes: MapInteractionModes = .all, showsUserLocation: Bool = false, userTrackingMode: Binding<MapUserTrackingMode>? = nil) where Content == _DefaultMapContent {
        _conteudo = _DefaultMapContent(_fonte: .retangulo(mapRect), _modos: interactionModes, _mostraUsuario: showsUserLocation,
                                       _rastreio: userTrackingMode)
    }

    @available(macOS, introduced: 11.0, deprecated: 100000.0)
    @MainActor @preconcurrency public init(coordinateRegion: Binding<MKCoordinateRegion>, interactionModes: MapInteractionModes = .all, showsUserLocation: Bool = false, userTrackingMode: Binding<MapUserTrackingMode>? = nil) where Content == _DefaultMapContent {
        _conteudo = _DefaultMapContent(_fonte: .regiao(coordinateRegion), _modos: interactionModes, _mostraUsuario: showsUserLocation,
                                       _rastreio: userTrackingMode)
    }

    @MainActor @preconcurrency public var body: some View { _conteudo }
}

@available(macOS 14.0, iOS 17.0, *)
extension Map {
    @MainActor @preconcurrency public init(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil) where Content == MapContentView<Never, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @MainActor @preconcurrency public init<C>(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<Never, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @MainActor @preconcurrency public init(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil) where Content == MapContentView<Never, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .inicial(initialPosition), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @MainActor @preconcurrency public init<C>(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<Never, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(initialPosition), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @MainActor @preconcurrency public init(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil) where Content == MapContentView<Never, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .vinculo(position), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @MainActor @preconcurrency public init<C>(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<Never, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .vinculo(position), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: nil))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<SelectedValue>(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil) where Content == MapContentView<SelectedValue, EmptyMapContent>, SelectedValue: Hashable {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<SelectedValue, C>(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<SelectedValue, C>(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(initialPosition), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<SelectedValue, C>(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<SelectedValue, C>, SelectedValue: Hashable, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .vinculo(position), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension Map {
    @MainActor @preconcurrency public init(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil) where Content == MapContentView<MapFeature, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @MainActor @preconcurrency public init<C>(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<MapFeature, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(.automatic), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @MainActor @preconcurrency public init(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil) where Content == MapContentView<MapFeature, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .inicial(initialPosition), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @MainActor @preconcurrency public init<C>(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<MapFeature, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .inicial(initialPosition), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @MainActor @preconcurrency public init(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil) where Content == MapContentView<MapFeature, EmptyMapContent> {
        self.init(_conteudo: MapContentView(_conteudo: EmptyMapContent(), _fonte: .vinculo(position), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @MainActor @preconcurrency public init<C>(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<MapFeature?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapContentView<MapFeature, C>, C: MapContent {
        self.init(_conteudo: MapContentView(_conteudo: content(), _fonte: .vinculo(position), _limites: bounds,
                                            _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init<SelectedValue, C>(bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapSelectableContentView<SelectedValue, C>, SelectedValue: MapSelectable, C: MapContent {
        self.init(_conteudo: MapSelectableContentView(_conteudo: content(), _fonte: .inicial(.automatic), _limites: bounds,
                                                      _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init<SelectedValue, C>(initialPosition: MapCameraPosition, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapSelectableContentView<SelectedValue, C>, SelectedValue: MapSelectable, C: MapContent {
        self.init(_conteudo: MapSelectableContentView(_conteudo: content(), _fonte: .inicial(initialPosition), _limites: bounds,
                                                      _modos: interactionModes, _escopo: scope, _selecao: selection))
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init<SelectedValue, C>(position: Binding<MapCameraPosition>, bounds: MapCameraBounds? = nil, interactionModes: MapInteractionModes = .all, selection: Binding<SelectedValue?>, scope: Namespace.ID? = nil, @MapContentBuilder content: () -> C) where Content == MapSelectableContentView<SelectedValue, C>, SelectedValue: MapSelectable, C: MapContent {
        self.init(_conteudo: MapSelectableContentView(_conteudo: content(), _fonte: .vinculo(position), _limites: bounds,
                                                      _modos: interactionModes, _escopo: scope, _selecao: selection))
    }
}

// MARK: - MapContentView e MapSelectableContentView

/// A vista do Map novo: o conteúdo coletado, a posição, os limites e a seleção por etiqueta (.tag).
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapContentView<SelectionValue, Content>: View where SelectionValue: Hashable, Content: MapContent {
    internal let _conteudo: Content
    internal let _fonte: _MKFonte
    internal let _limites: MapCameraBounds?
    internal let _modos: MapInteractionModes
    internal let _escopo: Namespace.ID?
    internal let _selecao: Binding<SelectionValue?>?

    internal init(_conteudo: Content, _fonte: _MKFonte, _limites: MapCameraBounds?, _modos: MapInteractionModes,
                  _escopo: Namespace.ID?, _selecao: Binding<SelectionValue?>?) {
        self._conteudo = _conteudo
        self._fonte = _fonte
        self._limites = _limites
        self._modos = _modos
        self._escopo = _escopo
        self._selecao = _selecao
    }

    @MainActor @preconcurrency public var body: some View {
        var c = _MKConfig(elementos: _MKColetor.coletar(_conteudo), fonte: _fonte, limites: _limites, modos: _modos, escopo: _escopo)
        if let s = _selecao {
            c.corresponde = { t in s.wrappedValue.map { AnyHashable($0) == t } ?? false }
            c.selecionar = { t in
                guard let t else { s.wrappedValue = nil; return }
                if let v = t.base as? SelectionValue { s.wrappedValue = v }
            }
        }
        return _MKMapa(config: c)
    }
}

/// A vista do Map com seleção MapSelectable (MapSelection<V>): as etiquetas do conteúdo valem como V ou como a própria
/// seleção.
@available(macOS 15.0, iOS 18.0, *)
@preconcurrency @MainActor public struct MapSelectableContentView<SelectionValue, Content>: View where SelectionValue: MapSelectable, Content: MapContent {
    internal let _conteudo: Content
    internal let _fonte: _MKFonte
    internal let _limites: MapCameraBounds?
    internal let _modos: MapInteractionModes
    internal let _escopo: Namespace.ID?
    internal let _selecao: Binding<SelectionValue?>

    internal init(_conteudo: Content, _fonte: _MKFonte, _limites: MapCameraBounds?, _modos: MapInteractionModes,
                  _escopo: Namespace.ID?, _selecao: Binding<SelectionValue?>) {
        self._conteudo = _conteudo
        self._fonte = _fonte
        self._limites = _limites
        self._modos = _modos
        self._escopo = _escopo
        self._selecao = _selecao
    }

    @MainActor @preconcurrency public var body: some View {
        var c = _MKConfig(elementos: _MKColetor.coletar(_conteudo), fonte: _fonte, limites: _limites, modos: _modos, escopo: _escopo)
        let s = _selecao
        c.corresponde = { t in
            guard let atual = s.wrappedValue else { return false }
            if let e = atual as? _MKEmbrulhavel { return e._mkCorresponde(t) }
            return AnyHashable(atual) == t
        }
        c.selecionar = { t in
            guard let t else { s.wrappedValue = nil; return }
            if let v = t.base as? SelectionValue {
                s.wrappedValue = v
            } else if let tipo = SelectionValue.self as? _MKEmbrulhavel.Type, let v = tipo._mkEmbrulhar(t) as? SelectionValue {
                s.wrappedValue = v
            }
        }
        return _MKMapa(config: c)
    }
}

// MARK: - as vistas da API antiga

@available(macOS 11.0, iOS 14.0, *)
@preconcurrency @MainActor public struct _DefaultMapContent: View {
    internal let _fonte: _MKFonte
    internal let _modos: MapInteractionModes
    /// sem serviço de localização no mOS, o ponto do usuário e o rastreio não têm posição a mostrar
    internal let _mostraUsuario: Bool
    internal let _rastreio: Binding<MapUserTrackingMode>?

    internal init(_fonte: _MKFonte, _modos: MapInteractionModes, _mostraUsuario: Bool, _rastreio: Binding<MapUserTrackingMode>?) {
        self._fonte = _fonte
        self._modos = _modos
        self._mostraUsuario = _mostraUsuario
        self._rastreio = _rastreio
    }

    internal func _mapa(_ elementos: [_MKElemento]) -> _MKMapa {
        _MKMapa(config: _MKConfig(elementos: elementos, fonte: _fonte, modos: _modos))
    }

    @MainActor @preconcurrency public var body: some View { _mapa([]) }
}

@available(macOS 11.0, iOS 14.0, *)
@preconcurrency @MainActor public struct _DefaultAnnotatedMapContent<Items>: View where Items: RandomAccessCollection, Items.Element: Identifiable {
    internal let _base: _DefaultMapContent
    internal let _itens: Items
    internal let _anotacao: (Items.Element) -> _MapAnnotationData

    internal init(_base: _DefaultMapContent, _itens: Items, _anotacao: @escaping (Items.Element) -> _MapAnnotationData) {
        self._base = _base
        self._itens = _itens
        self._anotacao = _anotacao
    }

    @MainActor @preconcurrency public var body: some View {
        _base._mapa(_itens.map { _anotacao($0).elemento })
    }
}

// MARK: - MapReader e MapProxy

/// Liga o MapProxy ao Map de dentro do MapReader.
internal final class _MKLeitor: ObservableObject {
    weak var estado: _MKEstadoMapa? = nil
}

@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct MapReader<Content>: View where Content: View {
    internal let _conteudo: (MapProxy) -> Content
    @StateObject private var _leitor = _MKLeitor()

    @MainActor @preconcurrency public init(@ViewBuilder content: @escaping (MapProxy) -> Content) {
        _conteudo = content
    }

    @MainActor @preconcurrency public var body: some View {
        let l = _leitor
        return _conteudo(MapProxy(_leitor: l)).transformEnvironment(\._mkAmbiente) { $0.leitor = l }
    }
}

/// Converte entre pontos da tela e coordenadas do Map de dentro do MapReader (sem mapa desenhado ainda: nil).
@available(macOS 14.0, iOS 17.0, *)
public struct MapProxy {
    internal let _leitor: _MKLeitor

    internal init(_leitor: _MKLeitor) { self._leitor = _leitor }

    private var _tamanho: CGSize { _leitor.estado?.tamanho ?? CGSize(width: 320, height: 320) }

    public func camera(framing region: MKCoordinateRegion) -> MapCamera {
        _MKProjecao.camera(enquadrando: _MKProjecao.retangulo(region), tamanho: _tamanho)
    }

    public func camera(framing rect: MKMapRect) -> MapCamera {
        _MKProjecao.camera(enquadrando: rect, tamanho: _tamanho)
    }

    /// o item no centro, a uns 1500 m (com allowPitch, inclinado como no MapKit quando há relevo; o mapa do mOS é plano)
    public func camera(framing item: MKMapItem, allowPitch: Bool = true) -> MapCamera {
        MapCamera(centerCoordinate: _mkCoordenada(item), distance: 1500, heading: 0, pitch: 0)
    }

    private func _local(_ p: CGPoint, _ espaco: CoordinateSpace, _ e: _MKEstadoMapa) -> CGPoint? {
        switch espaco {
        case .local: return p
        case .global: return CGPoint(x: p.x - e.moldura.minX, y: p.y - e.moldura.minY)
        default: return nil
        }
    }

    public func convert(_ point: CGPoint, from space: some CoordinateSpaceProtocol) -> CLLocationCoordinate2D? {
        guard let e = _leitor.estado, let p = _local(point, space.coordinateSpace, e) else { return nil }
        return _MKProjecao.coordenada(e.vista.mapa(p))
    }

    public func convert(_ coordinate: CLLocationCoordinate2D, to space: some CoordinateSpaceProtocol) -> CGPoint? {
        guard let e = _leitor.estado else { return nil }
        let p = e.vista.tela(_MKProjecao.ponto(coordinate))
        switch space.coordinateSpace {
        case .local: return p
        case .global: return CGPoint(x: p.x + e.moldura.minX, y: p.y + e.moldura.minY)
        default: return nil
        }
    }
}

// MARK: - modificadores de View

internal struct _MKModAnimador<T: Equatable, K: Keyframes>: ViewModifier where K.Value == MapCamera {
    let gatilho: T
    let quadros: (MapCamera) -> K
    @State private var contador = 0

    func body(content: Content) -> some View {
        let q = quadros
        let n = contador
        return content
            .transformEnvironment(\._mkAmbiente) {
                $0.animador = _MKPedidoAnimacao(contador: n, linhaDoTempo: { cam in KeyframeTimeline(initialValue: cam) { q(cam) } })
            }
            .onChange(of: gatilho) { _, _ in contador += 1 }
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension View {
    /// Anima a câmera dos mapas de dentro pelos quadros-chave, cada vez que o gatilho muda.
    @MainActor @preconcurrency public func mapCameraKeyframeAnimator(trigger: some Equatable, @KeyframesBuilder<MapCamera> keyframes: @escaping (MapCamera) -> some Keyframes<MapCamera>) -> some View {
        modifier(_MKModAnimador(gatilho: trigger, quadros: keyframes))
    }

    /// O escopo dos controles de mapa de fora do Map (MapCompass(scope:) e Map(scope:) com o mesmo Namespace.ID).
    @MainActor @preconcurrency public func mapScope(_ scope: Namespace.ID) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.escopo = scope }
    }

    /// Os controles que os mapas de dentro mostram (no lugar dos padrão).
    @MainActor @preconcurrency public func mapControls(@ViewBuilder _ content: () -> some View) -> some View {
        let v = AnyView(content())
        return transformEnvironment(\._mkAmbiente) { $0.controles = v }
    }

    /// Mostra, esconde ou deixa automáticos os controles de mapa de dentro.
    @MainActor @preconcurrency public func mapControlVisibility(_ visibility: Visibility) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.visibilidadeControles = visibility }
    }

    /// Chamada quando a câmera dos mapas de dentro muda (no fim do movimento ou a cada passo).
    @MainActor @preconcurrency public func onMapCameraChange(frequency: MapCameraUpdateFrequency = .onEnd, _ action: @escaping () -> Void) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.aoMudarCamera.append((frequency._continua, { _ in action() })) }
    }

    @MainActor @preconcurrency public func onMapCameraChange(frequency: MapCameraUpdateFrequency = .onEnd, _ action: @escaping (MapCameraUpdateContext) -> Void) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.aoMudarCamera.append((frequency._continua, action)) }
    }

    /// O estilo dos mapas de dentro.
    @MainActor @preconcurrency public func mapStyle(_ value: MapStyle) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.estilo = value }
    }

    /// Quais elementos do mapa não podem ser selecionados (o mapa do mOS não tem elementos de dados de mapa).
    @MainActor @preconcurrency public func mapFeatureSelectionDisabled(_ selectionDisabled: @escaping (MapFeature) -> Bool) -> some View {
        transformEnvironment(\._mkAmbiente) { $0.selecaoElementoDesativada = selectionDisabled }
    }

    /// O conteúdo que substitui um elemento do mapa selecionado.
    @MainActor @preconcurrency public func mapFeatureSelectionContent(@MapContentBuilder content: @escaping (MapFeature) -> some MapContent) -> some View {
        transformEnvironment(\._mkAmbiente) { a in a.conteudoSelecaoElemento = { AnyMapContent(content($0)) } }
    }

    /// A ficha do item numa folha.
    @MainActor @preconcurrency public func mapItemDetailSheet(isPresented: Binding<Bool>, item: MKMapItem?, displaysMap: Bool = true) -> some View {
        sheet(isPresented: isPresented) {
            if let i = item { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }

    @MainActor @preconcurrency public func mapItemDetailSheet(item: Binding<MKMapItem?>, displaysMap: Bool = true) -> some View {
        sheet(isPresented: Binding(get: { item.wrappedValue != nil }, set: { if !$0 { item.wrappedValue = nil } })) {
            if let i = item.wrappedValue { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }

    /// A ficha do item num popover.
    @MainActor @preconcurrency public func mapItemDetailPopover(isPresented: Binding<Bool>, item: MKMapItem?, displaysMap: Bool = true, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds)) -> some View {
        popover(isPresented: isPresented, attachmentAnchor: attachmentAnchor) {
            if let i = item { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }

    @MainActor @preconcurrency public func mapItemDetailPopover(isPresented: Binding<Bool>, item: MKMapItem?, displaysMap: Bool = true, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), arrowEdge: Edge) -> some View {
        popover(isPresented: isPresented, attachmentAnchor: attachmentAnchor, arrowEdge: arrowEdge) {
            if let i = item { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }

    @MainActor @preconcurrency public func mapItemDetailPopover(item: Binding<MKMapItem?>, displaysMap: Bool = true, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds)) -> some View {
        popover(isPresented: Binding(get: { item.wrappedValue != nil }, set: { if !$0 { item.wrappedValue = nil } }),
                attachmentAnchor: attachmentAnchor) {
            if let i = item.wrappedValue { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }

    @MainActor @preconcurrency public func mapItemDetailPopover(item: Binding<MKMapItem?>, displaysMap: Bool = true, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), arrowEdge: Edge) -> some View {
        popover(isPresented: Binding(get: { item.wrappedValue != nil }, set: { if !$0 { item.wrappedValue = nil } }),
                attachmentAnchor: attachmentAnchor, arrowEdge: arrowEdge) {
            if let i = item.wrappedValue { _MKDetalheItem(item: i, mostraMapa: displaysMap) }
        }
    }
}
