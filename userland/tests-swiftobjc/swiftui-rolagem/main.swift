// mOS — teste da família de rolagem do macOS 10.15 no SwiftUI (UI/MOSFrenteCompat.swift, "Rolagem do macOS 10.15"):
// _ScrollViewConfig, _ScrollViewProxy, _scrollable, _ScrollableLayout com o seu proxy e itens, _PagingView,
// _ScrollViewBoundsModifier e Transaction._scrollViewAnimates. As views são hospedadas num NSHostingView, como no
// tests-swiftobjc/swiftui-compat. Montagem: tools/test-swiftui-rolagem.sh. Placar: "swiftui-rolagem: N/N ok".
import AppKit
import OpenSwiftUI

var total = 0, passou = 0
func check(_ ok: Bool, _ what: String) {
    total += 1
    if ok { passou += 1; print("  ok   \(what)") } else { print("  FALHA \(what)") }
}

func hospedar<V: View>(_ nome: String, _ v: V) -> NSSize {
    let host = NSHostingView(rootView: v)
    host.setFrameSize(NSSize(width: 400, height: 300))
    host.layout()
    let f = host.fittingSize
    check(f.width > 0 && f.height > 0, "\(nome) hospeda e mede (\(Int(f.width))x\(Int(f.height)))")
    return f
}

// MARK: configuração

do {
    let c = _ScrollViewConfig()
    check(c.isScrollEnabled && c.showsVerticalIndicator && c.showsHorizontalIndicator, "config padrão: rola e mostra indicadores")
    check(c.decelerationRate == _ScrollViewConfig.decelerationRateNormal, "config padrão: desaceleração normal")
    check(_ScrollViewConfig.decelerationRateFast < _ScrollViewConfig.decelerationRateNormal, "desaceleração rápida < normal")
    if case .initially(let p) = c.contentOffset { check(p == .zero, "deslocamento inicial zero") }
    else { check(false, "deslocamento inicial zero") }
}

// MARK: Transaction

do {
    var t = Transaction()
    check(t._scrollViewAnimates == .discreteChanges, "transação: anima só trocas discretas por padrão")
    t._scrollViewAnimates = .always
    check(t._scrollViewAnimates == .always, "transação: guarda o modo .always")
}

// MARK: _scrollable e _ScrollView

nonisolated(unsafe) var corposConteudo = 0
struct Conteudo: View {
    var body: some View {
        corposConteudo += 1
        return VStack { ForEach(0..<30) { i in Text("linha \(i)") } }
    }
}
_ = hospedar("_scrollable", Conteudo()._scrollable())
check(corposConteudo > 0, "_scrollable: o conteúdo é montado (\(corposConteudo)x)")

// MARK: _ScrollableLayout

nonisolated(unsafe) var updates = 0
nonisolated(unsafe) var itensMontados = 0
nonisolated(unsafe) var visto: (count: Int, id1: AnyHashable?, medida: CGSize) = (0, nil, .zero)
struct Lista: _ScrollableLayout {
    var altura: CGFloat = 20
    var animatableData: EmptyAnimatableData { get { EmptyAnimatableData() } set {} }
    func update(state: inout Void, proxy: inout _ScrollableLayoutProxy) {
        updates += 1
        visto = (proxy.count, proxy.count > 1 ? proxy[1] : nil, proxy.size(at: 0, in: CGSize(width: 10, height: 10)))
        proxy.removeAllSizes()
        proxy.contentSize = CGSize(width: proxy.size.width, height: CGFloat(proxy.count) * altura)
        let ultimo = min(proxy.count, Int((proxy.visibleRect.maxY / altura).rounded(.up)))
        proxy.visibleItems = (0..<ultimo).map { k in
            let s = proxy.size(at: k, in: CGSize(width: proxy.size.width, height: altura))
            return _ScrollableLayoutItem(id: proxy[k], proposedSize: s, at: CGPoint(x: 0, y: CGFloat(k) * altura))
        }
    }
}
struct Celula: View {
    var n: Int
    var body: some View {
        itensMontados += 1
        return Text("item \(n)")
    }
}
_ = hospedar("_ScrollableLayout[dados]", Lista()[(0..<100).map { Celula(n: $0) }])
check(updates > 0, "_ScrollableLayout: update chamado (\(updates)x)")
check(itensMontados > 0 && itensMontados < 100, "_ScrollableLayout: só os itens visíveis montados (\(itensMontados))")

do {
    check(visto.count == 100 && visto.id1 == AnyHashable(1), "proxy do layout: contagem e identidades (\(visto.count))")
    check(visto.medida == CGSize(width: 10, height: 10), "proxy do layout: tamanho proposto")
    let i = _ScrollableLayoutItem(id: 1, proposedSize: CGSize(width: 10, height: 10), anchoring: .center, at: CGPoint(x: 5, y: 5))
    check(i.anchor == .center && i.anchorPosition == CGPoint(x: 5, y: 5) && i == i, "item do layout: âncora e igualdade")
}

// MARK: _PagingView

nonisolated(unsafe) var paginas = 0
struct Pagina: View {
    var n: Int
    var body: some View {
        paginas += 1
        return Text("página \(n)")
    }
}
struct Paginado: View {
    @State var pagina = 1
    var body: some View { _PagingView(direction: .horizontal, page: $pagina, views: (0..<3).map { Pagina(n: $0) }) }
}
_ = hospedar("_PagingView", Paginado())
check(paginas > 0, "_PagingView: páginas montadas (\(paginas))")

// MARK: _ScrollViewBoundsModifier

nonisolated(unsafe) var limitesVistos: [CGRect?] = []
/// usa o retângulo no layout (o grafo só avalia o corpo de um modificador quando alguém lê o valor dele)
struct Marca: ViewModifier {
    var r: CGRect?
    func body(content: Content) -> some View { content.padding(r == nil ? 1 : 2) }
}
struct ComLimites: View {
    var body: some View {
        Text("dentro").modifier(_ScrollViewBoundsModifier { r in limitesVistos.append(r); return Marca(r: r) })
    }
}
_ = hospedar("_ScrollViewBoundsModifier fora da rolagem", ComLimites())
check(!limitesVistos.isEmpty && limitesVistos.allSatisfy { $0 == nil }, "limites: nil fora de uma rolagem (\(limitesVistos))")
limitesVistos = []
_ = hospedar("_ScrollViewBoundsModifier na rolagem", ComLimites()._scrollable())
check(limitesVistos.contains { $0 != nil }, "limites: o viewport dentro de uma rolagem (\(limitesVistos))")

// Estilos do iOS que apps do Mac importam: existem, montam a view e caem no desenho equivalente do mOS.
check(WheelPickerStyle()._mosKind == .inline && BorderlessMenuPickerStyle()._mosKind == .menu, "estilos de picker: roda e sem borda")
_ = hospedar("Picker .wheel", Picker("n", selection: .constant(1)) { Text("um").tag(1); Text("dois").tag(2) }.pickerStyle(.wheel))
_ = hospedar("List .grouped", List { Text("a"); Text("b") }.listStyle(.grouped))
_ = hospedar("TabView .lazyPage", TabView { Text("p1"); Text("p2") }.tabViewStyle(.lazyPage))
_ = hospedar("List ._sectionInset", List { Text("a") }.listStyle(GroupedListStyle._sectionInset(EdgeInsets())))

// ImageRenderer(_content:) e as propriedades com sublinhado (UI/MOSFrenteCompat.swift e Core/MOSFrenteCompatCore.swift):
// fazem o mesmo que as públicas do mesmo nome. Com _scale 2, a imagem sai com o dobro de pixels.
let quadro = Color.red.frame(width: 20, height: 10)
let r1 = ImageRenderer(_content: quadro)
let img1 = r1.cgImage
r1._scale = 2
let img2 = r1.cgImage
check(r1.scale == 2 && r1._scale == 2, "ImageRenderer._scale grava o scale")
check(img1?.width == 20 && img1?.height == 10, "ImageRenderer(_content:) desenha 20x10 (\(img1?.width ?? -1)x\(img1?.height ?? -1))")
check(img2?.width == 40 && img2?.height == 20, "ImageRenderer com _scale 2 desenha 40x20 (\(img2?.width ?? -1)x\(img2?.height ?? -1))")
r1._isOpaque = true
r1._colorMode = .linear
r1._proposedSize = ProposedViewSize(width: 50, height: nil)
check(r1.isOpaque && r1.colorMode == .linear && r1.proposedSize.width == 50 && r1._proposedSize.height == nil,
      "ImageRenderer: _isOpaque, _colorMode e _proposedSize gravam as públicas")
// onOpenURL com OpenURLOptions: monta a view como o de um argumento
_ = hospedar("onOpenURL com opções", Text("url").onOpenURL { (url: URL, opcoes: OpenURLOptions?) in _ = (url, opcoes?.referrerURL, opcoes?.sourceApplication) })

// InterfaceIdiom: o ambiente de um app AppKit é .mac, e os idiomas se distinguem
let idioma = EnvironmentValues().interfaceIdiom
check(InterfaceIdiom.vision == .vision && InterfaceIdiom.mac == .mac, "InterfaceIdiom: um idioma é igual a ele mesmo")
check(InterfaceIdiom.phone != .pad && InterfaceIdiom.mac != .macCatalyst, "InterfaceIdiom: idiomas diferentes se distinguem")
check(idioma == .mac, "InterfaceIdiom: o ambiente de um app AppKit é .mac")
check(idioma != .pad, "InterfaceIdiom: o ambiente não é .pad")

// LazyLayout_V1: uma pilha vertical preguiçosa. A raiz mede pelo sizeThatFits e põe pelo place do layout. A subview
// de índice 2 não é posicionada e fica fora da área.
nonisolated(unsafe) var colocadasPilha: [Int] = []
nonisolated(unsafe) var medidasPilha: [CGSize] = []
nonisolated(unsafe) var yPilha: [Int: CGFloat] = [:]
struct PilhaPreguicosa: LazyLayout_V1 {
    typealias Cache = Int
    static var initialCache: Int { 0 }
    func sizeThatFits(proposedSize: ProposedViewSize, subviews: _LazyLayout_Subviews_V1,
                      context: _LazyLayout_SizeAndSpacingContext_V1, cache: Int) -> CGSize {
        var w: CGFloat = 0, h: CGFloat = 0
        for s in subviews.views(from: 0) { let t = s.sizeThatFits(.unspecified); w = max(w, t.width); h += t.height }
        medidasPilha.append(CGSize(width: w, height: h))
        return CGSize(width: w, height: h)
    }
    func place(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1, cache: inout Int,
               in placements: inout _LazyLayout_Placements_V1) {
        var y: CGFloat = 0
        for s in subviews.views(from: 0) where s.index != 2 {
            if let p = s.place_v2(at: CGPoint(x: 0, y: y), anchor: .topLeading, proposal: .unspecified).value {
                placements.subviews.append(p); colocadasPilha.append(p.index); yPilha[p.index] = p.position.y
            }
            y += s.sizeThatFits(.unspecified).height
        }
        cache += 1
    }
}
_ = hospedar("LazyLayout_V1 numa _LazyLayoutRoot_V1",
                        _VariadicView.Tree(_LazyLayoutRoot_V1(PilhaPreguicosa())) {
                            Color.red.frame(width: 30, height: 10); Color.blue.frame(width: 20, height: 15)
                            Color.green.frame(width: 10, height: 5)
                        })
check(medidasPilha.contains(CGSize(width: 30, height: 30)), "LazyLayout_V1: a raiz mede pelo sizeThatFits do layout, 30x30 (\(medidasPilha))")
check(yPilha[0] == 0 && yPilha[1] == 10, "LazyLayout_V1: posições da pilha, y 0 e 10 (\(yPilha))")
check(colocadasPilha.contains(0) && colocadasPilha.contains(1) && !colocadasPilha.contains(2), "LazyLayout_V1: place põe 0 e 1 (\(colocadasPilha))")
check(_LazyLayout_Subview_V1.SubviewResult<Int>.cancelled.value == nil && _LazyLayout_Subview_V1.SubviewResult.value(3).value == 3,
      "LazyLayout_V1: SubviewResult.value")

// PPTTestCase, PrintingCommands e WindowCascadeBehavior
let ppt = PPTTestCase.Name("rolagem")
check(ppt == PPTTestCase.Name("rolagem") && ppt != PPTTestCase.Name("outro"), "PPTTestCase.Name compara pelo nome")
_ = hospedar("onTest", Text("t").onTest(ppt) { caso in caso.startTest(); caso.finishTest() })
_ = PrintingCommands().body
check(true, "PrintingCommands monta o corpo")

// PickerContent, ScrollEventStateReader e withCurrentWindow
nonisolated(unsafe) var escolhaOpcao = 2
let opcoes = Picker("Número", selection: Binding(get: { escolhaOpcao }, set: { escolhaOpcao = $0 })) {
    PickerOption(value: 1) { Text("um") }
    PickerOption(value: 2) { Text("dois") }.keyboardShortcut("2")
    PickerOption(value: 3) { Text("três") }.disabled(true)
    ForEach([4, 5], id: \.self) { n in PickerOption(value: n) { Text("n\(n)") } }
}
_ = hospedar("Picker com PickerOption", opcoes)
nonisolated(unsafe) var leuRolagem: Bool? = nil
_ = hospedar("ScrollEventStateReader", ScrollEventStateReader { estado in
    let _ = { leuRolagem = estado.isScrolling }()
    Text("r")
})
check(leuRolagem == false, "ScrollEventStateReader entrega isScrolling false (\(String(describing: leuRolagem)))")
nonisolated(unsafe) var chamouJanela = false
EnvironmentValues().withCurrentWindow { _ in chamouJanela = true }
check(chamouJanela, "withCurrentWindow chama o bloco")

// SwiftUI de iOSSupport: UIViewControllerRepresentable e afins
struct ControladorTeste: UIViewControllerRepresentable {
    func makeUIViewController(context: Context) -> UIViewController { UIViewController(nibName: nil, bundle: nil) }
    func updateUIViewController(_ uiViewController: UIViewController, context: Context) {}
}
_ = hospedar("UIViewControllerRepresentable", ControladorTeste())
check(UIHostingControllerSizingOptions.preferredContentSize != .intrinsicContentSize
      && UIHostingControllerSizingOptions([.preferredContentSize, .intrinsicContentSize]).rawValue == 3,
      "UIHostingControllerSizingOptions combina as opções")
_ = hospedar("textInputAutocapitalization e EditButton", VStack { Text("t").textInputAutocapitalization(.never); EditButton() })
nonisolated(unsafe) var controladorNil = false
EnvironmentValues().withCurrentHostingController { c in controladorNil = (c == nil) }
check(controladorNil, "withCurrentHostingController entrega nil")

// runTest roda o tratador do onTest; PrintingHostingView
nonisolated(unsafe) var pptRodou: String? = nil
let hostPPT = NSHostingView(rootView: Text("p").onTest(PPTTestCase.Name("rolar")) { caso in pptRodou = caso.parameters["modo"] as? String })
hostPPT.setFrameSize(NSSize(width: 100, height: 40))
hostPPT.layout()
RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.2))
hostPPT.runTest("rolar", options: ["modo": "rapido"])
check(pptRodou == "rapido", "NSHostingView.runTest roda o tratador do onTest com as opções (\(String(describing: pptRodou)))")
let impressao = PrintingHostingView(rootView: Text("impressão"))
check(impressao.rootView is Text, "PrintingHostingView guarda a raiz")

// sharingServices e accessibilitySubrole: o filtro roda com a lista vazia; o subpapel monta
nonisolated(unsafe) var filtroRodou = false
_ = hospedar("sharingServices", Text("c").sharingServices { _, servicos in filtroRodou = true; return servicos })
check(filtroRodou, "sharingServices chama o filtro com a lista vazia do mOS")
_ = hospedar("accessibilitySubrole", Text("s").accessibilitySubrole(NSAccessibilitySubrole(rawValue: "AXSecureTextField")))

print("swiftui-rolagem: \(passou)/\(total) ok")
exit(passou == total ? 0 : 1)
