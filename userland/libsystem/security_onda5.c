/*
 * mOS libSystem — Security, onda 5: SecTask a partir de um audit token e o Team ID (SecTask.h).
 *
 * O SecTask do mOS é um CFString (mach.c, security_legacy.c): não há AMFI nem assinatura de código no kernel, e os
 * entitlements respondem do mesmo jeito para todo processo. SecTaskCreateWithAuditToken lê o pid do token (val[5],
 * como o audit_token_to_pid da libbsm) e devolve a mesma tarefa de SecTaskCreateFromSelf quando o token é do próprio
 * processo; de outro processo, uma tarefa com o pid no nome.
 */
#include "foundation.h"
#include "libc.h"

typedef struct { unsigned int val[8]; } audit_token_t;

void *SecTaskCreateFromSelf(void *allocator);
int getpid(void);

void *SecTaskCreateWithAuditToken(void *allocator, audit_token_t token) {
    int pid = (int)token.val[5];
    if (pid <= 0) return 0;                                  /* token sem processo */
    if (pid == getpid()) return SecTaskCreateFromSelf(allocator);
    char b[40];
    snprintf(b, sizeof b, "mOS-sectask:%d", pid);
    return cx_str(b);
}

/* Team ID: só código assinado tem. Todo processo do mOS roda sem assinatura validada (SecTaskGetCodeSignStatus sem
 * CS_VALID, SecTaskCopySigningIdentifier NULL em security.c), e o macOS devolve NULL sem erro para tarefa sem
 * assinatura. Tarefa NULL é erro de parâmetro (errSecParam). */
id CFErrorCreate(void *alloc, id domain, long code, id info);
extern const void *kCFErrorDomainOSStatus;
id SecTaskCopyTeamIdentifier(id task, id *error) {
    if (error) *error = 0;
    if (!task) {
        if (error) *error = CFErrorCreate(0, (id)kCFErrorDomainOSStatus, -50, 0);
        return 0;
    }
    return 0;
}
