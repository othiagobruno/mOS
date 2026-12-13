/*
 * mOS libSystem — overlay Swift do IOKit (libswiftIOKit.dylib).
 *
 * O Swift não importa os kIOReturn* do IOReturn.h: eles são macros com função
 * (iokit_common_err(0x2bc)). O overlay da Apple os publica como variáveis
 * globais calculadas, `public var kIOReturnError: Int32 { get }`, e um app
 * Swift chama o getter pelo nome mangled ($s5IOKit<n><nome>s5Int32Vvg).
 * Cada getter devolve o mesmo número do header: sys_iokit (0xe0000000) |
 * sub_iokit_common (0) | código. O swiftcall de um getter sem argumentos que
 * devolve Int32 usa eax (x86_64) e w0 (arm64), os mesmos registradores da
 * ABI C, e o atributo deixa o compilador emitir a convenção nos dois alvos.
 * A tabela é a lista inteira do IOReturn.h, não só os nomes do corpus.
 */
#define MOS_SWIFT __attribute__((swiftcall))
#define IOKIT_COMMON_ERR(c) ((int)(0xe0000000u | (c)))

#define KIORETURN_LIST(X) \
    X(14, kIOReturnError, 0x2bc) \
    X(17, kIOReturnNoMemory, 0x2bd) \
    X(20, kIOReturnNoResources, 0x2be) \
    X(17, kIOReturnIPCError, 0x2bf) \
    X(17, kIOReturnNoDevice, 0x2c0) \
    X(22, kIOReturnNotPrivileged, 0x2c1) \
    X(20, kIOReturnBadArgument, 0x2c2) \
    X(19, kIOReturnLockedRead, 0x2c3) \
    X(20, kIOReturnLockedWrite, 0x2c4) \
    X(24, kIOReturnExclusiveAccess, 0x2c5) \
    X(21, kIOReturnBadMessageID, 0x2c6) \
    X(20, kIOReturnUnsupported, 0x2c7) \
    X(16, kIOReturnVMError, 0x2c8) \
    X(22, kIOReturnInternalError, 0x2c9) \
    X(16, kIOReturnIOError, 0x2ca) \
    X(19, kIOReturnCannotLock, 0x2cc) \
    X(16, kIOReturnNotOpen, 0x2cd) \
    X(20, kIOReturnNotReadable, 0x2ce) \
    X(20, kIOReturnNotWritable, 0x2cf) \
    X(19, kIOReturnNotAligned, 0x2d0) \
    X(17, kIOReturnBadMedia, 0x2d1) \
    X(18, kIOReturnStillOpen, 0x2d2) \
    X(17, kIOReturnRLDError, 0x2d3) \
    X(17, kIOReturnDMAError, 0x2d4) \
    X(13, kIOReturnBusy, 0x2d5) \
    X(16, kIOReturnTimeout, 0x2d6) \
    X(16, kIOReturnOffline, 0x2d7) \
    X(17, kIOReturnNotReady, 0x2d8) \
    X(20, kIOReturnNotAttached, 0x2d9) \
    X(19, kIOReturnNoChannels, 0x2da) \
    X(16, kIOReturnNoSpace, 0x2db) \
    X(19, kIOReturnPortExists, 0x2dd) \
    X(19, kIOReturnCannotWire, 0x2de) \
    X(20, kIOReturnNoInterrupt, 0x2df) \
    X(17, kIOReturnNoFrames, 0x2e0) \
    X(24, kIOReturnMessageTooLarge, 0x2e1) \
    X(21, kIOReturnNotPermitted, 0x2e2) \
    X(16, kIOReturnNoPower, 0x2e3) \
    X(16, kIOReturnNoMedia, 0x2e4) \
    X(25, kIOReturnUnformattedMedia, 0x2e5) \
    X(24, kIOReturnUnsupportedMode, 0x2e6) \
    X(17, kIOReturnUnderrun, 0x2e7) \
    X(16, kIOReturnOverrun, 0x2e8) \
    X(20, kIOReturnDeviceError, 0x2e9) \
    X(21, kIOReturnNoCompletion, 0x2ea) \
    X(16, kIOReturnAborted, 0x2eb) \
    X(20, kIOReturnNoBandwidth, 0x2ec) \
    X(22, kIOReturnNotResponding, 0x2ed) \
    X(18, kIOReturnIsoTooOld, 0x2ee) \
    X(18, kIOReturnIsoTooNew, 0x2ef) \
    X(17, kIOReturnNotFound, 0x2f0) \
    X(16, kIOReturnInvalid, 0x1) \

/* $s5IOKit + comprimento + nome + s5Int32V (tipo) + vg (getter) */
#define KIORETURN_GETTER(len, name, code) \
    MOS_SWIFT int $s5IOKit##len##name##s5Int32Vvg(void) { return IOKIT_COMMON_ERR(code); }
KIORETURN_LIST(KIORETURN_GETTER)
