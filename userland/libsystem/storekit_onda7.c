/* StoreKit: os dois nomes C públicos que faltavam (SKDownload.h e SKReceiptRefreshRequest.h). */
__attribute__((noreturn)) void exit(int code);

/* SKDownload.timeRemaining quando não há estimativa (valor do StoreKit do macOS) */
double SKDownloadTimeRemainingUnknown = -1.0;

/* recibo inválido: o app sai com o código 173, que no macOS pede ao sistema um recibo novo e reabre o app */
void SKTerminateForInvalidReceipt(void) {
    exit(173);
}
