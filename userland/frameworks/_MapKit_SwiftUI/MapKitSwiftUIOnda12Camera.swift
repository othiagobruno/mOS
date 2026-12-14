// mOS — _MapKit_SwiftUI: a câmera e a posição do mapa (MapCamera, MapCameraPosition, MapCameraBounds,
// MapCameraUpdateContext/Frequency), os modos de interação, o estilo (MapStyle e PointOfInterestCategories), a seleção
// (MapFeature, MapSelectable, MapSelection), o UserLocation, o estilo do acessório de detalhes e a conta da projeção de
// Mercator que o Map usa para desenhar (a mesma do MKGeometry: um mundo de 2^28 pontos de mapa de lado).
public import Foundation
public import OpenSwiftUI
public import CoreGraphics

// MARK: - projeção

/// A projeção de Mercator do MapKit e a relação entre a distância da câmera e o que cabe na tela.
internal enum _MKProjecao {
    /// MKMapSizeWorld: o lado do mundo em pontos de mapa
    static let mundo = 268_435_456.0
    /// circunferência do equador em metros (WGS 84)
    static let equador = 40_075_016.685_578_49
    /// metros visíveis no lado menor da vista para cada metro de distância da câmera (campo de visão de ~30°, o do
    /// MKMapView: MKMapCamera a 1000 m mostra ~540 m no lado menor)
    static let fator = 0.5395
    static let latMax = 85.051_128_779_806_59

    static func ponto(_ c: CLLocationCoordinate2D) -> MKMapPoint {
        let lat = max(-latMax, min(latMax, c.latitude)) * .pi / 180
        let x = (c.longitude + 180) / 360 * mundo
        let s = sin(lat)
        let y = (0.5 - log((1 + s) / (1 - s)) / (4 * .pi)) * mundo
        return MKMapPoint(x: x, y: y)
    }

    static func coordenada(_ p: MKMapPoint) -> CLLocationCoordinate2D {
        let lon = p.x / mundo * 360 - 180
        let n = .pi * (1 - 2 * p.y / mundo)
        let lat = atan(sinh(n)) * 180 / .pi
        return CLLocationCoordinate2D(latitude: lat, longitude: lon)
    }

    static func pontosPorMetro(_ latitude: Double) -> Double {
        let c = cos(max(-latMax, min(latMax, latitude)) * .pi / 180)
        return mundo / (equador * max(c, 1e-9))
    }

    static func retangulo(_ r: MKCoordinateRegion) -> MKMapRect {
        let a = ponto(CLLocationCoordinate2D(latitude: r.center.latitude + r.span.latitudeDelta / 2,
                                             longitude: r.center.longitude - r.span.longitudeDelta / 2))
        let b = ponto(CLLocationCoordinate2D(latitude: r.center.latitude - r.span.latitudeDelta / 2,
                                             longitude: r.center.longitude + r.span.longitudeDelta / 2))
        return MKMapRect(origin: MKMapPoint(x: min(a.x, b.x), y: min(a.y, b.y)),
                         size: MKMapSize(width: abs(b.x - a.x), height: abs(b.y - a.y)))
    }

    static func regiao(_ r: MKMapRect) -> MKCoordinateRegion {
        let a = coordenada(r.origin)
        let b = coordenada(MKMapPoint(x: r.origin.x + r.size.width, y: r.origin.y + r.size.height))
        let c = coordenada(MKMapPoint(x: r.origin.x + r.size.width / 2, y: r.origin.y + r.size.height / 2))
        return MKCoordinateRegion(center: c, span: MKCoordinateSpan(latitudeDelta: abs(a.latitude - b.latitude),
                                                                    longitudeDelta: abs(b.longitude - a.longitude)))
    }

    /// a câmera que mostra o retângulo inteiro numa vista desse tamanho (sem tamanho: uma vista quadrada)
    static func camera(enquadrando r: MKMapRect, tamanho: CGSize, heading: Double = 0, pitch: Double = 0) -> MapCamera {
        let meio = MKMapPoint(x: r.origin.x + r.size.width / 2, y: r.origin.y + r.size.height / 2)
        let centro = coordenada(meio)
        let w = max(Double(tamanho.width), 1), h = max(Double(tamanho.height), 1)
        let lado = min(w, h)
        // pontos de mapa por ponto de tela que fazem caber as duas dimensões
        let escala = max(r.size.width / w, r.size.height / h, 1e-6)
        let metros = escala * lado / pontosPorMetro(centro.latitude)
        return MapCamera(centerCoordinate: centro, distance: max(metros / fator, 1), heading: heading, pitch: pitch)
    }

    /// o que a câmera mostra numa vista desse tamanho
    static func vista(_ c: MapCamera, _ tamanho: CGSize) -> _MKVista {
        let lado = max(min(Double(tamanho.width), Double(tamanho.height)), 1)
        let metros = c.distance * fator
        let escala = metros * pontosPorMetro(c.centerCoordinate.latitude) / lado
        return _MKVista(centro: ponto(c.centerCoordinate), escala: max(escala, 1e-9), heading: c.heading, tamanho: tamanho)
    }

    /// distância de um ponto a outro na superfície (haversine), em metros
    static func metros(_ a: CLLocationCoordinate2D, _ b: CLLocationCoordinate2D) -> Double {
        let r = 6_371_008.8
        let f1 = a.latitude * .pi / 180, f2 = b.latitude * .pi / 180
        let df = f2 - f1, dl = (b.longitude - a.longitude) * .pi / 180
        let h = sin(df / 2) * sin(df / 2) + cos(f1) * cos(f2) * sin(dl / 2) * sin(dl / 2)
        return 2 * r * asin(min(1, sqrt(h)))
    }

    /// pontos do círculo máximo entre a e b (MapPolyline geodésica)
    static func geodesica(_ a: CLLocationCoordinate2D, _ b: CLLocationCoordinate2D, passos: Int = 32) -> [MKMapPoint] {
        func v(_ c: CLLocationCoordinate2D) -> (Double, Double, Double) {
            let f = c.latitude * .pi / 180, l = c.longitude * .pi / 180
            return (cos(f) * cos(l), cos(f) * sin(l), sin(f))
        }
        let p = v(a), q = v(b)
        let d = acos(max(-1, min(1, p.0 * q.0 + p.1 * q.1 + p.2 * q.2)))
        if d < 1e-9 { return [ponto(a), ponto(b)] }
        var r: [MKMapPoint] = []
        var lonAnterior = a.longitude
        for i in 0...passos {
            let t = Double(i) / Double(passos)
            let s1 = sin((1 - t) * d) / sin(d), s2 = sin(t * d) / sin(d)
            let x = s1 * p.0 + s2 * q.0, y = s1 * p.1 + s2 * q.1, z = s1 * p.2 + s2 * q.2
            let lat = atan2(z, sqrt(x * x + y * y)) * 180 / .pi
            var lon = atan2(y, x) * 180 / .pi
            // a linha segue contínua ao cruzar o antimeridiano
            while lon - lonAnterior > 180 { lon -= 360 }
            while lon - lonAnterior < -180 { lon += 360 }
            lonAnterior = lon
            r.append(ponto(CLLocationCoordinate2D(latitude: lat, longitude: lon)))
        }
        return r
    }
}

/// Uma vista do mapa: centro, escala (pontos de mapa por ponto de tela), rumo e tamanho.
internal struct _MKVista {
    var centro: MKMapPoint
    var escala: Double
    var heading: Double
    var tamanho: CGSize

    func tela(_ p: MKMapPoint) -> CGPoint {
        var dx = p.x - centro.x
        // o mundo dá a volta: o lado mais perto do centro
        let m = _MKProjecao.mundo
        if dx > m / 2 { dx -= m } else if dx < -m / 2 { dx += m }
        let dy = p.y - centro.y
        let a = -heading * .pi / 180
        let rx = dx * cos(a) - dy * sin(a), ry = dx * sin(a) + dy * cos(a)
        return CGPoint(x: Double(tamanho.width) / 2 + rx / escala, y: Double(tamanho.height) / 2 + ry / escala)
    }

    func mapa(_ t: CGPoint) -> MKMapPoint {
        let rx = (Double(t.x) - Double(tamanho.width) / 2) * escala
        let ry = (Double(t.y) - Double(tamanho.height) / 2) * escala
        let a = heading * .pi / 180
        let dx = rx * cos(a) - ry * sin(a), dy = rx * sin(a) + ry * cos(a)
        var x = centro.x + dx
        let m = _MKProjecao.mundo
        if x < 0 { x += m } else if x >= m { x -= m }
        return MKMapPoint(x: x, y: max(0, min(m, centro.y + dy)))
    }

    /// o retângulo de mapa que a vista cobre (sem o rumo)
    var retangulo: MKMapRect {
        let w = Double(tamanho.width) * escala, h = Double(tamanho.height) * escala
        return MKMapRect(origin: MKMapPoint(x: centro.x - w / 2, y: centro.y - h / 2), size: MKMapSize(width: w, height: h))
    }

    var regiao: MKCoordinateRegion { _MKProjecao.regiao(retangulo) }
}

internal func _mkIgual(_ a: CLLocationCoordinate2D, _ b: CLLocationCoordinate2D) -> Bool {
    a.latitude == b.latitude && a.longitude == b.longitude
}

internal func _mkIgual(_ a: MKCoordinateRegion, _ b: MKCoordinateRegion) -> Bool {
    _mkIgual(a.center, b.center) && a.span.latitudeDelta == b.span.latitudeDelta && a.span.longitudeDelta == b.span.longitudeDelta
}

internal func _mkIgual(_ a: MKMapRect, _ b: MKMapRect) -> Bool {
    a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.size.width == b.size.width && a.size.height == b.size.height
}

/// A coordenada de um MKMapItem (pela marca de lugar; sem ela, a origem).
internal func _mkCoordenada(_ item: MKMapItem) -> CLLocationCoordinate2D {
    if item.responds(to: #selector(getter: MKMapItem.placemark)), let p = item.placemark,
       p.responds(to: #selector(getter: MKPlacemark.coordinate)) {
        return p.coordinate
    }
    return CLLocationCoordinate2D(latitude: 0, longitude: 0)
}

internal func _mkNome(_ item: MKMapItem) -> String? {
    item.responds(to: #selector(getter: MKMapItem.name)) ? item.name : nil
}

// MARK: - CLLocationCoordinate2D: Animatable

@available(macOS 14.0, iOS 17.0, *)
extension CLLocationCoordinate2D: Animatable {
    public var animatableData: AnimatablePair<CLLocationDegrees, CLLocationDegrees> {
        get { AnimatablePair(latitude, longitude) }
        set { latitude = newValue.first; longitude = newValue.second }
    }

    public typealias AnimatableData = AnimatablePair<CLLocationDegrees, CLLocationDegrees>
}

// MARK: - MapCamera

@available(macOS 14.0, iOS 17.0, *)
public struct MapCamera: Equatable {
    public var centerCoordinate: CLLocationCoordinate2D
    public var distance: Double
    public var heading: Double
    public var pitch: Double

    public static func == (lhs: MapCamera, rhs: MapCamera) -> Bool {
        _mkIgual(lhs.centerCoordinate, rhs.centerCoordinate) && lhs.distance == rhs.distance
            && lhs.heading == rhs.heading && lhs.pitch == rhs.pitch
    }

    public init(centerCoordinate: CLLocationCoordinate2D, distance: Double, heading: Double = 0, pitch: Double = 0) {
        self.centerCoordinate = centerCoordinate
        self.distance = distance
        self.heading = heading
        self.pitch = pitch
    }

    /// a câmera do MKMapCamera (o do libSystem do mOS só guarda o centro: sem distância, a padrão do
    /// MKMapCamera(lookingAtCenter:...) de 1000 m; sem rumo e inclinação, zero)
    public init(_ camera: MKMapCamera) {
        let centro = camera.responds(to: #selector(getter: MKMapCamera.centerCoordinate))
            ? camera.centerCoordinate : CLLocationCoordinate2D(latitude: 0, longitude: 0)
        var d = 1000.0
        if camera.responds(to: #selector(getter: MKMapCamera.centerCoordinateDistance)) {
            d = camera.centerCoordinateDistance
        } else if camera.responds(to: #selector(getter: MKMapCamera.altitude)) {
            d = camera.altitude
        }
        let h = camera.responds(to: #selector(getter: MKMapCamera.heading)) ? camera.heading : 0
        let p = camera.responds(to: #selector(getter: MKMapCamera.pitch)) ? camera.pitch : 0
        self.init(centerCoordinate: centro, distance: d, heading: h, pitch: p)
    }
}

// MARK: - MapCameraPosition

@available(macOS 14.0, iOS 17.0, *)
public struct MapCameraPosition: Equatable {
    internal indirect enum _Fonte {
        case automatica
        case camera(MapCamera)
        case regiao(MKCoordinateRegion)
        case retangulo(MKMapRect)
        case item(MKMapItem, inclina: Bool)
        case usuario(rumo: Bool, reserva: MapCameraPosition)
        /// a posição que o usuário deixou ao arrastar, ampliar ou girar o mapa
        case doUsuario(MapCamera)
    }

    internal var _fonte: _Fonte

    internal init(_fonte: _Fonte) { self._fonte = _fonte }

    /// o mapa enquadra o conteúdo (ou, sem conteúdo, o mundo)
    public static var automatic: MapCameraPosition { MapCameraPosition(_fonte: .automatica) }

    public static func camera(_ camera: MapCamera) -> MapCameraPosition { MapCameraPosition(_fonte: .camera(camera)) }

    public static func region(_ region: MKCoordinateRegion) -> MapCameraPosition { MapCameraPosition(_fonte: .regiao(region)) }

    public static func rect(_ rect: MKMapRect) -> MapCameraPosition { MapCameraPosition(_fonte: .retangulo(rect)) }

    public static func item(_ item: MKMapItem, allowsAutomaticPitch: Bool = true) -> MapCameraPosition {
        MapCameraPosition(_fonte: .item(item, inclina: allowsAutomaticPitch))
    }

    /// segue a localização do usuário; enquanto ela não existe (no mOS não há serviço de localização), vale a reserva
    public static func userLocation(followsHeading: Bool = false, fallback: MapCameraPosition) -> MapCameraPosition {
        MapCameraPosition(_fonte: .usuario(rumo: followsHeading, reserva: fallback))
    }

    public var camera: MapCamera? {
        if case let .camera(c) = _fonte { return c }
        return nil
    }

    public var region: MKCoordinateRegion? {
        if case let .regiao(r) = _fonte { return r }
        return nil
    }

    public var rect: MKMapRect? {
        if case let .retangulo(r) = _fonte { return r }
        return nil
    }

    public var item: MKMapItem? {
        if case let .item(i, _) = _fonte { return i }
        return nil
    }

    public var positionedByUser: Bool {
        if case .doUsuario = _fonte { return true }
        return false
    }

    public var followsUserLocation: Bool {
        if case .usuario = _fonte { return true }
        return false
    }

    public var followsUserHeading: Bool {
        if case let .usuario(rumo, _) = _fonte { return rumo }
        return false
    }

    public var fallbackPosition: MapCameraPosition? {
        if case let .usuario(_, reserva) = _fonte { return reserva }
        return nil
    }

    public var allowsAutomaticPitch: Bool {
        if case let .item(_, inclina) = _fonte { return inclina }
        return false
    }

    public static func == (a: MapCameraPosition, b: MapCameraPosition) -> Bool {
        switch (a._fonte, b._fonte) {
        case (.automatica, .automatica): return true
        case let (.camera(x), .camera(y)): return x == y
        case let (.regiao(x), .regiao(y)): return _mkIgual(x, y)
        case let (.retangulo(x), .retangulo(y)): return _mkIgual(x, y)
        case let (.item(x, p), .item(y, q)): return x.isEqual(y) && p == q
        case let (.usuario(r, x), .usuario(s, y)): return r == s && x == y
        case let (.doUsuario(x), .doUsuario(y)): return x == y
        default: return false
        }
    }
}

// MARK: - MapCameraBounds

@available(macOS 14.0, iOS 17.0, *)
public struct MapCameraBounds {
    internal var _centro: MKMapRect?
    internal var _minimo: Double?
    internal var _maximo: Double?

    public init(centerCoordinateBounds: MKCoordinateRegion, minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
        _centro = _MKProjecao.retangulo(centerCoordinateBounds)
        _minimo = minimumDistance
        _maximo = maximumDistance
    }

    public init(centerCoordinateBounds: MKMapRect, minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
        _centro = centerCoordinateBounds
        _minimo = minimumDistance
        _maximo = maximumDistance
    }

    public init(minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
        _centro = nil
        _minimo = minimumDistance
        _maximo = maximumDistance
    }

    /// a câmera presa aos limites: o centro dentro do retângulo e a distância entre o mínimo e o máximo
    internal func prender(_ c: MapCamera) -> MapCamera {
        var r = c
        if let mn = _minimo { r.distance = max(r.distance, mn) }
        if let mx = _maximo { r.distance = min(r.distance, mx) }
        if let b = _centro {
            let p = _MKProjecao.ponto(r.centerCoordinate)
            let x = min(max(p.x, b.origin.x), b.origin.x + b.size.width)
            let y = min(max(p.y, b.origin.y), b.origin.y + b.size.height)
            r.centerCoordinate = _MKProjecao.coordenada(MKMapPoint(x: x, y: y))
        }
        return r
    }
}

// MARK: - MapCameraUpdateContext e MapCameraUpdateFrequency

@available(macOS 14.0, iOS 17.0, *)
public struct MapCameraUpdateContext {
    public let camera: MapCamera
    public let region: MKCoordinateRegion
    public let rect: MKMapRect

    internal init(camera: MapCamera, region: MKCoordinateRegion, rect: MKMapRect) {
        self.camera = camera
        self.region = region
        self.rect = rect
    }
}

@available(macOS 14.0, iOS 17.0, *)
public struct MapCameraUpdateFrequency {
    internal let _continua: Bool

    /// uma chamada quando a câmera para (fim do gesto ou da mudança de posição)
    public static var onEnd: MapCameraUpdateFrequency { MapCameraUpdateFrequency(_continua: false) }

    /// uma chamada a cada passo da câmera, também durante o gesto
    public static var continuous: MapCameraUpdateFrequency { MapCameraUpdateFrequency(_continua: true) }
}

// MARK: - MapInteractionModes

@available(macOS 11.0, iOS 14.0, *)
public struct MapInteractionModes: OptionSet {
    public let rawValue: Int

    public init(rawValue: Int) { self.rawValue = rawValue }

    // os valores do SDK (pan 1, zoom 2, rotate 4, pitch 8; all são os quatro)
    public static let pan = MapInteractionModes(rawValue: 1)
    public static let zoom = MapInteractionModes(rawValue: 2)
    public static let all = MapInteractionModes(rawValue: 15)
    @available(macOS 14.0, iOS 17.0, *)
    public static let rotate = MapInteractionModes(rawValue: 4)
    @available(macOS 14.0, iOS 17.0, *)
    public static let pitch = MapInteractionModes(rawValue: 8)

    public typealias ArrayLiteralElement = MapInteractionModes
    public typealias Element = MapInteractionModes
    public typealias RawValue = Int
}

// MARK: - MapUserTrackingMode

@available(macOS 11.0, iOS 14.0, *)
public enum MapUserTrackingMode {
    case none
    case follow
    case followWithHeading
}

// MARK: - PointOfInterestCategories

@available(macOS 13.0, iOS 16.0, *)
public struct PointOfInterestCategories {
    internal enum _Filtro {
        case todas
        case nenhuma
        case incluindo([MKPointOfInterestCategory])
        case excluindo([MKPointOfInterestCategory])
    }

    internal let _filtro: _Filtro

    public static var all: PointOfInterestCategories { PointOfInterestCategories(_filtro: .todas) }

    public static func including(_ categories: [MKPointOfInterestCategory]) -> PointOfInterestCategories {
        PointOfInterestCategories(_filtro: .incluindo(categories))
    }

    public static func including(_ categories: MKPointOfInterestCategory...) -> PointOfInterestCategories {
        including(categories)
    }

    public static func excluding(_ categories: [MKPointOfInterestCategory]) -> PointOfInterestCategories {
        PointOfInterestCategories(_filtro: .excluindo(categories))
    }

    public static func excluding(_ categories: MKPointOfInterestCategory...) -> PointOfInterestCategories {
        excluding(categories)
    }

    public static var excludingAll: PointOfInterestCategories { PointOfInterestCategories(_filtro: .nenhuma) }

    /// se a categoria passa pelo filtro
    internal func inclui(_ c: MKPointOfInterestCategory?) -> Bool {
        switch _filtro {
        case .todas: return true
        case .nenhuma: return false
        case let .incluindo(l): return c.map { l.contains($0) } ?? false
        case let .excluindo(l): return c.map { !l.contains($0) } ?? true
        }
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension PointOfInterestCategories: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MKPointOfInterestCategory...) {
        self = .including(arrayLiteral)
    }

    public typealias ArrayLiteralElement = MKPointOfInterestCategory
}

// MARK: - MapStyle

@available(macOS 14.0, iOS 17.0, *)
public struct MapStyle {
    internal enum _Base { case padrao, imagens, hibrido }

    internal var _base: _Base
    internal var _elevacao: Elevation = .automatic
    internal var _enfase: StandardEmphasis = .automatic
    internal var _pois: PointOfInterestCategories = .all
    internal var _transito = false

    internal init(_base: _Base) { self._base = _base }

    public struct Elevation {
        internal enum _Valor { case automatica, plana, realista }
        internal let _valor: _Valor

        public static var automatic: MapStyle.Elevation { Elevation(_valor: .automatica) }
        public static var flat: MapStyle.Elevation { Elevation(_valor: .plana) }
        public static var realistic: MapStyle.Elevation { Elevation(_valor: .realista) }
    }

    public struct StandardEmphasis {
        internal let _suave: Bool

        public static var automatic: MapStyle.StandardEmphasis { StandardEmphasis(_suave: false) }
        public static var muted: MapStyle.StandardEmphasis { StandardEmphasis(_suave: true) }
    }

    public static var standard: MapStyle { MapStyle(_base: .padrao) }
    public static var imagery: MapStyle { MapStyle(_base: .imagens) }
    public static var hybrid: MapStyle { MapStyle(_base: .hibrido) }

    public static func standard(elevation: MapStyle.Elevation = .automatic, emphasis: MapStyle.StandardEmphasis = .automatic, pointsOfInterest: PointOfInterestCategories = .all, showsTraffic: Bool = false) -> MapStyle {
        var s = MapStyle(_base: .padrao)
        s._elevacao = elevation
        s._enfase = emphasis
        s._pois = pointsOfInterest
        s._transito = showsTraffic
        return s
    }

    public static func imagery(elevation: MapStyle.Elevation = .automatic) -> MapStyle {
        var s = MapStyle(_base: .imagens)
        s._elevacao = elevation
        return s
    }

    public static func hybrid(elevation: MapStyle.Elevation = .automatic, pointsOfInterest: PointOfInterestCategories = .all, showsTraffic: Bool = false) -> MapStyle {
        var s = MapStyle(_base: .hibrido)
        s._elevacao = elevation
        s._pois = pointsOfInterest
        s._transito = showsTraffic
        return s
    }
}

// MARK: - MapFeature

/// Um elemento do próprio mapa (ponto de interesse, território, acidente físico) que o usuário pode selecionar. Os
/// elementos vêm dos dados do mapa; o mapa do mOS é desenhado sem dados de mapa, então nenhum é produzido e a seleção de
/// elementos fica vazia.
@available(macOS 14.0, iOS 17.0, *)
public struct MapFeature {
    public struct FeatureKind {
        internal let _valor: Int

        public static var pointOfInterest: MapFeature.FeatureKind { FeatureKind(_valor: 0) }
        public static var territory: MapFeature.FeatureKind { FeatureKind(_valor: 1) }
        public static var physicalFeature: MapFeature.FeatureKind { FeatureKind(_valor: 2) }
    }

    internal let _coordenada: CLLocationCoordinate2D
    internal let _titulo: String?
    internal let _tipo: FeatureKind
    internal let _corFundo: Color?
    internal let _imagem: Image?
    internal let _categoria: MKPointOfInterestCategory?

    internal init(coordenada: CLLocationCoordinate2D, titulo: String?, tipo: FeatureKind, corFundo: Color?,
                  imagem: Image?, categoria: MKPointOfInterestCategory?) {
        _coordenada = coordenada
        _titulo = titulo
        _tipo = tipo
        _corFundo = corFundo
        _imagem = imagem
        _categoria = categoria
    }

    public var coordinate: CLLocationCoordinate2D { _coordenada }
    public var title: String? { _titulo }
    public var kind: MapFeature.FeatureKind { _tipo }
    public var backgroundColor: Color? { _corFundo }
    public var image: Image? { _imagem }
    public var pointOfInterestCategory: MKPointOfInterestCategory? { _categoria }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapFeature: Equatable {
    public static func == (lhs: MapFeature, rhs: MapFeature) -> Bool {
        _mkIgual(lhs._coordenada, rhs._coordenada) && lhs._titulo == rhs._titulo && lhs._tipo == rhs._tipo
            && lhs._categoria == rhs._categoria
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapFeature: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_coordenada.latitude)
        hasher.combine(_coordenada.longitude)
        hasher.combine(_titulo)
        hasher.combine(_tipo._valor)
        hasher.combine(_categoria)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapFeature.FeatureKind: Equatable {
    public static func == (lhs: MapFeature.FeatureKind, rhs: MapFeature.FeatureKind) -> Bool {
        lhs._valor == rhs._valor
    }
}

// MARK: - MapSelectable e MapSelection

@available(macOS 15.0, iOS 18.0, *)
public protocol MapSelectable: Hashable {
    var feature: MapFeature? { get }
    init(_ feature: MapFeature?)
}

@available(macOS 15.0, iOS 18.0, *)
extension Never: MapSelectable {
    /// Never não tem valor: o acesso não acontece
    public var feature: MapFeature? {
        get { switch self {} }
        set { switch self {} }
    }

    /// Never não pode ser criado: não há seleção com Never
    public init(_ feature: MapFeature?) {
        fatalError("não existe valor de Never para a seleção do mapa")
    }
}

/// Quem sabe embrulhar a etiqueta de um conteúdo (o valor do .tag) num valor de seleção.
internal protocol _MKEmbrulhavel {
    static func _mkEmbrulhar(_ etiqueta: AnyHashable) -> Self?
    func _mkCorresponde(_ etiqueta: AnyHashable) -> Bool
}

@available(macOS 15.0, iOS 18.0, *)
public struct MapSelection<SelectionValue>: MapSelectable where SelectionValue: Hashable {
    internal enum _Valor: Hashable {
        case valor(SelectionValue)
        case elemento(MapFeature?)
    }

    internal let _valor: _Valor

    public var value: SelectionValue? {
        if case let .valor(v) = _valor { return v }
        return nil
    }

    public var feature: MapFeature? {
        if case let .elemento(f) = _valor { return f }
        return nil
    }

    public init(_ value: SelectionValue) { _valor = .valor(value) }

    public init(_ feature: MapFeature?) { _valor = .elemento(feature) }

    public static func == (a: MapSelection<SelectionValue>, b: MapSelection<SelectionValue>) -> Bool {
        a._valor == b._valor
    }

    public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
}

@available(macOS 15.0, iOS 18.0, *)
extension MapSelection: _MKEmbrulhavel {
    static func _mkEmbrulhar(_ etiqueta: AnyHashable) -> MapSelection<SelectionValue>? {
        if let s = etiqueta.base as? MapSelection<SelectionValue> { return s }
        if let v = etiqueta.base as? SelectionValue { return MapSelection(v) }
        return nil
    }

    func _mkCorresponde(_ etiqueta: AnyHashable) -> Bool {
        if let s = etiqueta.base as? MapSelection<SelectionValue> { return s == self }
        if let v = etiqueta.base as? SelectionValue { return value == v }
        return false
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension MapSelection: @unchecked Sendable {}

// MARK: - UserLocation

/// A localização do usuário que o UserAnnotation recebe. O mOS não tem serviço de localização: sem posição nem rumo
/// conhecidos, os dois ficam nil (o estado do CoreLocation antes da primeira atualização).
@available(macOS 14.0, iOS 17.0, *)
public struct UserLocation {
    internal let _local: CLLocation?
    internal let _rumo: CLHeading?

    internal init(local: CLLocation?, rumo: CLHeading?) {
        _local = local
        _rumo = rumo
    }

    public var location: CLLocation? { _local }
    public var heading: CLHeading? { _rumo }
}

// MARK: - MapItemDetailSelectionAccessoryStyle

@available(macOS 15.0, iOS 18.0, *)
public struct MapItemDetailSelectionAccessoryStyle {
    internal enum _Tipo { case automatico, balao(CalloutStyle), folha, legenda }
    internal let _tipo: _Tipo

    public static var automatic: MapItemDetailSelectionAccessoryStyle { .init(_tipo: .automatico) }

    public struct CalloutStyle {
        internal enum _Tipo { case automatico, completo, compacto }
        internal let _tipo: _Tipo

        public static var automatic: MapItemDetailSelectionAccessoryStyle.CalloutStyle { .init(_tipo: .automatico) }
        public static var full: MapItemDetailSelectionAccessoryStyle.CalloutStyle { .init(_tipo: .completo) }
        public static var compact: MapItemDetailSelectionAccessoryStyle.CalloutStyle { .init(_tipo: .compacto) }
    }

    public static var callout: MapItemDetailSelectionAccessoryStyle { .init(_tipo: .balao(.automatic)) }

    public static func callout(_ style: MapItemDetailSelectionAccessoryStyle.CalloutStyle = .automatic) -> MapItemDetailSelectionAccessoryStyle {
        .init(_tipo: .balao(style))
    }

    public static var sheet: MapItemDetailSelectionAccessoryStyle { .init(_tipo: .folha) }
    public static var caption: MapItemDetailSelectionAccessoryStyle { .init(_tipo: .legenda) }
}
