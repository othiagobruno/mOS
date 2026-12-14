#!/usr/bin/env python3
"""mOS — servidor MCP (stdio) do harness de testes: as operações do tools/mosctl.py como ferramentas de um agente.

Registrado no .mcp.json do projeto. Cada processo do servidor (uma sessão do Claude) usa a sua VM, com o nome
"mcp-<pid>", a não ser que a chamada passe "nome". Guia em docs/harness-ia.md.

Protocolo: JSON-RPC 2.0 por linhas no stdin/stdout, com o handshake initialize (versões até 2025-11-25). Um cliente das
versões sem initialize sonda com server/discover, recebe "método desconhecido" e volta ao initialize, como manda a
especificação. Só a biblioteca padrão do Python; nada além de mensagens MCP sai no stdout (o log vai para o stderr)."""

import base64, contextlib, io, json, os, sys, traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mosctl  # noqa: E402

VERSOES = ["2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"]
NOME_PADRAO = os.environ.get("MOS_HARNESS_NOME") or f"mcp-{os.getpid()}"
CAPTURAS = os.path.join(mosctl.BASE, "capturas")


def log(*a):
    print("mosctl-mcp:", *a, file=sys.stderr, flush=True)


def rodar(argv, nome):
    """roda um comando do mosctl.py e devolve (resposta, ok). O mosctl imprime JSON e sai com sys.exit: aqui o stdout
    vai para um buffer (o stdout de verdade é o canal MCP) e o SystemExit vira o código."""
    buf = io.StringIO()
    code = 0
    velho = sys.argv
    sys.argv = ["mosctl.py", "--nome", nome] + argv
    try:
        with contextlib.redirect_stdout(buf):
            mosctl.main()
    except SystemExit as e:
        code = e.code if isinstance(e.code, int) else (0 if e.code is None else 1)
    finally:
        sys.argv = velho
    if code != 0:                              # a conexão pode ter morrido com a VM: a próxima chamada reconecta
        mosctl.soltar(nome)
    saida = buf.getvalue().strip()
    linhas = [l for l in saida.splitlines() if l.strip()]
    try:
        r = json.loads(linhas[-1]) if linhas else {"ok": code == 0}
        if len(linhas) > 1:                    # roteiro: uma linha por passo
            r = {"ok": code == 0, "passos": [json.loads(l) for l in linhas]}
    except ValueError:
        r = {"ok": code == 0, "saida": saida}  # serial: texto puro
    return r, code == 0 and r.get("ok", True) is not False


# ------------------------------------------------------------------ ferramentas
N = {"type": "string", "description": "nome da VM (padrão: a desta sessão, mcp-<pid>)"}
ID = {"type": "integer", "description": "id da janela (de mos_janelas); 0 = coordenadas de tela"}


def ferramenta(nome, desc, props=None, req=None):
    p = dict(props or {})
    p["nome"] = N
    return {"name": nome, "description": desc,
            "inputSchema": {"type": "object", "properties": p, "required": req or [], "additionalProperties": False}}


FERRAMENTAS = [
    ferramenta("mos_preparar",
               "Monta a imagem de teste da frente (build/harness/_img/<nome>/mOS.img) a partir de um build e apaga "
               "o snapshot dela. Depois de mexer só no kernel, prefira tools/build-rapido.sh --out build/frentes/<nome> "
               "(já chama o preparar, ~3 s).",
               {"out": {"type": "string", "description": "pasta do build (padrão: build)"}}),
    ferramenta("mos_snapshot",
               "Salva o desktop pronto (uma vez por imagem, ~25 s). Depois dele, mos_boot sobe em ~1 s.",
               {"sem_apps": {"type": "boolean", "description": "sem o disco de apps de terceiros"}}),
    ferramenta("mos_boot",
               "Sobe a VM do mOS em segundo plano (do snapshot quando ele casa com a imagem) e espera o canal de "
               "controle responder. Devolve tela, foco e se veio do snapshot.",
               {"frio": {"type": "boolean", "description": "boot do zero mesmo com snapshot"},
                "sem_apps": {"type": "boolean"},
                "janela": {"type": "boolean", "description": "mostra a tela do QEMU no Mac"}}),
    ferramenta("mos_parar", "Desliga a VM e apaga as cópias dos discos dela."),
    ferramenta("mos_estado", "Tamanho da tela, mouse, janela com foco, app ativo, número de janelas."),
    ferramenta("mos_janelas",
               "Janelas do topo para o fundo: id, app, exec, título, quadro e conteúdo (x, y, w, h em pixels de tela), "
               "foco, visível, minimizada. Use o id e as coordenadas do conteúdo em mos_clicar."),
    ferramenta("mos_apps", "Apps do registro: exec, nome, se está rodando e quantas janelas tem."),
    ferramenta("mos_abrir", "Abre um app pelo exec ou nome (ex.: calculadora, Notas) ou um caminho/URL pelo Launch Services. "
               "env: variáveis K=V para o processo de um .app ou executável (somadas ao ambiente padrão, só neste "
               "lançamento; os helpers herdam), ex.: [\"ELECTRON_ENABLE_LOGGING=1\"].",
               {"app": {"type": "string"},
                "env": {"type": "array", "items": {"type": "string"}, "description": "K=V sem espaços, até 16"}}, ["app"]),
    ferramenta("mos_esperar",
               "Espera uma janela aparecer (ou sumir) e devolve ela. Casa app/exec igual e título contendo o texto.",
               {"app": {"type": "string"}, "titulo": {"type": "string"},
                "sumir": {"type": "boolean"}, "timeout": {"type": "number", "description": "segundos (padrão 30)"}}),
    ferramenta("mos_clicar",
               "Clica num ponto. Com o id de uma janela, x e y são relativos ao canto superior esquerdo do CONTEÚDO "
               "dela (abaixo da barra de título); numa captura recortada com mos_captura(janela), subtraia "
               "conteudo.y - quadro.y do y.",
               {"janela": ID, "x": {"type": "integer"}, "y": {"type": "integer"},
                "modo": {"type": "string", "enum": ["simples", "direito", "duplo"]}}, ["janela", "x", "y"]),
    ferramenta("mos_arrastar", "Aperta em (x1, y1), arrasta até (x2, y2) e solta; coordenadas como em mos_clicar.",
               {"janela": ID, "x1": {"type": "integer"}, "y1": {"type": "integer"},
                "x2": {"type": "integer"}, "y2": {"type": "integer"}}, ["janela", "x1", "y1", "x2", "y2"]),
    ferramenta("mos_rolar", "Roda do mouse no ponto (n positivo ou negativo).",
               {"janela": ID, "x": {"type": "integer"}, "y": {"type": "integer"}, "n": {"type": "integer"}},
               ["janela", "x", "y", "n"]),
    ferramenta("mos_tecla", "Uma tecla com modificadores: cmd+q, cmd+shift+n, ctrl+cmd+q, ret, esc, tab, bs, cima, f3, a.",
               {"combo": {"type": "string"}}, ["combo"]),
    ferramenta("mos_texto", "Digita texto UTF-8 na janela com foco (acentos e ç saem certos). Clique no campo antes.",
               {"texto": {"type": "string"}}, ["texto"]),
    ferramenta("mos_janela_acao", "Fecha ou foca uma janela, ou encerra um app (sair/forcar-sair).",
               {"acao": {"type": "string", "enum": ["fechar", "focar", "sair", "forcar-sair"]},
                "alvo": {"type": "string", "description": "id da janela (fechar, focar) ou exec/nome do app (sair)"}},
               ["acao", "alvo"]),
    ferramenta("mos_captura",
               "Captura a tela (ou só uma janela, recortada pelo quadro dela) depois de a entrada pendente chegar à "
               "tela. Devolve a imagem PNG e o caminho do arquivo.",
               {"janela": {"type": "integer", "description": "id da janela para recortar (omitido: tela inteira)"},
                "arquivo": {"type": "string", "description": "onde gravar (padrão: build/harness/capturas/)"},
                "espera": {"type": "integer", "description": "ms a mais antes de capturar (apps SwiftUI pintam num "
                           "timer depois do evento; no TCG, 1000 a 4000)"}}),
    ferramenta("mos_ax",
               "Árvore de controles de uma janela, lida na pintura: cada controle clicável (id, x, y, w, h no "
               "CONTEÚDO, como em mos_clicar, e o texto dentro dele) e os textos soltos com a posição. Use para achar "
               "botões e conferir o que a janela mostra sem precisar de captura.",
               {"janela": {"type": "integer", "description": "id da janela (de mos_janelas)"}}, ["janela"]),
    ferramenta("mos_tocar", "Clica no controle (ou texto) da janela cujo rótulo é o texto dado: igual primeiro, "
               "depois contendo, sem diferenciar maiúsculas. Faz o ax e o clique numa chamada.",
               {"janela": {"type": "integer"}, "texto": {"type": "string"},
                "modo": {"type": "string", "enum": ["simples", "direito", "duplo"]}}, ["janela", "texto"]),
    ferramenta("mos_smoke", "Smoke test dos apps do sistema: abre cada um, espera a janela, lê a árvore de controles, "
               "procura falhas no serial (appguard, pânico, SIGSEGV) e fecha. Devolve o placar e os problemas.",
               {"apps": {"type": "string", "description": "só estes (exec ou nome, separados por vírgula)"},
                "pular": {"type": "string"}, "timeout": {"type": "number", "description": "s para a janela (8)"},
                "capturas": {"type": "string", "description": "pasta para um PNG por app"},
                "terceiros": {"type": "string", "description": "pasta de .app (ex.: /Volumes/MOS-APPS/Aplicativos) "
                              "em vez dos apps do sistema; precisa do mos_boot com o disco de apps"}}),
    ferramenta("mos_enviar", "Manda um arquivo do host para a VM de pé, sem reboot (disco de troca, ~13 MB/s). "
               "O caminho remoto é absoluto, ex.: /Usuarios/teste/x.dylib.",
               {"local": {"type": "string"}, "remoto": {"type": "string"}}, ["local", "remoto"]),
    ferramenta("mos_recarregar", "Hot reload: roda o build do host (opcional), manda os arquivos para a VM, fecha o app "
               "e abre de novo, espera a janela e captura. Sem mudança no kernel: < 1 s. kernel=true: build-rapido "
               "e boot a frio (~11 s).",
               {"build": {"type": "string", "description": "comando do host, roda na raiz do repo"},
                "enviar": {"type": "string", "description": "pares local:/remoto separados por vírgula"},
                "app": {"type": "string", "description": "exec, nome ou caminho do app a reabrir"},
                "kernel": {"type": "boolean", "description": "mudou kernel/**: recompila e reinicia a VM"},
                "captura": {"type": "boolean", "description": "devolve a captura da janela nova"}}),
    ferramenta("mos_serial", "O fim do log serial da VM (procure appguard, pânico, SIGSEGV, dyld).",
               {"linhas": {"type": "integer", "description": "padrão 40"}, "grep": {"type": "string"}}),
    ferramenta("mos_roteiro", "Roda vários passos do mosctl, um por linha (abrir, esperar, clicar, tecla, texto, "
               "captura, dormir <ms>), e para no primeiro que falha.",
               {"passos": {"type": "string", "description": "um passo por linha"}}, ["passos"]),
]


def chamar(nome_ferr, a):
    nome = a.get("nome") or NOME_PADRAO
    conteudo = []
    if nome_ferr == "mos_preparar":
        argv = ["preparar"] + (["--out", a["out"]] if a.get("out") else [])
    elif nome_ferr == "mos_snapshot":
        argv = ["snapshot"] + (["--sem-apps"] if a.get("sem_apps") else [])
    elif nome_ferr == "mos_boot":
        argv = ["boot"] + (["--frio"] if a.get("frio") else []) + (["--sem-apps"] if a.get("sem_apps") else []) \
            + (["--janela"] if a.get("janela") else [])
    elif nome_ferr == "mos_parar":
        argv = ["parar"]
    elif nome_ferr in ("mos_estado", "mos_janelas", "mos_apps"):
        argv = [nome_ferr[4:]]
    elif nome_ferr == "mos_abrir":
        argv = ["abrir"]
        for kv in a.get("env") or []:
            argv += ["--env", kv]
        argv.append(a["app"])
    elif nome_ferr == "mos_esperar":
        argv = ["esperar"]
        for k in ("app", "titulo"):
            if a.get(k):
                argv += [f"--{k}", a[k]]
        if a.get("sumir"):
            argv.append("--sumir")
        argv += ["--timeout", str(a.get("timeout", 30))]
    elif nome_ferr == "mos_clicar":
        argv = ["clicar", str(a["janela"]), str(a["x"]), str(a["y"])]
        if a.get("modo") in ("direito", "duplo"):
            argv.append(a["modo"])
    elif nome_ferr == "mos_arrastar":
        argv = ["arrastar"] + [str(a[k]) for k in ("janela", "x1", "y1", "x2", "y2")]
    elif nome_ferr == "mos_rolar":
        argv = ["rolar"] + [str(a[k]) for k in ("janela", "x", "y", "n")]
    elif nome_ferr == "mos_ax":
        argv = ["ax", str(a["janela"])]
    elif nome_ferr == "mos_tocar":
        argv = ["tocar", str(a["janela"]), a["texto"]] + ({"direito": ["--direito"], "duplo": ["--duplo"]}.get(a.get("modo"), []))
    elif nome_ferr == "mos_smoke":
        argv = ["smoke"]
        for k in ("apps", "pular", "capturas"):
            if a.get(k):
                argv += [f"--{k}", a[k]]
        if a.get("timeout"):
            argv += ["--timeout", str(a["timeout"])]
        if a.get("terceiros"):
            argv += ["--terceiros", a["terceiros"]]
    elif nome_ferr == "mos_enviar":
        argv = ["enviar", a["local"], a["remoto"]]
    elif nome_ferr == "mos_recarregar":
        argv = ["recarregar"]
        if a.get("build"):
            argv += ["--build", a["build"]]
        for par in filter(None, (a.get("enviar") or "").split(",")):
            argv += ["--enviar", par.strip()]
        if a.get("app"):
            argv += ["--app", a["app"]]
        if a.get("kernel"):
            argv.append("--kernel")
        if a.get("captura"):
            os.makedirs(CAPTURAS, exist_ok=True)
            arq = os.path.join(CAPTURAS, f"{nome}-recarga-{len(os.listdir(CAPTURAS)) + 1:04d}.png")
            argv += ["--captura", arq]
            r, ok = rodar(argv, nome)
            if ok and os.path.exists(arq):
                conteudo.append({"type": "image", "mimeType": "image/png",
                                 "data": base64.b64encode(open(arq, "rb").read()).decode()})
            return [{"type": "text", "text": json.dumps(r, ensure_ascii=False)}] + conteudo, not ok
    elif nome_ferr == "mos_tecla":
        argv = ["tecla", a["combo"]]
    elif nome_ferr == "mos_texto":
        argv = ["texto", a["texto"]]
    elif nome_ferr == "mos_janela_acao":
        argv = [a["acao"], str(a["alvo"])]
    elif nome_ferr == "mos_captura":
        os.makedirs(CAPTURAS, exist_ok=True)
        arq = a.get("arquivo") or os.path.join(CAPTURAS, f"{nome}-{len(os.listdir(CAPTURAS)) + 1:04d}.png")
        argv = ["captura", arq] + (["--janela", str(a["janela"])] if a.get("janela") is not None else []) \
            + (["--espera", str(a["espera"])] if a.get("espera") else [])
        r, ok = rodar(argv, nome)
        if ok and os.path.exists(r.get("arquivo", "")):
            conteudo.append({"type": "image", "mimeType": "image/png",
                             "data": base64.b64encode(open(r["arquivo"], "rb").read()).decode()})
        return [{"type": "text", "text": json.dumps(r, ensure_ascii=False)}] + conteudo, not ok
    elif nome_ferr == "mos_serial":
        argv = ["serial", "-n", str(a.get("linhas", 40))] + (["--grep", a["grep"]] if a.get("grep") else [])
    elif nome_ferr == "mos_roteiro":
        import tempfile
        with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False, encoding="utf-8") as f:
            f.write(a["passos"])
        try:
            r, ok = rodar(["roteiro", f.name], nome)
        finally:
            os.remove(f.name)
        return [{"type": "text", "text": json.dumps(r, ensure_ascii=False)}], not ok
    else:
        return [{"type": "text", "text": f"ferramenta desconhecida: {nome_ferr}"}], True
    if nome_ferr == "mos_serial":                # texto puro, não JSON
        buf = io.StringIO()
        try:
            with contextlib.redirect_stdout(buf):
                mosctl.serial(nome, a.get("linhas", 40), a.get("grep"))
        except SystemExit:
            return [{"type": "text", "text": buf.getvalue().strip()}], True
        return [{"type": "text", "text": buf.getvalue().strip() or "(nenhuma linha)"}], False
    r, ok = rodar(argv, nome)
    return [{"type": "text", "text": json.dumps(r, ensure_ascii=False)}], not ok


# ------------------------------------------------------------------ JSON-RPC
def responder(id_, result=None, error=None):
    m = {"jsonrpc": "2.0", "id": id_}
    if error:
        m["error"] = error
    else:
        m["result"] = result
    sys.stdout.write(json.dumps(m, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def tratar(msg):
    metodo, id_, params = msg.get("method"), msg.get("id"), msg.get("params") or {}
    if id_ is None:                            # notificação (notifications/initialized, cancelled...): nada a responder
        return
    if metodo == "initialize":
        pedida = params.get("protocolVersion")
        responder(id_, {"protocolVersion": pedida if pedida in VERSOES else VERSOES[0],
                        "capabilities": {"tools": {"listChanged": False}},
                        "serverInfo": {"name": "mos-harness", "version": "3"},
                        "instructions": "Harness de testes do mOS na VM (docs/harness-ia.md). Fluxo: mos_boot, "
                                        "mos_abrir, mos_esperar, mos_janelas, mos_clicar/mos_tecla/mos_texto, "
                                        "mos_captura, mos_serial, mos_parar. Uma VM por sessão (mcp-<pid>)."})
    elif metodo == "ping":
        responder(id_, {})
    elif metodo == "tools/list":
        responder(id_, {"tools": FERRAMENTAS})
    elif metodo == "tools/call":
        try:
            conteudo, erro = chamar(params.get("name"), params.get("arguments") or {})
            responder(id_, {"content": conteudo, "isError": erro})
        except Exception as e:                 # a falha vira resultado de erro, não derruba o servidor
            log(traceback.format_exc())
            responder(id_, {"content": [{"type": "text", "text": f"erro: {e}"}], "isError": True})
    else:
        responder(id_, error={"code": -32601, "message": f"método desconhecido: {metodo}"})


def main():
    log(f"pronto (VM padrão {NOME_PADRAO})")
    for linha in sys.stdin:
        linha = linha.strip()
        if not linha:
            continue
        try:
            msg = json.loads(linha)
        except ValueError:
            responder(None, error={"code": -32700, "message": "JSON inválido"})
            continue
        for m in msg if isinstance(msg, list) else [msg]:
            tratar(m)


if __name__ == "__main__":
    main()
