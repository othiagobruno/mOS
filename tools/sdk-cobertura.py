#!/usr/bin/env python3
"""Cobertura do mOS contra a API do macOS, framework por framework (docs/compat-geral.md).

Mede o que todo app enxerga, sem olhar para nenhum app em particular:

  1. Lê os .tbd do MacOSX.sdk (só a lista de nomes exportados de cada framework/dylib, sem código).
     Conta os símbolos C/Swift e as classes ObjC exportados para x86_64-macos.
  2. Lê os exports do build/libSystem.mos (ELF) e, com --disco, dos dylibs Mach-O reais do mOS
     (libc++, libswift*, frameworks de userland/frameworks...). Dylib com o marcador de stub fica de fora.
  3. Marca como "vazio" o nome que só existe como corpo vazio em sys_zerados.c / swiftui_imports.c
     (a mesma regra do tools/meta/placar.py).
  4. Com --apps (pastas ou .zip com bundles), pesa cada ausente por quantos binários distintos o importam:
     é a lista de prioridade geral. Os apps só dão o peso; nada é medido "por app".

O que NÃO mede: se a implementação está certa, nem métodos ObjC (o .tbd lista classes, não seletores).
Um nome exportado é "presente", não "funciona".

Uso:
  python3 tools/sdk-cobertura.py [--sdk DIR] [--libsystem build/libSystem.mos] [--disco DIR ...]
                                 [--apps DIR|ZIP ...] [--saida docs/compat-cobertura.md] [--json X]
"""
import argparse
import collections
import io
import importlib.util
import json
import os
import re
import struct
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
_spec = importlib.util.spec_from_file_location("macho_alias", os.path.join(ROOT, "tools", "macho-alias.py"))
_ma = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_ma)
STUB_MARK = b"STUB mOS libswift"
STUB_FONTES = ("userland/libsystem/sys_zerados.c", "userland/libsystem/swiftui_imports.c")
ALVO = "x86_64-macos"

# ---------------------------------------------------------------- .tbd (TAPI v4, YAML)

_ITEM = re.compile(r"'((?:[^']|'')*)'|([^,\s\[\]]+)")
_LISTA = re.compile(r"([a-z][a-z-]*):\s*\[(.*?)\]", re.S)


def _itens(txt):
    out = []
    for m in _ITEM.finditer(txt):
        out.append(m.group(1).replace("''", "'") if m.group(1) is not None else m.group(2))
    return out


def ler_tbd(caminho, alvo=ALVO):
    """Devolve (install_name, conjunto de nomes Mach-O exportados para o alvo)."""
    txt = open(caminho, encoding="utf-8", errors="replace").read()
    nomes, install = set(), None
    # um .tbd pode ter vários documentos (--- ... ...); cada um é uma imagem
    for doc in re.split(r"^--- ", txt, flags=re.M):
        m = re.search(r"^install-name:\s*'?([^'\n]+)'?", doc, re.M)
        if not m:
            continue
        if install is None:
            install = m.group(1).strip()
        elif m.group(1).strip() != install:
            continue   # sub-documento de outra imagem (re-export inline): o dono é o próprio .tbd dele
        sec = re.search(r"^exports:\n(.*?)(?=^\S|\Z)", doc, re.M | re.S)
        if not sec:
            continue
        for item in re.split(r"^\s*- targets:", sec.group(1), flags=re.M)[1:]:
            alvos = _itens(item[: item.index("]") + 1]) if "]" in item else []
            if alvo not in alvos:
                continue
            for chave, corpo in _LISTA.findall(item):
                for n in _itens(corpo):
                    if n.startswith("$ld$"):
                        continue
                    if chave in ("symbols", "weak-symbols", "thread-local-symbols"):
                        nomes.add(n)
                    elif chave == "objc-classes":
                        nomes.add("_OBJC_CLASS_$_" + n)
    return install, nomes


def tbds_do_sdk(sdk):
    vistos = set()
    for base in ("System/Library/Frameworks", "usr/lib"):
        raiz = os.path.join(sdk, base)
        for dp, dn, fn in os.walk(raiz):
            dn.sort()
            for n in sorted(fn):
                if n.endswith(".tbd"):
                    real = os.path.realpath(os.path.join(dp, n))
                    if real not in vistos:   # o mesmo .tbd por Versions/Current e pelo link do topo
                        vistos.add(real)
                        yield real


def nome_curto(install):
    b = os.path.basename(install)
    m = re.search(r"/([^/]+)\.framework/", install)
    if m and "/Frameworks/" in install[install.find(".framework/") :]:
        # subframework: ApplicationServices.framework/.../Frameworks/HIServices.framework
        return re.findall(r"([^/]+)\.framework/", install)[-1]
    return m.group(1) if m else b


# ---------------------------------------------------------------- binários do mOS


def elf_exports(dados):
    """Nomes globais definidos do ELF, na forma Mach-O (com '_' na frente) e crua."""
    e = dados
    if e[:4] != b"\x7fELF" or e[4] != 2:
        return set()
    shoff, = struct.unpack_from("<Q", e, 40)
    shes, shn = struct.unpack_from("<HH", e, 58)
    out = set()
    for i in range(shn):
        sh = shoff + i * shes
        typ, = struct.unpack_from("<I", e, sh + 4)
        if typ not in (2, 11):
            continue
        off, size = struct.unpack_from("<QQ", e, sh + 24)
        link, = struct.unpack_from("<I", e, sh + 40)
        es, = struct.unpack_from("<Q", e, sh + 56)
        strsh = shoff + link * shes
        stroff, strsz = struct.unpack_from("<QQ", e, strsh + 24)
        for k in range(size // es):
            s = off + k * es
            noff, info, _o, shndx = struct.unpack_from("<IBBH", e, s)
            bind, ty = info >> 4, info & 15
            if bind not in (1, 2) or not shndx or ty > 2:
                continue
            fim = e.index(b"\0", stroff + noff)
            nm = e[stroff + noff : fim].decode("utf-8", "replace")
            out.add("_" + nm)
            out.add(nm)   # nomes sem '_' no Mach-O também (dyld_stub_binder), como o machocheck
    return out


MAGIAS_MACHO = (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xca\xfe\xba\xbf")
CPU_X64, CPU_A64 = 0x01000007, 0x0100000C


def fatias(dados):
    """[(cpu, bytes)] de um Mach-O fino ou universal."""
    mg = dados[:4]
    if mg in (b"\xca\xfe\xba\xbe", b"\xca\xfe\xba\xbf"):
        n, = struct.unpack_from(">I", dados, 4)
        larga = mg == b"\xca\xfe\xba\xbf"
        out = []
        for i in range(min(n, 32)):
            if larga:
                cpu, _s, off, size = struct.unpack_from(">IIQQ", dados, 8 + i * 32)
            else:
                cpu, _s, off, size = struct.unpack_from(">IIII", dados, 8 + i * 20)
            out.append((cpu, dados[off : off + size]))
        return out
    if mg == b"\xcf\xfa\xed\xfe":
        cpu, = struct.unpack_from("<I", dados, 4)
        return [(cpu, dados)]
    return []


def macho_simbolos(m):
    """(definidos externos, indefinidos) do LC_SYMTAB de uma fatia Mach-O 64."""
    ncmds, = struct.unpack_from("<I", m, 16)
    p = 32
    defs, und = set(), set()
    for _ in range(ncmds):
        cmd, csz = struct.unpack_from("<II", m, p)
        if cmd == 0x2:   # LC_SYMTAB
            symoff, nsyms, stroff, strsize = struct.unpack_from("<IIII", m, p + 8)
            for k in range(nsyms):
                strx, ntype, _sect, _desc, _val = struct.unpack_from("<IBBHQ", m, symoff + k * 16)
                if ntype & 0xE0:          # N_STAB
                    continue
                if not ntype & 0x01:      # N_EXT
                    continue
                fim = m.find(b"\0", stroff + strx)
                nm = m[stroff + strx : fim].decode("utf-8", "replace")
                if (ntype & 0x0E) == 0x0:
                    und.add(nm)
                else:
                    defs.add(nm)
        p += csz
    return defs, und


def fatia_preferida(dados):
    fs = dict(fatias(dados))
    if CPU_X64 in fs:
        return fs[CPU_X64]
    return fs.get(CPU_A64)


def macho_exports(m):
    """Nomes que image_export do kernel consulta, inclusive apelidos ausentes de LC_SYMTAB."""
    ncmds, = struct.unpack_from("<I", m, 16)
    p = 32
    for _ in range(ncmds):
        cmd, csz = struct.unpack_from("<II", m, p)
        if cmd in (_ma.LC_DYLD_INFO, _ma.LC_DYLD_INFO_ONLY, _ma.LC_DYLD_EXPORTS_TRIE):
            campo = 8 if cmd == _ma.LC_DYLD_EXPORTS_TRIE else 40
            inicio, tamanho = struct.unpack_from("<II", m, p + campo)
            if tamanho:
                trie = _ma.ler_trie(m[inicio:inicio + tamanho])
                return {nome.decode("utf-8", "replace") for nome in trie}
        p += csz
    return set()


def exports_disco(pastas):
    out, usados, pulados = set(), [], []
    for raiz in pastas:
        for dp, _dn, fn in os.walk(raiz):
            for n in fn:
                p = os.path.join(dp, n)
                if os.path.islink(p) or not os.path.isfile(p) or os.path.getsize(p) < 32:
                    continue
                with open(p, "rb") as f:
                    if f.read(4) not in MAGIAS_MACHO:
                        continue
                dados = open(p, "rb").read()
                # O denominador do SDK é x86_64. Um stub arm64 não invalida a outra fatia.
                m = dict(fatias(dados)).get(CPU_X64)
                if m is None:
                    continue
                if STUB_MARK in m:
                    pulados.append(p)
                    continue
                if struct.unpack_from("<I", m, 12)[0] not in (6, 8):   # MH_DYLIB, MH_BUNDLE
                    continue
                out |= macho_exports(m)
                usados.append(p)
    return out, usados, pulados


def stubs_vazios():
    rx = re.compile(r"^\s*(?:void|int|long)\s*\*?\s*([A-Za-z_$][\w$.]*)\s*(?:\(void\)\s*\{\s*\}|;|=\s*0\s*;)\s*$")
    nomes = set()
    for rel in STUB_FONTES:
        p = os.path.join(ROOT, rel)
        if os.path.exists(p):
            for linha in open(p, encoding="utf-8"):
                m = rx.match(linha)
                if m:
                    nomes.add("_" + m.group(1))
    return nomes


# ---------------------------------------------------------------- peso pelos apps


def binarios_dos_apps(fontes):
    """Gera (rótulo, bytes) de cada Mach-O em pastas ou .zip."""
    for f in fontes:
        if f.endswith(".zip") and os.path.isfile(f):
            with zipfile.ZipFile(f) as z:
                for info in z.infolist():
                    if info.is_dir() or info.file_size < 4096:
                        continue
                    # symlink gravado no zip (atributo Unix 0o120000): é texto, não binário
                    if (info.external_attr >> 16) & 0o170000 == 0o120000:
                        continue
                    with z.open(info) as h:
                        if h.read(4) not in MAGIAS_MACHO:
                            continue
                    yield os.path.basename(f) + ":" + info.filename, z.read(info)
        else:
            for dp, _dn, fn in os.walk(f):
                for n in fn:
                    p = os.path.join(dp, n)
                    if os.path.islink(p) or not os.path.isfile(p) or os.path.getsize(p) < 4096:
                        continue
                    with open(p, "rb") as h:
                        if h.read(4) not in MAGIAS_MACHO:
                            continue
                    yield p, open(p, "rb").read()


def pesos(fontes):
    """símbolo -> nº de binários distintos (por conteúdo da fatia) que o importam; e o nº de binários."""
    vistos, conta = set(), collections.Counter()
    for _rot, dados in binarios_dos_apps(fontes):
        m = fatia_preferida(dados)
        if m is None:
            continue
        h = hash(m[:65536]) ^ len(m)
        if h in vistos:
            continue
        vistos.add(h)
        try:
            _d, u = macho_simbolos(m)
        except struct.error:
            continue
        conta.update(u)
    return conta, len(vistos)


# ---------------------------------------------------------------- relatório


def eh_swift(n):
    return n.startswith(("_$s", "_$S", "_$e", "__T"))


def variante(n):
    i = n.find("$", 1)
    return n[:i] if i > 0 and not n.startswith("_$s") and not n.startswith("$") and "OBJC_" not in n else n


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", default=None)
    ap.add_argument("--libsystem", default=os.path.join(ROOT, "build", "libSystem.mos"))
    ap.add_argument("--disco", action="append", default=[], help="pasta com dylibs Mach-O reais do mOS")
    ap.add_argument("--apps", action="append", default=[], help="pasta ou .zip de bundles (só para o peso)")
    ap.add_argument("--saida", default=None, help="markdown do placar")
    ap.add_argument("--json", default=None)
    ap.add_argument("--top", type=int, default=60)
    ap.add_argument("--nota", action="append", default=[], help="linha a mais no cabeçalho (onde e com o quê mediu)")
    a = ap.parse_args()

    sdk = a.sdk or os.environ.get("MOS_SDK")
    if not sdk:
        try:
            sdk = subprocess.check_output(["xcrun", "--sdk", "macosx", "--show-sdk-path"], text=True).strip()
        except (OSError, subprocess.CalledProcessError):
            sys.exit("sem SDK: passe --sdk ou MOS_SDK (pasta MacOSX.sdk)")
    sdk_ver = os.path.basename(os.path.realpath(sdk))
    try:
        sdk_ver = "macOS %s SDK" % json.load(open(os.path.join(sdk, "SDKSettings.json")))["Version"]
    except (OSError, ValueError, KeyError):
        pass

    mos = elf_exports(open(a.libsystem, "rb").read())
    n_libsys = len(mos) // 2   # cada nome entra nas duas formas (com e sem '_')
    disco, usados, pulados = exports_disco(a.disco)
    mos |= disco
    vazios = stubs_vazios()

    peso, n_bins = pesos(a.apps) if a.apps else (collections.Counter(), 0)

    fws = []
    ausentes_global = collections.Counter()
    dono = {}
    installs = set()
    for tbd in tbds_do_sdk(sdk):
        install, nomes = ler_tbd(tbd)
        if not install or not nomes or install in installs or "/introspection/" in install:
            continue   # introspection = cópia instrumentada da mesma dylib: contaria duas vezes
        installs.add(install)
        pres = {n for n in nomes if n in mos or variante(n) in mos}
        vaz = {n for n in pres if n in vazios}
        aus = nomes - pres
        sw = {n for n in nomes if eh_swift(n)}
        cls = [n for n in nomes if n.startswith("_OBJC_CLASS_$_")]
        cls_pres = [n for n in cls if n in pres]
        fws.append({
            "framework": nome_curto(install), "install": install,
            "total": len(nomes), "presentes": len(pres) - len(vaz), "vazios": len(vaz),
            "swift": len(sw), "swift_presentes": len(sw & (pres - vaz)),
            "classes": len(cls), "classes_presentes": len(cls_pres),
            "usados_pelos_apps": sum(1 for n in nomes if peso[n]),
            "usados_presentes": sum(1 for n in pres - vaz if peso[n]),
        })
        for n in aus | vaz:
            dono.setdefault(n, nome_curto(install))
            if peso[n]:
                ausentes_global[n] = peso[n]

    tot = sum(f["total"] for f in fws)
    pres = sum(f["presentes"] for f in fws)
    vaz = sum(f["vazios"] for f in fws)
    sw_tot = sum(f["swift"] for f in fws)
    sw_pres = sum(f["swift_presentes"] for f in fws)
    usados_tot = sum(f["usados_pelos_apps"] for f in fws)
    usados_pres = sum(f["usados_presentes"] for f in fws)

    def pct(x, y):
        return "%.1f%%" % (100.0 * x / y) if y else "—"

    L = ["# Placar de cobertura da API do macOS",
         "",
         "Gerado por `tools/sdk-cobertura.py` (ver [compat-geral.md](compat-geral.md)). Não edite à mão.",
         "",
         "- SDK: `%s`, alvo `%s`, %d imagens (.tbd) com exports" % (sdk_ver, ALVO, len(fws)),
         "- mOS: `libSystem.mos` (%d nomes) + %d dylibs reais do disco (%d com marcador de stub, fora)"
         % (n_libsys, len(usados), len(pulados)),
         "- **Presente** = o nome está exportado no mOS. Não quer dizer que a implementação está certa nem completa.",
         "- **Vazio** = exportado só como corpo vazio em `sys_zerados.c`/`swiftui_imports.c`: conta como ausente.",
         "- Classes ObjC contam a classe, não os métodos.",
         ] + (["- O corpus usa a fatia x86_64 quando disponível e arm64 nos demais binários. "
               "A comparação verifica nomes exportados em x86_64."] if a.apps else []) + ["- " + x for x in a.nota] + [
         "",
         "## Total",
         "",
         "| Medida | Presentes | Total | % |",
         "|---|---:|---:|---:|",
         "| Toda a API x86_64 do SDK | %d | %d | %s |" % (pres, tot, pct(pres, tot)),
         "| ... só C e ObjC | %d | %d | %s |" % (pres - sw_pres, tot - sw_tot, pct(pres - sw_pres, tot - sw_tot)),
         "| ... só Swift | %d | %d | %s |" % (sw_pres, sw_tot, pct(sw_pres, sw_tot)),
         ]
    if n_bins:
        L.append("| Só o que os %d binários do corpus importam | %d | %d | %s |"
                 % (n_bins, usados_pres, usados_tot, pct(usados_pres, usados_tot)))
    L += ["", "Stubs vazios alcançados pela API do SDK: %d." % vaz, ""]

    L += ["## Por framework", "",
          "Ordenado pelo que o corpus usa e falta; depois pelo tamanho da API.", "",
          "| Framework | Presentes | Total | % | C/ObjC | Swift | Classes ObjC | Corpus (presentes/usados) |",
          "|---|---:|---:|---:|---:|---:|---:|---:|"]
    fws.sort(key=lambda f: (-(f["usados_pelos_apps"] - f["usados_presentes"]), -f["total"]))
    curtos = collections.Counter(f["framework"] for f in fws)
    for f in fws:
        if curtos[f["framework"]] > 1:   # mesmo nome em dois caminhos (ex.: /usr/lib/system e /usr/lib/system/introspection)
            f["framework"] = f["install"]
    for f in fws:
        if f["total"] < 5 and not f["usados_pelos_apps"]:
            continue
        L.append("| %s | %d | %d | %s | %s | %s | %d/%d | %s |" % (
            f["framework"], f["presentes"], f["total"], pct(f["presentes"], f["total"]),
            pct(f["presentes"] - f["swift_presentes"], f["total"] - f["swift"]),
            pct(f["swift_presentes"], f["swift"]),
            f["classes_presentes"], f["classes"],
            "%d/%d" % (f["usados_presentes"], f["usados_pelos_apps"]) if f["usados_pelos_apps"] else "—"))

    if ausentes_global:
        L += ["", "## Prioridade: ausentes mais importados pelo corpus", "",
              "| Símbolo | Framework | Binários que importam |", "|---|---|---:|"]
        for n, c in ausentes_global.most_common(a.top):
            L.append("| `%s` | %s | %d |" % (n.replace("|", "\\|"), dono.get(n, "?"), c))

    texto = "\n".join(L) + "\n"
    if a.saida:
        open(a.saida, "w", encoding="utf-8").write(texto)
        print("placar:", a.saida)
    else:
        sys.stdout.write(texto)
    if a.json:
        json.dump({"sdk": sdk_ver, "frameworks": fws,
                   "prioridade": ausentes_global.most_common(1000)}, open(a.json, "w"), indent=1)
    print("API do SDK: %d/%d presentes (%s); corpus: %d/%d (%s)" % (
        pres, tot, pct(pres, tot), usados_pres, usados_tot, pct(usados_pres, usados_tot)), file=sys.stderr)


if __name__ == "__main__":
    main()
