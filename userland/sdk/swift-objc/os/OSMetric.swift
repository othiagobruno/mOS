// mOS — OSMetric: métricas com grupo, rótulo e dimensões (gauge, contador e histograma). No libswiftos do macOS
// isto é SPI, sem swiftinterface público. As declarações abaixo saíram só do que os nomes do .tbd do SDK dizem
// (tipos dos argumentos, do retorno e os where dos genéricos). O comportamento é nosso: cada OSMetricBridge guarda o
// estado da métrica (total do contador, último valor do gauge, caixas do histograma) e cada emit vira uma linha de
// debug no log unificado (o mesmo _mosEmit do Logger, oslog.c -> logd), no OSLog do subsistema e da categoria do grupo.
//
// O que o mangling não diz e ficou por nossa conta:
// - os rótulos dos valores associados de OSMetricBinType (o nome mostra que logarithmic e custom têm rótulo, mas não
//   qual; em interval nem isso). Os nomes base/count/width/bounds são nossos e não mudam o símbolo.
// - a ordem dos casos dos enums (resilientes: o código dos apps usa os símbolos "enum case", não a ordem).
// - se setUnit/setScale são mutating (num struct resiliente o self vai por endereço nos dois casos).
// - os métodos que o código dos apps inlina (os que chamam bridge.emit) não estão no .tbd e não foram inventados.

// MARK: - Opções e enums

public struct OSMetricFlags: OptionSet {
    public let rawValue: UInt8
    public init(rawValue: UInt8) { self.rawValue = rawValue }
}

/// O tipo da métrica, que o OSMetricBridge recebe de OSMetricGauge, OSMetricCounter e OSMetricHistogram.
public enum OSMetricType: Hashable {
    case gauge
    case counter
    case histogram
}

public enum OSMetricUnit: Hashable {
    case none
    case bytes
    case seconds
}

/// O que um emit faz com o valor: soma, subtrai, troca ou zera.
public enum OSMetricOperation: Hashable {
    case add
    case subtract
    case set
    case reset
}

/// Quanto de estatística guardar: nada além do valor, contagem/soma/mín/máx, ou também as caixas do histograma.
public enum OSMetricStatisticalLevel: Hashable {
    case none
    case basic
    case detail
}

/// O prefixo SI do valor (custom: o expoente de 10).
public enum OSMetricScale {
    case none
    case pico
    case nano
    case micro
    case milli
    case kilo
    case mega
    case giga
    case tera
    case custom(Int8)

    var _expoente: Int {
        switch self {
        case .none: return 0
        case .pico: return -12
        case .nano: return -9
        case .micro: return -6
        case .milli: return -3
        case .kilo: return 3
        case .mega: return 6
        case .giga: return 9
        case .tera: return 12
        case .custom(let e): return Int(e)
        }
    }
}

/// Como o histograma divide os valores em caixas.
public enum OSMetricBinType {
    /// caixas em potências de `base` (1, base, base², ...)
    case logarithmic(base: UInt8)
    /// `count` caixas de largura `width`
    case interval(count: UInt8, width: UInt32)
    /// caixas com os limites superiores dados, em ordem crescente
    case custom(bounds: [UInt64])
}

// MARK: - Dimensões e grupo

/// Pares chave/valor que qualificam a métrica (por exemplo ["fila": "rede"]).
public struct OSMetricDimensions: ExpressibleByDictionaryLiteral {
    public let values: [(String, String)]
    public init(values: [(String, String)]) { self.values = values }
    public init(dictionaryLiteral elements: (String, String)...) { values = elements }
    public static var empty: OSMetricDimensions { OSMetricDimensions(values: []) }

    var _texto: String {
        values.isEmpty ? "" : " {" + values.map { "\($0.0)=\($0.1)" }.joined(separator: ", ") + "}"
    }
}

/// O subsistema e a categoria do log onde as métricas saem, mais as dimensões comuns a todas elas.
public struct OSMetricGroup {
    let _subsystem: String
    let _category: String
    let _dimensions: OSMetricDimensions

    public init(subsystem: String, category: String, dimensions: OSMetricDimensions) {
        _subsystem = subsystem
        _category = category
        _dimensions = dimensions
    }
    /// o grupo padrão: sai no OSLog.default, sem dimensões
    public init() { self.init(subsystem: "", category: "", dimensions: .empty) }
    public static var `default`: OSMetricGroup { OSMetricGroup() }

    var _log: OSLog { _subsystem.isEmpty ? .default : os_log_create(_subsystem, _category) }
}

// MARK: - Estado de uma métrica

/// Caixas do histograma: os limites superiores (o último é infinito) e quantos valores caíram em cada uma.
struct _OSMetricCaixas {
    var limites: [Double]
    var contagens: [UInt64]

    init(bins: UInt8, interval: UInt32) {
        var l: [Double] = []
        if interval > 0 {
            // `bins` caixas de largura `interval`
            let n = max(Int(bins), 1)
            for i in 1..<n { l.append(Double(i) * Double(interval)) }
        } else if bins > 1 {
            // potências de `bins` até cobrir o UInt64
            var p = 1.0
            while p < 1.8e19 { l.append(p); p *= Double(bins) }
        }
        limites = l
        contagens = [UInt64](repeating: 0, count: l.count + 1)
    }
    init(intervals: [UInt64]) {
        limites = intervals.sorted().map { Double($0) }
        contagens = [UInt64](repeating: 0, count: limites.count + 1)
    }

    mutating func registrar(_ v: Double) {
        var i = 0
        while i < limites.count && v > limites[i] { i += 1 }
        contagens[i] &+= 1
    }
    mutating func zerar() { for i in contagens.indices { contagens[i] = 0 } }
}

struct _OSMetricEstado {
    var unidade: OSMetricUnit = .none
    var escala: OSMetricScale = .none
    var valor: Double = 0       // total do contador, último valor do gauge
    var amostras: UInt64 = 0
    var soma: Double = 0
    var minimo: Double = .infinity
    var maximo: Double = -.infinity
    var caixas: _OSMetricCaixas?

    mutating func zerar() {
        valor = 0; amostras = 0; soma = 0; minimo = .infinity; maximo = -.infinity
        caixas?.zerar()
    }
}

// MARK: - OSMetricBridge

/// A métrica em si: OSMetricGauge, OSMetricCounter e OSMetricHistogram guardam uma e mandam os valores por emit.
/// As cópias de um bridge dividem o mesmo estado (como uma métrica registrada uma vez só).
public struct OSMetricBridge<T> {
    let _log: OSLog
    let _label: String
    let _dimensions: OSMetricDimensions
    let _type: OSMetricType
    let _level: OSMetricStatisticalLevel
    let _flags: UInt8
    let _estado: OSAllocatedUnfairLock<_OSMetricEstado>

    init(_group group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
         level: OSMetricStatisticalLevel, flags: UInt8, caixas: _OSMetricCaixas?) {
        _log = group._log
        _label = label
        _dimensions = OSMetricDimensions(values: group._dimensions.values + dimensions.values)
        _type = type
        _level = level
        _flags = flags
        var e = _OSMetricEstado()
        if type == .histogram { e.caixas = caixas }
        _estado = OSAllocatedUnfairLock(uncheckedState: e)
    }

    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, interval: UInt32, flags: UInt8) where T == Double {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(bins: bins, interval: interval))
    }
    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, interval: UInt32, flags: UInt8) where T == Int64 {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(bins: bins, interval: interval))
    }
    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, interval: UInt32, flags: UInt8) where T == UInt64 {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(bins: bins, interval: interval))
    }
    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, intervals: [UInt64], flags: UInt8) where T == Double {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(intervals: intervals))
    }
    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, intervals: [UInt64], flags: UInt8) where T == Int64 {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(intervals: intervals))
    }
    public init(group: OSMetricGroup, label: String, dimensions: OSMetricDimensions, type: OSMetricType,
                level: OSMetricStatisticalLevel, bins: UInt8, intervals: [UInt64], flags: UInt8) where T == UInt64 {
        self.init(_group: group, label: label, dimensions: dimensions, type: type, level: level, flags: flags,
                  caixas: _OSMetricCaixas(intervals: intervals))
    }

    public func setUnit(to unit: OSMetricUnit) { _estado.withLockUnchecked { $0.unidade = unit } }
    public func setScale(to scale: OSMetricScale) { _estado.withLockUnchecked { $0.escala = scale } }

    /// o terceiro argumento é o dso de quem chamou (#dsohandle no código inlinado); o log unificado daqui não o usa
    public func emit(_ operation: OSMetricOperation, _ value: Double, _ dso: UnsafeRawPointer) where T == Double {
        _registrar(operation, value, String(describing: value))
    }
    public func emit(_ operation: OSMetricOperation, _ value: Int64, _ dso: UnsafeRawPointer) where T == Int64 {
        _registrar(operation, Double(value), String(value))
    }
    public func emit(_ operation: OSMetricOperation, _ value: UInt64, _ dso: UnsafeRawPointer) where T == UInt64 {
        _registrar(operation, Double(value), String(value))
    }

    func _registrar(_ op: OSMetricOperation, _ v: Double, _ textoValor: String) {
        let resumo: String = _estado.withLockUnchecked { e in
            switch op {
            case .reset:
                e.zerar()
            case .set:
                e.valor = v
            case .add:
                e.valor += v
            case .subtract:
                e.valor -= v
            }
            if op != .reset && _level != .none {
                let amostra = _type == .counter ? e.valor : v
                e.amostras &+= 1
                e.soma += amostra
                if amostra < e.minimo { e.minimo = amostra }
                if amostra > e.maximo { e.maximo = amostra }
                if _type == .histogram && _level == .detail { e.caixas?.registrar(amostra) }
            }
            return _resumo(e)
        }
        let nomeOp: String
        switch op {
        case .add: nomeOp = "+"
        case .subtract: nomeOp = "-"
        case .set: nomeOp = "="
        case .reset: nomeOp = "zera"
        }
        let valor = op == .reset ? "" : " " + textoValor
        _mosEmit(_log, .debug, "métrica \(_label)\(_dimensions._texto) [\(_tipo)] \(nomeOp)\(valor): \(resumo)")
    }

    var _tipo: String {
        switch _type {
        case .gauge: return "gauge"
        case .counter: return "contador"
        case .histogram: return "histograma"
        }
    }

    func _resumo(_ e: _OSMetricEstado) -> String {
        var unidade: String
        switch e.unidade {
        case .none: unidade = ""
        case .bytes: unidade = "B"
        case .seconds: unidade = "s"
        }
        let exp = e.escala._expoente
        if exp != 0 { unidade = "e\(exp)" + unidade }
        var s = "valor \(e.valor)\(unidade)"
        if _level != .none && e.amostras > 0 {
            s += ", n \(e.amostras), soma \(e.soma), mín \(e.minimo), máx \(e.maximo)"
        }
        if _type == .histogram && _level == .detail, let c = e.caixas {
            s += ", caixas \(c.contagens)"
        }
        return s
    }
}

// MARK: - Gauge, contador e histograma

/// Um valor que sobe e desce (memória em uso, itens numa fila).
public struct OSMetricGauge<T> {
    public var bridge: OSMetricBridge<T>

    public init(type: Double.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, flags: OSMetricFlags) where T == Double {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .gauge, level: level,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }
    public init(type: Int64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, flags: OSMetricFlags) where T == Int64 {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .gauge, level: level,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }
    public init(type: UInt64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, flags: OSMetricFlags) where T == UInt64 {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .gauge, level: level,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }

    public mutating func setUnit(to unit: OSMetricUnit) { bridge.setUnit(to: unit) }
    public mutating func setScale(to scale: OSMetricScale) { bridge.setScale(to: scale) }
}

/// Um total que só acumula (requisições atendidas, bytes enviados).
public struct OSMetricCounter<T> {
    public var bridge: OSMetricBridge<T>

    public init(type: Double.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                flags: OSMetricFlags) where T == Double {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .counter, level: .none,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }
    public init(type: Int64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                flags: OSMetricFlags) where T == Int64 {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .counter, level: .none,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }
    public init(type: UInt64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                flags: OSMetricFlags) where T == UInt64 {
        bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .counter, level: .none,
                                bins: 0, interval: 0, flags: flags.rawValue)
    }

    public mutating func setUnit(to unit: OSMetricUnit) { bridge.setUnit(to: unit) }
    public mutating func setScale(to scale: OSMetricScale) { bridge.setScale(to: scale) }
}

/// A distribuição de um valor (latências, tamanhos), contada em caixas.
public struct OSMetricHistogram<T> {
    public var bridge: OSMetricBridge<T>

    public init(type: Double.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, bins: OSMetricBinType, flags: OSMetricFlags) where T == Double {
        switch bins {
        case .logarithmic(let b):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: b, interval: 0, flags: flags.rawValue)
        case .interval(let n, let w):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: n, interval: w, flags: flags.rawValue)
        case .custom(let l):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: UInt8(clamping: l.count), intervals: l, flags: flags.rawValue)
        }
    }
    public init(type: Int64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, bins: OSMetricBinType, flags: OSMetricFlags) where T == Int64 {
        switch bins {
        case .logarithmic(let b):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: b, interval: 0, flags: flags.rawValue)
        case .interval(let n, let w):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: n, interval: w, flags: flags.rawValue)
        case .custom(let l):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: UInt8(clamping: l.count), intervals: l, flags: flags.rawValue)
        }
    }
    public init(type: UInt64.Type, group: OSMetricGroup, label: String, extraDimensions: OSMetricDimensions,
                level: OSMetricStatisticalLevel, bins: OSMetricBinType, flags: OSMetricFlags) where T == UInt64 {
        switch bins {
        case .logarithmic(let b):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: b, interval: 0, flags: flags.rawValue)
        case .interval(let n, let w):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: n, interval: w, flags: flags.rawValue)
        case .custom(let l):
            bridge = OSMetricBridge(group: group, label: label, dimensions: extraDimensions, type: .histogram,
                                    level: level, bins: UInt8(clamping: l.count), intervals: l, flags: flags.rawValue)
        }
    }

    public mutating func setUnit(to unit: OSMetricUnit) { bridge.setUnit(to: unit) }
    public mutating func setScale(to scale: OSMetricScale) { bridge.setScale(to: scale) }
}
