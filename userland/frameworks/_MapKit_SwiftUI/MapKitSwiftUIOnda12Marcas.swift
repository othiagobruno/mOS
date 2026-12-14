// mOS — _MapKit_SwiftUI: o conteúdo primitivo do mapa. Marcadores (Marker, SelectedMarker), anotações (Annotation),
// a anotação do usuário (UserAnnotation, SelectedUserAnnotation, DefaultUserAnnotationContent), as sobreposições
// (MapPolyline, MapPolygon, MapCircle) e as anotações da API antiga (MapAnnotationProtocol, MapAnnotation, MapPin,
// MapMarker, _MapAnnotationData). Cada um acrescenta um _MKElemento na coleta; o desenho fica no Map.
public import Foundation
public import OpenSwiftUI
public import CoreGraphics

/// Os pontos de um MKMultiPoint (MKPolyline, MKPolygon). Uma instância que não responde (as classes não existem no
/// libSystem do mOS) não tem pontos.
internal func _mkPontos(_ m: MKMultiPoint) -> [MKMapPoint] {
    guard m.responds(to: #selector(MKMultiPoint.points)),
          m.responds(to: #selector(getter: MKMultiPoint.pointCount)) else { return [] }
    let n = m.pointCount
    guard n > 0 else { return [] }
    let p = m.points()
    return (0..<n).map { p[$0] }
}

// MARK: - Marker

@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct Marker<Label>: MapContent where Label: View {
    internal let _coordenada: CLLocationCoordinate2D
    internal let _rotulo: Label
    internal let _titulo: Text?
    internal let _glifo: _MKGlifo
    internal let _item: MKMapItem?

    internal init(_coordenada: CLLocationCoordinate2D, _rotulo: Label, _titulo: Text?, _glifo: _MKGlifo, _item: MKMapItem? = nil) {
        self._coordenada = _coordenada
        self._rotulo = _rotulo
        self._titulo = _titulo
        self._glifo = _glifo
        self._item = _item
    }

    @MainActor @preconcurrency public init(coordinate: CLLocationCoordinate2D, @ViewBuilder label: () -> Label) {
        self.init(_coordenada: coordinate, _rotulo: label(), _titulo: nil, _glifo: .padrao)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D) where Label == Text {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _rotulo: t, _titulo: t, _glifo: .padrao)
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, coordinate: CLLocationCoordinate2D) where Label == Text, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _rotulo: t, _titulo: t, _glifo: .padrao)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Text> {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { monogram }, _titulo: t, _glifo: .monograma(monogram))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Text>, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { monogram }, _titulo: t, _glifo: .monograma(monogram))
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image> {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { Image(systemName: systemImage) }, _titulo: t, _glifo: .sistema(systemImage))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image>, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { Image(systemName: systemImage) }, _titulo: t, _glifo: .sistema(systemImage))
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, image: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image> {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { Image(image) }, _titulo: t, _glifo: .imagem(image))
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, image: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image>, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _rotulo: OpenSwiftUI.Label { t } icon: { Image(image) }, _titulo: t, _glifo: .imagem(image))
    }

    /// o marcador do item, com o nome dele como título (e o item como etiqueta de seleção)
    @MainActor @preconcurrency public init(item: MKMapItem) where Label == Text {
        let t = Text(verbatim: _mkNome(item) ?? "")
        self.init(_coordenada: _mkCoordenada(item), _rotulo: t, _titulo: t, _glifo: .padrao, _item: item)
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<Marker<Label>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: Marker<Label>, coleta: _MOSMapContentColeta) {
        coleta.coletor.acrescentar(content._elemento(selecionado: false), coleta)
    }

    internal func _elemento(selecionado: Bool) -> _MKElemento {
        var e = _MKElemento(.marcador)
        e.coordenada = _coordenada
        e.titulo = _titulo
        if _titulo == nil { e.rotulo = AnyView(_rotulo) }
        e.glifo = _glifo
        e.item = _item
        e.selecionadoSempre = selecionado
        e.ancora = .bottom
        return e
    }

    public typealias Body = Never
}

// MARK: - SelectedMarker

/// O marcador na aparência de selecionado (o balão maior), para o conteúdo de seleção do mapa.
@available(macOS 15.0, iOS 18.0, *)
@preconcurrency @MainActor public struct SelectedMarker<Label>: MapContent where Label: View {
    internal let _base: Marker<Label>

    @MainActor @preconcurrency public init(coordinate: CLLocationCoordinate2D, @ViewBuilder label: () -> Label) {
        _base = Marker(coordinate: coordinate, label: label)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D) where Label == Text {
        _base = Marker(titleKey, coordinate: coordinate)
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, coordinate: CLLocationCoordinate2D) where Label == Text, S: StringProtocol {
        _base = Marker(title, coordinate: coordinate)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Text> {
        _base = Marker(titleKey, monogram: monogram, coordinate: coordinate)
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, monogram: Text, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Text>, S: StringProtocol {
        _base = Marker(title, monogram: monogram, coordinate: coordinate)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image> {
        _base = Marker(titleKey, systemImage: systemImage, coordinate: coordinate)
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, systemImage: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image>, S: StringProtocol {
        _base = Marker(title, systemImage: systemImage, coordinate: coordinate)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, image: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image> {
        _base = Marker(titleKey, image: image, coordinate: coordinate)
    }

    @_disfavoredOverload @MainActor @preconcurrency public init<S>(_ title: S, image: String, coordinate: CLLocationCoordinate2D) where Label == OpenSwiftUI.Label<Text, Image>, S: StringProtocol {
        _base = Marker(title, image: image, coordinate: coordinate)
    }

    @MainActor @preconcurrency public init(item: MKMapItem) where Label == Text {
        _base = Marker(item: item)
    }

    @MainActor @preconcurrency public init(feature: MKMapItem) where Label == Text {
        _base = Marker(item: feature)
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<SelectedMarker<Label>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: SelectedMarker<Label>, coleta: _MOSMapContentColeta) {
        coleta.coletor.acrescentar(content._base._elemento(selecionado: true), coleta)
    }

    public typealias Body = Never
}

// MARK: - Annotation

@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct Annotation<Label, Content>: MapContent where Label: View, Content: View {
    internal let _coordenada: CLLocationCoordinate2D
    internal let _ancora: UnitPoint
    internal let _ancoraAcessorio: UnitPoint
    internal let _conteudo: Content
    internal let _rotulo: Label
    internal let _titulo: Text?
    internal let _item: MKMapItem?

    internal init(_coordenada: CLLocationCoordinate2D, _ancora: UnitPoint, _ancoraAcessorio: UnitPoint, _conteudo: Content,
                  _rotulo: Label, _titulo: Text?, _item: MKMapItem? = nil) {
        self._coordenada = _coordenada
        self._ancora = _ancora
        self._ancoraAcessorio = _ancoraAcessorio
        self._conteudo = _conteudo
        self._rotulo = _rotulo
        self._titulo = _titulo
        self._item = _item
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init(coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: accessoryAnchor, _conteudo: content(),
                  _rotulo: label(), _titulo: nil)
    }

    @MainActor @preconcurrency public init(coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: anchor, _conteudo: content(),
                  _rotulo: label(), _titulo: nil)
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint, @ViewBuilder content: () -> Content) where Label == Text {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: accessoryAnchor, _conteudo: content(),
                  _rotulo: t, _titulo: t)
    }

    @MainActor @preconcurrency public init(_ titleKey: LocalizedStringKey, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content) where Label == Text {
        let t = Text(titleKey)
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: anchor, _conteudo: content(),
                  _rotulo: t, _titulo: t)
    }

    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init<S>(_ title: S, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint, @ViewBuilder content: () -> Content) where Label == Text, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: accessoryAnchor, _conteudo: content(),
                  _rotulo: t, _titulo: t)
    }

    @MainActor @preconcurrency public init<S>(_ title: S, coordinate: CLLocationCoordinate2D, anchor: UnitPoint = .center, @ViewBuilder content: () -> Content) where Label == Text, S: StringProtocol {
        let t = Text(title)
        self.init(_coordenada: coordinate, _ancora: anchor, _ancoraAcessorio: anchor, _conteudo: content(),
                  _rotulo: t, _titulo: t)
    }

    /// a anotação do item, com o nome dele como título (e o item como etiqueta de seleção)
    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public init(item: MKMapItem, anchor: UnitPoint = .center, accessoryAnchor: UnitPoint = .center, @ViewBuilder content: () -> Content) where Label == Text {
        let t = Text(verbatim: _mkNome(item) ?? "")
        self.init(_coordenada: _mkCoordenada(item), _ancora: anchor, _ancoraAcessorio: accessoryAnchor, _conteudo: content(),
                  _rotulo: t, _titulo: t, _item: item)
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<Annotation<Label, Content>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: Annotation<Label, Content>, coleta: _MOSMapContentColeta) {
        var e = _MKElemento(.anotacao)
        e.coordenada = content._coordenada
        e.ancora = content._ancora
        e.ancoraAcessorio = content._ancoraAcessorio
        e.conteudo = AnyView(content._conteudo)
        e.titulo = content._titulo
        if content._titulo == nil { e.rotulo = AnyView(content._rotulo) }
        e.item = content._item
        coleta.coletor.acrescentar(e, coleta)
    }

    public typealias Body = Never
}

// MARK: - UserAnnotation

/// A anotação da localização do usuário. Ela só aparece com uma posição conhecida; o mOS não tem serviço de
/// localização, então o mapa não a desenha (como o MapKit antes da primeira posição ou sem permissão).
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct UserAnnotation<Content>: MapContent where Content: View {
    internal let _ancora: UnitPoint
    internal let _conteudo: (UserLocation) -> Content

    @_disfavoredOverload @MainActor @preconcurrency public init(anchor: UnitPoint = .center) where Content == EmptyView {
        _ancora = anchor
        _conteudo = { _ in EmptyView() }
    }

    @MainActor @preconcurrency public init() where Content == DefaultUserAnnotationContent {
        _ancora = .center
        _conteudo = { _ in DefaultUserAnnotationContent() }
    }

    @MainActor @preconcurrency public init(anchor: UnitPoint = .center, @ViewBuilder content: @escaping () -> Content) {
        _ancora = anchor
        _conteudo = { _ in content() }
    }

    @MainActor @preconcurrency public init(anchor: UnitPoint = .center, @ViewBuilder content: @escaping (UserLocation) -> Content) {
        _ancora = anchor
        _conteudo = content
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<UserAnnotation<Content>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: UserAnnotation<Content>, coleta: _MOSMapContentColeta) {
        coleta.coletor.acrescentar(_mkElementoUsuario(content._ancora, content._conteudo, selecionado: false), coleta)
    }

    public typealias Body = Never
}

internal func _mkElementoUsuario<C: View>(_ ancora: UnitPoint, _ f: @escaping (UserLocation) -> C, selecionado: Bool) -> _MKElemento {
    var e = _MKElemento(.usuario)
    e.ancora = ancora
    e.conteudoUsuario = { AnyView(f($0)) }
    e.selecionadoSempre = selecionado
    return e
}

/// O conteúdo padrão da anotação do usuário: o ponto azul com borda branca.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct DefaultUserAnnotationContent: View {
    internal init() {}

    @MainActor @preconcurrency public var body: some View {
        ZStack {
            Circle().fill(Color.blue.opacity(0.18)).frame(width: 44, height: 44)
            Circle().fill(Color.white).frame(width: 22, height: 22).shadow(radius: 1.5)
            Circle().fill(Color.blue).frame(width: 16, height: 16)
        }
    }
}

// MARK: - SelectedUserAnnotation

@available(macOS 15.0, iOS 18.0, *)
@preconcurrency @MainActor public struct SelectedUserAnnotation<Content>: MapContent where Content: View {
    internal let _ancora: UnitPoint
    internal let _conteudo: (UserLocation) -> Content

    @_disfavoredOverload @MainActor @preconcurrency public init(anchor: UnitPoint = .center) where Content == EmptyView {
        _ancora = anchor
        _conteudo = { _ in EmptyView() }
    }

    @MainActor @preconcurrency public init() where Content == DefaultUserAnnotationContent {
        _ancora = .center
        _conteudo = { _ in DefaultUserAnnotationContent() }
    }

    @MainActor @preconcurrency public init(anchor: UnitPoint = .center, @ViewBuilder content: @escaping () -> Content) {
        _ancora = anchor
        _conteudo = { _ in content() }
    }

    @MainActor @preconcurrency public init(anchor: UnitPoint = .center, @ViewBuilder content: @escaping (UserLocation) -> Content) {
        _ancora = anchor
        _conteudo = content
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<SelectedUserAnnotation<Content>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: SelectedUserAnnotation<Content>, coleta: _MOSMapContentColeta) {
        coleta.coletor.acrescentar(_mkElementoUsuario(content._ancora, content._conteudo, selecionado: true), coleta)
    }

    public typealias Body = Never
}

// MARK: - MapPolyline

@available(macOS 14.0, iOS 17.0, *)
public struct MapPolyline {
    public struct ContourStyle {
        internal let _geodesica: Bool

        /// segmentos retos na projeção do mapa
        public static var straight: MapPolyline.ContourStyle { ContourStyle(_geodesica: false) }
        /// segmentos pelo círculo máximo da Terra
        public static var geodesic: MapPolyline.ContourStyle { ContourStyle(_geodesica: true) }
    }

    internal let _pontos: [MKMapPoint]
    internal let _geodesica: Bool

    internal init(_pontos: [MKMapPoint], _geodesica: Bool) {
        self._pontos = _pontos
        self._geodesica = _geodesica
    }

    public init(coordinates: [CLLocationCoordinate2D], contourStyle: MapPolyline.ContourStyle = .straight) {
        _geodesica = contourStyle._geodesica
        if contourStyle._geodesica, coordinates.count > 1 {
            var r: [MKMapPoint] = []
            for i in 1..<coordinates.count {
                let seg = _MKProjecao.geodesica(coordinates[i - 1], coordinates[i])
                r.append(contentsOf: i == 1 ? seg : Array(seg.dropFirst()))
            }
            _pontos = r
        } else {
            _pontos = coordinates.map(_MKProjecao.ponto)
        }
    }

    public init(points: [MKMapPoint], contourStyle: MapPolyline.ContourStyle = .straight) {
        if contourStyle._geodesica {
            self = MapPolyline(coordinates: points.map(_MKProjecao.coordenada), contourStyle: contourStyle)
        } else {
            self = MapPolyline(_pontos: points, _geodesica: false)
        }
    }

    public init(_ polyline: MKPolyline) {
        _pontos = _mkPontos(polyline)
        _geodesica = false
    }

    /// a linha da rota (sem a MKPolyline dela, nenhuma)
    public init(_ route: MKRoute) {
        if route.responds(to: #selector(getter: MKRoute.polyline)), let l = route.polyline {
            _pontos = _mkPontos(l)
        } else {
            _pontos = []
        }
        _geodesica = false
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<MapPolyline>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: MapPolyline, coleta: _MOSMapContentColeta) {
        var e = _MKElemento(.linha)
        e.pontos = content._pontos
        e.geodesica = content._geodesica
        coleta.coletor.acrescentar(e, coleta)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapPolyline: MapContent {
    public typealias Body = Never
}

// MARK: - MapPolygon

@available(macOS 14.0, iOS 17.0, *)
public struct MapPolygon {
    internal let _pontos: [MKMapPoint]

    public init(coordinates: [CLLocationCoordinate2D]) {
        _pontos = coordinates.map(_MKProjecao.ponto)
    }

    public init(points: [MKMapPoint]) {
        _pontos = points
    }

    public init(_ polygon: MKPolygon) {
        _pontos = _mkPontos(polygon)
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<MapPolygon>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: MapPolygon, coleta: _MOSMapContentColeta) {
        var e = _MKElemento(.poligono)
        e.pontos = content._pontos
        coleta.coletor.acrescentar(e, coleta)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapPolygon: MapContent {
    public typealias Body = Never
}

// MARK: - MapCircle

@available(macOS 14.0, iOS 17.0, *)
public struct MapCircle {
    internal let _centro: CLLocationCoordinate2D
    internal let _raio: CLLocationDistance

    public init(center coordinate: CLLocationCoordinate2D, radius: CLLocationDistance) {
        _centro = coordinate
        _raio = radius
    }

    /// o círculo inscrito no retângulo (raio = metade do lado menor)
    public init(mapRect: MKMapRect) {
        let meio = MKMapPoint(x: mapRect.origin.x + mapRect.size.width / 2, y: mapRect.origin.y + mapRect.size.height / 2)
        _centro = _MKProjecao.coordenada(meio)
        _raio = min(mapRect.size.width, mapRect.size.height) / 2 / _MKProjecao.pontosPorMetro(_centro.latitude)
    }

    public init(_ circle: MKCircle) {
        _centro = circle.responds(to: #selector(getter: MKCircle.coordinate))
            ? circle.coordinate : CLLocationCoordinate2D(latitude: 0, longitude: 0)
        _raio = circle.responds(to: #selector(getter: MKCircle.radius)) ? circle.radius : 0
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { 1 }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<MapCircle>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: MapCircle, coleta: _MOSMapContentColeta) {
        var e = _MKElemento(.circulo)
        e.coordenada = content._centro
        e.raio = content._raio
        coleta.coletor.acrescentar(e, coleta)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapCircle: MapContent {
    public typealias Body = Never
}

// MARK: - anotações da API antiga (Map(coordinateRegion:annotationItems:...))

@available(macOS 11.0, iOS 14.0, *)
public struct _MapAnnotationData {
    internal enum _Tipo {
        case alfinete(Color?)
        case marcador(Color?)
        case personalizado(AnyView, CGPoint)
    }

    internal let _coordenada: CLLocationCoordinate2D
    internal let _tipo: _Tipo

    internal init(_coordenada: CLLocationCoordinate2D, _tipo: _Tipo) {
        self._coordenada = _coordenada
        self._tipo = _tipo
    }

    /// o registro que o Map desenha
    internal var elemento: _MKElemento {
        var e: _MKElemento
        switch _tipo {
        case let .alfinete(c):
            e = _MKElemento(.alfinete)
            e.corFixa = c
            e.ancora = .bottom
        case let .marcador(c):
            e = _MKElemento(.marcador)
            e.corFixa = c
            e.ancora = .bottom
        case let .personalizado(v, p):
            e = _MKElemento(.anotacao)
            e.conteudo = v
            e.ancora = UnitPoint(x: p.x, y: p.y)
        }
        e.coordenada = _coordenada
        return e
    }
}

@available(macOS 11.0, iOS 14.0, *)
public protocol MapAnnotationProtocol {
    var _annotationData: _MapAnnotationData { get }
}

@available(macOS 11.0, iOS 14.0, *)
public struct MapAnnotation<Content>: MapAnnotationProtocol where Content: View {
    internal let _dados: _MapAnnotationData

    public init(coordinate: CLLocationCoordinate2D, anchorPoint: CGPoint = CGPoint(x: 0.5, y: 0.5), @ViewBuilder content: () -> Content) {
        _dados = _MapAnnotationData(_coordenada: coordinate, _tipo: .personalizado(AnyView(content()), anchorPoint))
    }

    public var _annotationData: _MapAnnotationData { _dados }
}

/// O alfinete da API antiga.
@available(macOS 11.0, iOS 14.0, *)
public struct MapPin: MapAnnotationProtocol {
    internal let _dados: _MapAnnotationData

    public init(coordinate: CLLocationCoordinate2D, tint: Color? = nil) {
        _dados = _MapAnnotationData(_coordenada: coordinate, _tipo: .alfinete(tint))
    }

    public var _annotationData: _MapAnnotationData { _dados }
}

/// O marcador em balão da API antiga.
@available(macOS 11.0, iOS 14.0, *)
public struct MapMarker: MapAnnotationProtocol {
    internal let _dados: _MapAnnotationData

    public init(coordinate: CLLocationCoordinate2D, tint: Color? = nil) {
        _dados = _MapAnnotationData(_coordenada: coordinate, _tipo: .marcador(tint))
    }

    public var _annotationData: _MapAnnotationData { _dados }
}
