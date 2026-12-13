/*
 * mOS libSystem — NetFS.framework (montar compartilhamentos de rede: smb://, afp://, nfs://, webdav).
 *
 * O mOS não tem cliente SMB, AFP, NFS nem WebDAV no kernel, então nenhuma montagem de rede é possível. A API pública
 * (NetFS.h) responde como o macOS responde a um esquema que ele não sabe montar: NetFSMountURLSync/Async devolvem
 * ENOTSUP e não criam ponto de montagem; o bloco do Async não é chamado (a Apple só o chama quando o retorno é 0).
 * NetFSGetSupportedSchemes devolve a lista vazia. A interface de plug-in (NetFSPlugin.h) não acha plug-in nenhum.
 * As funções privadas com assinatura conhecida (Mount*, netfs_*, que devolvem um errno) também dão ENOTSUP.
 * Ver docs/arquivos-volumes-plano.md.
 */
#include "sys.h"
#include "libc.h"

typedef void *id;
void *malloc(size_t n);
id CFArrayCreate(void *alloc, const void **vals, long n, const void *cb);
extern const char kCFTypeArrayCallBacks;
long CFStringGetLength(id s);
long CFStringGetMaximumSizeForEncoding(long len, u32 enc);
u8 CFStringGetCString(id s, char *buf, long max, u32 enc);

#define NETFS_ENOTSUP 45                        /* ENOTSUP do macOS */
#define NETFS_E_NOINTERFACE ((i32)0x80000004)

int NetFSMountURLSync(id url, id mountpath, id user, id passwd, id open_opts, id mount_opts, id *mountpoints) {
    (void)url; (void)mountpath; (void)user; (void)passwd; (void)open_opts; (void)mount_opts;
    if (mountpoints) *mountpoints = 0;
    return NETFS_ENOTSUP;
}
int NetFSMountURLAsync(id url, id mountpath, id user, id passwd, id open_opts, id mount_opts, void **req, void *q, void *blk) {
    (void)url; (void)mountpath; (void)user; (void)passwd; (void)open_opts; (void)mount_opts; (void)q; (void)blk;
    if (req) *req = 0;
    return NETFS_ENOTSUP;
}
int NetFSMountURLCancel(void *req) { (void)req; return NETFS_ENOTSUP; }
int NetFSMountURLWithAuthenticationSync(id url, id mountpath, id open_opts, id mount_opts, id *mountpoints) {
    (void)url; (void)mountpath; (void)open_opts; (void)mount_opts;
    if (mountpoints) *mountpoints = 0;
    return NETFS_ENOTSUP;
}
id NetFSMountURLProbe(id hostname) { (void)hostname; return 0; }          /* nenhum servidor achado */
id NetFSCopyURLForRemountingVolume(id localPathURL) { (void)localPathURL; return 0; }   /* não há volume de rede */
id NetFSCopyURLForRemountingVolumeURL(id localPathURL) { (void)localPathURL; return 0; }
id NetFSGetSupportedSchemes(void) {
    static id empty;
    if (!empty) empty = CFArrayCreate(0, 0, 0, &kCFTypeArrayCallBacks);
    return empty;
}
/* NetFSUtil.h: cópia em C (UTF-8) de uma CFString, que quem chama solta com free() */
char *NetFSCFStringtoCString(id s) {
    if (!s) return 0;
    long max = CFStringGetMaximumSizeForEncoding(CFStringGetLength(s), 0x08000100u) + 1;
    char *b = malloc((size_t)max);
    if (b && !CFStringGetCString(s, b, max, 0x08000100u)) b[0] = 0;
    return b;
}

/* NetFSPlugin.h (COM do CFPlugIn): sem plug-ins de sistema de arquivos de rede */
u32 NetFSInterface_AddRef(void *p) { (void)p; return 1; }
u32 NetFSInterface_Release(void *p) { (void)p; return 0; }
void *NetFS_CreateInterface(void *factory, void *tbl) { (void)factory; (void)tbl; return 0; }
i32 NetFSQueryInterface(void *self, u8 iid[16], void **ppv) { (void)self; (void)iid; if (ppv) *ppv = 0; return NETFS_E_NOINTERFACE; }

/* privadas que devolvem um errno (o mesmo contrato do Sync) */
int MountCompleteURL(void) { return NETFS_ENOTSUP; }
int MountServerURL(void) { return NETFS_ENOTSUP; }
int MountURLWithAuthentication(void) { return NETFS_ENOTSUP; }
int UnmountServerURL(void) { return NETFS_ENOTSUP; }
int NetFSMountHomeDirectoryWithAuthentication(void) { return NETFS_ENOTSUP; }
int NetFSUnmountHomeDirectory(void) { return NETFS_ENOTSUP; }
int netfs_Mount(void) { return NETFS_ENOTSUP; }
int netfs_MountURLWithAuthenticationSync(void) { return NETFS_ENOTSUP; }
int netfs_MountURLWithAuthenticationAsync(void) { return NETFS_ENOTSUP; }
int netfs_ConnectToServerSync(void) { return NETFS_ENOTSUP; }
int netfs_ConnectToServerAsync(void) { return NETFS_ENOTSUP; }
int netfs_OpenSession(void) { return NETFS_ENOTSUP; }
int netfs_EnumerateShares(void) { return NETFS_ENOTSUP; }
int netfs_GetServerInfo(void) { return NETFS_ENOTSUP; }
int netfs_CancelAsyncMount(void) { return NETFS_ENOTSUP; }
int netfs_Cancel(void) { return NETFS_ENOTSUP; }
int netfs_CloseSession(void) { return 0; }
