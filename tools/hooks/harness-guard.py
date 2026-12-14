#!/usr/bin/env python3
"""Hook PreToolUse (Bash) do projeto: obriga as sessões a usarem o harness (tools/mosctl.py).

Bloqueia, com a explicação do caminho certo:
  - QEMU direto (qemu-system-*, tools/qemu-mac.sh, run.ps1) — use mosctl.py boot/abrir/captura;
  - os scripts antigos de VM (qmp-passos.py, abrir-app-vm.sh) — use mosctl.py;
  - build completo (build-mac.sh, build.sh, build.ps1) sem MOS_BUILD_COMPLETO=1 no comando —
    mexeu só no kernel? tools/build-rapido.sh (~3 s);
  - build completo com outro build completo já rodando na máquina (sempre, mesmo com a variável).

Escapes: MOS_HARNESS_LIVRE=1 no comando libera o QEMU direto (depuração do próprio harness);
MOS_BUILD_COMPLETO=1 libera o build completo quando ele é de fato necessário (libSystem,
frameworks, Swift ou userland mudaram). O teste: tools/hooks/harness_guard_test.sh.
"""
import json
import os
import re
import shlex
import subprocess
import sys

PREFIXOS = {"sudo", "nohup", "time", "exec", "env", "command", "caffeinate", "nice"}
INTERPRETES = {"bash", "sh", "zsh", "python3", "python", "pwsh", "powershell"}


def sem_heredoc(texto):
    """tira o corpo dos heredocs (<<X ... X, <<'X', <<-"X"): é dado, não comando"""
    linhas, fora, fim = texto.split("\n"), [], None
    for l in linhas:
        if fim is not None:
            if l.strip() == fim:
                fim = None
            continue
        fora.append(l)
        m = re.search(r"<<-?\s*['\"]?([A-Za-z_][A-Za-z0-9_]*)['\"]?", l)
        if m and "<<<" not in l:
            fim = m.group(1)
    return "\n".join(fora)


def comandos(texto):
    """cada comando simples do texto, como lista de palavras (aproximado, sem shell de verdade)"""
    texto = sem_heredoc(texto)
    for parte in re.split(r"&&|\|\||[;|&\n()`]|\$\(", texto):
        try:
            pal = shlex.split(parte, comments=True)
        except ValueError:
            pal = parte.split()
        if pal:
            yield pal


def programa(pal):
    """(variáveis de ambiente do comando, nome do programa ou script que ele roda)"""
    amb, i = {}, 0
    while i < len(pal):
        p = pal[i]
        if re.match(r"^[A-Za-z_][A-Za-z0-9_]*=", p):
            k, _, v = p.partition("=")
            amb[k] = v
        elif p in PREFIXOS or (p.startswith("-") and i and pal[i - 1] in PREFIXOS):
            pass
        elif os.path.basename(p) in INTERPRETES:
            j = i + 1
            while j < len(pal) and pal[j].startswith("-"):
                j += 1
            return amb, (pal[j] if j < len(pal) else p)
        else:
            return amb, p
        i += 1
    return amb, ""


def build_rodando():
    if os.environ.get("MOS_GUARD_SEM_PGREP") == "1":      # só o teste do hook
        return ""
    try:
        r = subprocess.run(["pgrep", "-fl", r"tools/build\.sh|build-mac\.sh"], capture_output=True, text=True,
                           timeout=3)
    except (OSError, subprocess.SubprocessError):
        return ""
    meu = os.getpid()
    linhas = [l for l in r.stdout.splitlines() if l.split()[0] != str(meu) and "harness-guard" not in l]
    if not linhas:
        return ""
    m = re.search(r"\S*(tools/build\.sh|build-mac\.sh)[^'\";|&>]*", linhas[0])
    return "pid " + linhas[0].split()[0] + ": " + (m.group(0).strip() if m else linhas[0][:100])


def avaliar(texto, amb_global=os.environ):
    """devolve o motivo do bloqueio, ou None"""
    for pal in comandos(texto):
        amb, prog = programa(pal)
        nome = os.path.basename(prog)
        livre = amb.get("MOS_HARNESS_LIVRE") == "1" or amb_global.get("MOS_HARNESS_LIVRE") == "1"
        if (nome.startswith("qemu-system-") or nome in ("qemu-mac.sh", "run.ps1")) and not livre:
            return ("QEMU direto não: use o harness. `tools/mosctl.py --nome <frente> boot` (desktop em ~1 s, "
                    "VM enxuta de 512 MiB), depois `abrir`, `janelas`, `clicar`, `captura --janela <id>`, "
                    "`recarregar`/`vigiar` (hot reload). No MCP: ferramentas mos_*. Guia: docs/harness-ia.md. "
                    "Depurando o próprio harness? MOS_HARNESS_LIVRE=1 no comando.")
        if nome in ("qmp-passos.py", "abrir-app-vm.sh"):
            return (f"{nome} foi substituído pelo harness: `tools/mosctl.py --nome <frente> boot`, "
                    "`abrir <app>`, `esperar`, `clicar <id> x y`, `tecla`, `texto`, `captura --janela <id>`. "
                    "Ele dá as janelas por id e quadro, sem coordenada adivinhada. Guia: docs/harness-ia.md.")
        caminho = prog.replace("\\", "/")
        if re.search(r"(^|/)tools/build(-mac)?\.sh$", caminho) or nome == "build.ps1" \
                or (caminho in ("build.sh", "build-mac.sh") and os.path.isfile(os.path.join("tools", caminho))
                    and os.getcwd().endswith("/tools")):
            outro = build_rodando()
            if outro:
                return ("Já há um build completo rodando nesta máquina (" + outro[:160] + "). Um por vez: "
                        "espere ele acabar. Mexeu só no kernel? `tools/build-rapido.sh --out build/frentes/<frente>` "
                        "(~3 s) não concorre com ele.")
            completo = amb.get("MOS_BUILD_COMPLETO") == "1" or amb_global.get("MOS_BUILD_COMPLETO") == "1"
            if not completo:
                return ("Build completo leva ~20 min e a máquina é dividida. Mexeu só em kernel/**? "
                        "`tools/build-rapido.sh --out build/frentes/<frente>` (kernel em ~1 s, imagem em ~3 s) e "
                        "`tools/mosctl.py --nome <frente> snapshot`/`boot`. Arquivo de app ou de userland? "
                        "`tools/mosctl.py --nome <frente> recarregar --build '<cmd>' --enviar local:/caminho --app X` "
                        "manda para a VM sem reboot. Se mudou mesmo libSystem, frameworks, Swift ou programas "
                        "de userland, repita com MOS_BUILD_COMPLETO=1 no começo do comando.")
    return None


def main():
    try:
        dado = json.load(sys.stdin)
    except ValueError:
        return 0
    if dado.get("tool_name") != "Bash":
        return 0
    motivo = avaliar(dado.get("tool_input", {}).get("command", ""))
    if motivo:
        json.dump({"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "deny",
                                          "permissionDecisionReason": "harness-guard: " + motivo}},
                  sys.stdout, ensure_ascii=False)
    return 0


if __name__ == "__main__":
    sys.exit(main())
