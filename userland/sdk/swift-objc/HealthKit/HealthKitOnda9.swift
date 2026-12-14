// mOS — overlay Swift do HealthKit, onda 9: o que o .swiftinterface do SDK publica e as ondas anteriores não emitiam.
//  * HKHealthStore.HKUserPreferencesDidChangeMessage (macOS 26.4): a mensagem tipada da HKUserPreferencesDidChange-
//    Notification. Fica de fora a conformidade com NotificationCenter.MainActorMessage e a extensão
//    MessageIdentifier.userPreferencesDidChange: o Foundation do mOS ainda não tem o NotificationCenter tipado do
//    swift-foundation (o mesmo caso das mensagens do AppKit, userland/frameworks/AppKit/AppKit_Mensagens.swift).
//  * Os pontos de entrada de inicialização (sufixo "fc") dos init de conveniência que o SDK declara nas extensões das
//    classes ObjC. O HealthKit da Apple exporta os dois pontos de entrada de cada um desses init (o de alocação, "fC",
//    e o de inicialização, "fc"); o compilador só emite o "fC" para um init de conveniência numa extensão de classe
//    ObjC, então o "fc" vai aqui como um método com o nome mangled do SDK e a mesma convenção de chamada: os
//    argumentos do init chegam com posse (+1, __owned), o objeto já alocado chega como self com posse (__consuming)
//    e o objeto inicializado volta com posse. Como nos init da Apple que delegam a uma fábrica ObjC, o objeto alocado
//    é solto e quem volta é o objeto que a fábrica (ou o init ObjC) devolve, montado pelo próprio init(_:) do overlay
//    (HealthKit.swift e HKQueryDescriptors.swift).
@_exported import HealthKit
import Foundation

// ---------------------------------------------------------------- HKUserPreferencesDidChangeMessage

@available(iOS 26.4, watchOS 26.4, macCatalyst 26.4, macOS 26.4, visionOS 26.4, *)
extension HKHealthStore {
    /// HKUserPreferencesDidChangeNotification: cada HKHealthStore a posta quando a unidade preferida de um tipo muda.
    /// A notificação não leva object nem userInfo documentados, e a mensagem não tem propriedades.
    public struct HKUserPreferencesDidChangeMessage {
        public typealias Subject = HKHealthStore

        public static var name: Notification.Name {
            Notification.Name(rawValue: "HKUserPreferencesDidChangeNotification" as NSString)
        }

        internal init() {}

        @MainActor public static func makeMessage(_ notification: Notification) -> HKHealthStore.HKUserPreferencesDidChangeMessage? {
            guard notification.name == name else { return nil }
            return HKHealthStore.HKUserPreferencesDidChangeMessage()
        }
    }
}

// ---------------------------------------------------------------- pontos de entrada "fc" dos init(_:) dos tipos

extension HKCategoryType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo14HKCategoryTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKCategoryTypeIdentifier) -> HKCategoryType {
        HKCategoryType(identifier)
    }
}
extension HKCharacteristicType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo20HKCharacteristicTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKCharacteristicTypeIdentifier) -> HKCharacteristicType {
        HKCharacteristicType(identifier)
    }
}
@available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
extension HKClinicalType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo14HKClinicalTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKClinicalTypeIdentifier) -> HKClinicalType {
        HKClinicalType(identifier)
    }
}
extension HKCorrelationType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo17HKCorrelationTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKCorrelationTypeIdentifier) -> HKCorrelationType {
        HKCorrelationType(identifier)
    }
}
extension HKDocumentType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo14HKDocumentTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKDocumentTypeIdentifier) -> HKDocumentType {
        HKDocumentType(identifier)
    }
}
extension HKQuantityType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    @nonobjc @_silgen_name("$sSo14HKQuantityTypeC9HealthKitEyABSo0aB10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKQuantityTypeIdentifier) -> HKQuantityType {
        HKQuantityType(identifier)
    }
}
extension HKScoredAssessmentType {
    @available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
    @nonobjc @_silgen_name("$sSo22HKScoredAssessmentTypeC9HealthKitEyABSo0abC10Identifieracfc")
    public __consuming func __mosInicializar(_ identifier: __owned HKScoredAssessmentTypeIdentifier) -> HKScoredAssessmentType {
        HKScoredAssessmentType(identifier)
    }
}

// ---------------------------------------------------------------- avaliações, estado de espírito e ECG

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKGAD7Assessment {
    @nonobjc @_silgen_name("$sSo16HKGAD7AssessmentC9HealthKitE4date7answers8metadataAB10Foundation4DateV_SaySo0aB6AnswerVGSDySSypGSgtcfc")
    public __consuming func __mosInicializar(date: __owned Date, answers: __owned [HKGAD7Assessment.Answer],
                                             metadata: __owned [String: Any]?) -> HKGAD7Assessment {
        HKGAD7Assessment(date: date, answers: answers, metadata: metadata)
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKPHQ9Assessment {
    @nonobjc @_silgen_name("$sSo16HKPHQ9AssessmentC9HealthKitE4date7answers8metadataAB10Foundation4DateV_SaySo0aB6AnswerVGSDySSypGSgtcfc")
    public __consuming func __mosInicializar(date: __owned Date, answers: __owned [HKPHQ9Assessment.Answer],
                                             metadata: __owned [String: Any]?) -> HKPHQ9Assessment {
        HKPHQ9Assessment(date: date, answers: answers, metadata: metadata)
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKStateOfMind {
    @nonobjc @_silgen_name("$sSo13HKStateOfMindC9HealthKitE4date4kind7valence6labels12associations8metadataAB10Foundation4DateV_So0abC4KindVSdSaySo0abC5LabelVGSaySo0abC11AssociationVGSDySSypGSgtcfc")
    public __consuming func __mosInicializar(date: __owned Date, kind: HKStateOfMind.Kind, valence: Double,
                                             labels: __owned [HKStateOfMind.Label],
                                             associations: __owned [HKStateOfMind.Association],
                                             metadata: __owned [String: Any]?) -> HKStateOfMind {
        HKStateOfMind(date: date, kind: kind, valence: valence, labels: labels, associations: associations, metadata: metadata)
    }
}

@available(iOS 14.0, watchOS 7.0, macCatalyst 14.0, macOS 13.0, *)
extension HKElectrocardiogramQuery {
    @nonobjc @_silgen_name("$sSo24HKElectrocardiogramQueryC9HealthKitE_11dataHandlerABSo0A0C_yAB_AbCE6ResultOtctcfc")
    public __consuming func __mosInicializar(_ ecg: __owned HKElectrocardiogram,
                                             dataHandler: __owned @escaping (HKElectrocardiogramQuery, HKElectrocardiogramQuery.Result) -> Void)
        -> HKElectrocardiogramQuery {
        HKElectrocardiogramQuery(ecg, dataHandler: dataHandler)
    }
}
