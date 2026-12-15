#!/bin/bash
# mOS — devolve um caminho sem espaço para a raiz do repositório.
#   tools/raiz-sem-espaco.sh <raiz>
# No Ubuntu em português a área de trabalho é "~/Área de trabalho": o tools/build.sh e vários scripts de tools/ usam
# variáveis sem aspas ($HT_TMP, $OUT, $ROOT...) e quebram nesse caminho (o ld recebia "trabalho/projetos/.../cred_host").
# Em vez de mexer em centenas de linhas, o build roda de um link simbólico sem espaço:
#   ${MOS_RAIZ_LINKS:-$HOME/.cache/mos-raiz}/<8 hex do sha256 da raiz> -> <raiz>
# Imprime o link (criado ou refeito se apontava para outro lugar). Sai 1 se nem o link ficar sem espaço.
set -euo pipefail
raiz=${1:?uso: tools/raiz-sem-espaco.sh <raiz>}
case "$raiz" in *' '*) ;; *) echo "$raiz"; exit 0 ;; esac
dir=${MOS_RAIZ_LINKS:-$HOME/.cache/mos-raiz}
case "$dir" in *' '*) echo "raiz-sem-espaco: $dir também tem espaço; defina MOS_RAIZ_LINKS sem espaço" >&2; exit 1 ;; esac
mkdir -p "$dir"
h=$(printf '%s' "$raiz" | sha256sum | cut -c1-8)
link=$dir/$h
if [ "$(readlink "$link" 2>/dev/null || true)" != "$raiz" ]; then
    rm -f "$link"
    ln -s "$raiz" "$link"
fi
echo "$link"
