#!/usr/bin/env python3
"""Roda os .app do SwiftUI já instalados numa imagem do harness, sem reutilizar o serial de outra rodada."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import time

RAIZ = Path(__file__).resolve().parent.parent
SUITES = (("SwiftUITeste", "swiftui"), ("SwiftUIRolagemTest", "swiftui-rolagem"))


def esperar(log, inicio, suite, arch, limite):
    placar = re.compile(rf"^{re.escape(suite)}: (\d+)/(\d+) ok$", re.MULTILINE)
    if suite == "rtprobe":
        placar = re.compile(r"^RT-OK (\d+)/(\d+)$", re.MULTILINE)
    fim = time.monotonic() + limite
    with log.open("rb") as serial:
        serial.seek(inicio)
        dados = b""
        while time.monotonic() < fim:
            dados += serial.read()
            texto = dados.decode("utf-8", "replace").replace("\r", "")
            resultado = placar.search(texto)
            if resultado:
                print(resultado[0], flush=True)
                passou, total = map(int, resultado.groups())
                if ("macho: processo arm64 pelo tradutor" in texto) != (arch == "arm64"):
                    raise SystemExit(f"{suite}: a arquitetura do processo diverge de {arch}")
                if not total or passou != total or "  FALHA " in texto:
                    raise SystemExit(f"{suite}: falha nas verificações, consulte {log}")
                return
            time.sleep(1)
    raise SystemExit(f"{suite}: sem placar em {limite} s, consulte {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("imagem", type=Path)
    parser.add_argument("--arch", choices=("x86_64", "arm64"), required=True)
    parser.add_argument("--timeout", type=int, default=900, help="segundos por suíte")
    parser.add_argument("--compat", action="store_true", help="rodar também o SwiftUICompatTest")
    parser.add_argument("--foundation", action="store_true", help="rodar também o FoundationFITest")
    parser.add_argument("--runtime", action="store_true", help="rodar também o RTProbe")
    args = parser.parse_args()
    if not args.imagem.is_file():
        parser.error("imagem de teste inexistente")
    nome = f"sui-{os.getpid()}"
    base = Path(os.environ.get("MOS_HARNESS_DIR", RAIZ / "build/harness")).resolve()
    log = base / nome / "serial.log"
    print(f"Serial de {args.arch}: {log}", flush=True)

    def controle(*cmd):
        subprocess.run([sys.executable, str(RAIZ / "tools/mosctl.py"), "--nome", nome, *cmd],
                       env={**os.environ, "MOS_HARNESS_DIR": str(base)}, check=True)

    try:
        controle("boot", "--img", str(args.imagem.resolve()), "--sem-apps", "--frio", "--mem", "2048")
        suites = SUITES + (("SwiftUICompatTest", "swiftui-compat"),) if args.compat else SUITES
        if args.foundation:
            suites += (("FoundationFITest", "foundation-fi"),)
        if args.runtime:
            suites += (("RTProbe", "rtprobe"),)
        for app, suite in suites:
            inicio = log.stat().st_size
            controle("abrir", f"/Aplicativos/{app}.app")
            esperar(log, inicio, suite, args.arch, args.timeout)
    finally:
        controle("parar")


if __name__ == "__main__":
    main()
