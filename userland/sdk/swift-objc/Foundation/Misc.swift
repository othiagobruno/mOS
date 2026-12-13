// mOS — overlay Foundation (fase 5, marco A): constantes e funções globais com os nomes da Apple.

public var NSNotFound: Int { Int.max }

public func NSLog(_ format: String, _ args: CVarArg...) {
    let f = _mosNSString(format)
    withVaList(args) { NSLogv(f, $0) }
}

/// a tradução de `key` na tabela (Localizable se nil) do bundle; sem tradução, `value` (ou a própria chave), como no macOS
public func NSLocalizedString(_ key: String, tableName: String? = nil, bundle: Bundle = Bundle.main, value: String = "",
                              comment: String) -> String {
    _mosString(bundle.localizedString(forKey: _mosNSString(key), value: _mosNSString(value), table: tableName.map(_mosNSString)))
}

// MARK: - NSPredicate(format:_:)

extension NSPredicate {
    /// os argumentos vão como objetos pelo +predicateWithFormat:argumentArray: (%d, %f... viram %@ com NSNumber; %K
    /// continua nome de chave), que é como o NSPredicate da Apple os compara
    public convenience init(format predicateFormat: __shared String, _ args: CVarArg...) {
        let (f, objs) = _mosPredicateArguments(predicateFormat, args)
        self.init(format: _mosNSString(f), argumentArray: objs._bridgeToObjectiveC())
    }
}

/// o formato com cada especificador trocado por %@ (ou %K) e os argumentos como objetos ObjC, na ordem
internal func _mosPredicateArguments(_ format: String, _ args: [CVarArg]) -> (String, [AnyObject]) {
    let u = Array(format.unicodeScalars)
    let mods = "0123456789.-+ #'hlqLzjt".unicodeScalars
    var out = String.UnicodeScalarView()
    var objs: [AnyObject] = []
    var i = 0
    while i < u.count {
        guard u[i] == "%", i + 1 < u.count else { out.append(u[i]); i += 1; continue }
        if u[i + 1] == "%" { out.append(contentsOf: "%%".unicodeScalars); i += 2; continue }
        var j = i + 1
        while j < u.count, mods.contains(u[j]) { j += 1 }   // flags, largura, precisão e tamanho (%ld, %.2f...)
        guard j < u.count else { out.append(contentsOf: u[i...]); break }
        out.append(contentsOf: (u[j] == "K" ? "%K" : "%@").unicodeScalars)
        objs.append(objs.count < args.count ? _mosObject(args[objs.count]) : NSNull() as AnyObject)
        i = j + 1
    }
    return (String(out), objs)
}

extension String {
    // assinaturas da Apple (__shared entra no nome mangled)
    public init(format: __shared String, _ arguments: CVarArg...) {
        self = _mosString(NSString(format: format, arguments: arguments))
    }

    public init(format: __shared String, arguments: __shared [CVarArg]) {
        self = _mosString(NSString(format: format, arguments: arguments))
    }

    /// o mOS formata sempre no locale "C" (o do libSystem)
    public init(format: __shared String, locale: __shared Locale?, _ args: CVarArg...) {
        self = _mosString(NSString(format: format, arguments: args))
    }

    public init(format: __shared String, locale: __shared Locale?, arguments: __shared [CVarArg]) {
        self = _mosString(NSString(format: format, arguments: arguments))
    }

    public static func localizedStringWithFormat(_ format: String, _ arguments: CVarArg...) -> String {
        _mosString(NSString(format: format, arguments: arguments))
    }
}

/// String como argumento de formato (%@), pela NSString
extension String: CVarArg {
    public var _cVarArgEncoding: [Int] { _mosNSString(self)._cVarArgEncoding }
}

// MARK: - inteiros a partir de NSNumber (init(truncating:)/init(exactly:))

extension Int { public init(truncating number: __shared NSNumber) { self = number.intValue } }
extension UInt { public init(truncating number: __shared NSNumber) { self = number.uintValue } }
extension Int64 { public init(truncating number: __shared NSNumber) { self = number.int64Value } }
extension UInt64 { public init(truncating number: __shared NSNumber) { self = number.uint64Value } }
extension Int32 { public init(truncating number: __shared NSNumber) { self = number.int32Value } }
extension UInt32 { public init(truncating number: __shared NSNumber) { self = number.uint32Value } }
extension Double { public init(truncating number: __shared NSNumber) { self = number.doubleValue } }
extension Float { public init(truncating number: __shared NSNumber) { self = number.floatValue } }
extension Bool { public init(truncating number: __shared NSNumber) { self = number.boolValue } }

/// o objeto ObjC de uma String (atalho usado dentro do overlay)
extension String {
    @inline(__always) internal var _ns: NSString { _mosNSString(self) }
}
