// mOS — quadro (em coordenadas globais) de cada view marcada com `.id(...)`, para o ScrollViewProxy.scrollTo do
// módulo UI (UI/MOSScrollReader.swift) quando o alvo não está no registro do ScrollViewReader (_MOSScrollTargets).
// Quem anota é a sonda _MOSScrollIDProbe (Core/MOSScrollTargets.swift) que o IDView do mOS
// (Replace/OpenSwiftUICore/View/DynamicView/IDView.swift) põe atrás do conteúdo: um GeometryReader de fundo, o mesmo
// que o ScrollView do mOS usa para medir o conteúdo, sem mudar o layout.
package import OpenAttributeGraphShims
import Foundation

package enum MOSIDFrames {
    nonisolated(unsafe) package static var frames: [AnyHashable: CGRect] = [:]
}
