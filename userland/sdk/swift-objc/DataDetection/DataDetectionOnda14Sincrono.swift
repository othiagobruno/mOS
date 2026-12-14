// mOS — DataDetection, onda 14: a mesma análise do dataDetectorMatches(_:options:), devolvida de uma vez, para os
// frameworks do mOS que montam os achados num getter síncrono (o detectedData do DocumentObservation do Vision).
// É SPI do mOS (@_spi(mOS)): os apps só veem a sequência assíncrona do SDK.

import Foundation

extension StringProtocol {
    /// Os dados reconhecidos no texto, na ordem em que aparecem (os mesmos achados da sequência assíncrona).
    @_spi(mOS)
    public func _mosDataDetectorMatches(_ types: DataDetector.MatchType = .all,
                                        options: DataDetector.Options = DataDetector.Options()) -> [DataDetector.Match] {
        _DDAnalisador(texto: self, opcoes: options).analisar(types)
    }
}
