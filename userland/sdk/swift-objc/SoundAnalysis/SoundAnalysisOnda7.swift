// mOS — SoundAnalysis: a parte Swift do framework, SNTimeDurationConstraint (as durações de janela que um pedido de
// classificação aceita). Assinatura do SoundAnalysis.swiftinterface do SDK. As classes SN* (SNClassifySoundRequest,
// SNAudioStreamAnalyzer...) são ObjC e não existem no libSystem do mOS; sem elas, a extensão
// SNClassifySoundRequest.windowDurationConstraint do SDK fica de fora.

@_exported import SoundAnalysis
import Foundation
import CoreMedia

public enum SNTimeDurationConstraint {
    case enumeratedDurations([CMTime])
    case durationRange(CMTimeRange)
}
