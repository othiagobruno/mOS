// mOS — overlay Foundation: NSPredicate(_: Predicate<T>) e NSExpression(_: Expression<T, U>), a conversão do #Predicate
// do Swift para a árvore do NSPredicate (userland/libsystem/fdn_predicate.c), com as regras da Apple:
//
// - a entrada do predicado vira SELF; os laços (filter, contains(where:), allSatisfy) viram SUBQUERY com as variáveis
//   $_local_1, $_local_2...; caminhos @objc viram caminho de chave ("a.b" quando a base também é caminho);
//   count/isEmpty/first/last de coleção viram @count (length em String), [FIRST] e [LAST];
// - ==, !=, <, <=, >, >=, &&, ||, !, contains, starts(with:), BETWEEN, IN, +, -, *, / e o menos unário viram os
//   operadores e as funções do NSPredicate (add:to:, from:subtract:, multiply:by:, divide:by:, objectFrom:withIndex:);
//   ?:, ?? e o flatMap de Optional viram TERNARY; as comparações de String viram TERNARY com [c] ou [l];
// - um pedaço sem conversão é avaliado sem entrada e vira constante se o valor for de um tipo que o NSPredicate
//   aceita (String, números, Bool, Date, Data, UUID, URL, coleções deles); senão a conversão inteira falha e o init
//   devolve nil, como na Apple.
//
// A árvore é montada pelas fábricas ObjC (objc_msgSend, como no ObjCMsg.swift). Um caminho de chave aplicado a uma
// expressão que não é caminho (SUBQUERY(...).@count, $_local_1.nome) passa pelo +expressionWithFormat: com o texto da
// base, já que o NSKeyPathExpression é privado na Apple. O tools/fdn_predconv_hosttest.sh compila este arquivo no
// macOS (com MOS_PRED_HOSTTEST) e compara o resultado com o NSPredicate(_:) do Foundation do sistema.

import Darwin
import ObjectiveC

// MARK: - fábricas ObjC

internal enum _MOSPredObjC {
    typealias Obj = AnyObject
    static func cls(_ n: String) -> AnyClass { _MOSObjC.cls(n)! }

    static func expr0(_ s: String) -> Obj {
        _MOSObjC.obj(cls("NSExpression"), s)!
    }
    static func expr1(_ s: String, _ a: Obj?) -> Obj {
        _MOSObjC.obj(cls("NSExpression"), s, a)!
    }
    static func expr2(_ s: String, _ a: Obj?, _ b: Obj?) -> Obj {
        _MOSObjC.obj(cls("NSExpression"), s, a, b)!
    }
    static func expr3(_ s: String, _ a: Obj?, _ b: Obj?, _ c: Obj?) -> Obj {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?, AnyObject?, AnyObject?) -> Unmanaged<AnyObject>?
        return unsafeBitCast(_MOSObjC.msgSend, to: F.self)(cls("NSExpression"), _MOSObjC.sel(s), a, b, c)!.takeUnretainedValue()
    }

    static func constant(_ v: Obj?) -> Obj { expr1("expressionForConstantValue:", v) }
    static func keyPath(_ k: String) -> Obj { expr1("expressionForKeyPath:", _mosPredStr(k)) }
    static func variable(_ v: String) -> Obj { expr1("expressionForVariable:", _mosPredStr(v)) }
    static var evaluatedObject: Obj { expr0("expressionForEvaluatedObject") }
    static func function(_ name: String, _ args: [Obj]) -> Obj {
        expr2("expressionForFunction:arguments:", _mosPredStr(name), _mosPredArray(args))
    }
    static func aggregate(_ items: [Obj]) -> Obj { expr1("expressionForAggregate:", _mosPredArray(items)) }
    static func subquery(_ coll: Obj, _ v: String, _ p: Obj) -> Obj {
        expr3("expressionForSubquery:usingIteratorVariable:predicate:", coll, _mosPredStr(v), p)
    }
    static func conditional(_ p: Obj, _ t: Obj, _ f: Obj) -> Obj {
        expr3("expressionForConditional:trueExpression:falseExpression:", p, t, f)
    }
    static func format(_ f: String) -> Obj {
        expr2("expressionWithFormat:argumentArray:", _mosPredStr(f), _mosPredArray([]))
    }

    static func comparison(_ l: Obj, _ r: Obj, _ type: UInt, _ options: UInt = 0) -> Obj {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject, AnyObject, UInt, UInt, UInt) -> Unmanaged<AnyObject>?
        return unsafeBitCast(_MOSObjC.msgSend, to: F.self)(cls("NSComparisonPredicate"),
            _MOSObjC.sel("predicateWithLeftExpression:rightExpression:modifier:type:options:"), l, r, 0, type, options)!
            .takeUnretainedValue()
    }
    static func and(_ ps: [Obj]) -> Obj {
        _MOSObjC.obj(cls("NSCompoundPredicate"), "andPredicateWithSubpredicates:", _mosPredArray(ps))!
    }
    static func or(_ ps: [Obj]) -> Obj {
        _MOSObjC.obj(cls("NSCompoundPredicate"), "orPredicateWithSubpredicates:", _mosPredArray(ps))!
    }
    static func not(_ p: Obj) -> Obj {
        _MOSObjC.obj(cls("NSCompoundPredicate"), "notPredicateWithSubpredicate:", p)!
    }

    static func type(_ e: Obj) -> Int { _MOSObjC.int(e, "expressionType") }
    static func keyPathOf(_ e: Obj) -> String { _MOSObjC.string(_MOSObjC.obj(e, "keyPath")) ?? "" }
    static func text(_ e: Obj) -> String { _MOSObjC.string(_MOSObjC.obj(e, "description")) ?? "" }
}

// NSPredicateOperatorType e as opções do NSComparisonPredicate (os valores do cabeçalho da Apple)
private enum _MOSPredOp {
    static let lt: UInt = 0, le: UInt = 1, gt: UInt = 2, ge: UInt = 3, eq: UInt = 4, ne: UInt = 5, matches: UInt = 6
    static let beginsWith: UInt = 8, `in`: UInt = 10, contains: UInt = 99, between: UInt = 100
    static let caseInsensitive: UInt = 1, diacriticInsensitive: UInt = 2, localized: UInt = 8
}

// MARK: - estado e nós

internal struct _MOSPredConvState {
    private var nextLocal: UInt = 1
    private var vars: [PredicateExpressions.VariableID: AnyObject]

    init(object: PredicateExpressions.VariableID) { vars = [object: _MOSPredObjC.evaluatedObject] }

    subscript(_ id: PredicateExpressions.VariableID) -> AnyObject {
        get throws {
            guard let v = vars[id] else { throw _MOSPredConvError.unsupported }
            return v
        }
    }
    mutating func set(_ id: PredicateExpressions.VariableID, _ e: AnyObject) { vars[id] = e }

    mutating func makeLocal(for id: PredicateExpressions.VariableID) -> String {
        let name = "_local_\(nextLocal)"
        nextLocal += 1
        vars[id] = _MOSPredObjC.variable(name)
        return name
    }
}

internal enum _MOSPredConvError: Error { case unsupported }

internal enum _MOSPredNode {
    case expression(AnyObject)
    case predicate(AnyObject)
}

private protocol _MOSPredConvertible {
    func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode
}

extension PredicateExpression {
    fileprivate func _mosNode(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        var caught: Error?
        if let c = self as? any _MOSPredConvertible {
            do { return try c._mosConvert(&state) } catch { caught = error }
        }
        // sem conversão própria: o valor, se o pedaço não depende da entrada
        if let v = try? self.evaluate(PredicateBindings()), let obj = try? _mosPredConstant(v) {
            return .expression(_MOSPredObjC.constant(obj))
        }
        throw caught ?? _MOSPredConvError.unsupported
    }

    fileprivate func _mosExpr(_ state: inout _MOSPredConvState) throws -> AnyObject {
        switch try _mosNode(&state) {
        case .expression(let e): return e
        case .predicate(let p):
            return _MOSPredObjC.conditional(p, _MOSPredObjC.constant(_mosObject(true)), _MOSPredObjC.constant(_mosObject(false)))
        }
    }

    fileprivate func _mosPred(_ state: inout _MOSPredConvState) throws -> AnyObject {
        switch try _mosNode(&state) {
        case .expression(let e): return _MOSPredObjC.comparison(e, _MOSPredObjC.constant(_mosObject(true)), _MOSPredOp.eq)
        case .predicate(let p): return p
        }
    }
}

/// o caminho de chave sobre a base: SELF.k vira k, a.b + c vira a.b.c, o resto passa pelo texto da base
private func _mosAddingKeyPath(_ base: AnyObject, _ key: String) -> AnyObject {
    let t = _MOSPredObjC.type(base)
    if t == 1 { return _MOSPredObjC.keyPath(key) }
    if t == 3 {
        let kp = _MOSPredObjC.keyPathOf(base)
        if !kp.contains("@") { return _MOSPredObjC.keyPath("\(kp).\(key)") }
    }
    return _MOSPredObjC.format("\(_MOSPredObjC.text(base)).\(key)")
}

private func _mosSymbolicIndex(_ base: AnyObject, _ symbol: String) -> AnyObject {
    _MOSPredObjC.format("\(_MOSPredObjC.text(base))[\(symbol)]")
}

private protocol _MOSPredClosedRange { var _mosBounds: (Any, Any) { get } }
extension ClosedRange: _MOSPredClosedRange { var _mosBounds: (Any, Any) { (lowerBound, upperBound) } }

/// o valor como objeto do NSPredicate, só para os tipos que a Apple aceita
private func _mosPredConstant(_ value: Any) throws -> AnyObject? {
    let m = Mirror(reflecting: value)
    if m.displayStyle == .optional {
        guard let w = m.children.first else { return nil }
        return try _mosPredConstant(w.value)
    }
    switch value {
    case is String, is UUID, is Date, is Data, is URL,
         is Int, is Int8, is Int16, is Int32, is Int64, is UInt, is UInt8, is UInt16, is UInt32, is UInt64,
         is Float, is Double, is CGFloat, is Bool, is Decimal:
        return _mosObject(value)
    case let r as ComparisonResult:
        return _mosObject(r.rawValue)
    case let rx as PredicateExpressions.PredicateRegex:
        return _mosObject(rx.stringRepresentation)
    case let c as Character:
        return _mosObject(String(c))
    case let s as any Sequence:
        return _mosPredArray(try s.map { try _mosPredConstant($0) ?? _mosPredNull() })
    case let r as any _MOSPredClosedRange:
        let b = r._mosBounds
        return _mosPredArray([try _mosPredConstant(b.0) ?? _mosPredNull(), try _mosPredConstant(b.1) ?? _mosPredNull()])
    default:
        throw _MOSPredConvError.unsupported
    }
}

private func _mosPredNull() -> AnyObject { _MOSObjC.obj(_MOSPredObjC.cls("NSNull"), "null")! }

// MARK: - as expressões

extension PredicateExpressions.Value: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_MOSPredObjC.constant(try _mosPredConstant(value)))
    }
}

extension PredicateExpressions.Variable: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode { .expression(try state[key]) }
}

extension PredicateExpressions.KeyPath: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let base = try root._mosExpr(&state)
        let count = (Root.Output.self == String.self || Root.Output.self == Substring.self) ? "length" : "@count"
        if let kvc = keyPath._kvcKeyPathString { return .expression(_mosAddingKeyPath(base, kvc)) }
        switch kind {
        case .collectionCount?: return .expression(_mosAddingKeyPath(base, count))
        case .collectionIsEmpty?:
            return .predicate(_MOSPredObjC.comparison(_mosAddingKeyPath(base, count), _MOSPredObjC.constant(_mosObject(0)), _MOSPredOp.eq))
        case .collectionFirst?: return .expression(_mosSymbolicIndex(base, "FIRST"))
        case .bidirectionalCollectionLast?: return .expression(_mosSymbolicIndex(base, "LAST"))
        case nil: throw _MOSPredConvError.unsupported
        @unknown default: throw _MOSPredConvError.unsupported
        }
    }
}

extension PredicateExpressions.PredicateEvaluate: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        // só um predicado constante (capturado) pode ser aninhado
        guard let p = try? predicate.evaluate(PredicateBindings()) else { throw _MOSPredConvError.unsupported }
        repeat state.set((each p.variable).key, try (each input)._mosExpr(&state))
        return try p.expression._mosNode(&state)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension PredicateExpressions.ExpressionEvaluate: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        guard let e = try? expression.evaluate(PredicateBindings()) else { throw _MOSPredConvError.unsupported }
        repeat state.set((each e.variable).key, try (each input)._mosExpr(&state))
        return try e.expression._mosNode(&state)
    }
}

extension PredicateExpressions.Conjunction: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.and([try lhs._mosPred(&state), try rhs._mosPred(&state)]))
    }
}

extension PredicateExpressions.Disjunction: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.or([try lhs._mosPred(&state), try rhs._mosPred(&state)]))
    }
}

extension PredicateExpressions.Negation: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.not(try wrapped._mosPred(&state)))
    }
}

extension PredicateExpressions.Equal: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.comparison(try lhs._mosExpr(&state), try rhs._mosExpr(&state), _MOSPredOp.eq))
    }
}

extension PredicateExpressions.NotEqual: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.comparison(try lhs._mosExpr(&state), try rhs._mosExpr(&state), _MOSPredOp.ne))
    }
}

extension PredicateExpressions.Comparison: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let t: UInt
        switch op {
        case .greaterThan: t = _MOSPredOp.gt
        case .greaterThanOrEqual: t = _MOSPredOp.ge
        case .lessThan: t = _MOSPredOp.lt
        case .lessThanOrEqual: t = _MOSPredOp.le
        @unknown default: throw _MOSPredConvError.unsupported
        }
        return .predicate(_MOSPredObjC.comparison(try lhs._mosExpr(&state), try rhs._mosExpr(&state), t))
    }
}

extension PredicateExpressions.Arithmetic: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let f: String
        switch op {
        case .add: f = "add:to:"
        case .subtract: f = "from:subtract:"
        case .multiply: f = "multiply:by:"
        @unknown default: throw _MOSPredConvError.unsupported
        }
        return .expression(_MOSPredObjC.function(f, [try lhs._mosExpr(&state), try rhs._mosExpr(&state)]))
    }
}

extension PredicateExpressions.UnaryMinus: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_MOSPredObjC.function("multiply:by:", [try wrapped._mosExpr(&state), _MOSPredObjC.constant(_mosObject(-1))]))
    }
}

extension PredicateExpressions.FloatDivision: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_MOSPredObjC.function("divide:by:", [try lhs._mosExpr(&state), try rhs._mosExpr(&state)]))
    }
}

extension PredicateExpressions.Filter: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let local = state.makeLocal(for: variable.key)
        let coll = try sequence._mosExpr(&state)
        return .expression(_MOSPredObjC.subquery(coll, local, try filter._mosPred(&state)))
    }
}

extension PredicateExpressions.SequenceContainsWhere: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let local = state.makeLocal(for: variable.key)
        let coll = try sequence._mosExpr(&state)
        let sub = _MOSPredObjC.subquery(coll, local, try test._mosPred(&state))
        return .predicate(_MOSPredObjC.comparison(_mosAddingKeyPath(sub, "@count"), _MOSPredObjC.constant(_mosObject(0)), _MOSPredOp.ne))
    }
}

extension PredicateExpressions.SequenceAllSatisfy: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let local = state.makeLocal(for: variable.key)
        let negated = _MOSPredObjC.not(try test._mosPred(&state))
        let sub = _MOSPredObjC.subquery(try sequence._mosExpr(&state), local, negated)
        return .predicate(_MOSPredObjC.comparison(_mosAddingKeyPath(sub, "@count"), _MOSPredObjC.constant(_mosObject(0)), _MOSPredOp.eq))
    }
}

extension PredicateExpressions.SequenceMaximum: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_mosAddingKeyPath(try elements._mosExpr(&state), "@max.self"))
    }
}

extension PredicateExpressions.SequenceMinimum: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_mosAddingKeyPath(try elements._mosExpr(&state), "@min.self"))
    }
}

extension PredicateExpressions.SequenceContains: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let t = (LHS.Output.self is any RangeExpression.Type) ? _MOSPredOp.between : _MOSPredOp.in
        return .predicate(_MOSPredObjC.comparison(try element._mosExpr(&state), try sequence._mosExpr(&state), t))
    }
}

extension PredicateExpressions.ClosedRange: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_MOSPredObjC.aggregate([try lower._mosExpr(&state), try upper._mosExpr(&state)]))
    }
}

private protocol _MOSPredRangeOperator {
    var _mosLower: any PredicateExpression { get }
    var _mosUpper: any PredicateExpression { get }
}

extension PredicateExpressions.Range: _MOSPredRangeOperator {
    var _mosLower: any PredicateExpression { lower }
    var _mosUpper: any PredicateExpression { upper }
}

private enum _MOSPredAnyRange {
    case range(Any, Any), closed(Any, Any), from(Any), through(Any), upTo(Any)
}

private protocol _MOSPredRangeValue { var _mosRange: _MOSPredAnyRange? { get } }

extension PredicateExpressions.Value: _MOSPredRangeValue where Output: RangeExpression {
    fileprivate var _mosRange: _MOSPredAnyRange? {
        switch value {
        case let r as Range<Output.Bound>: return .range(r.lowerBound, r.upperBound)
        case let r as ClosedRange<Output.Bound>: return .closed(r.lowerBound, r.upperBound)
        case let r as PartialRangeFrom<Output.Bound>: return .from(r.lowerBound)
        case let r as PartialRangeThrough<Output.Bound>: return .through(r.upperBound)
        case let r as PartialRangeUpTo<Output.Bound>: return .upTo(r.upperBound)
        default: return nil
        }
    }
}

extension PredicateExpressions.RangeExpressionContains: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let el = try element._mosExpr(&state)
        func cmp(_ r: AnyObject, _ t: UInt) -> AnyObject { _MOSPredObjC.comparison(el, r, t) }
        func bound(_ b: Any) throws -> AnyObject { _MOSPredObjC.constant(try _mosPredConstant(b)) }
        var probe = state
        if let r = try? range._mosExpr(&probe) {
            state = probe
            return .predicate(cmp(r, _MOSPredOp.between))
        }
        if let op = range as? any _MOSPredRangeOperator {
            let lo = try op._mosLower._mosExpr(&state)
            let hi = try op._mosUpper._mosExpr(&state)
            return .predicate(_MOSPredObjC.and([cmp(lo, _MOSPredOp.ge), cmp(hi, _MOSPredOp.lt)]))
        }
        guard let rv = (range as? any _MOSPredRangeValue)?._mosRange else { throw _MOSPredConvError.unsupported }
        switch rv {
        case let .range(lo, hi): return .predicate(_MOSPredObjC.and([cmp(try bound(lo), _MOSPredOp.ge), cmp(try bound(hi), _MOSPredOp.lt)]))
        case let .closed(lo, hi):
            let pair = _mosPredArray([try _mosPredConstant(lo) ?? _mosPredNull(), try _mosPredConstant(hi) ?? _mosPredNull()])
            return .predicate(cmp(_MOSPredObjC.constant(pair), _MOSPredOp.between))
        case let .from(lo): return .predicate(cmp(try bound(lo), _MOSPredOp.ge))
        case let .through(hi): return .predicate(cmp(try bound(hi), _MOSPredOp.le))
        case let .upTo(hi): return .predicate(cmp(try bound(hi), _MOSPredOp.lt))
        }
    }
}

extension PredicateExpressions.Conditional: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let p = try test._mosPred(&state)
        let t = try trueBranch._mosExpr(&state)
        let f = try falseBranch._mosExpr(&state)
        return .expression(_MOSPredObjC.conditional(p, t, f))
    }
}

extension PredicateExpressions.NilCoalesce: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let l = try lhs._mosExpr(&state)
        let r = try rhs._mosExpr(&state)
        let notNil = _MOSPredObjC.comparison(l, _MOSPredObjC.constant(nil), _MOSPredOp.ne)
        return .expression(_MOSPredObjC.conditional(notNil, l, r))
    }
}

extension PredicateExpressions.OptionalFlatMap: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let w = try wrapped._mosExpr(&state)
        state.set(variable.key, w)
        let t = try transform._mosExpr(&state)
        let notNil = _MOSPredObjC.comparison(w, _MOSPredObjC.constant(nil), _MOSPredOp.ne)
        return .expression(_MOSPredObjC.conditional(notNil, t, _MOSPredObjC.constant(nil)))
    }
}

private protocol _MOSPredIndexable {}
extension Array: _MOSPredIndexable {}

extension PredicateExpressions.CollectionIndexSubscript: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        guard Wrapped.Output.self is any _MOSPredIndexable.Type else { throw _MOSPredConvError.unsupported }
        return .expression(_MOSPredObjC.function("objectFrom:withIndex:", [try wrapped._mosExpr(&state), try index._mosExpr(&state)]))
    }
}

extension PredicateExpressions.DictionaryKeySubscript: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .expression(_MOSPredObjC.function("objectFrom:withIndex:", [try wrapped._mosExpr(&state), try key._mosExpr(&state)]))
    }
}

extension PredicateExpressions.CollectionContainsCollection: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        guard Base.Output.self is any StringProtocol.Type, Other.Output.self is any StringProtocol.Type else {
            throw _MOSPredConvError.unsupported
        }
        return .predicate(_MOSPredObjC.comparison(try base._mosExpr(&state), try other._mosExpr(&state), _MOSPredOp.contains))
    }
}

extension PredicateExpressions.SequenceStartsWith: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        guard Base.Output.self is any StringProtocol.Type, Prefix.Output.self is any StringProtocol.Type else {
            throw _MOSPredConvError.unsupported
        }
        return .predicate(_MOSPredObjC.comparison(try base._mosExpr(&state), try prefix._mosExpr(&state), _MOSPredOp.beginsWith))
    }
}

extension PredicateExpressions.NilLiteral: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode { .expression(_MOSPredObjC.constant(nil)) }
}

extension PredicateExpressions.StringContainsRegex: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        let s = try subject._mosExpr(&state)
        var r = try regex._mosExpr(&state)
        // contains(regex) casa em qualquer lugar: o MATCHES do NSPredicate pede o texto inteiro
        if _MOSPredObjC.type(r) == 0, let v = _MOSObjC.string(_MOSObjC.obj(r, "constantValue")) {
            r = _MOSPredObjC.constant(_mosObject(".*\(v).*"))
        }
        return .predicate(_MOSPredObjC.comparison(s, r, _MOSPredOp.matches))
    }
}

/// a == b ? .orderedSame : (a < b ? .orderedAscending : .orderedDescending), com as opções da comparação
private func _mosComparisonResult(_ l: some PredicateExpression, _ r: some PredicateExpression,
                                  _ state: inout _MOSPredConvState, _ options: UInt) throws -> _MOSPredNode {
    func k(_ c: ComparisonResult) -> AnyObject { _MOSPredObjC.constant(_mosObject(c.rawValue)) }
    let eq = _MOSPredObjC.comparison(try l._mosExpr(&state), try r._mosExpr(&state), _MOSPredOp.eq, options)
    let lt = _MOSPredObjC.comparison(try l._mosExpr(&state), try r._mosExpr(&state), _MOSPredOp.lt, options)
    let inner = _MOSPredObjC.conditional(lt, k(.orderedAscending), k(.orderedDescending))
    return .expression(_MOSPredObjC.conditional(eq, k(.orderedSame), inner))
}

extension PredicateExpressions.StringCaseInsensitiveCompare: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        try _mosComparisonResult(root, other, &state, _MOSPredOp.caseInsensitive)
    }
}

extension PredicateExpressions.StringLocalizedCompare: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        try _mosComparisonResult(root, other, &state, _MOSPredOp.localized)
    }
}

extension PredicateExpressions.StringLocalizedStandardContains: _MOSPredConvertible {
    fileprivate func _mosConvert(_ state: inout _MOSPredConvState) throws -> _MOSPredNode {
        .predicate(_MOSPredObjC.comparison(try root._mosExpr(&state), try other._mosExpr(&state), _MOSPredOp.contains,
                                           _MOSPredOp.caseInsensitive | _MOSPredOp.diacriticInsensitive | _MOSPredOp.localized))
    }
}

// MARK: - as entradas públicas

/// o NSPredicate do Predicate, ou nil se algum pedaço não tem equivalente
internal func _mosNSPredicate<Input>(_ predicate: Predicate<Input>) -> AnyObject? {
    var state = _MOSPredConvState(object: predicate.variable.key)
    return try? predicate.expression._mosPred(&state)
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
internal func _mosNSExpression<Input, Output>(_ expression: Expression<Input, Output>) -> AnyObject? {
    var state = _MOSPredConvState(object: expression.variable.key)
    return try? expression.expression._mosExpr(&state)
}

#if !MOS_PRED_HOSTTEST
internal func _mosPredStr(_ s: String) -> AnyObject { _mosNSString(s) }
internal func _mosPredArray(_ a: [AnyObject]) -> AnyObject { _mosObject(a) }

private protocol _MOSPredOverwriting { init(_mosExisting: Self) }
extension _MOSPredOverwriting { init(_mosExisting e: Self) { self = e } }
extension NSPredicate: _MOSPredOverwriting {}
extension NSExpression: _MOSPredOverwriting {}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension NSPredicate {
    public convenience init?<Input>(_ predicate: Predicate<Input>) where Input: NSObject {
        guard let p = _mosNSPredicate(predicate) else { return nil }
        self.init(_mosExisting: p as! Self)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension NSExpression {
    public convenience init?<Input, Output>(_ expression: Expression<Input, Output>) where Input: NSObject {
        guard let e = _mosNSExpression(expression) else { return nil }
        self.init(_mosExisting: e as! Self)
    }
}
#endif
