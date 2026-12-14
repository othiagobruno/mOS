// mOS — overlay Swift do CoreMedia, onda 7: CMSimpleQueue (a fila circular de ponteiros de CMSimpleQueue.h).
// Assinaturas do overlay da Apple (CoreMedia.swiftinterface do SDK); por baixo, as funções CMSimpleQueue* do libSystem
// (openbot_cm.c), declaradas em include/CoreMedia_onda7.h. A struct Error (estáticos NSError) fica de fora: o overlay do
// CoreMedia é compilado sem o Foundation. Os métodos que lançam devolvem _CMOSStatusError com o OSStatus da função C.
import CoreFoundation

// kCMSimpleQueueError_ParameterOutOfRange (CMSimpleQueue.h)
internal let _cmSimpleQueueErrorParameterOutOfRange: Int32 = -12772

public protocol _CMSimpleQueueInitTrampoline: _CMInitTrampoline where Self.T == CMSimpleQueue {}

extension _CMSimpleQueueInitTrampoline {
    /// a capacidade vai para o int32_t da função C: fora dessa faixa, o erro de parâmetro fora da faixa
    public init(capacity: Int) throws {
        guard let c = Int32(exactly: capacity) else {
            throw _CMOSStatusError(status: _cmSimpleQueueErrorParameterOutOfRange)
        }
        var out: CMSimpleQueue?
        try _cmCheck(CMSimpleQueueCreate(nil, c, &out))
        guard let q = out else { throw _CMOSStatusError(status: _cmSimpleQueueErrorParameterOutOfRange) }
        self.init(referencing: q)
    }
}

extension CMSimpleQueue: _CMSimpleQueueInitTrampoline {
    public typealias T = CMSimpleQueue
}

extension CMSimpleQueue {
    public static var typeID: CFTypeID { CMSimpleQueueGetTypeID() }

    public func enqueue(_ element: UnsafeRawPointer) throws { try _cmCheck(CMSimpleQueueEnqueue(self, element)) }

    public func dequeue() -> UnsafeRawPointer? { CMSimpleQueueDequeue(self) }

    public var head: UnsafeRawPointer? { CMSimpleQueueGetHead(self) }

    public func reset() throws { try _cmCheck(CMSimpleQueueReset(self)) }

    public var capacity: Int { Int(CMSimpleQueueGetCapacity(self)) }

    public var count: Int { Int(CMSimpleQueueGetCount(self)) }

    /// a macro CMSimpleQueueGetFullness do C: count/capacity, 0 com capacidade 0
    public var fullness: Float {
        let cap = CMSimpleQueueGetCapacity(self)
        return cap != 0 ? Float(CMSimpleQueueGetCount(self)) / Float(cap) : 0
    }
}
