#!/usr/bin/env python3
"""Gera kernel/web/js_intl_nomes.inc: nomes de regiões, idiomas e escritas em inglês e português para o
Intl.DisplayNames do motor JS (kernel/web/js_intl.c).

Os dados vêm do CLDR (Unicode CLDR, licença Unicode v3), pelo repositório cldr-json:
  cldr-localenames-full/main/{en,pt}/{territories,languages,scripts}.json

Uso: tools/gerar-cldr-nomes.py <pasta com terr_en.json ...> [saída]
A pasta precisa de terr_en.json, terr_pt.json, lang_en.json, lang_pt.json, scr_en.json e scr_pt.json
(baixados de https://raw.githubusercontent.com/unicode-org/cldr-json/main/cldr-json/).
"""
import json
import os
import sys


def carrega(pasta, nome, lingua, chave):
    with open(os.path.join(pasta, f"{nome}_{lingua}.json"), encoding="utf-8") as f:
        d = json.load(f)
    return d["main"][lingua]["localeDisplayNames"][chave]


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def nome_pt(k, en, pt, reg_pt):
    """nome em português; um idioma composto que o CLDR pt não traz (pt-BR, en-GB) vira "idioma (região)",
    como o navegador monta (languageDisplay dialect com o padrão de nome de localidade)"""
    if k in pt:
        return pt[k]
    base, _, reg = k.partition("-")
    if reg and base in pt and reg in reg_pt:
        return f"{pt[base]} ({reg_pt[reg]})"
    return en[k]


def tabela(nome, en, pt, filtro, reg_pt):
    linhas = [f"static const name_t {nome}[] = {{"]
    n = 0
    for k in sorted(en):
        if "-alt-" in k or not filtro(k):
            continue
        linhas.append(f"    {{{c_str(k)}, {c_str(en[k])}, {c_str(nome_pt(k, en, pt, reg_pt))}}},")
        n += 1
    linhas.append("};")
    return "\n".join(linhas), n


def main():
    pasta = sys.argv[1]
    saida = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "kernel", "web", "js_intl_nomes.inc")
    reg_en, reg_pt = carrega(pasta, "terr", "en", "territories"), carrega(pasta, "terr", "pt", "territories")
    lang_en, lang_pt = carrega(pasta, "lang", "en", "languages"), carrega(pasta, "lang", "pt", "languages")
    scr_en, scr_pt = carrega(pasta, "scr", "en", "scripts"), carrega(pasta, "scr", "pt", "scripts")
    partes = [
        "/* gerado por tools/gerar-cldr-nomes.py a partir do Unicode CLDR (cldr-json, licença Unicode v3): não editar */",
    ]
    total = []
    for nome, en, pt, filtro in (
        ("DN_REG", reg_en, reg_pt, lambda k: k.isalpha() and k.isupper() or k.isdigit()),
        ("DN_LANG", lang_en, lang_pt, lambda k: True),
        ("DN_SCR", scr_en, scr_pt, lambda k: len(k) == 4),
    ):
        t, n = tabela(nome, en, pt, filtro, reg_pt)
        partes.append(t)
        total.append(f"{nome} {n}")
    with open(saida, "w", encoding="utf-8") as f:
        f.write("\n".join(partes) + "\n")
    print("gerado:", saida, "(" + ", ".join(total) + ")")


if __name__ == "__main__":
    main()
