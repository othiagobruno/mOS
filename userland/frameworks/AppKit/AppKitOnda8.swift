// mOS — overlay Swift do AppKit (onda 8 da cobertura do SDK): o que o AppKit.swiftinterface do SDK declara e o
// libswiftAppKit da Apple exporta, e o overlay do mOS ainda não tinha:
//  - os inicializadores de NSPopUpButton do macOS 15 (pull-down com título/imagem e pop-up com alvo e ação), com a
//    mesma configuração que o SDK mostra no corpo @backDeployed (estilo automático, imagem à esquerda, escala
//    proporcional, truncamento no fim, fonte do sistema);
//  - NSMenuItemBadge.stringValue e o Codable do selo (macOS 15);
//  - URLResourceValues.thumbnail (o valor de NSURLThumbnailKey, se o sistema de arquivos tiver um).
// As classes e os seletores ficam no libSystem.mos (appkit*.c); o cabeçalho é include/AppKit_mos_onda8.h.

import Foundation

// MARK: - NSPopUpButton

extension NSPopUpButton {
    /// A configuração de um botão pull-down do macOS 14 em diante (a do SDK): o item mostrado não vem do menu, é um
    /// NSMenuItem próprio com o título e a imagem pedidos.
    @MainActor
    internal func _mosConfigurePullDown(title: String?, image: NSImage?, pullDownMenu: NSMenu) {
        pullsDown = true
        bezelStyle = .automatic
        switch (title, image) {
        case (.some, .some): imagePosition = .imageLeading
        case (nil, .some): imagePosition = .imageOnly
        default: imagePosition = .noImage
        }
        imageScaling = .scaleProportionallyDown
        lineBreakMode = .byTruncatingTail
        setButtonType(.momentaryPushIn)
        font = .systemFont(ofSize: 0.0)

        let popupCell = cell as? NSPopUpButtonCell
        popupCell?.usesItemFromMenu = false
        menu = pullDownMenu
        if pullDownMenu.numberOfItems > 0 {
            pullDownMenu.item(at: 0)?.isHidden = false
        }
        if let displayItem = NSMenuItem() {
            displayItem.title = (title ?? "") as NSString
            displayItem.image = image
            popupCell?.menuItem = displayItem
        }
    }

    @MainActor @preconcurrency
    convenience public init(title: String, image: NSImage? = nil, pullDownMenu: NSMenu) {
        self.init(frame: .zero)
        _mosConfigurePullDown(title: title, image: image, pullDownMenu: pullDownMenu)
        sizeToFit()
    }

    @MainActor @preconcurrency
    convenience public init(image: NSImage, pullDownMenu: NSMenu) {
        self.init(frame: .zero)
        _mosConfigurePullDown(title: nil, image: image, pullDownMenu: pullDownMenu)
        sizeToFit()
    }

    @MainActor @preconcurrency
    convenience public init(popUpMenu: NSMenu, target: AnyObject?, action: Selector?) {
        self.init(frame: .zero)
        bezelStyle = .automatic
        imagePosition = .imageLeading
        imageScaling = .scaleProportionallyDown
        setButtonType(.momentaryPushIn)
        lineBreakMode = .byTruncatingTail
        font = .systemFont(ofSize: 0.0)
        menu = popUpMenu
        selectItem(at: 0)
        self.target = target
        self.action = action
        sizeToFit()
    }
}

// MARK: - NSMenuItemBadge

extension NSMenuItemBadge {
    /// O texto do selo: o de um selo criado com initWithString:, ou o que o AppKit mostra para a contagem
    @nonobjc public var stringValue: String? { __stringValue.map { String(describing: $0) } }
}

extension NSMenuItemBadge: Codable {
    private enum _MOSChaves: String, CodingKey {
        case itemCount
        case type
        case stringValue
    }

    /// Um selo de texto guarda o texto; um de contagem guarda a contagem e o tipo (updates, newItems, alerts)
    required convenience public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _MOSChaves.self)
        let tipo = try c.decode(Int.self, forKey: .type)
        if tipo == NSMenuItemBadge.BadgeType.none.rawValue {
            self.init(string: try c.decode(String.self, forKey: .stringValue) as NSString)
        } else {
            guard let t = NSMenuItemBadge.BadgeType(rawValue: tipo) else {
                throw DecodingError.dataCorruptedError(forKey: .type, in: c,
                                                       debugDescription: "tipo de NSMenuItemBadge inválido: \(tipo)")
            }
            self.init(count: try c.decode(Int.self, forKey: .itemCount), type: t)
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _MOSChaves.self)
        try c.encode(type.rawValue, forKey: .type)
        if type == .none {
            try c.encode(stringValue ?? "", forKey: .stringValue)
        } else {
            try c.encode(itemCount, forKey: .itemCount)
        }
    }
}

// MARK: - URLResourceValues

extension URLResourceValues {
    /// O valor de NSURLThumbnailKey; nil quando o sistema de arquivos não guarda uma miniatura (o mOS não guarda)
    public var thumbnail: NSImage? {
        for (k, v) in allValues where String(describing: k.rawValue) == "NSURLThumbnailKey" {
            return v as? NSImage
        }
        return nil
    }
}
