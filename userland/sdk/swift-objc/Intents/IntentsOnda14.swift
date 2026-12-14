// mOS — overlay Swift do Intents (libswiftIntents): a parte que o Intents.swiftinterface do SDK declara por cima das
// classes ObjC. As classes são as do libSystem (userland/libsystem/intents_tab_classes.inc, intents_classes.c,
// fw_intents_auth.c); aqui fica só o que o Swift acrescenta: os inits e as propriedades NS_REFINED_FOR_SWIFT que trocam
// NSNumber por Bool?/Int?/Double?/Float?, o INParameter e o setImage por KeyPath, o NSString.deferredLocalizedIntentsString
// e os enums INShortcut e INMediaDestination com a ponte para INShortcutReference e INMediaDestinationReference.
import Foundation
import CoreLocation
@_exported import Intents

// MARK: - conversões NSNumber <-> opcionais

@inline(__always) private func _n(_ v: Bool?) -> NSNumber? { v.map { NSNumber(value: $0) } }
@inline(__always) private func _n(_ v: Int?) -> NSNumber? { v.map { NSNumber(value: $0) } }
@inline(__always) private func _n(_ v: Double?) -> NSNumber? { v.map { NSNumber(value: $0) } }
@inline(__always) private func _n(_ v: Float?) -> NSNumber? { v.map { NSNumber(value: $0) } }
// String, Array, Date e URL viram NSString, NSArray, NSDate e NSURL na chamada ao ObjC.
@inline(__always) private func _b<T: _ObjectiveCBridgeable>(_ v: T?) -> T._ObjectiveCType? { v.map { $0._bridgeToObjectiveC() } }
@inline(__always) private func _b<T: _ObjectiveCBridgeable>(_ v: T) -> T._ObjectiveCType { v._bridgeToObjectiveC() }

// MARK: - mídia

extension INMediaSearch {
  @nonobjc convenience public init(mediaType: INMediaItemType = .unknown, sortOrder: INMediaSortOrder = .unknown, mediaName: String? = nil, artistName: String? = nil, albumName: String? = nil, genreNames: [String]? = nil, moodNames: [String]? = nil, releaseDate: INDateComponentsRange? = nil, reference: INMediaReference = .unknown, mediaIdentifier: String? = nil) {
    self.init(__mediaType: mediaType, sortOrder: sortOrder, mediaName: _b(mediaName), artistName: _b(artistName), albumName: _b(albumName), genreNames: _b(genreNames), moodNames: _b(moodNames), releaseDate: releaseDate, reference: reference, mediaIdentifier: _b(mediaIdentifier))
  }
}

extension INPlayMediaIntent {
  @nonobjc convenience public init(mediaItems: [INMediaItem]? = nil, mediaContainer: INMediaItem? = nil, playShuffled: Bool? = nil, playbackRepeatMode: INPlaybackRepeatMode = .unknown, resumePlayback: Bool? = nil) {
    self.init(mediaItems: mediaItems, mediaContainer: mediaContainer, playShuffled: playShuffled, playbackRepeatMode: playbackRepeatMode, resumePlayback: resumePlayback, playbackQueueLocation: .unknown, playbackSpeed: nil, mediaSearch: nil)
  }
  @nonobjc convenience public init(mediaItems: [INMediaItem]? = nil, mediaContainer: INMediaItem? = nil, playShuffled: Bool? = nil, playbackRepeatMode: INPlaybackRepeatMode = .unknown, resumePlayback: Bool? = nil, playbackQueueLocation: INPlaybackQueueLocation = .unknown, playbackSpeed: Double? = nil, mediaSearch: INMediaSearch? = nil) {
    self.init(__mediaItems: _b(mediaItems), mediaContainer: mediaContainer, playShuffled: _n(playShuffled), playbackRepeatMode: playbackRepeatMode, resumePlayback: _n(resumePlayback), playbackQueueLocation: playbackQueueLocation, playbackSpeed: _n(playbackSpeed), mediaSearch: mediaSearch)
  }
  @nonobjc final public var playShuffled: Bool? { __playShuffled?.boolValue }
  @nonobjc final public var resumePlayback: Bool? { __resumePlayback?.boolValue }
  @nonobjc final public var playbackSpeed: Double? { __playbackSpeed?.doubleValue }
}

extension INMediaUserContext {
  @nonobjc final public var numberOfLibraryItems: Int? {
    get { __numberOfLibraryItems?.intValue }
    set { __numberOfLibraryItems = _n(newValue) }
  }
}

// O enum que o Swift mostra no lugar do INMediaDestination do ObjC (renomeado INMediaDestinationReference no apinotes).
public enum INMediaDestination : ReferenceConvertible {
  public typealias ReferenceType = INMediaDestinationReference
  case library
  case playlist(String)
}

extension INMediaDestination {
  public var playlistName: String? {
    if case .playlist(let nome) = self { return nome }
    return nil
  }
}

extension INMediaDestination : CustomStringConvertible {
  public var description: String {
    switch self {
    case .library: return "library"
    case .playlist(let nome): return "playlist(\(nome))"
    }
  }
}

extension INMediaDestination : CustomDebugStringConvertible {
  public var debugDescription: String { "INMediaDestination." + description }
}

extension INMediaDestination : Hashable {
  public func hash(into hasher: inout Hasher) {
    switch self {
    case .library: hasher.combine(1)
    case .playlist(let nome): hasher.combine(2); hasher.combine(nome)
    }
  }
  public var hashValue: Int {
    var h = Hasher()
    hash(into: &h)
    return h.finalize()
  }
}

extension INMediaDestination : Equatable {
  public static func == (a: INMediaDestination, b: INMediaDestination) -> Bool {
    switch (a, b) {
    case (.library, .library): return true
    case (.playlist(let x), .playlist(let y)): return x == y
    default: return false
    }
  }
}

extension INMediaDestination : _ObjectiveCBridgeable {
  @_semantics("convertToObjectiveC") public func _bridgeToObjectiveC() -> INMediaDestinationReference {
    switch self {
    case .library: return INMediaDestinationReference.library()
    case .playlist(let nome): return INMediaDestinationReference.playlistDestination(withName: _b(nome))
    }
  }
  public static func _forceBridgeFromObjectiveC(_ source: INMediaDestinationReference, result: inout INMediaDestination?) {
    if !_conditionallyBridgeFromObjectiveC(source, result: &result) {
      fatalError("INMediaDestinationReference sem tipo de destino: não vira INMediaDestination")
    }
  }
  public static func _conditionallyBridgeFromObjectiveC(_ source: INMediaDestinationReference, result: inout INMediaDestination?) -> Bool {
    switch source.mediaDestinationType {
    case .library: result = .library
    case .playlist: result = .playlist(source.playlistName.map { $0 as String } ?? "")
    default: result = nil
    }
    return result != nil
  }
  @_effects(readonly) public static func _unconditionallyBridgeFromObjectiveC(_ source: INMediaDestinationReference?) -> INMediaDestination {
    var r: INMediaDestination?
    _forceBridgeFromObjectiveC(source!, result: &r)
    return r!
  }
  public typealias _ObjectiveCType = INMediaDestinationReference
}

// MARK: - parâmetros e imagens por KeyPath

extension INParameter {
  // Como no macOS: precisa de uma classe como raiz e de um KeyPath que o ObjC entenda (propriedade @objc); senão, nil.
  @nonobjc convenience public init?<Root, Value>(keyPath: KeyPath<Root, Value>) {
    guard let classe = Root.self as? AnyClass, let caminho = keyPath._kvcKeyPathString else { return nil }
    self.init(for: classe, keyPath: _b(caminho))
  }
}

public protocol _INIntentSetImageKeyPath {
}

extension _INIntentSetImageKeyPath {
  // O nome do parâmetro é o caminho KVC do KeyPath; um KeyPath sem equivalente no ObjC não nomeia parâmetro nenhum.
  public func setImage<Value>(_ image: INImage?, forParameterNamed parameterName: KeyPath<Self, Value>) {
    guard let intent = self as? INIntent, let nome = parameterName._kvcKeyPathString else { return }
    intent.__setImage(image, forParameterNamed: _b(nome))
  }
  public func image<Value>(forParameterNamed parameterName: KeyPath<Self, Value>) -> INImage? {
    guard let intent = self as? INIntent, let nome = parameterName._kvcKeyPathString else { return nil }
    return intent.__image(forParameterNamed: _b(nome))
  }
}

extension INIntent : _INIntentSetImageKeyPath {
}

public protocol INIntentSetImageKeyPath : _INIntentSetImageKeyPath {
}

extension INIntent : INIntentSetImageKeyPath {
}

// MARK: - resultados de resolução

extension INNotebookItemTypeResolutionResult {
  @nonobjc public static func disambiguation(with notebookItemTypesToDisambiguate: [INNotebookItemType]) -> Self {
    __disambiguationWithNotebookItemTypes(toDisambiguate: _b(notebookItemTypesToDisambiguate.map { NSNumber(value: $0.rawValue) }))
  }
}

extension INIntegerResolutionResult {
  @nonobjc public static func confirmationRequired(with valueToConfirm: Int?) -> Self {
    __confirmationRequiredWithValue(toConfirm: _n(valueToConfirm))
  }
}

extension INDoubleResolutionResult {
  @nonobjc public static func confirmationRequired(with valueToConfirm: Double?) -> Self {
    __confirmationRequiredWithValue(toConfirm: _n(valueToConfirm))
  }
}

extension INBooleanResolutionResult {
  @nonobjc public static func confirmationRequired(with valueToConfirm: Bool?) -> Self {
    __confirmationRequiredWithValue(toConfirm: _n(valueToConfirm))
  }
}

// MARK: - carro

extension INSetCarLockStatusIntent {
  @nonobjc convenience public init(locked: Bool?, carName: INSpeakableString?) {
    self.init(__locked: _n(locked), carName: carName)
  }
  @nonobjc final public var locked: Bool? { __locked?.boolValue }
}

extension INGetCarLockStatusIntentResponse {
  @nonobjc final public var locked: Bool? {
    get { __locked?.boolValue }
    set(newLocked) { __locked = _n(newLocked) }
  }
}

extension INGetCarPowerLevelStatusIntentResponse {
  @nonobjc final public var fuelPercentRemaining: Float? {
    get { __fuelPercentRemaining?.floatValue }
    set(newPercent) { __fuelPercentRemaining = _n(newPercent) }
  }
  @nonobjc final public var chargePercentRemaining: Float? {
    get { __chargePercentRemaining?.floatValue }
    set(newPercent) { __chargePercentRemaining = _n(newPercent) }
  }
  @nonobjc final public var charging: Bool? {
    get { __charging?.boolValue }
    set(newCharging) { __charging = _n(newCharging) }
  }
  @nonobjc final public var minutesToFull: Int? {
    get { __minutesToFull?.intValue }
    set(newMinutesToFull) { __minutesToFull = _n(newMinutesToFull) }
  }
}

extension INSetDefrosterSettingsInCarIntent {
  @nonobjc convenience public init(enable: Bool? = nil, defroster: INCarDefroster = .unknown, carName: INSpeakableString? = nil) {
    self.init(__enable: _n(enable), defroster: defroster, carName: carName)
  }
  @nonobjc convenience public init(enable: Bool? = nil, defroster: INCarDefroster = .unknown) {
    self.init(__enable: _n(enable), defroster: defroster, carName: nil)
  }
  @nonobjc final public var enable: Bool? { __enable?.boolValue }
}

extension INSetClimateSettingsInCarIntent {
  @nonobjc convenience public init(enableFan: Bool? = nil, enableAirConditioner: Bool? = nil, enableClimateControl: Bool? = nil, enableAutoMode: Bool? = nil, airCirculationMode: INCarAirCirculationMode = .unknown, fanSpeedIndex: Int? = nil, fanSpeedPercentage: Double? = nil, relativeFanSpeedSetting: INRelativeSetting = .unknown, temperature: Measurement<UnitTemperature>? = nil, relativeTemperatureSetting: INRelativeSetting = .unknown, climateZone: INCarSeat = .unknown, carName: INSpeakableString? = nil) {
    self.init(__enableFan: _n(enableFan), enableAirConditioner: _n(enableAirConditioner), enableClimateControl: _n(enableClimateControl), enableAutoMode: _n(enableAutoMode), airCirculationMode: airCirculationMode, fanSpeedIndex: _n(fanSpeedIndex), fanSpeedPercentage: _n(fanSpeedPercentage), relativeFanSpeedSetting: relativeFanSpeedSetting, temperature: temperature.map { $0._bridgeToObjectiveC() }, relativeTemperatureSetting: relativeTemperatureSetting, climateZone: climateZone, carName: carName)
  }
  @nonobjc convenience public init(enableFan: Bool? = nil, enableAirConditioner: Bool? = nil, enableClimateControl: Bool? = nil, enableAutoMode: Bool? = nil, airCirculationMode: INCarAirCirculationMode = .unknown, fanSpeedIndex: Int? = nil, fanSpeedPercentage: Double? = nil, relativeFanSpeedSetting: INRelativeSetting = .unknown, temperature: Measurement<UnitTemperature>? = nil, relativeTemperatureSetting: INRelativeSetting = .unknown, climateZone: INCarSeat = .unknown) {
    self.init(enableFan: enableFan, enableAirConditioner: enableAirConditioner, enableClimateControl: enableClimateControl, enableAutoMode: enableAutoMode, airCirculationMode: airCirculationMode, fanSpeedIndex: fanSpeedIndex, fanSpeedPercentage: fanSpeedPercentage, relativeFanSpeedSetting: relativeFanSpeedSetting, temperature: temperature, relativeTemperatureSetting: relativeTemperatureSetting, climateZone: climateZone, carName: nil)
  }
  @nonobjc final public var enableFan: Bool? { __enableFan?.boolValue }
  @nonobjc final public var enableAirConditioner: Bool? { __enableAirConditioner?.boolValue }
  @nonobjc final public var enableClimateControl: Bool? { __enableClimateControl?.boolValue }
  @nonobjc final public var enableAutoMode: Bool? { __enableAutoMode?.boolValue }
  @nonobjc final public var fanSpeedIndex: Int? { __fanSpeedIndex?.intValue }
  @nonobjc final public var fanSpeedPercentage: Double? { __fanSpeedPercentage?.doubleValue }
}

// Os inits antigos (profileLabel, defaultProfile como Int) caem no designado de hoje: o rótulo é o nome do perfil e o
// defaultProfile vai como NSNumber, que o isDefaultProfile lê como Bool e o defaultProfile como Int.
@nonobjc extension INSetProfileInCarIntent {
  convenience public init(profileNumber: Int? = nil, profileName: String? = nil, isDefaultProfile: Bool? = nil, carName: INSpeakableString? = nil) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileName), defaultProfile: _n(isDefaultProfile), carName: carName)
  }
  convenience public init(profileNumber: Int? = nil, profileName: String? = nil, isDefaultProfile: Bool? = nil) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileName), defaultProfile: _n(isDefaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(defaultProfile: Int?) {
    self.init(__profileNumber: nil, profileName: nil, defaultProfile: _n(defaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileLabel: String?) {
    self.init(__profileNumber: nil, profileName: _b(profileLabel), defaultProfile: nil, carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileLabel: String?, defaultProfile: Int?) {
    self.init(__profileNumber: nil, profileName: _b(profileLabel), defaultProfile: _n(defaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileLabel: String?, isDefaultProfile: Bool?) {
    self.init(__profileNumber: nil, profileName: _b(profileLabel), defaultProfile: _n(isDefaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileName: String?, defaultProfile: Int?) {
    self.init(__profileNumber: nil, profileName: _b(profileName), defaultProfile: _n(defaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileNumber: Int?, defaultProfile: Int?) {
    self.init(__profileNumber: _n(profileNumber), profileName: nil, defaultProfile: _n(defaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileNumber: Int?, profileLabel: String?) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileLabel), defaultProfile: nil, carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileNumber: Int?, profileLabel: String?, defaultProfile: Int?) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileLabel), defaultProfile: _n(defaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileNumber: Int?, profileLabel: String?, isDefaultProfile: Bool?) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileLabel), defaultProfile: _n(isDefaultProfile), carName: nil)
  }
  @available(*, deprecated, message: "Use init(profileNumber:profileName:isDefaultProfile:carName:)")
  convenience public init(profileNumber: Int?, profileName: String?, defaultProfile: Int?) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileName), defaultProfile: _n(defaultProfile), carName: nil)
  }
  public var isDefaultProfile: Bool? { __defaultProfile?.boolValue }
  public var defaultProfile: Int? { __defaultProfile?.intValue }
  final public var profileNumber: Int? { __profileNumber?.intValue }
}

extension INSaveProfileInCarIntent {
  @nonobjc convenience public init(profileNumber: Int? = nil, profileLabel: String? = nil) {
    self.init(__profileNumber: _n(profileNumber), profileName: _b(profileLabel))
  }
  @nonobjc final public var profileNumber: Int? { __profileNumber?.intValue }
}

extension INSetSeatSettingsInCarIntent {
  @nonobjc convenience public init(enableHeating: Bool? = nil, enableCooling: Bool? = nil, enableMassage: Bool? = nil, seat: INCarSeat = .unknown, level: Int? = nil, relativeLevel: INRelativeSetting = .unknown, carName: INSpeakableString? = nil) {
    self.init(__enableHeating: _n(enableHeating), enableCooling: _n(enableCooling), enableMassage: _n(enableMassage), seat: seat, level: _n(level), relativeLevel: relativeLevel, carName: carName)
  }
  @nonobjc convenience public init(enableHeating: Bool? = nil, enableCooling: Bool? = nil, enableMassage: Bool? = nil, seat: INCarSeat = .unknown, level: Int? = nil, relativeLevel: INRelativeSetting = .unknown) {
    self.init(__enableHeating: _n(enableHeating), enableCooling: _n(enableCooling), enableMassage: _n(enableMassage), seat: seat, level: _n(level), relativeLevel: relativeLevel, carName: nil)
  }
  @nonobjc final public var enableHeating: Bool? { __enableHeating?.boolValue }
  @nonobjc final public var enableCooling: Bool? { __enableCooling?.boolValue }
  @nonobjc final public var enableMassage: Bool? { __enableMassage?.boolValue }
  @nonobjc final public var level: Int? { __level?.intValue }
}

extension INSetRadioStationIntent {
  @nonobjc convenience public init(radioType: INRadioType = .unknown, frequency: Double? = nil, stationName: String? = nil, channel: String? = nil, presetNumber: Int? = nil) {
    self.init(__radioType: radioType, frequency: _n(frequency), stationName: _b(stationName), channel: _b(channel), presetNumber: _n(presetNumber))
  }
  @nonobjc final public var frequency: Double? { __frequency?.doubleValue }
  @nonobjc final public var presetNumber: Int? { __presetNumber?.intValue }
}

// MARK: - viagens e reservas

extension INRequestRideIntent {
  @nonobjc convenience public init(pickupLocation: CLPlacemark? = nil, dropOffLocation: CLPlacemark? = nil, rideOptionName: INSpeakableString? = nil, partySize: Int? = nil, paymentMethod: INPaymentMethod? = nil, scheduledPickupTime: INDateComponentsRange? = nil) {
    self.init(__pickupLocation: pickupLocation, dropOffLocation: dropOffLocation, rideOptionName: rideOptionName, partySize: _n(partySize), paymentMethod: paymentMethod, scheduledPickupTime: scheduledPickupTime)
  }
  @nonobjc final public var partySize: Int? { __partySize?.intValue }
}

extension INRideOption {
  @available(swift, obsoleted: 4)
  @nonobjc public var usesMeteredFare: NSNumber? {
    get { __usesMeteredFare }
    set(newUsesMeteredFare) { __usesMeteredFare = newUsesMeteredFare }
  }
  @available(swift 4.0)
  @nonobjc public var usesMeteredFare: Bool? {
    get { __usesMeteredFare?.boolValue }
    set(newUsesMeteredFare) { __usesMeteredFare = _n(newUsesMeteredFare) }
  }
}

extension INRestaurantReservation {
  @nonobjc convenience public init(itemReference: INSpeakableString, reservationNumber: String? = nil, bookingTime: Date? = nil, reservationStatus: INReservationStatus = .unknown, reservationHolderName: String? = nil, actions: [INReservationAction]? = nil, reservationDuration: INDateComponentsRange, partySize: Int? = nil, restaurantLocation: CLPlacemark) {
    self.init(__itemReference: itemReference, reservationNumber: _b(reservationNumber), bookingTime: _b(bookingTime), reservationStatus: reservationStatus, reservationHolderName: _b(reservationHolderName), actions: _b(actions), reservationDuration: reservationDuration, partySize: _n(partySize), restaurantLocation: restaurantLocation)
  }
  @nonobjc convenience public init(itemReference: INSpeakableString, reservationNumber: String? = nil, bookingTime: Date? = nil, reservationStatus: INReservationStatus = .unknown, reservationHolderName: String? = nil, actions: [INReservationAction]? = nil, url: URL? = nil, reservationDuration: INDateComponentsRange, partySize: Int? = nil, restaurantLocation: CLPlacemark) {
    self.init(__itemReference: itemReference, reservationNumber: _b(reservationNumber), bookingTime: _b(bookingTime), reservationStatus: reservationStatus, reservationHolderName: _b(reservationHolderName), actions: _b(actions), url: _b(url), reservationDuration: reservationDuration, partySize: _n(partySize), restaurantLocation: restaurantLocation)
  }
  @nonobjc final public var partySize: Int? { __partySize?.intValue }
}

extension INLodgingReservation {
  @nonobjc convenience public init(itemReference: INSpeakableString, reservationNumber: String? = nil, bookingTime: Date? = nil, reservationStatus: INReservationStatus = .unknown, reservationHolderName: String? = nil, actions: [INReservationAction]? = nil, lodgingBusinessLocation: CLPlacemark, reservationDuration: INDateComponentsRange, numberOfAdults: Int? = nil, numberOfChildren: Int? = nil) {
    self.init(__itemReference: itemReference, reservationNumber: _b(reservationNumber), bookingTime: _b(bookingTime), reservationStatus: reservationStatus, reservationHolderName: _b(reservationHolderName), actions: _b(actions), lodgingBusinessLocation: lodgingBusinessLocation, reservationDuration: reservationDuration, numberOfAdults: _n(numberOfAdults), numberOfChildren: _n(numberOfChildren))
  }
  @nonobjc convenience public init(itemReference: INSpeakableString, reservationNumber: String? = nil, bookingTime: Date? = nil, reservationStatus: INReservationStatus = .unknown, reservationHolderName: String? = nil, actions: [INReservationAction]? = nil, url: URL? = nil, lodgingBusinessLocation: CLPlacemark, reservationDuration: INDateComponentsRange, numberOfAdults: Int? = nil, numberOfChildren: Int? = nil) {
    self.init(__itemReference: itemReference, reservationNumber: _b(reservationNumber), bookingTime: _b(bookingTime), reservationStatus: reservationStatus, reservationHolderName: _b(reservationHolderName), actions: _b(actions), url: _b(url), lodgingBusinessLocation: lodgingBusinessLocation, reservationDuration: reservationDuration, numberOfAdults: _n(numberOfAdults), numberOfChildren: _n(numberOfChildren))
  }
  @nonobjc final public var numberOfAdults: Int? { __numberOfAdults?.intValue }
  @nonobjc final public var numberOfChildren: Int? { __numberOfChildren?.intValue }
}

// MARK: - chamadas

extension INSearchCallHistoryIntent {
  @nonobjc convenience public init(dateCreated: INDateComponentsRange? = nil, recipient: INPerson? = nil, callCapabilities: INCallCapabilityOptions, callTypes: INCallRecordTypeOptions, unseen: Bool? = nil) {
    self.init(__dateCreated: dateCreated, recipient: recipient, callCapabilities: callCapabilities, callTypes: callTypes, unseen: _n(unseen))
  }
  @nonobjc final public var unseen: Bool? { __unseen?.boolValue }
}

extension INCallRecord {
  @nonobjc convenience public init(identifier: String, dateCreated: Date? = nil, caller: INPerson? = nil, callRecordType: INCallRecordType = .unknown, callCapability: INCallCapability = .unknown, callDuration: Double? = nil, unseen: Bool? = nil, numberOfCalls: Int? = nil) {
    self.init(__identifier: _b(identifier), dateCreated: _b(dateCreated), callRecordType: callRecordType, callCapability: callCapability, callDuration: _n(callDuration), unseen: _n(unseen), participants: _b(caller.map { [$0] }), numberOfCalls: _n(numberOfCalls), isCallerIdBlocked: nil)
  }
  @nonobjc convenience public init(identifier: String, dateCreated: Date? = nil, caller: INPerson? = nil, callRecordType: INCallRecordType, callCapability: INCallCapability, callDuration: Double? = nil, unseen: Bool? = nil) {
    self.init(identifier: identifier, dateCreated: dateCreated, caller: caller, callRecordType: callRecordType, callCapability: callCapability, callDuration: callDuration, unseen: unseen, numberOfCalls: nil)
  }
  @nonobjc final public var callDuration: Double? { __callDuration?.doubleValue }
  @nonobjc final public var unseen: Bool? { __unseen?.boolValue }
  @nonobjc final public var numberOfCalls: Int? { __numberOfCalls?.intValue }
}

// MARK: - tarefas, treinos, fotos e foco

extension INDeleteTasksIntent {
  @nonobjc convenience public init(taskList: INTaskList? = nil, tasks: [INTask]? = nil, all: Bool? = nil) {
    self.init(__taskList: taskList, tasks: _b(tasks), all: _n(all))
  }
  @nonobjc final public var all: Bool? { __all?.boolValue }
}

extension INSnoozeTasksIntent {
  @nonobjc convenience public init(tasks: [INTask]? = nil, nextTriggerTime: INDateComponentsRange? = nil, all: Bool? = nil) {
    self.init(__tasks: _b(tasks), nextTriggerTime: nextTriggerTime, all: _n(all))
  }
  @nonobjc final public var all: Bool? { __all?.boolValue }
}

extension INStartWorkoutIntent {
  @nonobjc convenience public init(workoutName: INSpeakableString? = nil, goalValue: Double? = nil, workoutGoalUnitType: INWorkoutGoalUnitType = .unknown, workoutLocationType: INWorkoutLocationType = .unknown, isOpenEnded: Bool? = nil) {
    self.init(__workoutName: workoutName, goalValue: _n(goalValue), workoutGoalUnitType: workoutGoalUnitType, workoutLocationType: workoutLocationType, isOpenEnded: _n(isOpenEnded))
  }
  @nonobjc final public var goalValue: Double? { __goalValue?.doubleValue }
  @nonobjc final public var isOpenEnded: Bool? { __isOpenEnded?.boolValue }
}

extension INSearchForPhotosIntentResponse {
  @nonobjc final public var searchResultsCount: Int? {
    get { __searchResultsCount?.intValue }
    set { __searchResultsCount = _n(newValue) }
  }
}

extension INStartPhotoPlaybackIntentResponse {
  @nonobjc final public var searchResultsCount: Int? {
    get { __searchResultsCount?.intValue }
    set { __searchResultsCount = _n(newValue) }
  }
}

extension INFocusStatus {
  @nonobjc convenience public init(isFocused: Bool? = nil) {
    self.init(__isFocused: _n(isFocused))
  }
  @nonobjc final public var isFocused: Bool? { __isFocused?.boolValue }
}

// MARK: - textos com localização adiada

// No macOS o texto guarda o formato e a tabela e só é localizado quando o sistema o mostra; aqui o processo é o próprio
// app, então a localização sai na hora, do Bundle.main (tabela nil = Localizable.strings), e os argumentos entram no
// formato localizado.
extension NSString {
  public class func deferredLocalizedIntentsString(with format: String, _ args: any CVarArg...) -> NSString {
    withVaList(args) { deferredLocalizedIntentsString(with: format, table: nil, arguments: $0) }
  }
  public class func deferredLocalizedIntentsString(with format: String, table: String, _ args: any CVarArg...) -> NSString {
    withVaList(args) { deferredLocalizedIntentsString(with: format, table: table, arguments: $0) }
  }
  public class func deferredLocalizedIntentsString(with format: String, table: String, arguments: CVaListPointer) -> NSString {
    deferredLocalizedIntentsString(with: format, table: Optional(table), arguments: arguments)
  }
  private class func deferredLocalizedIntentsString(with format: String, table: String?, arguments: CVaListPointer) -> NSString {
    let localizado = Bundle.main.localizedString(forKey: _b(format), value: _b(format), table: _b(table))
    return NSString(format: localizado, arguments: arguments)
  }
}

// MARK: - atalhos

// O enum que o Swift mostra no lugar do INShortcut do ObjC (renomeado INShortcutReference no apinotes).
public enum INShortcut : ReferenceConvertible {
  public typealias ReferenceType = INShortcutReference
  case intent(INIntent)
  case userActivity(NSUserActivity)
}

extension INShortcut {
  // Como o initWithIntent: do ObjC: só vale um intent que o INShortcutReference aceita.
  public init?(intent: INIntent) {
    guard INShortcutReference(intent: intent) != nil else { return nil }
    self = .intent(intent)
  }
  public init(userActivity: NSUserActivity) {
    self = .userActivity(userActivity)
  }
}

extension INShortcut {
  public var intent: INIntent? {
    if case .intent(let i) = self { return i }
    return nil
  }
  public var userActivity: NSUserActivity? {
    if case .userActivity(let a) = self { return a }
    return nil
  }
}

extension INShortcut : CustomStringConvertible {
  public var description: String {
    switch self {
    case .intent(let i): return "intent(\(i.description))"
    case .userActivity(let a): return "userActivity(\(a.description))"
    }
  }
}

extension INShortcut : CustomDebugStringConvertible {
  public var debugDescription: String { "INShortcut." + description }
}

extension INShortcut : Hashable {
  public func hash(into hasher: inout Hasher) {
    switch self {
    case .intent(let i): hasher.combine(1); hasher.combine(i.hash)
    case .userActivity(let a): hasher.combine(2); hasher.combine(a.hash)
    }
  }
  public var hashValue: Int {
    var h = Hasher()
    hash(into: &h)
    return h.finalize()
  }
}

extension INShortcut : Equatable {
  public static func == (a: INShortcut, b: INShortcut) -> Bool {
    switch (a, b) {
    case (.intent(let x), .intent(let y)): return x.isEqual(y)
    case (.userActivity(let x), .userActivity(let y)): return x.isEqual(y)
    default: return false
    }
  }
}

extension INShortcut : _ObjectiveCBridgeable {
  @_semantics("convertToObjectiveC") public func _bridgeToObjectiveC() -> INShortcutReference {
    switch self {
    case .intent(let i):
      guard let r = INShortcutReference(intent: i) else { fatalError("INShortcut com um intent que o INShortcutReference recusa") }
      return r
    case .userActivity(let a):
      return INShortcutReference(userActivity: a)
    }
  }
  public static func _forceBridgeFromObjectiveC(_ source: INShortcutReference, result: inout INShortcut?) {
    if !_conditionallyBridgeFromObjectiveC(source, result: &result) {
      fatalError("INShortcutReference sem intent nem userActivity: não vira INShortcut")
    }
  }
  public static func _conditionallyBridgeFromObjectiveC(_ source: INShortcutReference, result: inout INShortcut?) -> Bool {
    if let i = source.intent { result = .intent(i) }
    else if let a = source.userActivity { result = .userActivity(a) }
    else { result = nil }
    return result != nil
  }
  @_effects(readonly) public static func _unconditionallyBridgeFromObjectiveC(_ source: INShortcutReference?) -> INShortcut {
    var r: INShortcut?
    _forceBridgeFromObjectiveC(source!, result: &r)
    return r!
  }
  public typealias _ObjectiveCType = INShortcutReference
}
