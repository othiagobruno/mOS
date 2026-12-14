// mOS — overlay Foundation: NotificationCenter.notifications(named:object:), a sequência assíncrona de notificações do
// Foundation da Apple, sobre o addObserverForName:object:queue:usingBlock: do NSNotificationCenter do libSystem.
// O observador é registrado quando a sequência é criada e retirado no deinit dela (ou quando o consumidor sai do
// laço, pelo onTermination do AsyncStream). Notificações que chegam antes do next() ficam num buffer sem limite.

extension NotificationCenter {
    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    @preconcurrency
    public func notifications(named name: Notification.Name, object: (any AnyObject & Sendable)? = nil) -> Notifications {
        Notifications(center: self, name: name, object: object)
    }

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public final class Notifications: AsyncSequence, @unchecked Sendable {
        public typealias Element = Notification

        private let _stream: AsyncStream<Notification>
        private let _box: _Observer

        /// guarda o token do observador; o NotificationCenter não é Sendable no import, daí o @unchecked
        private final class _Observer: @unchecked Sendable {
            let center: NotificationCenter
            var token: AnyObject?
            init(center: NotificationCenter) { self.center = center }
            func stop() {
                if let t = token { center.removeObserver(t) }
                token = nil
            }
        }

        internal init(center: NotificationCenter, name: Notification.Name, object: AnyObject?) {
            let box = _Observer(center: center)
            var cont: AsyncStream<Notification>.Continuation!
            _stream = AsyncStream(Notification.self, bufferingPolicy: .unbounded) { cont = $0 }
            let c = cont!
            box.token = center.addObserver(forName: name, object: object, queue: nil) { n in
                c.yield(Notification._unconditionallyBridgeFromObjectiveC(n))
            } as AnyObject
            c.onTermination = { _ in box.stop() }
            _box = box
        }

        deinit { _box.stop() }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<Notification>.Iterator
            public mutating func next() async -> Notification? { await _it.next() }
            public typealias Element = Notification
            @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
            @_implements(AsyncIteratorProtocol, Failure) public typealias __AsyncIteratorProtocol_Failure = Never
        }

        public __consuming func makeAsyncIterator() -> Iterator { Iterator(_it: _stream.makeAsyncIterator()) }

        public typealias AsyncIterator = Iterator
        @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
        @_implements(AsyncSequence, Failure) public typealias __AsyncSequence_Failure = Never
    }
}

@available(*, unavailable)
extension NotificationCenter.Notifications.Iterator: Sendable {}
