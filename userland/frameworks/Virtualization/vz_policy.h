/* Comportamento do Virtualization.framework no mOS.
 * Stub de compatibilidade: as classes existem e cada chamada tem resultado
 * definido. Não há hipervisor. isSupported == 0 é a limitação, não a entrega. */
#pragma once

#define VZ_UNSUPPORTED_MSG "não suportado"
#define VZ_ERROR_DOMAIN "VZErrorDomain"
#define VZ_ERROR_CODE 1
#define VZ_STATE_STOPPED 0

#define VZ_CLASS_LIST(X) \
    X(VZConsoleDeviceConfiguration) \
    X(VZDirectorySharingDeviceConfiguration) \
    X(VZDiskImageStorageDeviceAttachment) \
    X(VZEFIBootLoader) \
    X(VZEFIVariableStore) \
    X(VZEntropyDeviceConfiguration) \
    X(VZFileHandleNetworkDeviceAttachment) \
    X(VZFileHandleSerialPortAttachment) \
    X(VZGenericMachineIdentifier) \
    X(VZGenericPlatformConfiguration) \
    X(VZGraphicsDeviceConfiguration) \
    X(VZKeyboardConfiguration) \
    X(VZLinuxBootLoader) \
    X(VZMACAddress) \
    X(VZMemoryBalloonDeviceConfiguration) \
    X(VZMultipleDirectoryShare) \
    X(VZNATNetworkDeviceAttachment) \
    X(VZNVMExpressControllerDeviceConfiguration) \
    X(VZNetworkDeviceConfiguration) \
    X(VZPointingDeviceConfiguration) \
    X(VZSharedDirectory) \
    X(VZSocketDevice) \
    X(VZSocketDeviceConfiguration) \
    X(VZStorageDeviceConfiguration) \
    X(VZUSBKeyboardConfiguration) \
    X(VZUSBScreenCoordinatePointingDeviceConfiguration) \
    X(VZVirtioBlockDeviceConfiguration) \
    X(VZVirtioConsoleDeviceConfiguration) \
    X(VZVirtioConsolePortConfiguration) \
    X(VZVirtioEntropyDeviceConfiguration) \
    X(VZVirtioFileSystemDeviceConfiguration) \
    X(VZVirtioGraphicsDeviceConfiguration) \
    X(VZVirtioGraphicsScanoutConfiguration) \
    X(VZVirtioNetworkDeviceConfiguration) \
    X(VZVirtioSocketDevice) \
    X(VZVirtioSocketDeviceConfiguration) \
    X(VZVirtioSocketListener) \
    X(VZVirtioTraditionalMemoryBalloonDeviceConfiguration) \
    X(VZVirtualMachine) \
    X(VZVirtualMachineConfiguration) \
    X(VZVmnetNetworkDeviceAttachment)

/* classes que vieram depois (docs/lacunas/: Virtualization.framework), com a superclasse da Apple. O framework
 * (Virtualization.m) declara cada uma com @interface; o libSystem (virtualization_fw.c) usa esta lista.
 * A ordem importa: a superclasse vem antes. */
#define VZ_CLASS_LIST_EXTRA(X) \
    X(VZSerialPortConfiguration, NSObject) \
    X(VZVirtioConsoleDeviceSerialPortConfiguration, VZSerialPortConfiguration) \
    X(VZSerialPortAttachment, NSObject) \
    X(VZFileSerialPortAttachment, VZSerialPortAttachment) \
    X(VZSingleDirectoryShare, NSObject) \
    X(VZBridgedNetworkDeviceAttachment, NSObject) \
    X(VZBridgedNetworkInterface, NSObject) \
    X(VZAudioDeviceConfiguration, NSObject) \
    X(VZVirtioSoundDeviceConfiguration, VZAudioDeviceConfiguration) \
    X(VZVirtioSoundDeviceStreamConfiguration, NSObject) \
    X(VZVirtioSoundDeviceOutputStreamConfiguration, VZVirtioSoundDeviceStreamConfiguration) \
    X(VZVirtioSoundDeviceInputStreamConfiguration, VZVirtioSoundDeviceStreamConfiguration) \
    X(VZAudioOutputStreamSink, NSObject) \
    X(VZHostAudioOutputStreamSink, VZAudioOutputStreamSink) \
    X(VZAudioInputStreamSource, NSObject) \
    X(VZHostAudioInputStreamSource, VZAudioInputStreamSource) \
    X(VZVirtioSocketConnection, NSObject) \
    X(_VZGDBDebugStubConfiguration, NSObject)

/* Overlay Swift do framework: VZVirtualMachine.start/pause/resume(completionHandler: (Result<Void, Error>) -> Void).
 * Métodos de extensão de classe ObjC num módulo Swift: despacho estático, swiftcall, o closure em dois argumentos
 * (função, contexto) e self no registrador swiftself (r13 no x86_64, x20 no arm64). Result<Void, Error> tem uma
 * só carga útil com conteúdo (o caso success é vazio), então cabe num ponteiro: 0 = success, senão a caixa do
 * Error. No Darwin a caixa de um Error pode ser o próprio NSError. O closure é chamado na hora com .failure, como
 * o método ObjC chama o bloco, e fica com quem chamou (parâmetro guaranteed). connect(toPort:completionHandler:)
 * do VZVirtioSocketDevice tem Result com duas cargas (a conexão e o erro), cujo leiaute depende dos bits livres
 * dos ponteiros: fica de fora. ERRFN é uma expressão que devolve o NSError do "não suportado". */
#define VZ_SWIFT_CC __attribute__((swiftcall))
#define VZ_SWIFT_CTX __attribute__((swift_context))
typedef VZ_SWIFT_CC void (*vz_swift_result_fn)(void *result, VZ_SWIFT_CTX void *ctx);
#define VZ_SWIFT_RESULT_METHOD(SYM, ERRFN) \
    VZ_SWIFT_CC void SYM(void *fn, void *ctx, VZ_SWIFT_CTX void *self) { \
        const char *m_ = 0; \
        (void)self; \
        vz_policy_start(&m_); \
        if (fn) ((vz_swift_result_fn)fn)((void *)(ERRFN), ctx); \
    }
#define VZ_SWIFT_OVERLAY(ERRFN) \
    VZ_SWIFT_RESULT_METHOD($sSo16VZVirtualMachineC14VirtualizationE5start17completionHandleryys6ResultOyyts5Error_pGc_tF, ERRFN) \
    VZ_SWIFT_RESULT_METHOD($sSo16VZVirtualMachineC14VirtualizationE5pause17completionHandleryys6ResultOyyts5Error_pGc_tF, ERRFN) \
    VZ_SWIFT_RESULT_METHOD($sSo16VZVirtualMachineC14VirtualizationE6resume17completionHandleryys6ResultOyyts5Error_pGc_tF, ERRFN)

#define VZ_CLASS_PLUS(N) + 1
enum { VZ_CLASS_COUNT = 0 VZ_CLASS_LIST(VZ_CLASS_PLUS) };

/* 0: o hardware virtual não existe neste sistema. */
static inline int vz_policy_supported(void) { return 0; }

/* 0 e *msg = "não suportado". Não há configuração que passe. */
static inline int vz_policy_validate(const char **msg) {
    if (msg) *msg = VZ_UNSUPPORTED_MSG;
    return 0;
}

/* O completion sempre recebe a mensagem de erro. Não há partida. */
static inline void vz_policy_start(const char **msg) {
    if (msg) *msg = VZ_UNSUPPORTED_MSG;
}

static inline int vz_policy_state(void) { return VZ_STATE_STOPPED; }
static inline int vz_policy_can(void) { return 0; }

/* 0: nenhum objeto de disco ou de variáveis EFI é criado. */
static inline int vz_policy_disk(const char **msg) {
    if (msg) *msg = VZ_UNSUPPORTED_MSG;
    return 0;
}
static inline int vz_policy_efi(const char **msg) {
    if (msg) *msg = VZ_UNSUPPORTED_MSG;
    return 0;
}

/* 0: nenhum endereço MAC é fabricado. */
static inline int vz_policy_mac(void) { return 0; }
