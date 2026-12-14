#!/bin/bash
# Drivers de sistema de arquivos do kernel (kernel/fs) contra o macOS, que serve de oráculo. Só roda no macOS.
#   1. escrita: o voltest grava FAT32/FAT16/HFS+/HFSX/HFS+ com journal com os drivers do mOS; o fsck_msdos e o
#      fsck_hfs do macOS conferem cada volume (anexado sem montar).
#   2. leitura: o hdiutil do macOS cria volumes HFS+, HFSX, APFS, APFS case-sensitive e FAT32 a partir de uma pasta
#      (acentos, 400 arquivos, hard link, link simbólico, xattr inline e grande, FinderInfo, resource fork, modos,
#      datas, flags); depois de montado, o ditto --hfsCompression acrescenta arquivos comprimidos (decmpfs). O
#      manifesto do que o macOS vê no volume montado (stat, conteúdo, xattrs) é comparado com o que os drivers do
#      mOS leem da mesma imagem (tools/fsoracle.c), crua e convertida em UDZO/UDBZ/ULFO/ULMO.
#   fs_macos_oracle_test.sh <dir-de-saída>
set -eu
[ "$(uname -s)" = Darwin ] || { echo "fs_macos_oracle: pulado (só no macOS)"; exit 0; }
cd "$(dirname "$0")/.."
D=${1:-$(mktemp -d)}
mkdir -p "$D"
S="kernel/fs/apfs.c kernel/fs/blkdev.c kernel/fs/bzip2.c kernel/fs/dfs.c kernel/fs/dmg.c kernel/fs/hfsplus.c kernel/fs/hfsplus_wr.c kernel/fs/inflate.c kernel/fs/lzfse.c kernel/fs/xz.c kernel/fs/fat.c"
gcc -O1 -w -D_FILE_OFFSET_BITS=64 tools/volimg.c -o "$D/volimg"
gcc -O1 -w -D_FILE_OFFSET_BITS=64 -DMOS_HOST_TEST -Ikernel/include -Itools tools/voltest.c $S -o "$D/voltest"
gcc -O1 -g -fsanitize=address,undefined -w -D_FILE_OFFSET_BITS=64 -DMOS_HOST_TEST -Ikernel/include -Itools tools/fsoracle.c $S -o "$D/fsoracle"
export ASAN_OPTIONS=detect_leaks=0
M="python3 -I tools/fs_oracle_manifest.py"
ok=0; falhas=0
pass() { ok=$((ok + 1)); }
fail() { falhas=$((falhas + 1)); echo "FALHA: $*"; }
anexar() { hdiutil attach "$@" 2>/dev/null | awk 'NR==1 {print $1}'; }
soltar() { hdiutil detach "$1" -quiet 2>/dev/null || hdiutil detach "$1" -force -quiet 2>/dev/null || true; }
DEV=
trap '[ -n "$DEV" ] && soltar "$DEV"' EXIT   # erro no meio não deixa imagem anexada

# ---------------------------------------------------------------- 1. o mOS grava, o fsck do macOS confere
"$D/volimg" mkdisk "$D/w.img" 160 fat32:MOSFAT:40 fat16:CARTAO:20 hfs:Mac:30 hfsx:Caixa:30 hfsj:Jornal:30 >/dev/null
"$D/voltest" "$D/w.img" > "$D/voltest.log" 2>&1 || { tail -5 "$D/voltest.log"; fail "voltest"; }
grep -q " 0 falha(s)" "$D/voltest.log" && pass || fail "voltest: $(tail -2 "$D/voltest.log" | head -1)"
DEV=$(anexar -imagekey diskimage-class=CRawDiskImage -nomount "$D/w.img")
[ -n "$DEV" ] || { echo "hdiutil attach falhou (sem permissão para anexar imagens?)"; exit 1; }
for s in 1 2; do
    out=$(fsck_msdos -n "/dev/r${DEV#/dev/}s$s" 2>&1 || true)
    if echo "$out" | grep -qiE "fix\?|error|corrupt|mismatch|unset|lost"; then fail "fsck_msdos s$s:"; echo "$out" | sed 's/^/    /'
    else pass; fi
done
for s in 3 4 5; do
    out=$(fsck_hfs -fn "/dev/r${DEV#/dev/}s$s" 2>&1 || true)
    if echo "$out" | grep -q "appears to be OK"; then pass; else fail "fsck_hfs s$s:"; echo "$out" | sed 's/^/    /'; fi
done
soltar "$DEV"; DEV=
# o que o macOS lê dos volumes gravados pelo mOS (montados só leitura) = o que os drivers do mOS leem de volta.
# A raiz de cada volume fica de fora (o mOS não lista a raiz). No FAT o modo é a máscara da montagem do macOS e a
# hora é local: o voltest grava com o relógio do teste, então o FAT é comparado sem modo e sem mtime.
mkdir -p "$D/wm"
DEV=$(anexar -imagekey diskimage-class=CRawDiskImage -readonly -mountroot "$D/wm" -nobrowse "$D/w.img")
$M gerar "$D/wm" | grep -vE '^[DX] /[^/ ]+ ' > "$D/w_mac.txt"
soltar "$DEV"; DEV=
"$D/fsoracle" "$D/w.img" --com-volume > "$D/w_mos.txt" 2>/dev/null || fail "fsoracle na imagem gravada pelo mOS"
for grupo in "HFS:Mac|Caixa|Jornal:" "FAT:MOSFAT|CARTAO:--sem-modo --sem-mtime"; do
    nome=${grupo%%:*}; resto=${grupo#*:}; vols=${resto%%:*}; opt=${resto#*:}
    grep -E "^[A-Z] /($vols)/" "$D/w_mac.txt" > "$D/w_mac_$nome.txt" || true
    grep -E "^[A-Z] /($vols)/" "$D/w_mos.txt" > "$D/w_mos_$nome.txt" || true
    if [ -s "$D/w_mac_$nome.txt" ] && $M comparar "$D/w_mac_$nome.txt" "$D/w_mos_$nome.txt" $opt > "$D/w_cmp_$nome.txt"; then pass
    else fail "volumes $nome gravados pelo mOS, lidos pelo macOS: $(tail -1 "$D/w_cmp_$nome.txt")"; head -20 "$D/w_cmp_$nome.txt"; fi
    echo "  $nome gravado pelo mOS: $(tail -1 "$D/w_cmp_$nome.txt")"
done

# ---------------------------------------------------------------- 2. o macOS grava, o mOS lê
SRC="$D/origem"
rm -rf "$SRC"; mkdir -p "$SRC/pasta/sub/profunda" "$SRC/Ações e Ícones" "$SRC/oculta"
printf 'olá mundo\n' > "$SRC/Ações e Ícones/coração.txt"
: > "$SRC/vazio"
head -c 3000000 /dev/urandom > "$SRC/grande.bin"
python3 -I -c "open('$SRC/texto.txt','w').write(''.join('linha %d de texto repetitivo para comprimir\n' % i for i in range(200000)))"
echo profundo > "$SRC/pasta/sub/profunda/x.txt"
ln -s pasta/sub/profunda/x.txt "$SRC/link"
ln -s "/caminho/absoluto/que/não existe" "$SRC/link_quebrado"
ln "$SRC/pasta/sub/profunda/x.txt" "$SRC/hardlink.txt"
for i in $(seq 1 400); do echo "$i" > "$SRC/pasta/f$i.txt"; done
printf '#!/bin/sh\necho oi\n' > "$SRC/script.sh"; chmod 755 "$SRC/script.sh"
echo segredo > "$SRC/privado.txt"; chmod 600 "$SRC/privado.txt"
xattr -w com.exemplo.teste valor "$SRC/vazio"
xattr -w com.exemplo.pasta "atributo de pasta" "$SRC/pasta"
python3 -I -c "print('x' * 20000, end='')" > "$D/xgrande"
xattr -w com.exemplo.grande "$(cat "$D/xgrande")" "$SRC/grande.bin"
xattr -wx com.apple.FinderInfo "5445585474747874010000000000000000000000000000000000000000000000" "$SRC/texto.txt" 2>/dev/null || true
printf 'recurso' > "$SRC/com_recurso.txt.rsrc"; echo dados > "$SRC/com_recurso.txt"
xattr -wx com.apple.ResourceFork "$(xxd -p "$SRC/com_recurso.txt.rsrc" | tr -d '\n')" "$SRC/com_recurso.txt"; rm "$SRC/com_recurso.txt.rsrc"
chflags hidden "$SRC/oculta"
touch -t 200102030405.06 "$SRC/vazio" "$SRC/Ações e Ícones/coração.txt"
# nomes difíceis: emoji (par substituto no UTF-16 do HFS+), hangul e japonês (decompostos no HFS+), 255 bytes
mkdir -p "$SRC/nomes"
for n in "emoji 😀🎉.txt" "한국어 파일.txt" "日本語のファイル ガギグ パピプ.txt" "ﬁ ligadura e ñ.txt" "Tiếng Việt, Şğčąő.txt" "$(python3 -I -c "print('n' * 251 + '.txt')")"; do
    echo "$n" > "$SRC/nomes/$n"
done
d="$SRC/fundo"; for i in $(seq 1 30); do d="$d/n$i"; done; mkdir -p "$d"; echo fundo > "$d/arquivo.txt"
# arquivo esparso (buraco no meio) e arquivo fragmentado (gravado em pedaços intercalados com outro)
python3 -I - "$SRC" <<'PY'
import os, sys
src = sys.argv[1]
with open(os.path.join(src, 'esparso.bin'), 'wb') as f:
    f.write(b'inicio'); f.seek(5 << 20); f.write(b'meio'); f.seek(12 << 20); f.write(b'fim')
a = open(os.path.join(src, 'frag_a.bin'), 'wb'); b = open(os.path.join(src, 'frag_b.bin'), 'wb')
for i in range(300):
    a.write(bytes([i % 251]) * 4096); a.flush(); os.fsync(a.fileno())
    b.write(bytes([(i * 7) % 253]) * 4096); b.flush(); os.fsync(b.fileno())
PY

for fs in "HFS+" "HFSX" "APFS" "Case-sensitive APFS" "MS-DOS FAT32"; do
    tag=$(echo "$fs" | tr -cd 'A-Za-z0-9')
    img="$D/r_$tag.dmg"; rm -f "$img"
    mp="$D/mnt_$tag"; mkdir -p "$mp"
    case "$fs" in
    *FAT*)   # FAT não guarda link, hard link nem xattr (o macOS poria AppleDouble ._): volume vazio e cópia sem xattr
        hdiutil create -quiet -fs "$fs" -volname ORIGEM -size 80m "$img" 2>"$D/create_$tag.log" || {
            fail "$fs: hdiutil create: $(tail -1 "$D/create_$tag.log")"; continue; }
        DEV=$(anexar "$img" -mountpoint "$mp" -nobrowse)
        (cd "$SRC" && find . -type d ! -name . -exec mkdir -p "$mp/{}" \; && find . -type f -exec cp -X {} "$mp/{}" \;)
        xattr -w com.exemplo.teste valor "$mp/vazio"; xattr -w com.exemplo.pasta "atributo de pasta" "$mp/pasta"
        xattr -w com.exemplo.grande "$(cat "$D/xgrande")" "$mp/grande.bin"
        xattr -wx com.apple.FinderInfo "5445585474747874010000000000000000000000000000000000000000000000" "$mp/texto.txt"
        chflags hidden "$mp/oculta"; chflags uchg "$mp/privado.txt" ;;
    *)
        hdiutil create -quiet -srcfolder "$SRC" -fs "$fs" -volname Origem -format UDRW -size 80m "$img" 2>"$D/create_$tag.log" || {
            fail "$fs: hdiutil create: $(tail -1 "$D/create_$tag.log")"; continue; }
        DEV=$(anexar "$img" -mountpoint "$mp" -nobrowse) ;;
    esac
    case "$fs" in *FAT*) ;; *)   # decmpfs: só HFS+/APFS
        ditto --hfsCompression "$SRC/texto.txt" "$mp/comprimido.txt"
        ditto --hfsCompression "$SRC/script.sh" "$mp/comprimido_pequeno.sh"
        ditto --hfsCompression "$SRC/grande.bin" "$mp/comprimido_aleatorio.bin"
        case "$fs" in *APFS*) cp -c "$mp/texto.txt" "$mp/clone.txt" && echo mudou >> "$mp/clone.txt" ;; esac ;;   # clone do APFS (extents compartilhados) alterado depois
    esac
    $M gerar "$mp" > "$D/mac_$tag.txt"
    soltar "$DEV"; DEV=
    for fmt in RAW UDZO UDBZ ULFO ULMO; do
        f="$img"
        if [ $fmt != RAW ]; then
            f="$D/r_${tag}_$fmt.dmg"; rm -f "$f"
            hdiutil convert -quiet "$img" -format $fmt -o "$f" 2>/dev/null || { fail "$fs: convert $fmt"; continue; }
        fi
        "$D/fsoracle" "$f" > "$D/mos_${tag}_$fmt.txt" 2>"$D/mos_${tag}_$fmt.err" || true
        opt=; case "$fs" in *FAT*) opt=--sem-modo ;; esac
        if $M comparar "$D/mac_$tag.txt" "$D/mos_${tag}_$fmt.txt" $opt > "$D/cmp_${tag}_$fmt.txt"; then pass
        else fail "$fs ($fmt): $(tail -1 "$D/cmp_${tag}_$fmt.txt")"; head -40 "$D/cmp_${tag}_$fmt.txt"; fi
        [ $fmt = RAW ] && grep -c . "$D/mac_$tag.txt" | sed "s/^/  $fs: /;s/$/ entradas no manifesto do macOS/"
    done
done
echo "fs_macos_oracle: $ok ok, $falhas falha(s)"
[ $falhas = 0 ]
