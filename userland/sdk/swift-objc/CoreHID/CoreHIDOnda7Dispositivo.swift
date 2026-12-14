// mOS — CoreHID (Swift, macOS 15): HIDDeviceManager, HIDDeviceClient e HIDVirtualDevice sobre o IOKit HID do
// libSystem (userland/libsystem/iokit_hid.c, declarado em include/CoreHID_mos.h).
//
// O que o mOS tem e o que não tem, igual a um Mac sem as permissões:
// - os dispositivos são as entradas IOHIDDevice do registro (o teclado e o apontador do window server, com o
//   descritor de boot de cada um). HIDDeviceManager os acha e HIDDeviceClient lê as propriedades e monta os
//   elementos a partir do descritor (parser de CoreHIDOnda7Tipos.swift);
// - abrir um dispositivo (IOHIDDeviceOpen) devolve kIOReturnNotPermitted, como no macOS sem a "Monitoração de
//   Entrada": monitorNotifications(reportIDsToMonitor:elementsToMonitor:) termina com HIDDeviceError.notPermitted,
//   seizeDevice() lança o erro do IOKit e os pedidos de relatório falham com o erro do dispositivo fechado;
// - HIDVirtualDevice(properties:) devolve nil: o IOHIDUserDeviceCreateWithProperties do libSystem recusa, como o
//   macOS sem o direito com.apple.developer.hid.virtual.device (conferido num Mac: lá também volta nil).
// O caminho completo (callbacks de relatório, fila, blocos do dispositivo virtual) está ligado mesmo assim, para
// funcionar no dia em que o IOKit do mOS entregar a entrada.

import Foundation
import Dispatch
import Darwin

// MARK: - auxiliares

/// um objeto ObjC guardado num tipo Sendable (as propriedades extras dos critérios e do dispositivo virtual)
struct _MOSHIDObjeto: @unchecked Sendable {
    let objeto: AnyObject
}

/// as propriedades de um IOHIDDevice, com as chaves de IOHIDKeys.h
struct _MOSHIDPropriedades {
    let objeto: AnyObject

    func valor(_ chave: String) -> Any? { IOHIDDeviceGetProperty(objeto, chave as NSString) }
    func numero(_ chave: String) -> NSNumber? { valor(chave) as? NSNumber }
    func texto(_ chave: String) -> String? { valor(chave) as? String }

    var registryID: UInt64 { IOHIDDeviceGetRegistryEntryID(objeto) }
    var descritor: Data { (valor("ReportDescriptor") as? Data) ?? Data() }
    var vendorID: UInt32 { UInt32(truncatingIfNeeded: numero("VendorID")?.unsignedLongLongValue ?? 0) }
    var productID: UInt32 { UInt32(truncatingIfNeeded: numero("ProductID")?.unsignedLongLongValue ?? 0) }
    var transport: HIDDeviceTransport? { texto("Transport").map { HIDDeviceTransport(_ioKit: $0) } }
    var product: String? { texto("Product") }
    var manufacturer: String? { texto("Manufacturer") }
    var modelNumber: String? { texto("ModelNumber") }
    var versionNumber: UInt64? { numero("VersionNumber")?.unsignedLongLongValue }
    var serialNumber: String? { texto("SerialNumber") }
    var uniqueID: String? { texto("UniqueID") ?? texto("PhysicalDeviceUniqueID") }
    var locationID: UInt64? { numero("LocationID")?.unsignedLongLongValue }
    var localizationCode: HIDDeviceLocalizationCode {
        HIDDeviceLocalizationCode(_codigo: Int(numero("CountryCode")?.longLongValue ?? 0))
    }
    var isBuiltIn: Bool { numero("Built-In")?.boolValue ?? false }

    var primaryUsage: HIDUsage {
        HIDUsage(page: UInt16(truncatingIfNeeded: numero("PrimaryUsagePage")?.unsignedLongLongValue ?? 0),
                 usage: UInt16(truncatingIfNeeded: numero("PrimaryUsage")?.unsignedLongLongValue ?? 0))
    }

    /// kIOHIDDeviceUsagePairsKey; sem a chave, só o uso primário
    var deviceUsages: [HIDUsage] {
        var r: [HIDUsage] = []
        for par in (valor("DeviceUsagePairs") as? [Any]) ?? [] {
            guard let d = par as? NSDictionary,
                  let p = d.object(forKey: "DeviceUsagePage") as? NSNumber,
                  let u = d.object(forKey: "DeviceUsage") as? NSNumber else { continue }
            r.append(HIDUsage(page: UInt16(truncatingIfNeeded: p.unsignedLongLongValue),
                              usage: UInt16(truncatingIfNeeded: u.unsignedLongLongValue)))
        }
        return r.isEmpty ? [primaryUsage] : r
    }

    /// um uso pedido casa com o do dispositivo pela página e, se o pedido tiver uso, também pelo uso
    static func casa(_ pedido: HIDUsage, _ real: HIDUsage) -> Bool {
        pedido.page == real.page && (pedido.usage == nil || pedido.usage == real.usage)
    }

    func casa(_ c: HIDDeviceManager.DeviceMatchingCriteria) -> Bool {
        if let u = c.primaryUsage, !_MOSHIDPropriedades.casa(u, primaryUsage) { return false }
        if let lista = c.deviceUsages {
            let meus = deviceUsages
            for u in lista where !meus.contains(where: { _MOSHIDPropriedades.casa(u, $0) }) { return false }
        }
        if let v = c.vendorID, v != vendorID { return false }
        if let v = c.productID, v != productID { return false }
        if let v = c.transport, v != transport { return false }
        if let v = c.product, v != product { return false }
        if let v = c.manufacturer, v != manufacturer { return false }
        if let v = c.modelNumber, v != modelNumber { return false }
        if let v = c.versionNumber, v != versionNumber { return false }
        if let v = c.serialNumber, v != serialNumber { return false }
        if let v = c.uniqueID, v != uniqueID { return false }
        if let v = c.locationID, v != locationID { return false }
        if let v = c.localizationCode, v != localizationCode { return false }
        if let v = c.isBuiltIn, v != isBuiltIn { return false }
        for (chave, esperado) in c._extra {
            guard let atual = valor(chave) as? NSObject, atual.isEqual(esperado.objeto) else { return false }
        }
        return true
    }
}

enum _MOSHIDBusca {
    /// todos os IOHIDDevice do registro
    static func dispositivos() -> [AnyObject] {
        guard let gerente = IOHIDManagerCreate(nil, 0) else { return [] }
        IOHIDManagerSetDeviceMatching(gerente, nil)
        guard let conjunto = IOHIDManagerCopyDevices(gerente) else { return [] }
        return conjunto.allObjects.map { $0 as AnyObject }
    }

    static func dispositivo(id: UInt64) -> AnyObject? {
        dispositivos().first { IOHIDDeviceGetRegistryEntryID($0) == id }
    }
}

enum _MOSHIDTempo {
    /// um instante do SuspendingClock em tiques de mach_absolute_time (o relógio dos relatórios do IOKit)
    static func mach(de t: SuspendingClock.Instant) -> UInt64 {
        let agora = mach_absolute_time()
        var info = mach_timebase_info_data_t()
        guard mach_timebase_info(&info) == 0, info.numer != 0 else { return agora }
        let atraso = t.duration(to: SuspendingClock.now).components   // positivo: o instante já passou
        let ns = Double(atraso.seconds) * 1e9 + Double(atraso.attoseconds) / 1e9
        let tiques = Double(agora) - ns * Double(info.denom) / Double(info.numer)
        if tiques <= 0 { return 0 }
        if tiques >= Double(UInt64.max / 2) { return UInt64.max / 2 }
        return UInt64(tiques)
    }
}

// MARK: - HIDDeviceManager

@available(macOS 15, *)
public actor HIDDeviceManager {
    public struct DeviceMatchingCriteria: Sendable {
        public var primaryUsage: HIDUsage?
        public var deviceUsages: [HIDUsage]?
        public var vendorID: UInt32?
        public var productID: UInt32?
        public var transport: HIDDeviceTransport?
        public var product: String?
        public var manufacturer: String?
        public var modelNumber: String?
        public var versionNumber: UInt64?
        public var serialNumber: String?
        public var uniqueID: String?
        public var locationID: UInt64?
        public var localizationCode: HIDDeviceLocalizationCode?
        public var isBuiltIn: Bool?
        var _extra: [String: _MOSHIDObjeto]

        public init(primaryUsage: HIDUsage? = nil, deviceUsages: [HIDUsage]? = nil, vendorID: UInt32? = nil,
                    productID: UInt32? = nil, transport: HIDDeviceTransport? = nil, product: String? = nil,
                    manufacturer: String? = nil, modelNumber: String? = nil, versionNumber: UInt64? = nil,
                    serialNumber: String? = nil, uniqueID: String? = nil, locationID: UInt64? = nil,
                    localizationCode: HIDDeviceLocalizationCode? = nil, isBuiltIn: Bool? = nil,
                    extraProperties: [String: AnyObject]? = nil) {
            self.primaryUsage = primaryUsage
            self.deviceUsages = deviceUsages
            self.vendorID = vendorID
            self.productID = productID
            self.transport = transport
            self.product = product
            self.manufacturer = manufacturer
            self.modelNumber = modelNumber
            self.versionNumber = versionNumber
            self.serialNumber = serialNumber
            self.uniqueID = uniqueID
            self.locationID = locationID
            self.localizationCode = localizationCode
            self.isBuiltIn = isBuiltIn
            _extra = (extraProperties ?? [:]).mapValues { _MOSHIDObjeto(objeto: $0) }
        }
    }

    public init() {}

    public enum Notification: Sendable {
        case deviceMatched(HIDDeviceClient.DeviceReference)
        case deviceRemoved(HIDDeviceClient.DeviceReference)
    }

    /// Avisa cada dispositivo que casa com algum dos critérios (os que já existem logo de início, depois os que
    /// chegam) e cada um que sai. Uma lista vazia não casa com nada; DeviceMatchingCriteria() casa com todos.
    public func monitorNotifications(matchingCriteria: [HIDDeviceManager.DeviceMatchingCriteria]) -> AsyncThrowingStream<HIDDeviceManager.Notification, any Error> {
        let (fluxo, continuacao) = AsyncThrowingStream<HIDDeviceManager.Notification, any Error>.makeStream()
        guard let gerente = IOHIDManagerCreate(nil, 0) else {
            continuacao.finish(throwing: HIDDeviceError.noResources)
            return fluxo
        }
        let monitor = _MOSHIDMonitorDeGerente(gerente: gerente as AnyObject, criterios: matchingCriteria,
                                              continuacao: continuacao)
        monitor.inicia()
        continuacao.onTermination = { _ in monitor.encerra() }
        return fluxo
    }
}

@available(macOS 15, *)
extension HIDDeviceManager: Equatable {
    public static func == (lhs: HIDDeviceManager, rhs: HIDDeviceManager) -> Bool { lhs === rhs }
}

@available(macOS 15, *)
extension HIDDeviceManager: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

/// o IOHIDManager de um monitorNotifications: callbacks de casamento e remoção numa fila serial própria
final class _MOSHIDMonitorDeGerente: @unchecked Sendable {
    let fila = DispatchQueue(label: "mOS.CoreHID.HIDDeviceManager")
    let gerente: AnyObject
    let criterios: [HIDDeviceManager.DeviceMatchingCriteria]
    let continuacao: AsyncThrowingStream<HIDDeviceManager.Notification, any Error>.Continuation
    /// os dispositivos já avisados (só na fila)
    var casados: Set<UInt64> = []
    var contexto: UnsafeMutableRawPointer?

    init(gerente: AnyObject, criterios: [HIDDeviceManager.DeviceMatchingCriteria],
         continuacao: AsyncThrowingStream<HIDDeviceManager.Notification, any Error>.Continuation) {
        self.gerente = gerente
        self.criterios = criterios
        self.continuacao = continuacao
    }

    func inicia() {
        let ctx = Unmanaged.passRetained(self).toOpaque()
        contexto = ctx
        IOHIDManagerSetDeviceMatching(gerente, nil)
        IOHIDManagerRegisterDeviceMatchingCallback(gerente, { ctx, _, _, dispositivo in
            guard let ctx else { return }
            let eu = Unmanaged<_MOSHIDMonitorDeGerente>.fromOpaque(ctx).takeUnretainedValue()
            eu.chegou(Unmanaged<AnyObject>.fromOpaque(dispositivo).takeUnretainedValue())
        }, ctx)
        IOHIDManagerRegisterDeviceRemovalCallback(gerente, { ctx, _, _, dispositivo in
            guard let ctx else { return }
            let eu = Unmanaged<_MOSHIDMonitorDeGerente>.fromOpaque(ctx).takeUnretainedValue()
            eu.saiu(Unmanaged<AnyObject>.fromOpaque(dispositivo).takeUnretainedValue())
        }, ctx)
        IOHIDManagerSetDispatchQueue(gerente, fila)
        IOHIDManagerActivate(gerente)
    }

    /// na fila do gerente
    func chegou(_ dispositivo: AnyObject) {
        let p = _MOSHIDPropriedades(objeto: dispositivo)
        let id = p.registryID
        guard !casados.contains(id), criterios.contains(where: { p.casa($0) }) else { return }
        casados.insert(id)
        continuacao.yield(.deviceMatched(HIDDeviceClient.DeviceReference(deviceID: id)))
    }

    /// na fila do gerente
    func saiu(_ dispositivo: AnyObject) {
        let id = IOHIDDeviceGetRegistryEntryID(dispositivo)
        guard casados.remove(id) != nil else { return }
        continuacao.yield(.deviceRemoved(HIDDeviceClient.DeviceReference(deviceID: id)))
    }

    /// cancela o gerente na própria fila: as entregas que já estavam na fila rodam antes, com o contexto vivo
    func encerra() {
        fila.async {
            IOHIDManagerCancel(self.gerente)
            if let ctx = self.contexto {
                self.contexto = nil
                Unmanaged<_MOSHIDMonitorDeGerente>.fromOpaque(ctx).release()
            }
        }
    }
}

// MARK: - HIDDeviceClient

@available(macOS 15, *)
public actor HIDDeviceClient {
    public struct DeviceReference: Hashable, Sendable {
        /// o IORegistryEntryID do dispositivo
        public let deviceID: UInt64
    }

    nonisolated public let deviceReference: HIDDeviceClient.DeviceReference
    public let descriptor: Data
    public let primaryUsage: HIDUsage
    public let deviceUsages: [HIDUsage]
    public let vendorID: UInt32
    public let productID: UInt32
    nonisolated(unsafe) let _dispositivo: AnyObject
    let _arvore: _MOSHIDArvore?
    var _aberto = false
    var _entrada: _MOSHIDEntrada?

    var _propriedades: _MOSHIDPropriedades { _MOSHIDPropriedades(objeto: _dispositivo) }

    public var transport: HIDDeviceTransport? { _propriedades.transport }
    public var product: String? { _propriedades.product }
    public var manufacturer: String? { _propriedades.manufacturer }
    public var modelNumber: String? { _propriedades.modelNumber }
    public var versionNumber: UInt64? { _propriedades.versionNumber }
    public var serialNumber: String? { _propriedades.serialNumber }
    public var uniqueID: String? { _propriedades.uniqueID }
    public var locationID: UInt64? { _propriedades.locationID }
    public var localizationCode: HIDDeviceLocalizationCode { _propriedades.localizationCode }
    public var isBuiltIn: Bool { _propriedades.isBuiltIn }

    /// Os campos de entrada, saída e recurso do descritor, na ordem do descritor. O macOS só lista os elementos
    /// depois de abrir o dispositivo; aqui a lista sai direto do descritor do registro.
    public var elements: [HIDElement] {
        guard let a = _arvore else { return [] }
        return a.campos.indices.map { HIDElement(self, a, $0) }
    }

    /// nil se não houver IOHIDDevice com esse IORegistryEntryID
    public init?(deviceReference: HIDDeviceClient.DeviceReference) {
        guard let d = _MOSHIDBusca.dispositivo(id: deviceReference.deviceID) else { return nil }
        let p = _MOSHIDPropriedades(objeto: d)
        let desc = p.descritor
        self.deviceReference = deviceReference
        _dispositivo = d
        descriptor = desc
        primaryUsage = p.primaryUsage
        deviceUsages = p.deviceUsages
        vendorID = p.vendorID
        productID = p.productID
        _arvore = _MOSHIDArvore(descritor: desc)
    }

    isolated deinit {
        _entrada?.encerra()
        if _aberto { _ = IOHIDDeviceClose(_dispositivo, 0) }
    }

    /// Abre o dispositivo com acesso exclusivo (kIOHIDOptionsTypeSeizeDevice).
    public func seizeDevice() throws {
        let r = IOHIDDeviceOpen(_dispositivo, 1)
        guard r == 0 else { throw HIDDeviceError(_ioReturn: r) }
        _aberto = true
    }

    public enum Notification: Sendable {
        case inputReport(id: HIDReportID?, data: Data, timestamp: SuspendingClock.Instant)
        case elementUpdates(values: [HIDElement.Value])
        case deviceSeized
        case deviceUnseized
        case deviceRemoved
    }

    /// Relatórios de entrada com id numa das faixas (um relatório sem id vai para quem pediu alguma faixa) e os
    /// valores novos dos elementos de entrada pedidos. Abre o dispositivo; sem permissão o fluxo termina com o erro.
    public func monitorNotifications(reportIDsToMonitor: [ClosedRange<HIDReportID>], elementsToMonitor: [HIDElement]) -> AsyncThrowingStream<HIDDeviceClient.Notification, any Error> {
        let (fluxo, continuacao) = AsyncThrowingStream<HIDDeviceClient.Notification, any Error>.makeStream()
        if !_aberto {
            let r = IOHIDDeviceOpen(_dispositivo, 0)
            guard r == 0 else {
                continuacao.finish(throwing: HIDDeviceError(_ioReturn: r))
                return fluxo
            }
            _aberto = true
        }
        let entrada = _entradaAtiva()
        let id = entrada.adiciona(faixas: reportIDsToMonitor, elementos: elementsToMonitor, continuacao: continuacao)
        continuacao.onTermination = { _ in entrada.remove(id) }
        return fluxo
    }

    func _entradaAtiva() -> _MOSHIDEntrada {
        if let e = _entrada { return e }
        let tamanho = max(_arvore?.maior(tipo: .input) ?? 0, _propriedades.numero("MaxInputReportSize")?.integerValue ?? 0, 1)
        let e = _MOSHIDEntrada(dispositivo: _dispositivo, arvore: _arvore, tamanho: tamanho)
        e.inicia()
        _entrada = e
        return e
    }

    public struct UnsafeProperty: @unchecked Sendable {
        public let unsafeObject: AnyObject
    }

    /// uma propriedade do IOHIDDevice pela chave do IOKit (IOHIDKeys.h)
    public subscript(key: String) -> HIDDeviceClient.UnsafeProperty? {
        get { IOHIDDeviceGetProperty(_dispositivo, key as NSString).map { UnsafeProperty(unsafeObject: $0 as AnyObject) } }
        set { _ = IOHIDDeviceSetProperty(_dispositivo, key as NSString, newValue?.unsafeObject) }
    }

    /// o tamanho de um relatório: o do descritor, senão o máximo que o dispositivo declara
    func _tamanho(_ tipo: HIDReportType, _ id: UInt8) -> Int {
        if let a = _arvore {
            let n = a.bytes(tipo: tipo, id: id)
            if n > (a.usaIDs ? 1 : 0) { return n }
        }
        let chave: String
        switch tipo {
        case .input: chave = "MaxInputReportSize"
        case .output: chave = "MaxOutputReportSize"
        case .feature: chave = "MaxFeatureReportSize"
        }
        return max(_propriedades.numero(chave)?.integerValue ?? 0, 1)
    }

    // As chamadas de relatório do IOKit usadas aqui são síncronas e voltam antes de qualquer prazo, então o
    // timeout não muda o resultado.
    public func dispatchSetReportRequest(type: HIDReportType, id: HIDReportID? = nil, data: Data, timeout: Duration? = nil) async throws {
        guard !data.isEmpty else { throw HIDDeviceError.badArgument }
        let bytes = [UInt8](data)
        let r = bytes.withUnsafeBufferPointer { b in
            IOHIDDeviceSetReport(_dispositivo, type._ioKit, Int(id?.rawValue ?? 0), b.baseAddress!, b.count)
        }
        guard r == 0 else { throw HIDDeviceError(_ioReturn: r) }
    }

    public func dispatchGetReportRequest(type: HIDReportType, id: HIDReportID? = nil, timeout: Duration? = nil) async throws -> Data {
        let n = _tamanho(type, id?.rawValue ?? 0)
        var bytes = [UInt8](repeating: 0, count: n)
        var lidos = n
        let r = bytes.withUnsafeMutableBufferPointer { b in
            IOHIDDeviceGetReport(_dispositivo, type._ioKit, Int(id?.rawValue ?? 0), b.baseAddress!, &lidos)
        }
        guard r == 0 else { throw HIDDeviceError(_ioReturn: r) }
        return Data(bytes.prefix(max(0, min(lidos, n))))
    }

    public struct ProvideElementUpdate: HIDElementUpdate {
        public var values: [HIDElement.Value]
        public init(values: [HIDElement.Value]) { self.values = values }
    }

    public struct RequestElementUpdate: HIDElementUpdate {
        public var elements: [HIDElement]
        public var pollDevice: Bool
        public init(elements: [HIDElement], pollDevice: Bool = true) {
            self.elements = elements
            self.pollDevice = pollDevice
        }
    }

    public struct HIDElementUpdateResult: Sendable {
        let _fornecidos: [HIDDeviceClient.ProvideElementUpdate: Result<Void, any Error>]
        let _pedidos: [HIDDeviceClient.RequestElementUpdate: Result<[HIDElement.Value], any Error>]

        public subscript(originalRequest: HIDDeviceClient.ProvideElementUpdate) -> Result<Void, any Error>? {
            _fornecidos[originalRequest]
        }

        public subscript(originalRequest: HIDDeviceClient.RequestElementUpdate) -> Result<[HIDElement.Value], any Error>? {
            _pedidos[originalRequest]
        }
    }

    /// Escreve (ProvideElementUpdate) ou lê (RequestElementUpdate) valores de elementos, um relatório por
    /// (tipo, id). Os pedidos são síncronos (ver dispatchSetReportRequest), então o timeout não muda o resultado.
    public func updateElements(_ updates: [any HIDElementUpdate], timeout: Duration? = nil) async -> HIDDeviceClient.HIDElementUpdateResult {
        var fornecidos: [ProvideElementUpdate: Result<Void, any Error>] = [:]
        var pedidos: [RequestElementUpdate: Result<[HIDElement.Value], any Error>] = [:]
        for u in updates {
            if let p = u as? ProvideElementUpdate {
                fornecidos[p] = _fornece(p)
            } else if let q = u as? RequestElementUpdate {
                pedidos[q] = _pede(q)
            }
        }
        return HIDElementUpdateResult(_fornecidos: fornecidos, _pedidos: pedidos)
    }

    func _fornece(_ p: ProvideElementUpdate) -> Result<Void, any Error> {
        guard let a = _arvore else { return .failure(HIDDeviceError.unsupported) }
        var grupos: [_MOSHIDArvore.Chave: [HIDElement.Value]] = [:]
        var ordem: [_MOSHIDArvore.Chave] = []
        for v in p.values {
            // relatório de entrada não se escreve; elemento de outro cliente não é deste descritor
            guard v.element._arvore === a, v.element.type != .input else { return .failure(HIDDeviceError.badArgument) }
            let chave = _MOSHIDArvore.Chave(tipo: v.element.type._ioKit, id: v.element.reportID?.rawValue ?? 0)
            if grupos[chave] == nil { ordem.append(chave) }
            grupos[chave, default: []].append(v)
        }
        for chave in ordem {
            guard let tipo = HIDReportType(_ioKit: chave.tipo), let valores = grupos[chave] else { continue }
            let n = _tamanho(tipo, chave.id)
            // parte do relatório atual, para não zerar os campos que o pedido não traz
            var relatorio = [UInt8](repeating: 0, count: n)
            var lidos = n
            let rg = relatorio.withUnsafeMutableBufferPointer { b in
                IOHIDDeviceGetReport(_dispositivo, chave.tipo, Int(chave.id), b.baseAddress!, &lidos)
            }
            if rg != 0 || lidos != n { relatorio = [UInt8](repeating: 0, count: n) }
            if a.usaIDs { relatorio[0] = chave.id }
            for v in valores { a.grava(campo: v.element._indice, bytes: [UInt8](v.bytes), relatorio: &relatorio) }
            let r = relatorio.withUnsafeBufferPointer { b in
                IOHIDDeviceSetReport(_dispositivo, chave.tipo, Int(chave.id), b.baseAddress!, b.count)
            }
            if r != 0 { return .failure(HIDDeviceError(_ioReturn: r)) }
        }
        return .success(())
    }

    func _pede(_ q: RequestElementUpdate) -> Result<[HIDElement.Value], any Error> {
        guard let a = _arvore else { return .failure(HIDDeviceError.unsupported) }
        var lidos: [_MOSHIDArvore.Chave: [UInt8]] = [:]
        var saida: [HIDElement.Value] = []
        let agora = SuspendingClock.now
        for el in q.elements {
            guard el._arvore === a else { return .failure(HIDDeviceError.badArgument) }
            // sem consultar o dispositivo: o último valor que chegou num relatório de entrada
            if !q.pollDevice, let e = _entrada, let u = e.ultimo(campo: el._indice) {
                saida.append(HIDElement.Value(element: el, fromBytes: u.bytes, timestamp: u.instante))
                continue
            }
            let chave = _MOSHIDArvore.Chave(tipo: el.type._ioKit, id: el.reportID?.rawValue ?? 0)
            if lidos[chave] == nil {
                let n = _tamanho(el.type, chave.id)
                var relatorio = [UInt8](repeating: 0, count: n)
                var len = n
                let r = relatorio.withUnsafeMutableBufferPointer { b in
                    IOHIDDeviceGetReport(_dispositivo, chave.tipo, Int(chave.id), b.baseAddress!, &len)
                }
                guard r == 0 else { return .failure(HIDDeviceError(_ioReturn: r)) }
                lidos[chave] = Array(relatorio.prefix(max(0, min(len, n))))
            }
            let bytes = a.valor(campo: el._indice, relatorio: lidos[chave] ?? [])
            saida.append(HIDElement.Value(element: el, fromBytes: Data(bytes), timestamp: agora))
        }
        return .success(saida)
    }
}

@available(macOS 15, *)
extension HIDDeviceClient: Equatable {
    public static func == (lhs: HIDDeviceClient, rhs: HIDDeviceClient) -> Bool { lhs === rhs }
}

@available(macOS 15, *)
extension HIDDeviceClient: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 15, *)
extension HIDDeviceClient: CustomStringConvertible {
    nonisolated public var description: String {
        "CoreHID.HIDDeviceClient:(deviceID: 0x\(String(deviceReference.deviceID, radix: 16)), primaryUsage: \(primaryUsage), vendorID: \(vendorID), productID: \(productID))"
    }
}

@available(macOS 15, *)
extension HIDDeviceClient.DeviceReference: CustomStringConvertible {
    nonisolated public var description: String { "CoreHID.DeviceReference(deviceID: 0x\(String(deviceID, radix: 16)))" }
}

@available(macOS 15, *)
public protocol HIDElementUpdate: Hashable, Sendable {}

/// os relatórios de entrada de um dispositivo aberto: um callback do IOKit para todos os monitores do cliente,
/// numa fila serial própria (o estado só muda nela)
final class _MOSHIDEntrada: @unchecked Sendable {
    struct Assinante {
        var faixas: [ClosedRange<HIDReportID>]
        var elementos: [HIDElement]
        var continuacao: AsyncThrowingStream<HIDDeviceClient.Notification, any Error>.Continuation
    }

    let fila = DispatchQueue(label: "mOS.CoreHID.HIDDeviceClient")
    let dispositivo: AnyObject
    let arvore: _MOSHIDArvore?
    let tamanho: Int
    let buffer: UnsafeMutablePointer<UInt8>
    var assinantes: [Int: Assinante] = [:]
    var proximo = 0
    /// o último valor de cada campo de entrada, pelo índice do campo
    var ultimos: [Int: (bytes: Data, instante: SuspendingClock.Instant)] = [:]
    var contexto: UnsafeMutableRawPointer?

    init(dispositivo: AnyObject, arvore: _MOSHIDArvore?, tamanho: Int) {
        self.dispositivo = dispositivo
        self.arvore = arvore
        self.tamanho = tamanho
        buffer = UnsafeMutablePointer<UInt8>.allocate(capacity: tamanho)
        buffer.initialize(repeating: 0, count: tamanho)
    }

    deinit {
        buffer.deinitialize(count: tamanho)
        buffer.deallocate()
    }

    func inicia() {
        let ctx = Unmanaged.passRetained(self).toOpaque()
        contexto = ctx
        IOHIDDeviceRegisterInputReportWithTimeStampCallback(dispositivo, buffer, tamanho, { ctx, resultado, _, _, id, relatorio, n, _ in
            guard let ctx, resultado == 0 else { return }
            let eu = Unmanaged<_MOSHIDEntrada>.fromOpaque(ctx).takeUnretainedValue()
            eu.recebeu(id: id, bytes: Array(UnsafeBufferPointer(start: relatorio, count: max(0, n))))
        }, ctx)
        IOHIDDeviceRegisterRemovalCallback(dispositivo, { ctx, _, _ in
            guard let ctx else { return }
            Unmanaged<_MOSHIDEntrada>.fromOpaque(ctx).takeUnretainedValue().removido()
        }, ctx)
        IOHIDDeviceSetDispatchQueue(dispositivo, fila)
        IOHIDDeviceActivate(dispositivo)
    }

    func adiciona(faixas: [ClosedRange<HIDReportID>], elementos: [HIDElement],
                  continuacao: AsyncThrowingStream<HIDDeviceClient.Notification, any Error>.Continuation) -> Int {
        fila.sync {
            let id = proximo
            proximo += 1
            assinantes[id] = Assinante(faixas: faixas, elementos: elementos, continuacao: continuacao)
            return id
        }
    }

    func remove(_ id: Int) {
        fila.async { self.assinantes[id] = nil }
    }

    func ultimo(campo: Int) -> (bytes: Data, instante: SuspendingClock.Instant)? {
        fila.sync { ultimos[campo] }
    }

    /// na fila
    func recebeu(id: UInt32, bytes: [UInt8]) {
        let agora = SuspendingClock.now
        let rid = HIDReportID(rawValue: UInt8(truncatingIfNeeded: id))
        let dados = Data(bytes)
        var mudaram: Set<Int> = []
        if let a = arvore {
            for (i, c) in a.campos.enumerated() where c.tipo == .input && c.reportID == (rid?.rawValue ?? 0) {
                let v = Data(a.valor(campo: i, relatorio: bytes))
                if ultimos[i]?.bytes != v { mudaram.insert(i) }
                ultimos[i] = (v, agora)
            }
        }
        for (_, s) in assinantes {
            let quer = rid.map { r in s.faixas.contains { $0.contains(r) } } ?? !s.faixas.isEmpty
            if quer { s.continuacao.yield(.inputReport(id: rid, data: dados, timestamp: agora)) }
            var valores: [HIDElement.Value] = []
            for el in s.elementos where el._arvore === arvore && mudaram.contains(el._indice) {
                if let u = ultimos[el._indice] {
                    valores.append(HIDElement.Value(element: el, fromBytes: u.bytes, timestamp: u.instante))
                }
            }
            if !valores.isEmpty { s.continuacao.yield(.elementUpdates(values: valores)) }
        }
    }

    /// na fila
    func removido() {
        for (_, s) in assinantes {
            s.continuacao.yield(.deviceRemoved)
            s.continuacao.finish()
        }
        assinantes = [:]
    }

    /// desliga os callbacks na própria fila: um relatório que já estava na fila é entregue antes
    func encerra() {
        fila.async {
            IOHIDDeviceRegisterInputReportWithTimeStampCallback(self.dispositivo, self.buffer, self.tamanho, nil, nil)
            IOHIDDeviceRegisterRemovalCallback(self.dispositivo, nil, nil)
            IOHIDDeviceCancel(self.dispositivo)
            for (_, s) in self.assinantes { s.continuacao.finish() }
            self.assinantes = [:]
            if let ctx = self.contexto {
                self.contexto = nil
                Unmanaged<_MOSHIDEntrada>.fromOpaque(ctx).release()
            }
        }
    }
}

// MARK: - HIDVirtualDevice

@available(macOS 15, *)
public actor HIDVirtualDevice {
    public struct Properties: Sendable {
        public let descriptor: Data
        public let vendorID: UInt32
        public let productID: UInt32?
        public let transport: HIDDeviceTransport?
        public let product: String?
        public let manufacturer: String?
        public let modelNumber: String?
        public let versionNumber: UInt64?
        public let serialNumber: String?
        public let uniqueID: String?
        public let locationID: UInt64?
        public let localizationCode: HIDDeviceLocalizationCode?
        let _extra: [String: _MOSHIDObjeto]

        public init(descriptor: Data, vendorID: UInt32, productID: UInt32? = nil, transport: HIDDeviceTransport? = nil,
                    product: String? = nil, manufacturer: String? = nil, modelNumber: String? = nil,
                    versionNumber: UInt64? = nil, serialNumber: String? = nil, uniqueID: String? = nil,
                    locationID: UInt64? = nil, localizationCode: HIDDeviceLocalizationCode? = nil,
                    extraProperties: [String: AnyObject]? = nil) {
            self.descriptor = descriptor
            self.vendorID = vendorID
            self.productID = productID
            self.transport = transport
            self.product = product
            self.manufacturer = manufacturer
            self.modelNumber = modelNumber
            self.versionNumber = versionNumber
            self.serialNumber = serialNumber
            self.uniqueID = uniqueID
            self.locationID = locationID
            self.localizationCode = localizationCode
            _extra = (extraProperties ?? [:]).mapValues { _MOSHIDObjeto(objeto: $0) }
        }

        /// o dicionário de propriedades do IOHIDUserDevice (chaves de IOHIDKeys.h)
        var _dicionario: NSDictionary {
            var d: [String: AnyObject] = [:]
            for (k, v) in _extra { d[k] = v.objeto }
            d["ReportDescriptor"] = descriptor as NSData
            d["VendorID"] = vendorID as NSNumber
            if let v = productID { d["ProductID"] = v as NSNumber }
            if let v = transport { d["Transport"] = v._ioKit as NSString }
            if let v = product { d["Product"] = v as NSString }
            if let v = manufacturer { d["Manufacturer"] = v as NSString }
            if let v = modelNumber { d["ModelNumber"] = v as NSString }
            if let v = versionNumber { d["VersionNumber"] = v as NSNumber }
            if let v = serialNumber { d["SerialNumber"] = v as NSString }
            if let v = uniqueID { d["UniqueID"] = v as NSString }
            if let v = locationID { d["LocationID"] = v as NSNumber }
            if let v = localizationCode { d["CountryCode"] = v._codigo as NSNumber }
            return d as NSDictionary
        }
    }

    nonisolated public let deviceReference: HIDDeviceClient.DeviceReference
    nonisolated(unsafe) let _dispositivo: IOHIDUserDevice
    var _ativo = false

    /// nil se o descritor não for válido ou se o sistema não criar o dispositivo (sem o direito
    /// com.apple.developer.hid.virtual.device, o caso do mOS)
    public init?(properties: HIDVirtualDevice.Properties) {
        guard _MOSHIDArvore(descritor: properties.descriptor) != nil else { return nil }
        guard let d = IOHIDUserDeviceCreateWithProperties(nil, properties._dicionario, 0) else { return nil }
        guard let id = (IOHIDUserDeviceCopyProperty(d, "IORegistryEntryID") as? NSNumber)?.unsignedLongLongValue else {
            IOHIDUserDeviceCancel(d)
            return nil
        }
        _dispositivo = d
        deviceReference = HIDDeviceClient.DeviceReference(deviceID: id)
    }

    deinit {
        IOHIDUserDeviceCancel(_dispositivo)
    }

    /// Liga os pedidos de relatório do sistema ao delegado e publica o dispositivo. Uma segunda chamada não faz
    /// nada, como no IOHIDUserDeviceActivate.
    public func activate(delegate: any HIDVirtualDeviceDelegate) {
        guard !_ativo else { return }
        _ativo = true
        let ponte = _MOSHIDPonteVirtual(dispositivo: self, delegado: delegate)
        IOHIDUserDeviceRegisterGetReportBlock(_dispositivo) { tipo, id, relatorio, tamanho in
            ponte.pedeRelatorio(tipo, id, relatorio, tamanho)
        }
        IOHIDUserDeviceRegisterSetReportBlock(_dispositivo) { tipo, id, relatorio, tamanho in
            ponte.recebeRelatorio(tipo, id, relatorio, tamanho)
        }
        IOHIDUserDeviceActivate(_dispositivo)
    }

    public func dispatchInputReport(data: Data, timestamp: SuspendingClock.Instant) async throws {
        guard !data.isEmpty else { throw HIDDeviceError.badArgument }
        let quando = _MOSHIDTempo.mach(de: timestamp)
        let bytes = [UInt8](data)
        let r = bytes.withUnsafeBufferPointer { b in
            IOHIDUserDeviceHandleReportWithTimeStamp(_dispositivo, quando, b.baseAddress!, b.count)
        }
        guard r == 0 else { throw HIDDeviceError(_ioReturn: r) }
    }
}

@available(macOS 15, *)
extension HIDVirtualDevice: Equatable {
    public static func == (lhs: HIDVirtualDevice, rhs: HIDVirtualDevice) -> Bool { lhs === rhs }
}

@available(macOS 15, *)
extension HIDVirtualDevice: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 15, *)
extension HIDVirtualDevice: CustomStringConvertible {
    nonisolated public var description: String {
        "CoreHID.HIDVirtualDevice(deviceID: 0x\(String(deviceReference.deviceID, radix: 16)))"
    }
}

@available(macOS 15, *)
public protocol HIDVirtualDeviceDelegate: Sendable {
    func hidVirtualDevice(_ device: HIDVirtualDevice, receivedSetReportRequestOfType type: HIDReportType, id: HIDReportID?, data: Data) async throws
    func hidVirtualDevice(_ device: HIDVirtualDevice, receivedGetReportRequestOfType type: HIDReportType, id: HIDReportID?, maxSize: Int) async throws -> Data
}

@available(macOS 26.0, *)
extension HIDVirtualDevice {
    nonisolated public var hidDevice: IOHIDUserDevice? { _dispositivo }
}

/// o resultado de uma chamada assíncrona do delegado, lido pela thread do IOKit depois do semáforo
final class _MOSHIDResultado<T>: @unchecked Sendable {
    var valor: Result<T, any Error>?
}

/// Os blocos de relatório do IOHIDUserDevice são síncronos e o delegado é assíncrono: a thread do IOKit espera a
/// tarefa do delegado num semáforo. A referência ao dispositivo é fraca (o dispositivo guarda os blocos).
final class _MOSHIDPonteVirtual: @unchecked Sendable {
    weak var dispositivo: HIDVirtualDevice?
    let delegado: any HIDVirtualDeviceDelegate

    init(dispositivo: HIDVirtualDevice, delegado: any HIDVirtualDeviceDelegate) {
        self.dispositivo = dispositivo
        self.delegado = delegado
    }

    static func codigo(_ e: any Error) -> Int32 {
        (e as? HIDDeviceError)?._ioReturn ?? HIDDeviceError.deviceError._ioReturn
    }

    func pedeRelatorio(_ tipo: Int32, _ id: UInt32, _ relatorio: UnsafeMutablePointer<UInt8>, _ tamanho: UnsafeMutablePointer<Int>) -> Int32 {
        guard let dispositivo, let t = HIDReportType(_ioKit: tipo) else { return HIDDeviceError.badArgument._ioReturn }
        let maximo = tamanho.pointee
        let rid = HIDReportID(rawValue: UInt8(truncatingIfNeeded: id))
        let caixa = _MOSHIDResultado<Data>()
        let semaforo = DispatchSemaphore(value: 0)
        let delegado = self.delegado
        Task {
            do {
                caixa.valor = .success(try await delegado.hidVirtualDevice(dispositivo, receivedGetReportRequestOfType: t, id: rid, maxSize: maximo))
            } catch {
                caixa.valor = .failure(error)
            }
            _ = semaforo.signal()
        }
        semaforo.wait()
        switch caixa.valor {
        case .success(let d)?:
            let n = min(d.count, maximo)
            d.withUnsafeBytes { b in
                if n > 0, let base = b.baseAddress { relatorio.update(from: base.assumingMemoryBound(to: UInt8.self), count: n) }
            }
            tamanho.pointee = n
            return 0
        case .failure(let e)?:
            return _MOSHIDPonteVirtual.codigo(e)
        case nil:
            return HIDDeviceError.aborted._ioReturn
        }
    }

    func recebeRelatorio(_ tipo: Int32, _ id: UInt32, _ relatorio: UnsafePointer<UInt8>, _ tamanho: Int) -> Int32 {
        guard let dispositivo, let t = HIDReportType(_ioKit: tipo) else { return HIDDeviceError.badArgument._ioReturn }
        let dados = Data(bytes: relatorio, count: max(0, tamanho))
        let rid = HIDReportID(rawValue: UInt8(truncatingIfNeeded: id))
        let caixa = _MOSHIDResultado<Void>()
        let semaforo = DispatchSemaphore(value: 0)
        let delegado = self.delegado
        Task {
            do {
                try await delegado.hidVirtualDevice(dispositivo, receivedSetReportRequestOfType: t, id: rid, data: dados)
                caixa.valor = .success(())
            } catch {
                caixa.valor = .failure(error)
            }
            _ = semaforo.signal()
        }
        semaforo.wait()
        switch caixa.valor {
        case .success?: return 0
        case .failure(let e)?: return _MOSHIDPonteVirtual.codigo(e)
        case nil: return HIDDeviceError.aborted._ioReturn
        }
    }
}
