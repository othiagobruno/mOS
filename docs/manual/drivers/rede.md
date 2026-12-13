# Rede com fio e pilha TCP/IP

Esta página cobre as três placas Ethernet ([kernel/dev/e1000.c](../../../kernel/dev/e1000.c),
[kernel/dev/rtl8139.c](../../../kernel/dev/rtl8139.c), [kernel/dev/r8169.c](../../../kernel/dev/r8169.c)), o contrato
entre placa e pilha ([kernel/include/net.h](../../../kernel/include/net.h)) e a pilha em [kernel/net](../../../kernel/net):
Ethernet, ARP, IPv4, ICMP, UDP, IPv6/NDP/SLAAC, TCP, DHCP, DNS, o cliente HTTP do kernel, AF_UNIX e as pontes para os
sockets dos apps. O TLS tem página própria: [tls.md](tls.md). O Wi-Fi entra na pilha como mais uma interface
([wifi.md](wifi.md)).

Resumo do que há de evidência (detalhe em cada seção e em [hardware-suportado.md](hardware-suportado.md)):

| Peça | Evidência registrada | Onde |
|---|---|---|
| e1000 (8086:100E no QEMU) | Testes de rede dos apps no QEMU: TCP 16/16, IPv6 11/11, UDP 34/34, TLS 16/16 | [docs/compat-apps.md](../../compat-apps.md), [docs/ipv6.md](../../ipv6.md), [docs/falta-compat.md](../../falta-compat.md) |
| Os outros 76 IDs do e1000 (e1000e, I217/I218/I219) | Nenhuma | — |
| rtl8139 | Nenhum registro de execução | — |
| r8169 (RTL8168H) | Só teste de host contra chip simulado: `r8169_host: 68/68 ok` (rodado de novo para esta página, clang do macOS) | [tools/r8169_host.c](../../../tools/r8169_host.c) |
| Pilha TCP/IP | Os mesmos testes de QEMU acima; nenhum teste de host da pilha em si | — |

Nada desta página rodou numa máquina física. O hardware-alvo (RTL8168H do PC do Thiago) está descrito em
[docs/rede-hardware.md](../../rede-hardware.md) e o roteiro do que olhar no primeiro boot real em
[docs/roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) §5.8.

## Pilha em camadas

```mermaid
flowchart TB
    subgraph Apps["Processos (ring 3)"]
        BSD["sockets do libSystem<br/>sockets_inet.inc / sockets_udp.inc"]
        ST["SecureTransport<br/>securetransport.c"]
        UNIXAPI["AF_UNIX do libSystem"]
    end
    subgraph Ponte["Syscalls"]
        US["SYS_NET (43): usersock.c<br/>TCP, DNS, ICMP, TLS por memsock"]
        UU["MOS_NET_UDP_*: userudp.c"]
        UX["SYS_UNIX (61): unix.c"]
    end
    subgraph Kernel["Pilha do kernel (kernel/net)"]
        HTTP["http.c (HTTP/1.1, Horizonte e apps do desktop)"]
        TLS["tls.c + x509.c + pk.c + crypto.c"]
        TCP["tcp.c"]
        DNS["dns.c"]
        DHCP["dhcp.c"]
        UDP["UDP (net.c)"]
        ICMP["ICMP (net.c) / ICMPv6 (ipv6.c)"]
        IP4["IPv4 + ARP (net.c)"]
        IP6["IPv6 + NDP + SLAAC (ipv6.c)"]
        LOOP["laço local: net_loop_enqueue / net_loop_drain"]
        ETH["Ethernet: net_eth_send / eth_input (net.c)"]
    end
    subgraph Placas["netdev_t (uma ativa)"]
        E1["e1000.c"]
        R81["r8169.c"]
        R39["rtl8139.c"]
        WL["wlan0 (wifi/ieee80211.c)"]
    end
    BSD --> US & UU
    ST --> US
    UNIXAPI --> UX
    US --> TCP & DNS & ICMP & TLS
    UU --> UDP
    HTTP --> DNS & TCP & TLS
    TLS --> TCP
    DNS --> UDP
    DHCP --> UDP
    TCP --> IP4 & IP6
    UDP --> IP4 & IP6
    ICMP --> IP4 & IP6
    IP4 --> LOOP & ETH
    IP6 --> LOOP & ETH
    ETH --> E1 & R81 & R39 & WL
```

Toda a pilha é **por consulta (polling), sem interrupção de placa e sem thread própria**. As três placas com fio
desligam INTx no comando PCI (bit 10) e nenhuma pede MSI. O motor é `net_poll()` ([net.c](../../../kernel/net/net.c)),
chamado a cada volta do laço da área de trabalho (`kernel/ui/desktop.c`, junto de `wifi_poll`, `usb_poll`,
`acpi_poll`), pelos laços de espera do motor web (`kernel/web/web_fetch.c`, `web_worker.c`) e pelo app Mail. A trava
`g_net_lock` serializa esse laço com as syscalls de rede, que chegam de qualquer núcleo. A latência de recepção é,
portanto, a do quadro do desktop (o período do monitor, ~16 ms a 60 Hz), não a da placa.

## Como uma placa se registra

O contrato é a estrutura `netdev_t` de [net.h](../../../kernel/include/net.h):

```c
typedef struct {
    const char *name;
    bool (*send)(const void *frame, u16 len);   /* quadro Ethernet completo, sem FCS */
    int  (*recv)(void *frame, u16 max);         /* 0 se nada pendente */
    bool (*link_up)(void);
    u8   mac[6];
} netdev_t;
```

Passos de um driver novo (é o que as três placas fazem):

1. **Descoberta**: no `*_probe()`, percorrer `pci_count()`/`pci_get(i)` ou usar `pci_find(vendor, device)`.
2. **BAR**: `pci_bar_addr(pd, n)`; MMIO passa por `vmm_map_mmio(bar, tamanho)`; I/O de porta usa `inb/outl` direto.
3. **PCI**: `pci_enable_bus_master(pd)` e INTx desligado (`pci_write(pd, 0x04, ... | (1u << 10))`).
4. **DMA**: `dma_alloc(tamanho, &phys)` devolve memória de identidade (o endereço virtual é o físico); a placa recebe
   esse endereço direto nos registradores de anel.
5. **MAC**: ler do chip; sem MAC válido, os drivers geram um endereço localmente administrado `02:6D:4F:xx:xx:xx`.
6. **Registro**: preencher o `netdev_t` e chamar `net_register_device(&dev)`. Se o driver precisa voltar do S3,
   também `pm_register(&ops)` com `PM_RESTORES_NET` ([energia.md](energia.md)).

`net_init()` ([net.c](../../../kernel/net/net.c)), chamado por `kernel/main.c`, sonda nesta ordem: `e1000_probe()`,
`r8169_probe()` e, só se não houver Intel, `rtl8139_probe()`. O Wi-Fi registra `wlan0` mais tarde, em
`wifi_register_radio()` ([kernel/wifi/ieee80211.c](../../../kernel/wifi/ieee80211.c)); o `recv` dele chama
`wifi_poll()` e lê uma fila de quadros já convertidos para Ethernet.

Regras de escolha (`net_register_device`, `activate`, `choose_interface`):

- até `MAX_NETDEV` = 4 interfaces; **uma só fica ativa** (`g_netdev`). Não há roteamento entre interfaces.
- a primeira registrada vira ativa; uma nova toma o lugar se a ativa estiver sem link.
- a cada 500 ms, com mais de uma interface, a primeira da lista com link vira a ativa. Como o cabo é registrado antes
  do Wi-Fi, um cabo com link ganha.
- trocar de interface zera o IP, refaz o DHCP (`dhcp_init`) e o link-local IPv6 (`ipv6_start`).

## Placas

### Intel PRO/1000 — [e1000.c](../../../kernel/dev/e1000.c)

`e1000_probe()` aceita **77 IDs** do fabricante 0x8086, em quatro famílias que mudam o formato do EERD e a espera do
reset:

| Família (`fam`) | IDs (device) | Chips |
|---|---|---|
| `FAM_8254X` | 1000, 1001, 1004, 1008, 100C, 100E, 100F, 1010, 1011, 1015, 1016, 1017, 101E, 1026, 1027, 1028, 1079 | 82542, 82543GC, 82544, 82540EM/EP, 82545EM/GM, 82546EB/GB |
| `FAM_8254X_EERD2` | 1019, 1075, 1076, 1077, 1078, 107C | 82547EI/GI, 82541GI/ER/PI |
| `FAM_E1000E` | 105E, 105F, 107D, 107E, 10B9, 108B, 108C, 109A, 10D3, 10F6, 150C | 82571EB, 82572EI, 82573, 82574L/LA, 82583V |
| `FAM_PCH` | 10EA, 10EB, 10EF, 10F0, 1502, 1503, 153A, 153B, 155A, 1559, 15A0–15A3, 156F, 1570, 15B7–15B9, 15BB–15BE, 15D6–15D8, 15E3, 15DF–15E2, 0D4C–0D4F, 0D53, 0D55, 15FB, 15FC, 1A1C–1A1F | 82577/82578/82579, I217, I218, I219 |

- **Anéis**: descritores legados; RX com 128 descritores, TX com 64, buffers de 2048 bytes (`RX_DESC`, `TX_DESC`,
  `BUF_SIZE`), em `dma_alloc` (`setup_rings`).
- **MAC**: RAL/RAH antes do reset (nas PCH o reset pode limpá-lo), depois do reset, depois a EEPROM (`read_mac_ral`,
  `read_mac_eeprom`), por fim um endereço local.
- **Interrupções**: todas mascaradas (`REG_IMC = 0xFFFFFFFF`); `e1000_recv` lê o bit DD do descritor.
- **Filtro**: o RCTL aceita todo multicast (`RCTL_MPE`), porque a pilha não fala MLD; o filtro fino é em software.
- **Testado**: só o 82540EM (`8086:100E`), o modelo que `tools/qemu-mac.sh` (`-nic user,model=e1000`) e `run.ps1`
  (`-device e1000`) põem na VM. Os testes de rede dos apps (abaixo) rodaram por ele. Nenhum outro ID tem registro.
  O comentário de `run.ps1` lembra que, sem placa explícita, o QEMU q35 põe uma `e1000e` (82574L, `10D3`), que está
  na tabela mas não tem execução registrada.
- **Não tem**: interrupção, offload de checksum/TSO, jumbo frames, VLAN, Wake-on-LAN, repouso S3 (não chama
  `pm_register`), afinação de PHY das PCH (I219 depende do que o firmware deixou configurado).

### Realtek RTL8139 — [rtl8139.c](../../../kernel/dev/rtl8139.c)

- **ID**: só `10EC:8139`, por porta de I/O (BAR0 com bit 0 ligado).
- **RX**: buffer circular de 32 KiB + 16 (`RX_LEN`, modo WRAP), lido em `rtl_recv`; estouro (`ISR` bit 4) reinicia a
  recepção. **TX**: os 4 slots fixos do chip, 2048 bytes cada, quadro até 1792 bytes.
- **DMA de 32 bits**: o probe recusa se `dma_alloc` não devolver memória abaixo de 4 GiB.
- **Testado**: nenhum registro de execução (nem QEMU, que tem `-device rtl8139`, nem host). O
  [docs/gap-ravynos.md](../../gap-ravynos.md) marca ✅ sem citar execução.

### Realtek RTL8111/8168 e RTL810x — [r8169.c](../../../kernel/dev/r8169.c)

O driver foi escrito para a placa do PC do Thiago (RTL8168H, `10ec:8168` rev 0x15). Tem o mesmo desenho dos
vizinhos (consulta, sem interrupção), mais o que a família 8168G/H pede.

- **IDs PCI**: `10EC:8168`, `10EC:8161`, `10EC:8136`. O modelo vem do **XID** (bits de `TxConfig`), que decide o
  `RxConfig` e os passos de subida (`models[]`, `model_of`):

| XID | Chip | Passos extras |
|---|---|---|
| 0x541 | RTL8168H/8111H | `F_G` + firmware e afinação do PHY + `hw_start_8168h` (EPHY, FIFO, pausa, ERI, MAC OCP) |
| 0x502, 0x5c8, 0x509, 0x4c1, 0x4c0 | 8168EP, 8411B, 8168GU, 8168G | `F_G`: sair do modo OOB (`hw_init_8168g`), RXDV gate, FIFOs por ERI |
| 0x488, 0x481, 0x480, 0x2c8 | 8411, 8168F, 8168E-VL | `F_EVL` (FIFO automático no TX) |
| 0x2c1, 0x2c0, 0x281, 0x280, 0x28a, 0x28b, 0x3c8, 0x3c0, 0x380, 0x300 | 8168E, D, DP, C, B | só o caminho comum |
| 0x448, 0x440, 0x409, 0x408, 0x348, 0x248, 0x340, 0x240 | 8106E, 8402, 8105E, 8101E/8102E | só o caminho comum |
| outro | "Realtek (XID desconhecido)" | `RXK_128`, sem extras |

- **BAR**: o primeiro BAR de memória (`find_mem_bar`; no 8168 o BAR0 é I/O e o MMIO de 64 bits é o BAR2).
- **Anéis**: descritores de 16 bytes, RX com 256 e TX com 64, buffers de 2048 bytes, quadro até 1792 bytes
  (`FRAME_MAX`). O alto do endereço é escrito antes do baixo, como no Linux.
- **ASPM e CLKREQ desligados** (`pcie_aspm_off`, `CONFIG5`/`CONFIG2`). Multicast todo aberto (`MAR0..7 = 0xFF`).
- **Firmware do PHY**: no XID 0x541, `chip_up` chama `phy_config_8168h()`, que pede
  `rtl_nic/rtl8168h-2.fw` a `r8169_firmware()`. Este lê `/Sistema/Firmware/rtl_nic/rtl8168h-2.fw` pelo VFS
  (`tools/build.sh` e `build.ps1` copiam [firmware/](../../../firmware) inteiro para `\mOS\Sistema\Firmware`). O
  interpretador `r8169_phy_fw()` confere a soma dos bytes e os saltos e executa a lista de ações de 32 bits. Sem o
  arquivo, o log diz `firmware do PHY ... não encontrado; seguindo sem ele` e a subida continua. Licença do arquivo:
  [firmware.md](firmware.md).
- **Link**: `watch_link()` imprime velocidade e duplex quando o `PHYSTATUS` muda.
- **Repouso**: `pm_register(&r8169_pm)` com `PM_RESTORES_NET`; no S3 `r8169_suspend` para TX/RX e `r8169_resume`
  refaz `chip_up(false)` (reset, PHY, `hw_start`, mesmos anéis). No s2idle não faz nada.
- **Fica de fora** (comentário do topo do arquivo): latência de entrada no ASPM (config PCI 0x70F, espaço estendido
  que o `pci.c` não escreve) e o MAC de reserva em 0x19E0.
- **Testado**: só no host. [tools/r8169_host.c](../../../tools/r8169_host.c) simula um 8168H (arquivo de registradores
  com reset que se apaga, ERI/OCP/PHY com bit de flag, `IntrStatus` W1C, BAR0 I/O + BAR2 MMIO 64 bits + BAR4 MSI-X) e
  roda no `tools/build.sh`. Rodado de novo para esta página: `r8169_host: 68/68 ok`. O QEMU não emula esse chip. O
  boot no PC real não tem registro; o que procurar no log está em
  [docs/roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) §5.8.

## Caminho de um pacote recebido

```mermaid
sequenceDiagram
    participant NIC as Placa (DMA no anel RX)
    participant Desk as laço do desktop
    participant Net as net_poll_body (net.c)
    participant IP as ipv4_input_from / ipv6_eth_input
    participant TCP as tcp_input6 (tcp.c)
    participant App as processo (recv)
    NIC->>NIC: grava o quadro e liga DD/OWN no descritor
    Desk->>Net: net_poll() com g_net_lock
    loop até 64 quadros por volta
        Net->>NIC: g_netdev->recv(rx_frame)
        Net->>Net: eth_input: MAC nosso, broadcast ou 33:33:*
        Net->>IP: tipo 0x0800 / 0x86DD (ARP vai para arp_input)
        IP->>IP: soma do cabeçalho, descarta fragmento, confere destino
        IP->>TCP: proto 6 (UDP: udp_input → serviço do kernel ou userudp)
        TCP->>TCP: acha o tcb, aceita só o segmento em ordem, copia para o anel RX de 64 KiB, marca ACK
    end
    Net->>TCP: tcp_tick (ACKs, retransmissão)
    App->>App: recv() do libSystem → SYS_NET MOS_NET_RECV
    App->>TCP: net_lock(): drena laço local, tcp_tick; tcp_recv copia do anel
```

O caminho de saída é o inverso: `tcp_send` põe bytes no anel de TX do tcb, `output` corta em segmentos de até MSS,
`ipv4_send_from`/`ipv6_send` montam o cabeçalho, e `net_eth_send` monta o quadro e chama `g_netdev->send`. Destino
`127.x`, `::1` ou o próprio endereço não vai à placa: `net_loop_enqueue` põe o pacote numa fila que
`net_loop_drain` devolve à entrada, inclusive a cada syscall de rede (`net_lock` em
[usersock.c](../../../kernel/net/usersock.c)), então o TCP local não espera o quadro do desktop.

## A pilha, arquivo por arquivo

### Ethernet, ARP, IPv4, ICMP, UDP — [net.c](../../../kernel/net/net.c)

- **Ethernet**: MTU 1500; quadro curto preenchido até 60 bytes. Aceita unicast nosso, broadcast e `33:33:*`.
- **ARP**: 32 entradas, 3 tentativas com 1 s entre elas, fila de 8 pacotes à espera de resolução (`arp_*`).
- **IPv4**: TTL 64, DF sempre ligado, sem opções na saída. **Fragmentos são descartados na entrada** e não há
  fragmentação na saída. Multicast de saída (224/4) vai para o MAC de grupo com TTL 1. Rota: mesma sub-rede direto,
  senão o gateway do DHCP; não há tabela de rotas.
- **ICMP**: responde eco (só com IP configurado); `icmp_ping_send`/`icmp_ping_reply` para o kernel; respostas a ping
  dos apps vão para o anel de `icmp_echo_deliver` ([ipv6.c](../../../kernel/net/ipv6.c)). Não gera "destino
  inalcançável" nem trata PMTU.
- **UDP**: até 16 portas de serviços do kernel (`udp_bind`: DHCP e DNS); o que não é deles vai para
  `udp_user_deliver` ([userudp.c](../../../kernel/net/userudp.c)).
- **Porta efêmera**: `net_ephemeral_port()` começa num ponto sorteado de 49152–65151 e incrementa.

### IPv6 — [ipv6.c](../../../kernel/net/ipv6.c)

Implementado (comentário do topo e [docs/ipv6.md](../../ipv6.md)): link-local EUI-64, RS até 4 vezes, SLAAC com o
primeiro prefixo /64 com A=1, roteador padrão pelo tempo de vida do RA, RDNSS (RFC 8106), NDP com cache de 16
vizinhos e fila de 8, ICMPv6 eco, UDP sobre IPv6, cabeçalhos de extensão salto a salto/destino pulados, laço local.

Não tem: fragmentação (descartada), MLD, DAD com espera (o endereço vale na hora), **DHCPv6**, endereços
temporários (RFC 4941), mais de um prefixo, PMTU, escopo/zona link-local (`sin6_scope_id` ignorado).

Testado: `net6test: 11/11 ok` no QEMU user-net em 7 nov. 2026 (SLAAC `fec0::5054:ff:fe12:3456/64`, AAAA de
example.com, GET HTTP em `[fec0::2]:8086`), [docs/ipv6.md](../../ipv6.md).

### TCP — [tcp.c](../../../kernel/net/tcp.c)

Endereços de 16 bytes; IPv4 entra como `::ffff:a.b.c.d`, então o mesmo tcb serve às duas famílias.

| Item | Valor no código |
|---|---|
| Conexões | `TCP_SOCKS` = 64; ouvintes `TCP_LISTENERS` = 16 (ids a partir de `TCP_LISTEN_BASE` = 0x20000) |
| Buffers | TX 64 KiB e RX 64 KiB por conexão |
| Janela | anunciada = espaço livre no RX, teto 65535 (**sem escala de janela**) |
| Opções | só MSS (1460 no IPv4, 1440 no IPv6). Sem SACK, sem timestamps |
| Estados | SYN_SENT, SYN_RCVD, ESTAB, FIN_WAIT1/2, CLOSING, TIME_WAIT, CLOSE_WAIT, LAST_ACK |
| RTO | inicial 1000 ms, mínimo 200, máximo 60000, estimado por SRTT/RTTVAR (RFC 6298, `rtt_sample`) |
| Retransmissão | go-back-N a partir de `snd_una` (`retransmit_one`) e retransmissão rápida no 3º ACK duplicado |
| Congestionamento | slow start e congestion avoidance (`cwnd`, `ssthresh`) |
| Fora de ordem | **descartado** (o remetente retransmite) |
| Tentativas | SYN 6, dados 10; TIME_WAIT 2 s; FIN_WAIT2 30 s |
| ISS | `rand32() ^ timer_ticks()*250` (`tcb_new`). O `rand32` é um xorshift semeado por `rdtsc` em `kernel/main.c`, **não** o CSPRNG de `crypto.c` |

Não tem: escala de janela, SACK, timestamps, keepalive, Nagle explícito, urgent, reordenação.

### DHCP — [dhcp.c](../../../kernel/net/dhcp.c)

Cliente RFC 2131: DISCOVER → OFFER → REQUEST → ACK, renovação em T1 e T2 (padrões: metade e 7/8 da concessão; 3600 s
sem a opção 51). Lê as opções 1, 3, 6, 51, 54, 58 e 59; um servidor DNS só. Ao configurar, `net_on_configured` loga
`net: configurado por DHCP: ...` e manda a notificação "Rede conectada". **Não há IP estático** nem configuração
manual no kernel.

### DNS — [dns.c](../../../kernel/net/dns.c)

Cliente assíncrono (`dns_resolve`, `dns_resolve6`): registros A e AAAA, cache de 32 entradas por (nome, tipo), TTL
limitado a 30 s–1 dia, cache negativo de 10 s, até 6 CNAMEs seguidos, 4 tentativas a cada 1,5 s, id sorteado, porta
efêmera. Servidor: o do DHCP, senão o gateway; numa rede só IPv6, o RDNSS do RA. Sem DNS sobre TCP, sem DNSSEC, sem
`/etc/hosts`.

### Cliente HTTP do kernel — [http.c](../../../kernel/net/http.c)

HTTP/1.1 assíncrono (`http_get`, `http_post`, `http_request`, `http_poll`): DNS → TCP → TLS (para `https://`) →
pedido; corpo por Content-Length, chunked ou até o fechamento; até 5 redirecionamentos; 15 s de inatividade; corpo
até 128 MB por padrão; URL até `MOS_URL_MAX` = 8192. Sempre `Connection: close` e `Accept-Encoding: identity` (sem
gzip, sem keep-alive, sem HTTP/2). Quem usa: o navegador Horizonte e o motor web (`kernel/web/*`), a atualização
(`kernel/fs/update.c`) e apps do desktop (Terminal, Bolsa, Mapas, Tempo, Referência). Os apps de macOS **não** usam
este cliente: o HTTP deles é o `mnet` do libSystem ([docs/rede-apps.md](../../rede-apps.md)).

### Sockets dos apps — [usersock.c](../../../kernel/net/usersock.c) e [userudp.c](../../../kernel/net/userudp.c)

- `SYS_NET` (43) expõe aos processos a pilha TCP/DNS do kernel: `MOS_NET_RESOLVE/RESOLVE6`, `CONNECT/CONNECT6`,
  `LISTEN`, `ACCEPT`, `SEND`, `RECV`, `STATE`, `AVAIL`, `CLOSE`, `INFO/INFO6`, `ADDRS`, `ICMP_SEND/RECV`. Até 64
  sockets (`USOCKS`), cada um preso ao pid; `net_user_exit` fecha os de um processo que sai. Tudo é não-bloqueante:
  o libSystem espera com `SYS_SLEEP` e pergunta de novo. O lado do libSystem é
  `userland/libsystem/sockets_inet.inc` (dual-stack, `IPV6_V6ONLY`, poll/kqueue).
- O TLS dos apps também passa por aqui (`MOS_NET_TLS_*`, "sockets de memória" com id ≥ `TCP_MEM_BASE`): ver
  [tls.md](tls.md).
- UDP (`MOS_NET_UDP_*`): 128 sockets, fila de 128 datagramas e 256 KiB por socket, IPv4/IPv6, laço local, broadcast
  e multicast de saída. Multicast de entrada só chega ao grupo que a placa já entrega (não há `IP_ADD_MEMBERSHIP`
  nem IGMP). Portas de serviços do kernel (DHCP, DNS) são recusadas no `bind`.
- Testado no QEMU: TCP 16/16 (`tools/build-nettest.ps1`, `userland/tests-net`, HTTP/1.1 200 de example.com
  bloqueante, não-bloqueante + poll e kqueue, [docs/compat-apps.md](../../compat-apps.md)); UDP 34/34
  (`tools/build-udptest.ps1`, [docs/falta-compat.md](../../falta-compat.md)); IPv6 11/11
  (`tools/build-nettest6.ps1`). Os três scripts são de PowerShell (fluxo Windows); o `tools/build.sh` não os roda.

### AF_UNIX — [unix.c](../../../kernel/net/unix.c)

`SYS_UNIX` (61), sem ligação com a pilha IP: stream e datagrama, `socketpair`, nomes no VFS, `SCM_RIGHTS` (até 16
descritores), `LOCAL_PEERCRED`/`LOCAL_PEERPID`. Limites: 128 sockets, 64 nomes, stream de 16 KiB, datagrama de 8192
bytes com fila de 32. É o transporte do XPC e do AX. O contrato completo e os stubs (`SO_ERROR` sempre 0,
`setsockopt` sem efeito) estão em [docs/af-unix.md](../../af-unix.md).

## Como testar

- Host (roda no `tools/build.sh`):
  `gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/r8169_host.c kernel/dev/r8169.c -o /tmp/r8169_host && /tmp/r8169_host`.
- VM: o QEMU dá uma e1000 com user-net (`tools/qemu-mac.sh`, `run.ps1`; `-NoNet` em `run.ps1` tira a placa para o
  rádio simulado do Wi-Fi virar a interface ativa). No serial, procurar `e1000: ...`, `net: interface ... registrada`
  e `net: configurado por DHCP`.
- Não há driver **virtio-net**: o comentário de `netdev_t` em [net.h](../../../kernel/include/net.h) cita
  "virtio-net" como exemplo, mas nenhum arquivo o implementa. Uma VM com `-device virtio-net-pci` fica sem rede com
  fio.

## O que não existe

- Interrupções/MSI em qualquer placa de rede; offload de checksum, TSO/LRO, jumbo frames, VLAN, Wake-on-LAN.
- Mais de uma interface ativa, tabela de rotas, IP estático, bridge, NAT, firewall/filtro de pacotes.
- Fragmentação IPv4/IPv6, PMTU, ICMP de erro, MLD/IGMP, DHCPv6.
- Driver virtio-net, USB-Ethernet (CDC-ECM/NCM, RNDIS), outras placas além das três acima.
