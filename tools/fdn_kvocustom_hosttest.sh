#!/bin/bash
# Teste de host (só macOS/Darwin) do NSKeyValueObservingCustomization do overlay Foundation
# (userland/sdk/swift-objc/Foundation/KVOCustomization.swift). Compila o arquivo do overlay contra o Foundation do
# sistema (o protocolo do módulo de teste esconde o da Apple) e roda o mesmo cenário duas vezes: com o protocolo e o
# KVO da Apple e com a ponte do overlay trocada no NSObject. As notificações (chave, kind, new, prior) têm de sair
# iguais, linha a linha. Uso: tools/fdn_kvocustom_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/fdn-kvocustom-hosttest}
if [ "$(uname -s)" != Darwin ]; then echo "fdn_kvocustom: pulado (precisa do Foundation do macOS como oráculo)"; exit 0; fi
mkdir -p "$OUT"
FDN=$ROOT/userland/sdk/swift-objc/Foundation
{ echo "import Foundation"; cat "$FDN/ObjCMsg.swift"; } > "$OUT/ObjCMsg.swift"
{ echo "import Foundation"; cat "$FDN/KVOCustomization.swift"; } > "$OUT/KVOCustomization.swift"
cat > "$OUT/shim.swift" <<'SWIFT'
import Foundation
internal func _mosString(_ ns: NSString) -> String { ns as String }
internal func _mosNSString(_ s: String) -> NSString { s as NSString }
SWIFT
# a mesma classe duas vezes: PersonA adota o protocolo da Apple, PersonM o do overlay
pessoa() {
    cat <<EOF
final class $1: NSObject, $2 {
    @objc dynamic var first = "A"
    @objc dynamic var last = "B"
    @objc dynamic var fullName: String { first + " " + last }
    @objc dynamic var quiet = 0
    @objc dynamic var nick = "n"
    @objc dynamic var nickUpper: String { nick.uppercased() }
    @objc class func keyPathsForValuesAffectingNickUpper() -> Set<String> { ["nick"] }
    @objc dynamic var age = 1
    @objc class func automaticallyNotifiesObserversOfAge() -> Bool { false }
    // o protocolo vale sozinho para as chaves registradas: estes dois métodos ObjC não são consultados
    @objc dynamic var initials: String { String(first.prefix(1)) }
    @objc class func keyPathsForValuesAffectingInitials() -> Set<String> { ["first"] }
    @objc dynamic var loud = 0
    @objc class func automaticallyNotifiesObserversOfLoud() -> Bool { false }
    // dependência transitiva: deep <- mid <- base (mid não é registrado: vale o +keyPathsForValuesAffectingMid)
    @objc dynamic var base = 0
    @objc dynamic var mid: Int { base * 2 }
    @objc class func keyPathsForValuesAffectingMid() -> Set<String> { ["base"] }
    @objc dynamic var deep: Int { mid + 1 }

    static func keyPathsAffectingValue(for key: AnyKeyPath) -> Set<AnyKeyPath> {
        if key == \\$1.fullName { return [\\$1.first, \\$1.last] }
        if key == \\$1.deep { return [\\$1.mid] }
        return []
    }
    static func automaticallyNotifiesObservers(for key: AnyKeyPath) -> Bool { key != \\$1.quiet }
}
EOF
}
{ echo "import Foundation"; pessoa PersonA Foundation.NSKeyValueObservingCustomization; pessoa PersonM NSKeyValueObservingCustomization; } > "$OUT/pessoas.swift"
cp "$ROOT/tools/fdn_kvocustom_hosttest.swift" "$OUT/main.swift"
xcrun swiftc -O -module-name KVOCustom -o "$OUT/fdn_kvocustom_hosttest" \
    "$OUT/ObjCMsg.swift" "$OUT/KVOCustomization.swift" "$OUT/shim.swift" "$OUT/pessoas.swift" "$OUT/main.swift"
"$OUT/fdn_kvocustom_hosttest" apple > "$OUT/apple.txt"
"$OUT/fdn_kvocustom_hosttest" mos > "$OUT/mos.txt"
n=$(wc -l < "$OUT/apple.txt" | tr -d ' ')
if [ "$n" -lt 10 ] || ! diff -u "$OUT/apple.txt" "$OUT/mos.txt"; then
    echo "fdn_kvocustom: FALHOU (Apple $n linhas; diff acima)"; exit 1
fi
echo "fdn_kvocustom: $n/$n notificações iguais às do Foundation do macOS"
