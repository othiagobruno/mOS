#!/usr/bin/env bash
# teste do hook harness-guard: cada linha "esperado|comando" (bloqueia = deny, passa = vazio)
set -u
cd "$(dirname "$0")/../.."
export MOS_GUARD_SEM_PGREP=1
falhas=0
while IFS='|' read -r esp cmd; do
  [ -z "$esp" ] && continue
  out=$(python3 -c 'import json,sys; print(json.dumps({"tool_name":"Bash","tool_input":{"command":sys.argv[1]}}))' "$cmd" \
        | python3 tools/hooks/harness-guard.py)
  if [ -n "$out" ]; then got=bloqueia; else got=passa; fi
  if [ "$got" != "$esp" ]; then echo "FALHA: esperado $esp, veio $got: $cmd"; falhas=$((falhas+1)); fi
done <<'CASOS'
bloqueia|tools/qemu-mac.sh --sem-janela
bloqueia|cd /x && bash tools/qemu-mac.sh --img build/mOS.img
bloqueia|qemu-system-x86_64 -m 2G -drive file=build/mOS.img
bloqueia|nohup /opt/homebrew/bin/qemu-system-x86_64 -nographic &
bloqueia|python3 tools/qmp-passos.py roteiro.txt
bloqueia|bash tools/abrir-app-vm.sh Notas
bloqueia|tools/build-mac.sh --out build/frentes/x
bloqueia|bash tools/build.sh --out build/frentes/x 2>&1 | tail
passa|MOS_HARNESS_LIVRE=1 tools/qemu-mac.sh --sem-janela
passa|MOS_BUILD_COMPLETO=1 tools/build-mac.sh --out build/frentes/x
passa|tools/build-rapido.sh --out build/frentes/x
passa|tools/mosctl.py --nome x boot
passa|grep -n tb-size tools/qemu-mac.sh
passa|cat tools/build.sh | head
passa|git add tools/qemu-mac.sh tools/build.sh
passa|sed -n 1,20p tools/qmp-passos.py
passa|bash userland/third_party/foo/build.sh
CASOS
# heredoc: o corpo é dado; o que vem depois do terminador volta a ser comando
caso() { out=$(python3 -c 'import json,sys; print(json.dumps({"tool_name":"Bash","tool_input":{"command":sys.argv[1]}}))' "$2" \
        | python3 tools/hooks/harness-guard.py); if [ -n "$out" ]; then g=bloqueia; else g=passa; fi
        [ "$g" = "$1" ] || { echo "FALHA: esperado $1, veio $g: $2"; falhas=$((falhas+1)); }; }
caso passa "$(printf "python3 - <<'EOF'\nx='qemu-system-x86_64 (tools/qemu-mac.sh)'\nEOF\necho ok")"
caso passa "$(printf 'cat > a.md <<FIM\n| `tools/build.sh` | x |\nFIM')"
caso bloqueia "$(printf "cat <<'EOF'\ntexto\nEOF\ntools/qemu-mac.sh")"
[ $falhas -eq 0 ] && echo "harness-guard: todos os casos ok" || { echo "harness-guard: $falhas falha(s)"; exit 1; }
