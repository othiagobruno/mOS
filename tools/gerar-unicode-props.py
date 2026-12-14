#!/usr/bin/env python3
"""Gera kernel/web/js_uniprops.inc: as propriedades Unicode que a regex da Brisa aceita em \\p{...} e \\P{...}
(ECMA-262 22.2.2.9, tabelas 67 a 69).

Entrada: os arquivos do Unicode Character Database (licença Unicode v3, permissiva), baixados de
https://www.unicode.org/Public/<versão>/ucd/ para uma pasta:
  extracted/DerivedGeneralCategory.txt, PropList.txt, DerivedCoreProperties.txt, Scripts.txt, ScriptExtensions.txt,
  PropertyValueAliases.txt, emoji/emoji-data.txt, extracted/DerivedBinaryProperties.txt, DerivedNormalizationProps.txt
(os nomes podem estar todos na mesma pasta, sem as subpastas).

Uso: python3 tools/gerar-unicode-props.py <pasta-do-ucd> [kernel/web/js_uniprops.inc]
"""
import os
import re
import sys

MAXCP = 0x10FFFF

# Tabela 68 da ECMA-262: propriedades binárias aceitas e os apelidos
BINARIAS = [
    ("ASCII", []), ("ASCII_Hex_Digit", ["AHex"]), ("Alphabetic", ["Alpha"]), ("Any", []), ("Assigned", []),
    ("Bidi_Control", ["Bidi_C"]), ("Bidi_Mirrored", ["Bidi_M"]), ("Case_Ignorable", ["CI"]), ("Cased", []),
    ("Changes_When_Casefolded", ["CWCF"]), ("Changes_When_Casemapped", ["CWCM"]),
    ("Changes_When_Lowercased", ["CWL"]), ("Changes_When_NFKC_Casefolded", ["CWKCF"]),
    ("Changes_When_Titlecased", ["CWT"]), ("Changes_When_Uppercased", ["CWU"]), ("Dash", []),
    ("Default_Ignorable_Code_Point", ["DI"]), ("Deprecated", ["Dep"]), ("Diacritic", ["Dia"]), ("Emoji", []),
    ("Emoji_Component", ["EComp"]), ("Emoji_Modifier", ["EMod"]), ("Emoji_Modifier_Base", ["EBase"]),
    ("Emoji_Presentation", ["EPres"]), ("Extended_Pictographic", ["ExtPict"]), ("Extender", ["Ext"]),
    ("Grapheme_Base", ["Gr_Base"]), ("Grapheme_Extend", ["Gr_Ext"]), ("Hex_Digit", ["Hex"]),
    ("IDS_Binary_Operator", ["IDSB"]), ("IDS_Trinary_Operator", ["IDST"]), ("ID_Continue", ["IDC"]),
    ("ID_Start", ["IDS"]), ("Ideographic", ["Ideo"]), ("Join_Control", ["Join_C"]),
    ("Logical_Order_Exception", ["LOE"]), ("Lowercase", ["Lower"]), ("Math", []),
    ("Noncharacter_Code_Point", ["NChar"]), ("Pattern_Syntax", ["Pat_Syn"]), ("Pattern_White_Space", ["Pat_WS"]),
    ("Quotation_Mark", ["QMark"]), ("Radical", []), ("Regional_Indicator", ["RI"]), ("Sentence_Terminal", ["STerm"]),
    ("Soft_Dotted", ["SD"]), ("Terminal_Punctuation", ["Term"]), ("Unified_Ideograph", ["UIdeo"]),
    ("Uppercase", ["Upper"]), ("Variation_Selector", ["VS"]), ("White_Space", ["space"]),
    ("XID_Continue", ["XIDC"]), ("XID_Start", ["XIDS"]),
]

GRUPOS_GC = {
    "L": ["Lu", "Ll", "Lt", "Lm", "Lo"], "LC": ["Lu", "Ll", "Lt"], "M": ["Mn", "Mc", "Me"], "N": ["Nd", "Nl", "No"],
    "P": ["Pc", "Pd", "Ps", "Pe", "Pi", "Pf", "Po"], "S": ["Sm", "Sc", "Sk", "So"], "Z": ["Zs", "Zl", "Zp"],
    "C": ["Cc", "Cf", "Cs", "Co", "Cn"],
}


def achar(pasta, nome):
    for sub in ("", "extracted", "emoji"):
        p = os.path.join(pasta, sub, nome)
        if os.path.exists(p):
            return p
    sys.exit(f"falta {nome} em {pasta}")


def ler(pasta, nome):
    """[(lo, hi, [campos...])] de um arquivo do UCD"""
    out = []
    for linha in open(achar(pasta, nome), encoding="utf-8"):
        linha = linha.split("#", 1)[0].strip()
        if not linha:
            continue
        campos = [c.strip() for c in linha.split(";")]
        r = campos[0]
        if ".." in r:
            a, b = r.split("..")
            lo, hi = int(a, 16), int(b, 16)
        else:
            lo = hi = int(r, 16)
        out.append((lo, hi, campos[1:]))
    return out


def normaliza(rs):
    rs = sorted(rs)
    out = []
    for lo, hi in rs:
        if out and lo <= out[-1][1] + 1:
            if hi > out[-1][1]:
                out[-1][1] = hi
        else:
            out.append([lo, hi])
    return [tuple(x) for x in out]


def complemento(rs):
    out, prev = [], 0
    for lo, hi in rs:
        if lo > prev:
            out.append((prev, lo - 1))
        prev = hi + 1
    if prev <= MAXCP:
        out.append((prev, MAXCP))
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    pasta = sys.argv[1]
    saida = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "kernel", "web", "js_uniprops.inc")
    versao = "?"
    for linha in open(achar(pasta, "Scripts.txt"), encoding="utf-8"):
        m = re.match(r"# Scripts-(\S+)\.txt", linha)
        if m:
            versao = m.group(1)
            break

    conjuntos = {}   # nome canônico -> faixas
    gc = {}
    for lo, hi, c in ler(pasta, "DerivedGeneralCategory.txt"):
        gc.setdefault(c[0], []).append((lo, hi))
    for k in gc:
        gc[k] = normaliza(gc[k])
    for g, membros in GRUPOS_GC.items():
        gc[g] = normaliza([r for m in membros for r in gc.get(m, [])])

    binp = {}
    for arq in ("PropList.txt", "DerivedCoreProperties.txt", "emoji-data.txt", "DerivedBinaryProperties.txt",
                "DerivedNormalizationProps.txt"):
        for lo, hi, c in ler(pasta, arq):
            if len(c) == 1:      # as propriedades com valor (InCB...) ficam de fora
                binp.setdefault(c[0], []).append((lo, hi))
    binp["ASCII"] = [(0, 0x7F)]
    binp["Any"] = [(0, MAXCP)]
    binp["Assigned"] = complemento(gc["Cn"])

    # apelidos de gc e de script
    gc_apelidos, sc_apelidos = {}, {}
    for linha in open(achar(pasta, "PropertyValueAliases.txt"), encoding="utf-8"):
        linha = linha.split("#", 1)[0].strip()
        if not linha:
            continue
        c = [x.strip() for x in linha.split(";")]
        if c[0] == "gc":
            gc_apelidos[c[1]] = [x for x in c[1:] if x]
        elif c[0] == "sc":
            sc_apelidos[c[1]] = [x for x in c[1:] if x]

    sc_curto = {}                         # nome longo -> curto
    for curto, nomes in sc_apelidos.items():
        for n in nomes:
            sc_curto[n] = curto
    sc = {}
    cp_sc = {}
    for lo, hi, c in ler(pasta, "Scripts.txt"):
        k = sc_curto.get(c[0], c[0])
        sc.setdefault(k, []).append((lo, hi))
    for k in sc:
        sc[k] = normaliza(sc[k])
    # Script_Extensions: quem tem entrada em ScriptExtensions.txt usa a lista dela; o resto, o próprio script
    scx_explicito = []
    for lo, hi, c in ler(pasta, "ScriptExtensions.txt"):
        scx_explicito.append((lo, hi, c[0].split()))
    tira = normaliza([(lo, hi) for lo, hi, _ in scx_explicito])
    scx = {}
    for k, rs in sc.items():
        # rs menos as faixas com extensão explícita
        out = []
        for lo, hi in rs:
            pedacos = [(lo, hi)]
            for tlo, thi in tira:
                novo = []
                for a, b in pedacos:
                    if thi < a or tlo > b:
                        novo.append((a, b))
                    else:
                        if a < tlo:
                            novo.append((a, tlo - 1))
                        if b > thi:
                            novo.append((thi + 1, b))
                pedacos = novo
            out += pedacos
        scx[k] = out
    for lo, hi, lista in scx_explicito:
        for k in lista:
            scx.setdefault(k, []).append((lo, hi))
    for k in scx:
        scx[k] = normaliza(scx[k])
    # Script=Unknown (Zzzz): o que nenhum script cobre (sem atribuição, uso privado, substitutos)
    tudo = normaliza([r for rs in sc.values() for r in rs])
    sc["Zzzz"] = complemento(tudo)
    scx["Zzzz"] = sc["Zzzz"]

    # monta as tabelas: cada conjunto vira (offset, n) no vetor de faixas; os nomes apontam para o conjunto
    faixas = []
    sets = []                             # (off, n)
    idx_de = {}

    def varint(v):
        while v >= 0x80:
            faixas.append((v & 0x7F) | 0x80)
            v >>= 7
        faixas.append(v)

    def add_set(chave, rs):
        """cada faixa vira dois varints: distância desde o fim da anterior (+1) e largura (hi - lo)"""
        if chave in idx_de:
            return idx_de[chave]
        idx_de[chave] = len(sets)
        sets.append((len(faixas), len(rs)))
        prev = 0
        for lo, hi in rs:
            varint(lo - prev)
            varint(hi - lo)
            prev = hi + 1
        return idx_de[chave]

    nomes = []                            # (tipo, nome, set)  tipo 0 = sozinho, 1 = gc=, 2 = sc=, 3 = scx=
    for k in sorted(gc):
        si = add_set(("gc", k), gc[k])
        apelidos = gc_apelidos.get(k, [k])
        for n in apelidos:
            nomes.append((0, n, si))
            nomes.append((1, n, si))
    for canon, apel in BINARIAS:
        if canon not in binp:
            sys.exit(f"propriedade binária {canon} não encontrada no UCD")
        si = add_set(("bin", canon), normaliza(binp[canon]))
        for n in [canon] + apel:
            nomes.append((0, n, si))
    for k in sorted(sc):
        si = add_set(("sc", k), sc[k])
        xi = add_set(("scx", k), scx.get(k, sc[k]))
        for n in sc_apelidos.get(k, [k]):
            nomes.append((2, n, si))
            nomes.append((3, n, xi))
    # scripts sem nenhum code point próprio que só aparecem em extensões (raro): ignora
    nomes.sort(key=lambda t: (t[0], t[1]))

    with open(saida, "w", encoding="utf-8") as f:
        f.write(f"/* Gerado por tools/gerar-unicode-props.py a partir do Unicode Character Database {versao}\n")
        f.write(" * (licença Unicode v3). Não edite à mão. */\n\n")
        f.write(f"#define UP_UNICODE_VERSAO \"{versao}\"\n\n")
        f.write("/* faixas em varint (7 bits por byte, bit alto = continua): início - (fim anterior + 1), depois hi - lo */\n")
        f.write("static const u8 up_dados[] = {\n")
        for i in range(0, len(faixas), 24):
            f.write("    " + ",".join(str(x) for x in faixas[i:i + 24]) + ",\n")
        f.write("};\n\n")
        f.write("static const struct { u32 off; u16 n; } up_sets[] = {\n")
        for i in range(0, len(sets), 8):
            f.write("    " + " ".join(f"{{{o},{n}}}," for o, n in sets[i:i + 8]) + "\n")
        f.write("};\n\n")
        f.write("/* tipo 0: \\p{Nome} (categoria geral ou propriedade binária); 1: gc=; 2: sc=; 3: scx= */\n")
        f.write("static const struct { u8 tipo; u16 set; const char *nome; } up_nomes[] = {\n")
        for t, n, s in nomes:
            f.write(f"    {{{t},{s},\"{n}\"}},\n")
        f.write("};\n")
    print(f"{saida}: Unicode {versao}, {len(sets)} conjuntos, {sum(n for _, n in sets)} faixas, {len(nomes)} nomes, "
          f"{len(faixas) // 1024} KiB de dados")


if __name__ == "__main__":
    main()
