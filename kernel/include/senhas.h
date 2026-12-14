/* mOS — cofre do Senhas para o resto do sistema (kernel/apps/scripts.c).
 * A chave vem da senha da conta: o login abre o cofre da sessão e o navegador guarda e preenche logins por aqui.
 * Chame do laço do desktop (usa o VFS). */
#pragma once
#include "kernel.h"

enum { SENHAS_FECHADO = -1, SENHAS_NOVO = 0, SENHAS_IGUAL = 1, SENHAS_MUDOU = 2 };

void senhas_sessao_abrir(const char *account, const char *password);   /* login: deriva e guarda a chave */
void senhas_sessao_fechar(void);
bool senhas_sessao_aberta(void);
/* host/usuário/senha contra o cofre: SENHAS_NOVO (não há item), SENHAS_IGUAL, SENHAS_MUDOU, SENHAS_FECHADO */
int  senhas_status(const char *host, const char *user, const char *pass);
bool senhas_guardar(const char *host, const char *user, const char *pass);   /* cria ou atualiza o item do host+usuário */
/* idx-ésimo login do host (e subdomínios); devolve quantos há (0 = nenhum ou cofre fechado) */
int  senhas_buscar(const char *host, int idx, char *user, int ucap, char *pass, int pcap);
void senhas_trocar_senha(const char *old_password, const char *new_password);   /* reescreve o cofre com a chave nova */
