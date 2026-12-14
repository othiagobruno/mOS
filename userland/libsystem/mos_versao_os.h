/*
 * mOS libSystem — a versão do macOS que o mOS informa aos apps, num lugar só.
 * Quem lê daqui (todos precisam dar o mesmo número):
 *   - o #available/@available: __isPlatformVersionAtLeast, _availability_version_check e
 *     os_system_version_get_current_version (objc.c);
 *   - o runtime Swift: _swift_stdlib_operatingSystemVersion (swift_rt_grok.c);
 *   - o sysctl: kern.osproductversion, kern.osversion, kern.osrelease e kern.version (sysctl.c);
 *   - o NSProcessInfo: operatingSystemVersion e afins (nsurl.c), o SystemVersion do CF (cf_sysversion.c) e o Gestalt
 *     (cs_legacy.c), que leem o sysctl.
 * O número é a versão do MacOSX.sdk com que o mOS compila e cuja cobertura mede (SDKSettings.json: 27.2). O build e o
 * iOSSupport vêm do SystemVersion.plist desse SDK (ProductBuildVersion 26B118, iOSSupportVersion 27.2). O Darwin
 * acompanha o número do macOS desde o 26: um Mac com o macOS 27.2.1 dá `uname -r` 27.2.0 (medido no host do build).
 */
#ifndef MOS_VERSAO_OS_H
#define MOS_VERSAO_OS_H

#define MOS_OS_MAIOR 27
#define MOS_OS_MENOR 2
#define MOS_OS_CORRECAO 0
#define MOS_OS_PRODUTO "27.2"               /* kern.osproductversion, ProductVersion */
#define MOS_OS_BUILD "26B118"               /* kern.osversion, ProductBuildVersion */
#define MOS_DARWIN_RELEASE "27.2.0"         /* kern.osrelease, uname -r */
#define MOS_IOSSUPPORT "27.2"               /* kern.iossupportversion: o iOSSupport do Mac Catalyst acompanha o macOS */

/* O sistema é pelo menos maior.menor.correção? A ordem é a do compiler-rt (os_version_check) e do
 * -[NSProcessInfo isOperatingSystemAtLeastVersion:]: maior, depois menor, depois correção. Vale para o #available
 * (objc.c) e para o NSProcessInfo (nsurl.c), que antes divergiam. */
static inline int mos_os_pelo_menos(long maior, long menor, long correcao) {
    if (maior != MOS_OS_MAIOR) return maior < MOS_OS_MAIOR;
    if (menor != MOS_OS_MENOR) return menor < MOS_OS_MENOR;
    return correcao <= MOS_OS_CORRECAO;
}

#endif
