// mOS — CoreHID (Swift, macOS 15): os tipos de valor (HIDReportID, HIDReportType, HIDDeviceTransport,
// HIDDeviceLocalizationCode, HIDDeviceError) e a árvore de elementos (HIDElementCollection, HIDElement,
// HIDElement.Value) montada pelo parser do descritor de relatório HID (_MOSHIDArvore, abaixo), com a semântica da
// especificação HID 1.11 (itens curtos e longos, Push/Pop, usos estendidos de 32 bits, faixas Usage Minimum/Maximum,
// campos de constante como enchimento).

import Foundation

// MARK: - HIDReportID

@available(macOS 15, *)
public struct HIDReportID: RawRepresentable, Comparable, Hashable, Sendable {
    public typealias RawValue = UInt8
    public var rawValue: HIDReportID.RawValue

    /// O id 0 não existe na especificação HID (é "sem id de relatório"): devolve nil.
    public init?(rawValue: UInt8) {
        guard rawValue != 0 else { return nil }
        self.rawValue = rawValue
    }

    public static func < (lhs: HIDReportID, rhs: HIDReportID) -> Bool { lhs.rawValue < rhs.rawValue }

    /// Todos os ids válidos, 1...255.
    public static let allReports: ClosedRange<HIDReportID> = HIDReportID(rawValue: 1)!...HIDReportID(rawValue: 255)!
}

@available(macOS 15, *)
extension HIDReportID: CustomStringConvertible {
    public var description: String { "CoreHID.HIDReportID(\(rawValue))" }
}

// MARK: - HIDReportType

@available(macOS 15, *)
public enum HIDReportType: Sendable {
    case input
    case output
    case feature

    /// o IOHIDReportType do IOKit
    var _ioKit: Int32 {
        switch self {
        case .input: return 0
        case .output: return 1
        case .feature: return 2
        }
    }

    init?(_ioKit v: Int32) {
        switch v {
        case 0: self = .input
        case 1: self = .output
        case 2: self = .feature
        default: return nil
        }
    }
}

// MARK: - HIDDeviceTransport

@available(macOS 15, *)
public enum HIDDeviceTransport: Equatable, Sendable {
    case usb
    case bluetooth
    case bluetoothLowEnergy
    case bluetoothAACP
    case aid
    case i2c
    case spi
    case serial
    case iap
    case airPlay
    case spu
    case fifo
    case inductiveInBand
    case virtual
    case unknown(String)

    /// os valores de kIOHIDTransportKey (IOHIDKeys.h)
    init(_ioKit s: String) {
        switch s {
        case "USB": self = .usb
        case "Bluetooth": self = .bluetooth
        case "BluetoothLowEnergy": self = .bluetoothLowEnergy
        case "BT-AACP": self = .bluetoothAACP
        case "AID": self = .aid
        case "I2C": self = .i2c
        case "SPI": self = .spi
        case "Serial": self = .serial
        case "iAP": self = .iap
        case "AirPlay": self = .airPlay
        case "SPU": self = .spu
        case "FIFO": self = .fifo
        case "Inductive In-Band": self = .inductiveInBand
        case "Virtual": self = .virtual
        default: self = .unknown(s)
        }
    }

    var _ioKit: String {
        switch self {
        case .usb: return "USB"
        case .bluetooth: return "Bluetooth"
        case .bluetoothLowEnergy: return "BluetoothLowEnergy"
        case .bluetoothAACP: return "BT-AACP"
        case .aid: return "AID"
        case .i2c: return "I2C"
        case .spi: return "SPI"
        case .serial: return "Serial"
        case .iap: return "iAP"
        case .airPlay: return "AirPlay"
        case .spu: return "SPU"
        case .fifo: return "FIFO"
        case .inductiveInBand: return "Inductive In-Band"
        case .virtual: return "Virtual"
        case .unknown(let s): return s
        }
    }
}

// MARK: - HIDDeviceLocalizationCode

/// O bCountryCode do descritor HID (seção 6.2.1 da especificação), na ordem dos códigos 0...35.
@available(macOS 15, *)
public enum HIDDeviceLocalizationCode: Equatable, Sendable {
    case unsupported
    case arabic
    case belgium
    case canada
    case canadaFrench
    case czechia
    case denmark
    case finland
    case france
    case germany
    case greece
    case hebrew
    case hungary
    case unitedStatesISO
    case italy
    case japan
    case korea
    case latinAmerica
    case netherlands
    case norway
    case persian
    case poland
    case portugal
    case russia
    case slovakia
    case spain
    case sweden
    case switzerlandFrench
    case switzerlandGerman
    case switzerland
    case chineseZhuyin
    case turkeyQWERTY
    case unitedKingdom
    case unitedStates
    case yugoslavia
    case turkeyStandard

    static let _ordem: [HIDDeviceLocalizationCode] = [
        .unsupported, .arabic, .belgium, .canada, .canadaFrench, .czechia, .denmark, .finland, .france, .germany,
        .greece, .hebrew, .hungary, .unitedStatesISO, .italy, .japan, .korea, .latinAmerica, .netherlands, .norway,
        .persian, .poland, .portugal, .russia, .slovakia, .spain, .sweden, .switzerlandFrench, .switzerlandGerman,
        .switzerland, .chineseZhuyin, .turkeyQWERTY, .unitedKingdom, .unitedStates, .yugoslavia, .turkeyStandard,
    ]

    /// código fora da tabela = .unsupported, como um teclado sem país declarado
    init(_codigo c: Int) {
        self = (c >= 0 && c < HIDDeviceLocalizationCode._ordem.count) ? HIDDeviceLocalizationCode._ordem[c] : .unsupported
    }

    var _codigo: Int { HIDDeviceLocalizationCode._ordem.firstIndex(of: self) ?? 0 }
}

// MARK: - HIDDeviceError

@available(macOS 15, *)
public enum HIDDeviceError: Equatable, Sendable, LocalizedError {
    case noResources
    case notPrivileged
    case badArgument
    case exclusiveAccess
    case unsupported
    case ioError
    case busy
    case timeout
    case notReady
    case messageTooLarge
    case notPermitted
    case noPower
    case deviceError
    case aborted
    case notResponding
    case unknown(Int32)

    public var errorDescription: String? {
        switch self {
        case .noResources: return "O dispositivo não tem os recursos para atender o pedido."
        case .notPrivileged: return "O cliente não tem o privilégio exigido por este pedido."
        case .badArgument: return "O pedido usou um argumento inválido."
        case .exclusiveAccess: return "Outro cliente tem acesso exclusivo a este dispositivo."
        case .unsupported: return "O pedido, com esses argumentos, não é suportado."
        case .ioError: return "Erro de entrada e saída entre o computador e o dispositivo."
        case .busy: return "O dispositivo está ocupado."
        case .timeout: return "O pedido passou do tempo limite."
        case .notReady: return "O dispositivo ainda não está pronto para este pedido."
        case .messageTooLarge: return "Os dados passados são grandes demais para o dispositivo."
        case .notPermitted: return "O cliente não tem permissão para este pedido com esses argumentos."
        case .noPower: return "O dispositivo está sem energia."
        case .deviceError: return "Erro no dispositivo, sem mais detalhes."
        case .aborted: return "O pedido foi interrompido."
        case .notResponding: return "O dispositivo não responde."
        case .unknown: return "Erro desconhecido; veja o código associado ou os registros do sistema."
        }
    }

    /// o IOReturn do IOKit (iokit_common_err(x) = 0xE0000000 | x, IOReturn.h)
    init(_ioReturn r: Int32) {
        switch UInt32(bitPattern: r) {
        case 0xE000_02BE: self = .noResources
        case 0xE000_02C1: self = .notPrivileged
        case 0xE000_02C2: self = .badArgument
        case 0xE000_02C5: self = .exclusiveAccess
        case 0xE000_02C7: self = .unsupported
        case 0xE000_02CA: self = .ioError
        case 0xE000_02CD: self = .notPermitted   // kIOReturnNotOpen: o cliente não abriu (não pôde abrir) o dispositivo
        case 0xE000_02D5: self = .busy
        case 0xE000_02D6: self = .timeout
        case 0xE000_02D8: self = .notReady
        case 0xE000_02E1: self = .messageTooLarge
        case 0xE000_02E2: self = .notPermitted
        case 0xE000_02E3: self = .noPower
        case 0xE000_02E9: self = .deviceError
        case 0xE000_02EB: self = .aborted
        case 0xE000_02ED: self = .notResponding
        default: self = .unknown(r)
        }
    }
}

extension HIDDeviceError {
    /// o IOReturn correspondente, para devolver ao IOKit (os blocos do dispositivo virtual)
    var _ioReturn: Int32 {
        let v: UInt32
        switch self {
        case .noResources: v = 0xE000_02BE
        case .notPrivileged: v = 0xE000_02C1
        case .badArgument: v = 0xE000_02C2
        case .exclusiveAccess: v = 0xE000_02C5
        case .unsupported: v = 0xE000_02C7
        case .ioError: v = 0xE000_02CA
        case .busy: v = 0xE000_02D5
        case .timeout: v = 0xE000_02D6
        case .notReady: v = 0xE000_02D8
        case .messageTooLarge: v = 0xE000_02E1
        case .notPermitted: v = 0xE000_02E2
        case .noPower: v = 0xE000_02E3
        case .deviceError: v = 0xE000_02E9
        case .aborted: v = 0xE000_02EB
        case .notResponding: v = 0xE000_02ED
        case .unknown(let r): return r
        }
        return Int32(bitPattern: v)
    }
}

// MARK: - parser do descritor de relatório

/// A árvore de coleções e campos de um descritor de relatório HID. Compartilhada (por referência) pelos
/// HIDElement/HIDElementCollection de um mesmo cliente; imutável depois de montada.
final class _MOSHIDArvore: @unchecked Sendable {
    struct Colecao {
        var tipo: HIDElementCollection.CollectionType
        var uso: HIDUsage
        var pai: Int?
        var filhas: [Int] = []
        var elementos: [Int] = []
    }
    struct Campo {
        var tipo: HIDReportType
        var uso: HIDUsage
        var reportID: UInt8
        var tamanho: UInt32
        var unidade: UInt32
        var expoente: Int8
        var lmin: Int64
        var lmax: Int64
        var pmin: Int64
        var pmax: Int64
        var colecao: Int
        /// posição do campo, em bits, nos dados do relatório (sem o byte do id)
        var bit: Int
        /// campo de um item Array: cada um dos `slots` campos traz o índice de um uso presente (o mínimo lógico
        /// mais a posição do uso na lista); o valor do elemento é 1 se algum campo trouxer o seu `indice`
        var array: Bool
        var indice: Int64
        var slots: Int
    }
    struct Chave: Hashable { var tipo: Int32; var id: UInt8 }

    let colecoes: [Colecao]
    let campos: [Campo]
    /// tamanho em bits de cada relatório (tipo, id), sem o byte do id
    let bitsPorRelatorio: [Chave: Int]
    let usaIDs: Bool

    private struct Global {
        var pagina: UInt32 = 0
        var lmin: Int64 = 0, lmax: Int64 = 0, pmin: Int64 = 0, pmax: Int64 = 0
        /// os máximos lidos sem sinal: com mínimo >= 0, um máximo "negativo" é um valor sem sinal (seção 6.2.2.7)
        var lmaxU: Int64 = 0, pmaxU: Int64 = 0
        var expoente: Int8 = 0
        var unidade: UInt32 = 0
        var tamanho: UInt32 = 0
        var id: UInt8 = 0
        var contagem: UInt32 = 0
    }

    /// nil se o descritor estiver vazio, truncado ou com coleções desbalanceadas
    init?(descritor: Data) {
        let b = [UInt8](descritor)
        guard !b.isEmpty else { return nil }
        var g = Global()
        var pilhaG: [Global] = []
        var usos: [(valor: UInt32, estendido: Bool)] = []
        var usoMin: (valor: UInt32, estendido: Bool)?
        var usoMax: (valor: UInt32, estendido: Bool)?
        var abertas: [Int] = []
        var colecoes: [Colecao] = []
        var campos: [Campo] = []
        var bitsPorRelatorio: [Chave: Int] = [:]
        var raiz: Int?
        var teveID = false
        var i = 0

        func resolve(_ u: (valor: UInt32, estendido: Bool), _ pagina: UInt32) -> HIDUsage {
            let v = u.estendido ? u.valor : (pagina << 16) | (u.valor & 0xFFFF)
            return HIDUsage(page: UInt16(truncatingIfNeeded: v >> 16), usage: UInt16(truncatingIfNeeded: v))
        }

        while i < b.count {
            let p = b[i]
            i += 1
            if p == 0xFE {   // item longo: bDataSize, bLongItemTag, dados (nenhum definido pela especificação)
                guard i + 1 < b.count else { return nil }
                let n = Int(b[i])
                i += 2 + n
                guard i <= b.count else { return nil }
                continue
            }
            var n = Int(p & 3)
            if n == 3 { n = 4 }
            guard i + n <= b.count else { return nil }
            var u: UInt32 = 0
            for k in 0..<n { u |= UInt32(b[i + k]) << UInt32(8 * k) }
            i += n
            var s = Int64(u)
            if n > 0 && n < 4 {
                let sinal = UInt32(1) << UInt32(8 * n - 1)
                if u & sinal != 0 { s = Int64(u) - Int64(1) << Int64(8 * n) }
            } else if n == 4 {
                s = Int64(Int32(bitPattern: u))
            }
            let tipo = (p >> 2) & 3
            let tag = p >> 4

            switch tipo {
            case 0:   // principais
                switch tag {
                case 0x8, 0x9, 0xB:
                    let rt: HIDReportType = tag == 0x8 ? .input : (tag == 0x9 ? .output : .feature)
                    let chave = Chave(tipo: rt._ioKit, id: g.id)
                    let inicio = bitsPorRelatorio[chave] ?? 0
                    let total = Int(g.contagem) * Int(g.tamanho)
                    let constante = u & 1 != 0
                    let variavel = u & 2 != 0
                    if !constante {
                        let col: Int
                        if let topo = abertas.last { col = topo } else {
                            if raiz == nil {
                                raiz = colecoes.count
                                colecoes.append(Colecao(tipo: .application, uso: HIDUsage(page: UInt16(truncatingIfNeeded: g.pagina), usage: nil), pai: nil))
                            }
                            col = raiz!
                        }
                        // os usos do item: a lista, ou a faixa mínimo...máximo (limitada a 4096 usos)
                        var lista = usos
                        if lista.isEmpty, let a = usoMin, let z = usoMax, z.valor >= a.valor {
                            let fim = min(z.valor, a.valor &+ 4095)
                            var v = a.valor
                            while v <= fim { lista.append((v, a.estendido)); if v == UInt32.max { break }; v += 1 }
                        }
                        let lmax = (g.lmin >= 0 && g.lmax < 0) ? g.lmaxU : g.lmax
                        var pmin = g.pmin
                        var pmax = (g.pmin >= 0 && g.pmax < 0) ? g.pmaxU : g.pmax
                        if pmin == 0 && pmax == 0 { pmin = g.lmin; pmax = lmax }   // seção 6.2.2.7: sem físico = lógico
                        // Variable: um elemento por campo; Array: um elemento por uso possível, todos no primeiro campo
                        // do item (como o IOKit)
                        var novos: [(uso: HIDUsage, bit: Int, array: Bool, indice: Int64)] = []
                        if variavel {
                            for k in 0..<Int(g.contagem) {
                                let uso = lista.isEmpty ? HIDUsage(page: UInt16(truncatingIfNeeded: g.pagina), usage: 0)
                                                        : resolve(lista[min(k, lista.count - 1)], g.pagina)
                                novos.append((uso, inicio + k * Int(g.tamanho), false, 0))
                            }
                        } else {
                            for (k, x) in lista.enumerated() { novos.append((resolve(x, g.pagina), inicio, true, g.lmin + Int64(k))) }
                        }
                        for n in novos {
                            colecoes[col].elementos.append(campos.count)
                            campos.append(Campo(tipo: rt, uso: n.uso, reportID: g.id, tamanho: g.tamanho, unidade: g.unidade,
                                                expoente: g.expoente, lmin: g.lmin, lmax: lmax, pmin: pmin, pmax: pmax,
                                                colecao: col, bit: n.bit, array: n.array, indice: n.indice,
                                                slots: n.array ? Int(g.contagem) : 1))
                        }
                    }
                    bitsPorRelatorio[chave] = inicio + total
                case 0xA:
                    let ct: HIDElementCollection.CollectionType
                    switch u {
                    case 0: ct = .physical
                    case 1: ct = .application
                    case 2: ct = .logical
                    case 3: ct = .report
                    case 4: ct = .namedArray
                    case 5: ct = .usageSwitch
                    case 6: ct = .usageModifier
                    default: ct = .logical   // 0x80...0xFF: definidos pelo fabricante
                    }
                    let uso = usos.first.map { resolve($0, g.pagina) } ?? HIDUsage(page: UInt16(truncatingIfNeeded: g.pagina), usage: nil)
                    let idx = colecoes.count
                    colecoes.append(Colecao(tipo: ct, uso: uso, pai: abertas.last))
                    if let pai = abertas.last { colecoes[pai].filhas.append(idx) }
                    abertas.append(idx)
                case 0xC:
                    guard !abertas.isEmpty else { return nil }
                    abertas.removeLast()
                default:
                    break
                }
                usos.removeAll()
                usoMin = nil
                usoMax = nil
            case 1:   // globais
                switch tag {
                case 0x0: g.pagina = u
                case 0x1: g.lmin = s
                case 0x2: g.lmax = s; g.lmaxU = Int64(u)
                case 0x3: g.pmin = s
                case 0x4: g.pmax = s; g.pmaxU = Int64(u)
                case 0x5: let e = Int8(truncatingIfNeeded: u & 0xF); g.expoente = e > 7 ? e - 16 : e
                case 0x6: g.unidade = u
                case 0x7: g.tamanho = u
                case 0x8:
                    guard u > 0 && u <= 255 else { return nil }
                    g.id = UInt8(u)
                    teveID = true
                case 0x9: g.contagem = u
                case 0xA: pilhaG.append(g)
                case 0xB:
                    guard let topo = pilhaG.popLast() else { return nil }
                    g = topo
                default: break
                }
            case 2:   // locais
                switch tag {
                case 0x0: usos.append((u, n == 4))
                case 0x1: usoMin = (u, n == 4)
                case 0x2: usoMax = (u, n == 4)
                default: break
                }
            default:
                break
            }
        }
        guard abertas.isEmpty else { return nil }
        self.colecoes = colecoes
        self.campos = campos
        self.bitsPorRelatorio = bitsPorRelatorio
        usaIDs = teveID
    }

    /// o tamanho em bytes de um relatório, com o byte do id quando o descritor usa ids
    func bytes(tipo: HIDReportType, id: UInt8) -> Int {
        let bits = bitsPorRelatorio[Chave(tipo: tipo._ioKit, id: id)] ?? 0
        return (bits + 7) / 8 + (usaIDs ? 1 : 0)
    }

    /// o maior relatório de um tipo, em bytes
    func maior(tipo: HIDReportType) -> Int {
        var m = 0
        for (k, bits) in bitsPorRelatorio where k.tipo == tipo._ioKit { m = max(m, (bits + 7) / 8 + (usaIDs ? 1 : 0)) }
        return m
    }

    /// os bytes do valor do campo `i` num relatório (com o byte do id na frente quando o descritor usa ids)
    func valor(campo i: Int, relatorio: [UInt8]) -> [UInt8] {
        let c = campos[i]
        let base = usaIDs ? 8 : 0
        let n = max(1, (Int(c.tamanho) + 7) / 8)
        var v: UInt64
        if c.array {
            v = 0
            for k in 0..<c.slots {
                var x = _MOSHIDArvore.extrai(relatorio, bit: base + c.bit + k * Int(c.tamanho), tamanho: Int(c.tamanho))
                if c.lmin < 0, c.tamanho > 0, c.tamanho < 64, x & (UInt64(1) << UInt64(c.tamanho - 1)) != 0 {
                    x |= ~((UInt64(1) << UInt64(c.tamanho)) - 1)
                }
                if Int64(bitPattern: x) == c.indice { v = 1; break }
            }
        } else {
            v = _MOSHIDArvore.extrai(relatorio, bit: base + c.bit, tamanho: Int(c.tamanho))
        }
        return (0..<min(n, 8)).map { UInt8(truncatingIfNeeded: v >> UInt64(8 * $0)) } + [UInt8](repeating: 0, count: max(0, n - 8))
    }

    /// grava os bytes de um valor no campo `i` do relatório (o inverso de valor(campo:relatorio:)); num campo de
    /// Array, um valor diferente de zero põe o índice do uso no primeiro campo livre do item
    func grava(campo i: Int, bytes: [UInt8], relatorio: inout [UInt8]) {
        let c = campos[i]
        let base = usaIDs ? 8 : 0
        var v: UInt64 = 0
        for (k, b) in bytes.prefix(8).enumerated() { v |= UInt64(b) << UInt64(8 * k) }
        if c.array {
            guard v != 0 else { return }
            for k in 0..<c.slots {
                let bit = base + c.bit + k * Int(c.tamanho)
                if _MOSHIDArvore.extrai(relatorio, bit: bit, tamanho: Int(c.tamanho)) == 0 {
                    _MOSHIDArvore.grava(&relatorio, bit: bit, tamanho: Int(c.tamanho), valor: UInt64(bitPattern: c.indice))
                    return
                }
            }
        } else {
            _MOSHIDArvore.grava(&relatorio, bit: base + c.bit, tamanho: Int(c.tamanho), valor: v)
        }
    }

    /// extrai `tamanho` bits a partir de `bit` (little-endian, como a especificação)
    static func extrai(_ dados: [UInt8], bit: Int, tamanho: Int) -> UInt64 {
        var v: UInt64 = 0
        let n = min(tamanho, 64)
        for k in 0..<n {
            let pos = bit + k
            let byte = pos / 8
            guard byte < dados.count else { break }
            if dados[byte] & UInt8(1 << (pos % 8)) != 0 { v |= UInt64(1) << UInt64(k) }
        }
        return v
    }

    /// grava `tamanho` bits de `valor` a partir de `bit`
    static func grava(_ dados: inout [UInt8], bit: Int, tamanho: Int, valor: UInt64) {
        let n = min(tamanho, 64)
        for k in 0..<n {
            let pos = bit + k
            let byte = pos / 8
            guard byte < dados.count else { break }
            if valor & (UInt64(1) << UInt64(k)) != 0 { dados[byte] |= UInt8(1 << (pos % 8)) }
            else { dados[byte] &= ~UInt8(1 << (pos % 8)) }
        }
    }
}

// MARK: - HIDElementCollection

@available(macOS 15, *)
public struct HIDElementCollection: Sendable {
    public enum CollectionType: Sendable {
        case physical
        case application
        case logical
        case report
        case namedArray
        case usageSwitch
        case usageModifier
    }

    unowned public var client: HIDDeviceClient
    public var type: HIDElementCollection.CollectionType
    public var usage: HIDUsage
    let _arvore: _MOSHIDArvore
    let _indice: Int

    init(_ client: HIDDeviceClient, _ arvore: _MOSHIDArvore, _ indice: Int) {
        self.client = client
        _arvore = arvore
        _indice = indice
        type = arvore.colecoes[indice].tipo
        usage = arvore.colecoes[indice].uso
    }

    public var parentCollection: HIDElementCollection? {
        _arvore.colecoes[_indice].pai.map { HIDElementCollection(client, _arvore, $0) }
    }

    public var childCollections: [HIDElementCollection] {
        _arvore.colecoes[_indice].filhas.map { HIDElementCollection(client, _arvore, $0) }
    }

    public var childElements: [HIDElement] {
        _arvore.colecoes[_indice].elementos.map { HIDElement(client, _arvore, $0) }
    }
}

@available(macOS 15, *)
extension HIDElementCollection: Equatable {
    public static func == (lhs: HIDElementCollection, rhs: HIDElementCollection) -> Bool {
        lhs._arvore === rhs._arvore && lhs._indice == rhs._indice && lhs.type == rhs.type && lhs.usage == rhs.usage
    }
}

@available(macOS 15, *)
extension HIDElementCollection: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(ObjectIdentifier(_arvore))
        hasher.combine(_indice)
    }
}

@available(macOS 15, *)
extension HIDElementCollection: CustomStringConvertible {
    public var description: String {
        "CoreHID.HIDElementCollection(type: \(type), usage: \(usage), childCollections: \(_arvore.colecoes[_indice].filhas.count), childElements: \(_arvore.colecoes[_indice].elementos.count))"
    }
}

// MARK: - HIDElement

@available(macOS 15, *)
public struct HIDElement: Sendable {
    public struct Value: Sendable {
        public var element: HIDElement
        public var timestamp: SuspendingClock.Instant
        public var bytes: Data

        public init(element: HIDElement, fromBytes: Data, timestamp: SuspendingClock.Instant) {
            self.element = element
            self.bytes = fromBytes
            self.timestamp = timestamp
        }
    }

    unowned public var client: HIDDeviceClient
    public var type: HIDReportType
    public var usage: HIDUsage
    public var reportID: HIDReportID?
    public var reportSize: UInt32
    public var unit: UInt32?
    public var unitExponent: Int8?
    public var logicalMinimum: Int64?
    public var logicalMaximum: Int64?
    public var physicalMinimum: Int64?
    public var physicalMaximum: Int64?
    let _arvore: _MOSHIDArvore
    let _indice: Int

    init(_ client: HIDDeviceClient, _ arvore: _MOSHIDArvore, _ indice: Int) {
        let c = arvore.campos[indice]
        self.client = client
        _arvore = arvore
        _indice = indice
        type = c.tipo
        usage = c.uso
        reportID = HIDReportID(rawValue: c.reportID)
        reportSize = c.tamanho
        unit = c.unidade != 0 ? c.unidade : nil
        unitExponent = c.unidade != 0 ? c.expoente : nil
        logicalMinimum = c.lmin
        logicalMaximum = c.lmax
        physicalMinimum = c.pmin
        physicalMaximum = c.pmax
    }

    public var parentCollection: HIDElementCollection {
        HIDElementCollection(client, _arvore, _arvore.campos[_indice].colecao)
    }

    /// bytes do valor de um elemento: o campo arredondado para cima em bytes
    var _bytesDoValor: Int { max(1, (Int(reportSize) + 7) / 8) }
}

@available(macOS 15, *)
extension HIDElement: Equatable {
    public static func == (lhs: HIDElement, rhs: HIDElement) -> Bool {
        lhs._arvore === rhs._arvore && lhs._indice == rhs._indice && lhs.type == rhs.type && lhs.usage == rhs.usage &&
            lhs.reportID == rhs.reportID && lhs.reportSize == rhs.reportSize && lhs.unit == rhs.unit &&
            lhs.unitExponent == rhs.unitExponent && lhs.logicalMinimum == rhs.logicalMinimum &&
            lhs.logicalMaximum == rhs.logicalMaximum && lhs.physicalMinimum == rhs.physicalMinimum &&
            lhs.physicalMaximum == rhs.physicalMaximum
    }
}

@available(macOS 15, *)
extension HIDElement: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(ObjectIdentifier(_arvore))
        hasher.combine(_indice)
    }
}

@available(macOS 15, *)
extension HIDElement: CustomStringConvertible {
    public var description: String {
        var s = "CoreHID.HIDElement(type: \(type), usage: \(usage)"
        if let r = reportID { s += ", reportID: \(r.rawValue)" }
        s += ", reportSize: \(reportSize)"
        if let a = logicalMinimum, let b = logicalMaximum { s += ", logical: \(a)...\(b)" }
        if let a = physicalMinimum, let b = physicalMaximum { s += ", physical: \(a)...\(b)" }
        if let u = unit { s += ", unit: 0x\(String(u, radix: 16))" }
        if let e = unitExponent { s += ", unitExponent: \(e)" }
        return s + ")"
    }
}

@available(macOS 15, *)
extension HIDElement.Value: Hashable {
    public static func == (lhs: HIDElement.Value, rhs: HIDElement.Value) -> Bool {
        lhs.element == rhs.element && lhs.timestamp == rhs.timestamp && lhs.bytes == rhs.bytes
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(element)
        hasher.combine(timestamp)
        hasher.combine(bytes)
    }
}

@available(macOS 15, *)
extension HIDElement.Value {
    /// o campo cru, little-endian; com mínimo lógico negativo, estendido com sinal a partir de reportSize bits
    var _cru: Int64 {
        var v: UInt64 = 0
        for (k, byte) in bytes.prefix(8).enumerated() { v |= UInt64(byte) << UInt64(8 * k) }
        let bits = Int(min(element.reportSize, 64))
        if bits > 0 && bits < 64 {
            v &= (UInt64(1) << UInt64(bits)) - 1
            if let m = element.logicalMinimum, m < 0, v & (UInt64(1) << UInt64(bits - 1)) != 0 {
                v |= ~((UInt64(1) << UInt64(bits)) - 1)
            }
        }
        return Int64(bitPattern: v)
    }

    public func integerValue<IntegerType>(asTypeTruncatingIfNeeded: IntegerType.Type) -> IntegerType where IntegerType: FixedWidthInteger {
        IntegerType(truncatingIfNeeded: _cru)
    }

    /// o valor, se estiver na faixa lógica do elemento
    public func logicalValue<IntegerType>(asTypeTruncatingIfNeeded: IntegerType.Type) -> IntegerType? where IntegerType: FixedWidthInteger {
        let v = _cru
        guard let a = element.logicalMinimum, let b = element.logicalMaximum, v >= a, v <= b else { return nil }
        return IntegerType(truncatingIfNeeded: v)
    }

    /// o valor lógico levado à faixa física: (v - lmin) * (pmax - pmin) / (lmax - lmin) + pmin
    public func physicalValue<IntegerType, FloatingType>(fromTypeTruncatingIfNeeded: IntegerType.Type, as: FloatingType.Type) -> FloatingType? where IntegerType: FixedWidthInteger, FloatingType: BinaryFloatingPoint {
        guard let l = logicalValue(asTypeTruncatingIfNeeded: IntegerType.self),
              let a = element.logicalMinimum, let b = element.logicalMaximum, b > a,
              let pa = element.physicalMinimum, let pb = element.physicalMaximum else { return nil }
        let v = Double(Int64(truncatingIfNeeded: l))
        let r = (v - Double(a)) * (Double(pb) - Double(pa)) / (Double(b) - Double(a)) + Double(pa)
        return FloatingType(r)
    }

    public init<IntegerType>(element: HIDElement, fromIntegerTruncatingIfNeeded: IntegerType, timestamp: SuspendingClock.Instant) where IntegerType: FixedWidthInteger {
        let v = UInt64(truncatingIfNeeded: Int64(truncatingIfNeeded: fromIntegerTruncatingIfNeeded))
        var b = [UInt8](repeating: 0, count: element._bytesDoValor)
        for k in 0..<min(b.count, 8) { b[k] = UInt8(truncatingIfNeeded: v >> UInt64(8 * k)) }
        let bits = Int(element.reportSize)
        if bits > 0 && bits % 8 != 0, let ultimo = b.indices.last {
            b[ultimo] &= UInt8((1 << (bits % 8)) - 1)
        }
        self.init(element: element, fromBytes: Data(b), timestamp: timestamp)
    }

    /// nil se o valor estiver fora da faixa lógica do elemento
    public init?<IntegerType>(element: HIDElement, fromLogicalValueTruncatingIfNeeded: IntegerType, timestamp: SuspendingClock.Instant) where IntegerType: FixedWidthInteger {
        let v = Int64(truncatingIfNeeded: fromLogicalValueTruncatingIfNeeded)
        guard let a = element.logicalMinimum, let b = element.logicalMaximum, v >= a, v <= b else { return nil }
        self.init(element: element, fromIntegerTruncatingIfNeeded: v, timestamp: timestamp)
    }

    /// nil se o valor estiver fora da faixa física (ou o elemento não tiver faixa)
    public init?<FloatingPointType>(element: HIDElement, fromPhysicalValue: FloatingPointType, timestamp: SuspendingClock.Instant) where FloatingPointType: BinaryFloatingPoint {
        guard let a = element.logicalMinimum, let b = element.logicalMaximum, b > a,
              let pa = element.physicalMinimum, let pb = element.physicalMaximum, pb != pa else { return nil }
        let f = Double(fromPhysicalValue)
        guard f.isFinite, f >= Double(min(pa, pb)), f <= Double(max(pa, pb)) else { return nil }
        let l = ((f - Double(pa)) * (Double(b) - Double(a)) / (Double(pb) - Double(pa)) + Double(a)).rounded()
        let v = Int64(Swift.max(Double(a), Swift.min(Double(b), l)))
        self.init(element: element, fromIntegerTruncatingIfNeeded: v, timestamp: timestamp)
    }
}

@available(macOS 15, *)
extension HIDElement.Value: CustomStringConvertible {
    public var description: String {
        let hex = bytes.map { b -> String in
            let s = String(b, radix: 16)
            return b < 16 ? "0" + s : s
        }.joined()
        return "CoreHID.HIDElement.Value(usage: \(element.usage), bytes: 0x\(hex))"
    }
}
