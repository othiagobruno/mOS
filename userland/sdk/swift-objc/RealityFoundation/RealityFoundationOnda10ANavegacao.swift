// mOS — RealityFoundation, onda 10 (A): navegação do macOS 27 (NavigationMeshResource, NavigationMeshComponent,
// NavigationComponent, NavigationController). Assinaturas do .swiftinterface do SDK; os padrões da configuração, a área
// (63) e a bandeira (15) padrão dos polígonos, o formato do heightData, as regras de marcar/remover áreas e bandeiras
// e os erros (domínio com.apple.re.navmesh e códigos) foram conferidos no RealityKit do macOS. O gerador e a busca
// ficam em RealityFoundationOnda10ANavMalha.swift. Bandeira = índice de bit (0–63) num FlagGroup, como no macOS.
import Foundation
import simd

// MARK: - NavigationMeshResource

public class NavigationMeshResource: Resource, @unchecked Sendable {
    public struct OffMeshConnection {
        public var startPoint: SIMD3<Float>
        public var endPoint: SIMD3<Float>
        public var radius: Float
        public var isBidirectional: Bool
        public var label: String
        public init(startPoint: SIMD3<Float>, endPoint: SIMD3<Float>, radius: Float, isBidirectional: Bool = true, label: String = "") {
            self.startPoint = startPoint
            self.endPoint = endPoint
            self.radius = radius
            self.isBidirectional = isBidirectional
            self.label = label
        }
    }

    public struct PathNode: Sendable {
        public enum Category: Sendable {
            case meshPoint
            case offMeshConnection
        }

        public var position: SIMD3<Float>
        public var category: NavigationMeshResource.PathNode.Category
        public var label: String
        public init(position: SIMD3<Float>, category: NavigationMeshResource.PathNode.Category = .meshPoint, label: String = "") {
            self.position = position
            self.category = category
            self.label = label
        }
    }

    public struct Area: RawRepresentable, Hashable {
        public typealias RawValue = UInt8
        public let rawValue: UInt8
        public init(rawValue: UInt8) { self.rawValue = rawValue }
        public init(_ rawValue: UInt8) { self.rawValue = rawValue }
        public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
    }

    public struct Flag: RawRepresentable, Hashable {
        public typealias RawValue = UInt16
        public let rawValue: UInt16
        public init(rawValue: UInt16) { self.rawValue = rawValue }
        public init(_ rawValue: UInt16) { self.rawValue = rawValue }
        public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
    }

    public struct FlagGroup: OptionSet, Hashable {
        public typealias RawValue = UInt64
        public typealias ArrayLiteralElement = NavigationMeshResource.FlagGroup
        public typealias Element = NavigationMeshResource.FlagGroup
        public var rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
        public init(_ rawValue: UInt64) { self.rawValue = rawValue }

        /// a bandeira é o índice do bit; um índice fora de 0–63 é erro de programação (o macOS também para)
        public mutating func setFlag(_ flag: NavigationMeshResource.Flag) {
            precondition(flag.rawValue < 64, "NavigationMeshResource.Flag fora de 0–63: \(flag.rawValue)")
            rawValue |= 1 << UInt64(flag.rawValue)
        }

        public mutating func unsetFlag(_ flag: NavigationMeshResource.Flag) {
            precondition(flag.rawValue < 64, "NavigationMeshResource.Flag fora de 0–63: \(flag.rawValue)")
            rawValue &= ~(1 << UInt64(flag.rawValue))
        }
    }

    public struct Layer: RawRepresentable, Hashable {
        public typealias RawValue = UInt32
        public let rawValue: UInt32
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public init(_ rawValue: UInt32) { self.rawValue = rawValue }
        public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
    }

    public struct Configuration {
        public enum PartitionMethod {
            case watershed
            case monotone
            case layer
        }

        public var cellSize: Double
        public var cellHeight: Double
        public var walkableSlopeAngle: Double
        public var characterHeight: Double
        public var walkableClimb: Double
        public var characterRadius: Double
        public var maximumEdgeLength: Double
        public var maximumSimplificationError: Double
        public var minimumCellsPerRegion: Int
        public var minimumCellsToMergeRegions: Int
        public var detailSampleDistance: Double
        public var detailSampleMaximumError: Double
        public var maximumVerticesPerPolygon: Int
        public var partitionMethod: NavigationMeshResource.Configuration.PartitionMethod

        /// os outros campos saem com os valores do macOS: aresta 10, erro 0,1, regiões 0 e 0, amostra 1 e 10,
        /// 6 vértices por polígono, watershed
        public init(cellSize: Double, cellHeight: Double, walkableSlopeAngle: Double, characterHeight: Double, walkableClimb: Double, characterRadius: Double) {
            self.cellSize = cellSize
            self.cellHeight = cellHeight
            self.walkableSlopeAngle = walkableSlopeAngle
            self.characterHeight = characterHeight
            self.walkableClimb = walkableClimb
            self.characterRadius = characterRadius
            maximumEdgeLength = 10
            maximumSimplificationError = 0.1
            minimumCellsPerRegion = 0
            minimumCellsToMergeRegions = 0
            detailSampleDistance = 1
            detailSampleMaximumError = 10
            maximumVerticesPerPolygon = 6
            partitionMethod = .watershed
        }
    }

    public struct HeightData {
        public var vertices: [SIMD3<Float>]
        /// por polígono, os triângulos (índices locais à fatia do polígono em vertices, de três em três)
        public var triangleIndices: [[Int]]
        /// por polígono, o primeiro índice dele em vertices
        public var polygonTriangleIndices: [Int]
        public init(vertices: [SIMD3<Float>], triangleIndices: [[Int]], polygonTriangleIndices: [Int]) {
            self.vertices = vertices
            self.triangleIndices = triangleIndices
            self.polygonTriangleIndices = polygonTriangleIndices
        }
    }

    // estado
    internal let _rkTrava = _RKTrava()
    internal var _rkVertices: [SIMD3<Float>]
    internal var _rkPoligonos: [[Int]]
    /// polígonos e depois as conexões fora da malha
    internal var _rkAreas: [Area]
    internal var _rkBandeiras: [[Flag]]
    internal var _rkConexoes: [OffMeshConnection]
    internal var _rkConfiguracao: Configuration
    internal var _rkAltura: HeightData
    internal var _rkCamada: Layer?
    internal var _rkBusca: _RKNavBusca?

    internal static let _rkAreaPadrao = Area(63)
    internal static let _rkBandeiraPadrao = Flag(15)

    internal init(_vertices: [SIMD3<Float>], poligonos: [[Int]], conexoes: [OffMeshConnection], configuracao: Configuration,
                  areas: [Area], bandeiras: [[Flag]], altura: HeightData) {
        _rkVertices = _vertices
        _rkPoligonos = poligonos
        _rkConexoes = conexoes
        _rkConfiguracao = configuracao
        _rkAreas = areas
        _rkBandeiras = bandeiras
        _rkAltura = altura
    }

    /// gera a malha a partir dos triângulos (anti-horários vistos de cima)
    public init(triangleIndices: [UInt32], vertices: [SIMD3<Float>], offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) throws {
        let r = try _RKGeradorNav(configuration).gerar(vertices: vertices, triangulos: triangleIndices)
        _rkVertices = r.vertices
        _rkPoligonos = r.poligonos
        _rkConexoes = offMeshConnections
        _rkConfiguracao = configuration
        // polígonos: área 63 e bandeira 15; conexões: área 0 e bandeira 15 (valores do macOS)
        _rkAreas = Array(repeating: Self._rkAreaPadrao, count: r.poligonos.count) + Array(repeating: Area(0), count: offMeshConnections.count)
        _rkBandeiras = Array(repeating: [Self._rkBandeiraPadrao], count: r.poligonos.count + offMeshConnections.count)
        _rkAltura = HeightData(vertices: r.detalheVertices, triangleIndices: r.detalheTriangulos, polygonTriangleIndices: r.detalheBase)
    }

    convenience public init(triangleIndices: [UInt32], vertices: [SIMD3<Float>], offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) async throws {
        let r = try _RKGeradorNav(configuration).gerar(vertices: vertices, triangulos: triangleIndices)
        self.init(_vertices: r.vertices, poligonos: r.poligonos, conexoes: offMeshConnections, configuracao: configuration,
                  areas: Array(repeating: Self._rkAreaPadrao, count: r.poligonos.count) + Array(repeating: Area(0), count: offMeshConnections.count),
                  bandeiras: Array(repeating: [Self._rkBandeiraPadrao], count: r.poligonos.count + offMeshConnections.count),
                  altura: HeightData(vertices: r.detalheVertices, triangleIndices: r.detalheTriangulos, polygonTriangleIndices: r.detalheBase))
    }

    internal static func _rkTriangulos(_ mesh: MeshResource) -> (vertices: [SIMD3<Float>], indices: [UInt32]) {
        let (p, t) = _rkPontosConteudo(mesh._rkConteudo)
        return (p, t)
    }

    convenience public init(mesh: MeshResource, offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) throws {
        let m = Self._rkTriangulos(mesh)
        try self.init(triangleIndices: m.indices, vertices: m.vertices, offMeshConnections: offMeshConnections, configuration: configuration)
    }

    convenience public init(mesh: MeshResource, offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) async throws {
        let m = await MainActor.run { Self._rkTriangulos(mesh) }
        try await self.init(triangleIndices: m.indices, vertices: m.vertices, offMeshConnections: offMeshConnections, configuration: configuration)
    }

    internal static func _rkTriangulos(_ d: MeshDescriptor) throws -> (vertices: [SIMD3<Float>], indices: [UInt32]) {
        let partes = try _rkPartesDeDescritor(d, indice: 0)
        var p: [SIMD3<Float>] = [], t: [UInt32] = []
        for parte in partes {
            let base = UInt32(p.count)
            p.append(contentsOf: parte.positions.elements)
            for i in parte.triangleIndices?.elements ?? [] { t.append(base + i) }
        }
        return (p, t)
    }

    convenience public init(meshDescriptor: MeshDescriptor, offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) throws {
        let m = try Self._rkTriangulos(meshDescriptor)
        try self.init(triangleIndices: m.indices, vertices: m.vertices, offMeshConnections: offMeshConnections, configuration: configuration)
    }

    convenience public init(meshDescriptor: MeshDescriptor, offMeshConnections: [OffMeshConnection] = [], configuration: Configuration) async throws {
        let m = try Self._rkTriangulos(meshDescriptor)
        try await self.init(triangleIndices: m.indices, vertices: m.vertices, offMeshConnections: offMeshConnections, configuration: configuration)
    }

    /// malha pronta; sem áreas ou bandeiras, cada polígono/conexão recebe área 0 e bandeira 15, como no macOS
    convenience public init(polygonIndices: [[Int]], vertices: [SIMD3<Float>], offMeshConnections: [OffMeshConnection], configuration: Configuration,
                            areas: [Area], flags: [[Flag]], heightData: HeightData) throws {
        guard !polygonIndices.isEmpty else { throw _rkErroNav(2022, "Polygon count must be > 0") }
        for p in polygonIndices {
            guard p.count >= 3 else { throw _RKErro("NavigationMeshResource: polígono com menos de 3 vértices") }
            guard p.allSatisfy({ $0 >= 0 && $0 < vertices.count }) else {
                throw _rkErroNav(2024, "Polygon indices are out of bounds for vertex data")
            }
        }
        let total = polygonIndices.count + offMeshConnections.count
        var a = Array(areas.prefix(total))
        if a.count < total { a += Array(repeating: Area(0), count: total - a.count) }
        var f = Array(flags.prefix(total))
        if f.count < total { f += Array(repeating: [Self._rkBandeiraPadrao], count: total - f.count) }
        self.init(_vertices: vertices, poligonos: polygonIndices, conexoes: offMeshConnections, configuracao: configuration,
                  areas: a, bandeiras: f.map { Array(Set($0)).sorted { $0.rawValue < $1.rawValue } }, altura: heightData)
    }

    /// a malha de navegação pronta, gravada no bundle; o mOS não tem leitor do formato compilado do Reality Composer
    internal static func _rkFalhaNomeada(_ name: String, _ bundle: Bundle?) throws -> Never {
        let b = bundle ?? Bundle.main
        guard let url = b.url(forResource: name as NSString, withExtension: nil).map({ $0 as URL }) else {
            throw _rkErroNS("NavigationMeshResource", -1, "NavigationMeshResource named '\(name)' not found in bundle")
        }
        throw _RKErro("NavigationMeshResource: o formato de '\(url.lastPathComponent)' não tem leitor neste sistema")
    }

    convenience public init(named name: String, in bundle: Bundle? = nil) throws {
        try Self._rkFalhaNomeada(name, bundle)
    }

    convenience public init(named name: String, in bundle: Bundle? = nil) async throws {
        try Self._rkFalhaNomeada(name, bundle)
    }

    deinit {}

    // MARK: leitura

    public var layer: Layer? {
        get { _rkTrava.com { _rkCamada } }
        set { _rkTrava.com { _rkCamada = newValue } }
    }

    public var polygonIndices: [[Int]] { _rkTrava.com { _rkPoligonos } }
    public var vertices: [SIMD3<Float>] { _rkTrava.com { _rkVertices } }
    public var areas: [Area] { _rkTrava.com { _rkAreas } }
    public var flags: [[Flag]] { _rkTrava.com { _rkBandeiras } }
    public var offMeshConnections: [OffMeshConnection] { _rkTrava.com { _rkConexoes } }
    public var configuration: Configuration { _rkTrava.com { _rkConfiguracao } }
    public var heightData: HeightData { _rkTrava.com { _rkAltura } }

    internal func _rkBuscador() -> _RKNavBusca {
        _rkTrava.com {
            if let b = _rkBusca { return b }
            let b = _RKNavBusca(vertices: _rkVertices, poligonos: _rkPoligonos, conexoes: _rkConexoes, areas: _rkAreas, bandeiras: _rkBandeiras)
            _rkBusca = b
            return b
        }
    }

    // MARK: marcar e remover

    /// índices (polígonos e, depois deles, as conexões) que passam no teste
    internal func _rkAlterar(_ indices: [Int], area: Area? = nil, removerArea: Area? = nil, bandeira: Flag? = nil, removerBandeira: Flag? = nil) {
        _rkTrava.com {
            for i in indices where i >= 0 && i < _rkAreas.count {
                if let a = area { _rkAreas[i] = a }
                if let a = removerArea, _rkAreas[i] == a { _rkAreas[i] = Area(0) }
                if let f = bandeira, !_rkBandeiras[i].contains(f) {
                    _rkBandeiras[i].append(f)
                    _rkBandeiras[i].sort { $0.rawValue < $1.rawValue }
                }
                if let f = removerBandeira { _rkBandeiras[i].removeAll { $0 == f } }
            }
            _rkBusca = nil
        }
    }

    internal func _rkPoligonosEm(_ teste: ([SIMD3<Float>]) -> Bool) -> [Int] {
        _rkTrava.com {
            _rkPoligonos.indices.filter { k in teste(_rkPoligonos[k].map { _rkVertices[$0] }) }
        }
    }

    /// o polígono (convexo) toca o cilindro vertical?
    internal static func _rkNoCilindro(_ p: [SIMD3<Float>], _ c: SIMD3<Float>, _ r: Float, _ meia: Float) -> Bool {
        guard let ymin = p.map({ $0.y }).min(), let ymax = p.map({ $0.y }).max(),
              ymax >= c.y - meia, ymin <= c.y + meia else { return false }
        // centro dentro do polígono (qualquer sentido de giro) ou alguma aresta a menos de r do centro
        var pos = true, neg = true
        for i in p.indices {
            let a = p[i], b = p[(i + 1) % p.count]
            let cr = (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)
            if cr < 0 { pos = false }
            if cr > 0 { neg = false }
        }
        if pos || neg { return true }
        for i in p.indices {
            let a = SIMD2<Float>(p[i].x, p[i].z), b = SIMD2<Float>(p[(i + 1) % p.count].x, p[(i + 1) % p.count].z)
            let q = SIMD2<Float>(c.x, c.z)
            let ab = b - a
            let l = simd_length_squared(ab)
            let t = l > 0 ? Swift.min(1, Swift.max(0, simd_dot(q - a, ab) / l)) : 0
            if simd_distance(a + ab * t, q) <= r { return true }
        }
        return false
    }

    /// o polígono toca a caixa? (separação pelos eixos da caixa e pelas arestas do polígono, no plano x-z)
    internal static func _rkNaCaixa(_ p: [SIMD3<Float>], _ caixa: BoundingBox) -> Bool {
        guard let ymin = p.map({ $0.y }).min(), let ymax = p.map({ $0.y }).max(),
              ymax >= caixa.min.y, ymin <= caixa.max.y else { return false }
        guard let xmin = p.map({ $0.x }).min(), let xmax = p.map({ $0.x }).max(),
              let zmin = p.map({ $0.z }).min(), let zmax = p.map({ $0.z }).max(),
              xmax >= caixa.min.x, xmin <= caixa.max.x, zmax >= caixa.min.z, zmin <= caixa.max.z else { return false }
        let cantos = [SIMD2<Float>(caixa.min.x, caixa.min.z), SIMD2<Float>(caixa.max.x, caixa.min.z),
                      SIMD2<Float>(caixa.max.x, caixa.max.z), SIMD2<Float>(caixa.min.x, caixa.max.z)]
        let pts = p.map { SIMD2<Float>($0.x, $0.z) }
        for i in pts.indices {
            let a = pts[i], b = pts[(i + 1) % pts.count]
            let n = SIMD2<Float>(b.y - a.y, a.x - b.x)
            let proj = pts.map { simd_dot($0, n) }
            let projC = cantos.map { simd_dot($0, n) }
            if let pmin = proj.min(), let pmax = proj.max(), let cmin = projC.min(), let cmax = projC.max(),
               cmax < pmin || cmin > pmax { return false }
        }
        return true
    }

    public func markAreaInCylinder(position: SIMD3<Float>, radius: Float, halfHeight: Float, area: Area) {
        _rkAlterar(_rkPoligonosEm { Self._rkNoCilindro($0, position, radius, halfHeight) }, area: area)
    }

    public func markFlagInCylinder(position: SIMD3<Float>, radius: Float, halfHeight: Float, flag: Flag) {
        _rkAlterar(_rkPoligonosEm { Self._rkNoCilindro($0, position, radius, halfHeight) }, bandeira: flag)
    }

    public func markAreaInBox(boundingBox: BoundingBox, area: Area) {
        _rkAlterar(_rkPoligonosEm { Self._rkNaCaixa($0, boundingBox) }, area: area)
    }

    public func markFlagInBox(boundingBox: BoundingBox, flag: Flag) {
        _rkAlterar(_rkPoligonosEm { Self._rkNaCaixa($0, boundingBox) }, bandeira: flag)
    }

    public func removeAreaInCylinder(position: SIMD3<Float>, radius: Float, halfHeight: Float, area: Area) {
        _rkAlterar(_rkPoligonosEm { Self._rkNoCilindro($0, position, radius, halfHeight) }, removerArea: area)
    }

    public func removeFlagInCylinder(position: SIMD3<Float>, radius: Float, halfHeight: Float, flag: Flag) {
        _rkAlterar(_rkPoligonosEm { Self._rkNoCilindro($0, position, radius, halfHeight) }, removerBandeira: flag)
    }

    public func removeAreaInBox(boundingBox: BoundingBox, area: Area) {
        _rkAlterar(_rkPoligonosEm { Self._rkNaCaixa($0, boundingBox) }, removerArea: area)
    }

    public func removeFlagInBox(boundingBox: BoundingBox, flag: Flag) {
        _rkAlterar(_rkPoligonosEm { Self._rkNaCaixa($0, boundingBox) }, removerBandeira: flag)
    }

    internal func _rkPoligonosValidos(_ l: [Int]) -> [Int] {
        let n = _rkTrava.com { _rkPoligonos.count }
        return l.filter { $0 >= 0 && $0 < n }
    }

    internal func _rkConexoesValidas(_ l: [Int]) -> [Int] {
        let (np, nc) = _rkTrava.com { (_rkPoligonos.count, _rkConexoes.count) }
        return l.filter { $0 >= 0 && $0 < nc }.map { $0 + np }
    }

    public func markAreaOnPolygons(polygonIndices: [Int], area: Area) { _rkAlterar(_rkPoligonosValidos(polygonIndices), area: area) }
    public func markFlagOnPolygons(polygonIndices: [Int], flag: Flag) { _rkAlterar(_rkPoligonosValidos(polygonIndices), bandeira: flag) }
    public func removeAreaOnPolygons(polygonIndices: [Int], area: Area) { _rkAlterar(_rkPoligonosValidos(polygonIndices), removerArea: area) }
    public func removeFlagOnPolygons(polygonIndices: [Int], flag: Flag) { _rkAlterar(_rkPoligonosValidos(polygonIndices), removerBandeira: flag) }

    public func markAreaOnOffMeshConnections(offMeshConnectionIndices: [Int], area: Area) {
        _rkAlterar(_rkConexoesValidas(offMeshConnectionIndices), area: area)
    }
    public func markFlagOnOffMeshConnections(offMeshConnectionIndices: [Int], flag: Flag) {
        _rkAlterar(_rkConexoesValidas(offMeshConnectionIndices), bandeira: flag)
    }
    public func removeAreaOnOffMeshConnections(offMeshConnectionIndices: [Int], area: Area) {
        _rkAlterar(_rkConexoesValidas(offMeshConnectionIndices), removerArea: area)
    }
    public func removeFlagOnOffMeshConnections(offMeshConnectionIndices: [Int], flag: Flag) {
        _rkAlterar(_rkConexoesValidas(offMeshConnectionIndices), removerBandeira: flag)
    }
}

extension NavigationMeshResource.PathNode.Category: Equatable {}
extension NavigationMeshResource.PathNode.Category: Hashable {}
extension NavigationMeshResource.Configuration.PartitionMethod: Equatable {}
extension NavigationMeshResource.Configuration.PartitionMethod: Hashable {}

// MARK: - componentes

public struct NavigationMeshComponent: Component {
    internal var _rkMalhas: [NavigationMeshResource]

    public init(navigationMeshes: [NavigationMeshResource]) { _rkMalhas = navigationMeshes }

    public var navigationMeshes: [NavigationMeshResource] {
        get { _rkMalhas }
        set { _rkMalhas = newValue }
    }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: NavigationMeshComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> NavigationMeshComponent {
        _rkLerComponente(coreComponent, NavigationMeshComponent.self)
    }
}

public struct NavigationComponent: Component {
    public struct Filter {
        /// custo por área (ausente = 1)
        public var areaCosts: [NavigationMeshResource.Area: Float]
        /// polígonos com alguma destas bandeiras ficam de fora
        public var ignoreFlags: NavigationMeshResource.FlagGroup
        /// se não vazio, só passam polígonos com alguma destas bandeiras
        public var includeFlags: NavigationMeshResource.FlagGroup
        public init() {
            areaCosts = [:]
            ignoreFlags = []
            includeFlags = []
        }
    }

    internal var _rkCamada: NavigationMeshResource.Layer?
    internal var _rkFiltro: Filter?

    public init(layer: NavigationMeshResource.Layer? = nil, filter: NavigationComponent.Filter? = nil) {
        _rkCamada = layer
        _rkFiltro = filter
    }

    public var filter: NavigationComponent.Filter? {
        get { _rkFiltro }
        set { _rkFiltro = newValue }
    }

    public var layer: NavigationMeshResource.Layer? {
        get { _rkCamada }
        set { _rkCamada = newValue }
    }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: NavigationComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> NavigationComponent {
        _rkLerComponente(coreComponent, NavigationComponent.self)
    }
}

// MARK: - NavigationController

internal final class _RKEstadoNavegacao: @unchecked Sendable {
    let trava = _RKTrava()
    var status: NavigationController.PathfindStatus = .none
    var caminho: [NavigationMeshResource.PathNode] = []
    var pedido: UInt64 = 0
}

public struct NavigationController {
    public enum PathfindStatus {
        case none
        case inProgress
        case failed
        case succeeded
    }

    internal let _rkEntidade: Entity
    internal let _rkEstado = _RKEstadoNavegacao()

    /// a entidade precisa do NavigationComponent (é dele a camada e o filtro)
    public init(entity: Entity) throws {
        let tem = MainActor.assumeIsolated { entity.components[NavigationComponent.self] != nil }
        guard tem else {
            throw _RKErro("NavigationController: a entidade '\(MainActor.assumeIsolated { entity.name })' não tem NavigationComponent")
        }
        _rkEntidade = entity
    }

    /// malhas da cena (ou da hierarquia, sem cena) que servem à camada do agente, com a matriz de mundo de cada uma
    @MainActor internal func _rkMalhas() -> [(NavigationMeshResource, simd_float4x4)] {
        let nav = _rkEntidade.components[NavigationComponent.self]
        var raizes: [Entity] = []
        if let cena = _rkEntidade.scene {
            for a in cena.anchors { if let e = a as? Entity { raizes.append(e) } }
        }
        if raizes.isEmpty { raizes = [_rkEntidade._rkRaiz] }
        var r: [(NavigationMeshResource, simd_float4x4)] = []
        func visitar(_ e: Entity) {
            if let c = e.components[NavigationMeshComponent.self] {
                let m = e._rkMatrizMundo()
                for malha in c.navigationMeshes {
                    if let camada = nav?.layer, malha.layer != camada { continue }
                    r.append((malha, m))
                }
            }
            for f in e._rkFilhos { visitar(f) }
        }
        for e in raizes { visitar(e) }
        return r
    }

    @MainActor internal func _rkCalcular(de origem: SIMD3<Float>?, para destino: SIMD3<Float>) -> [NavigationMeshResource.PathNode]? {
        let inicio = origem ?? _rkEntidade.position(relativeTo: nil)
        let filtro = _rkEntidade.components[NavigationComponent.self]?.filter
        var melhor: [NavigationMeshResource.PathNode]? = nil
        var melhorD = Float.infinity
        for (malha, m) in _rkMalhas() {
            let inv = m.inverse
            let a = _rkAplicarPonto(inv, inicio), b = _rkAplicarPonto(inv, destino)
            let busca = malha._rkBuscador()
            guard let (_, q) = busca.localizar(a, filtro) else { continue }
            let d = simd_distance(q, a)
            guard d < melhorD, let c = busca.caminho(de: a, para: b, filtro: filtro) else { continue }
            melhorD = d
            melhor = c.map { NavigationMeshResource.PathNode(position: _rkAplicarPonto(m, $0.position), category: $0.category, label: $0.label) }
        }
        return melhor
    }

    @MainActor internal func _rkPedir(de origem: SIMD3<Float>?, para destino: SIMD3<Float>) {
        let pedido: UInt64 = _rkEstado.trava.com {
            _rkEstado.pedido &+= 1
            _rkEstado.status = .inProgress
            return _rkEstado.pedido
        }
        let c = _rkCalcular(de: origem, para: destino)
        _rkEstado.trava.com {
            guard _rkEstado.pedido == pedido, _rkEstado.status == .inProgress else { return }
            _rkEstado.caminho = c ?? []
            _rkEstado.status = c == nil ? .failed : .succeeded
        }
    }

    @MainActor public func requestPath(to targetPosition: SIMD3<Float>) {
        _rkPedir(de: nil, para: targetPosition)
    }

    @MainActor public func requestPath(from startPosition: SIMD3<Float>, to targetPosition: SIMD3<Float>) {
        _rkPedir(de: startPosition, para: targetPosition)
    }

    @MainActor public func computePath(to targetPosition: SIMD3<Float>) async -> [NavigationMeshResource.PathNode]? {
        _rkCalcular(de: nil, para: targetPosition)
    }

    @MainActor public func computePath(from startPosition: SIMD3<Float>, to targetPosition: SIMD3<Float>) async -> [NavigationMeshResource.PathNode]? {
        _rkCalcular(de: startPosition, para: targetPosition)
    }

    /// para o pedido em andamento e esquece o caminho
    public func stopPathfind() {
        _rkEstado.trava.com {
            _rkEstado.pedido &+= 1
            _rkEstado.status = .none
            _rkEstado.caminho = []
        }
    }

    public var pathfindStatus: NavigationController.PathfindStatus { _rkEstado.trava.com { _rkEstado.status } }
    public var currentPath: [NavigationMeshResource.PathNode] { _rkEstado.trava.com { _rkEstado.caminho } }
}

extension NavigationController.PathfindStatus: Equatable {}
extension NavigationController.PathfindStatus: Hashable {}
