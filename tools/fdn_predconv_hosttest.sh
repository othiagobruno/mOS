#!/bin/bash
# Teste de host (só macOS/Darwin) da conversão #Predicate -> NSPredicate do overlay Foundation
# (userland/sdk/swift-objc/Foundation/PredicateNSConversion.swift). Compila o arquivo do overlay contra o Foundation
# do sistema (com -D MOS_PRED_HOSTTEST, que tira os inits públicos) e compara, caso a caso, o predicateFormat e a
# avaliação do nosso NSPredicate com o NSPredicate(_:) da Apple. Uso: tools/fdn_predconv_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/fdn-predconv-hosttest}
if [ "$(uname -s)" != Darwin ]; then echo "fdn_predconv: pulado (precisa do Foundation do macOS como oráculo)"; exit 0; fi
mkdir -p "$OUT"
FDN=$ROOT/userland/sdk/swift-objc/Foundation
{ echo "import Foundation"; cat "$FDN/ObjCMsg.swift"; } > "$OUT/ObjCMsg.swift"
{ echo "import Foundation"; cat "$FDN/PredicateNSConversion.swift"; } > "$OUT/PredicateNSConversion.swift"
cat > "$OUT/shim.swift" <<'SWIFT'
import Foundation
internal func _mosString(_ ns: NSString) -> String { ns as String }
internal func _mosObject(_ v: Any) -> AnyObject { v as AnyObject }
internal func _mosPredStr(_ s: String) -> AnyObject { s as NSString }
internal func _mosPredArray(_ a: [AnyObject]) -> AnyObject { a as NSArray }
SWIFT
cp "$ROOT/tools/fdn_predconv_hosttest.swift" "$OUT/main.swift"
xcrun swiftc -O -D MOS_PRED_HOSTTEST -module-name PredConv -o "$OUT/fdn_predconv_hosttest" \
    "$OUT/ObjCMsg.swift" "$OUT/PredicateNSConversion.swift" "$OUT/shim.swift" "$OUT/main.swift"
"$OUT/fdn_predconv_hosttest"
