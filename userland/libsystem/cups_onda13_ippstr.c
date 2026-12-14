/*
 * mOS libSystem — nomes do IPP no libcups (cups/ipp.h): operações, status, tags, estados e os valores enum dos
 * atributos (finishings, job-state, printer-state...). As palavras-chave são as do registro IANA do IPP e as
 * extensões do CUPS, as mesmas que o libcups do macOS devolve; um valor sem nome sai em hexadecimal ou decimal,
 * como lá.
 */
#include "cups_onda13.h"
typedef struct { int v; const char *s; } cups13_par;

static const cups13_par cups13_ops[] = {
    {0x0002, "Print-Job"},
    {0x0003, "Print-URI"},
    {0x0004, "Validate-Job"},
    {0x0005, "Create-Job"},
    {0x0006, "Send-Document"},
    {0x0007, "Send-URI"},
    {0x0008, "Cancel-Job"},
    {0x0009, "Get-Job-Attributes"},
    {0x000a, "Get-Jobs"},
    {0x000b, "Get-Printer-Attributes"},
    {0x000c, "Hold-Job"},
    {0x000d, "Release-Job"},
    {0x000e, "Restart-Job"},
    {0x0010, "Pause-Printer"},
    {0x0011, "Resume-Printer"},
    {0x0012, "Purge-Jobs"},
    {0x0013, "Set-Printer-Attributes"},
    {0x0014, "Set-Job-Attributes"},
    {0x0015, "Get-Printer-Supported-Values"},
    {0x0016, "Create-Printer-Subscriptions"},
    {0x0017, "Create-Job-Subscriptions"},
    {0x0018, "Get-Subscription-Attributes"},
    {0x0019, "Get-Subscriptions"},
    {0x001a, "Renew-Subscription"},
    {0x001b, "Cancel-Subscription"},
    {0x001c, "Get-Notifications"},
    {0x001d, "(Send-Notifications)"},
    {0x001e, "Get-Resource-Attributes"},
    {0x001f, "(Get-Resource-Data)"},
    {0x0020, "Get-Resources"},
    {0x0021, "(Get-Printer-Support-Files)"},
    {0x0022, "Enable-Printer"},
    {0x0023, "Disable-Printer"},
    {0x0024, "Pause-Printer-After-Current-Job"},
    {0x0025, "Hold-New-Jobs"},
    {0x0026, "Release-Held-New-Jobs"},
    {0x0027, "Deactivate-Printer"},
    {0x0028, "Activate-Printer"},
    {0x0029, "Restart-Printer"},
    {0x002a, "Shutdown-Printer"},
    {0x002b, "Startup-Printer"},
    {0x002c, "Reprocess-Job"},
    {0x002d, "Cancel-Current-Job"},
    {0x002e, "Suspend-Current-Job"},
    {0x002f, "Resume-Job"},
    {0x0030, "Promote-Job"},
    {0x0031, "Schedule-Job-After"},
    {0x0033, "Cancel-Document"},
    {0x0034, "Get-Document-Attributes"},
    {0x0035, "Get-Documents"},
    {0x0036, "Delete-Document"},
    {0x0037, "Set-Document-Attributes"},
    {0x0038, "Cancel-Jobs"},
    {0x0039, "Cancel-My-Jobs"},
    {0x003a, "Resubmit-Job"},
    {0x003b, "Close-Job"},
    {0x003c, "Identify-Printer"},
    {0x003d, "Validate-Document"},
    {0x003e, "Add-Document-Images"},
    {0x003f, "Acknowledge-Document"},
    {0x0040, "Acknowledge-Identify-Printer"},
    {0x0041, "Acknowledge-Job"},
    {0x0042, "Fetch-Document"},
    {0x0043, "Fetch-Job"},
    {0x0044, "Get-Output-Device-Attributes"},
    {0x0045, "Update-Active-Jobs"},
    {0x0046, "Deregister-Output-Device"},
    {0x0047, "Update-Document-Status"},
    {0x0048, "Update-Job-Status"},
    {0x0049, "Update-Output-Device-Attributes"},
    {0x004a, "Get-Next-Document-Data"},
    {0x004b, "Allocate-Printer-Resources"},
    {0x004c, "Create-Printer"},
    {0x004d, "Deallocate-Printer-Resources"},
    {0x004e, "Delete-Printer"},
    {0x004f, "Get-Printers"},
    {0x0050, "Shutdown-One-Printer"},
    {0x0051, "Startup-One-Printer"},
    {0x0052, "Cancel-Resource"},
    {0x0053, "Create-Resource"},
    {0x0054, "Install-Resource"},
    {0x0055, "Send-Resource-Data"},
    {0x0056, "Set-Resource-Attributes"},
    {0x0057, "Create-Resource-Subscriptions"},
    {0x0058, "Create-System-Subscriptions"},
    {0x0059, "Disable-All-Printers"},
    {0x005a, "Enable-All-Printers"},
    {0x005b, "Get-System-Attributes"},
    {0x005c, "Get-System-Supported-Values"},
    {0x005d, "Pause-All-Printers"},
    {0x005e, "Pause-All-Printers-After-Current-Job"},
    {0x005f, "Register-Output-Device"},
    {0x0060, "Restart-System"},
    {0x0061, "Resume-All-Printers"},
    {0x0062, "Set-System-Attributes"},
    {0x0063, "Shutdown-All-Printers"},
    {0x0064, "Startup-All-Printers"},
    {0x4000, "windows-ext"},
    {0x4001, "CUPS-Get-Default"},
    {0x4002, "CUPS-Get-Printers"},
    {0x4003, "CUPS-Add-Modify-Printer"},
    {0x4004, "CUPS-Delete-Printer"},
    {0x4005, "CUPS-Get-Classes"},
    {0x4006, "CUPS-Add-Modify-Class"},
    {0x4007, "CUPS-Delete-Class"},
    {0x4008, "CUPS-Accept-Jobs"},
    {0x4009, "CUPS-Reject-Jobs"},
    {0x400a, "CUPS-Set-Default"},
    {0x400b, "CUPS-Get-Devices"},
    {0x400c, "CUPS-Get-PPDs"},
    {0x400d, "CUPS-Move-Job"},
    {0x400e, "CUPS-Authenticate-Job"},
    {0x400f, "CUPS-Get-PPD"},
    {0x4027, "CUPS-Get-Document"},
    {0x4028, "CUPS-Create-Local-Printer"},
};
static const cups13_par cups13_erros[] = {
    {0x0000, "successful-ok"},
    {0x0001, "successful-ok-ignored-or-substituted-attributes"},
    {0x0002, "successful-ok-conflicting-attributes"},
    {0x0003, "successful-ok-ignored-subscriptions"},
    {0x0004, "(successful-ok-ignored-notifications)"},
    {0x0005, "successful-ok-too-many-events"},
    {0x0006, "(successful-ok-but-cancel-subscription)"},
    {0x0007, "successful-ok-events-complete"},
    {0x0200, "redirection-other-site"},
    {0x0280, "cups-see-other"},
    {0x0400, "client-error-bad-request"},
    {0x0401, "client-error-forbidden"},
    {0x0402, "client-error-not-authenticated"},
    {0x0403, "client-error-not-authorized"},
    {0x0404, "client-error-not-possible"},
    {0x0405, "client-error-timeout"},
    {0x0406, "client-error-not-found"},
    {0x0407, "client-error-gone"},
    {0x0408, "client-error-request-entity-too-large"},
    {0x0409, "client-error-request-value-too-long"},
    {0x040a, "client-error-document-format-not-supported"},
    {0x040b, "client-error-attributes-or-values-not-supported"},
    {0x040c, "client-error-uri-scheme-not-supported"},
    {0x040d, "client-error-charset-not-supported"},
    {0x040e, "client-error-conflicting-attributes"},
    {0x040f, "client-error-compression-not-supported"},
    {0x0410, "client-error-compression-error"},
    {0x0411, "client-error-document-format-error"},
    {0x0412, "client-error-document-access-error"},
    {0x0413, "client-error-attributes-not-settable"},
    {0x0414, "client-error-ignored-all-subscriptions"},
    {0x0415, "client-error-too-many-subscriptions"},
    {0x0416, "(client-error-ignored-all-notifications)"},
    {0x0417, "(client-error-client-print-support-file-not-found)"},
    {0x0418, "client-error-document-password-error"},
    {0x0419, "client-error-document-permission-error"},
    {0x041a, "client-error-document-security-error"},
    {0x041b, "client-error-document-unprintable-error"},
    {0x041c, "client-error-account-info-needed"},
    {0x041d, "client-error-account-closed"},
    {0x041e, "client-error-account-limit-reached"},
    {0x041f, "client-error-account-authorization-failed"},
    {0x049c, "cups-error-account-info-needed"},
    {0x049d, "cups-error-account-closed"},
    {0x049e, "cups-error-account-limit-reached"},
    {0x049f, "cups-error-account-authorization-failed"},
    {0x0500, "server-error-internal-error"},
    {0x0501, "server-error-operation-not-supported"},
    {0x0502, "server-error-service-unavailable"},
    {0x0503, "server-error-version-not-supported"},
    {0x0504, "server-error-device-error"},
    {0x0505, "server-error-temporary-error"},
    {0x0506, "server-error-not-accepting-jobs"},
    {0x0507, "server-error-busy"},
    {0x0508, "server-error-job-canceled"},
    {0x0509, "server-error-multiple-document-jobs-not-supported"},
    {0x050a, "server-error-printer-is-deactivated"},
    {0x050b, "server-error-too-many-jobs"},
    {0x050c, "server-error-too-many-documents"},
    {0x1000, "cups-authentication-canceled"},
    {0x1001, "cups-pki-error"},
    {0x1002, "cups-upgrade-required"},
};
static const cups13_par cups13_tags[] = {
    {0x00, "zero"},
    {0x01, "operation-attributes-tag"},
    {0x02, "job-attributes-tag"},
    {0x03, "end-of-attributes-tag"},
    {0x04, "printer-attributes-tag"},
    {0x05, "unsupported-attributes-tag"},
    {0x06, "subscription-attributes-tag"},
    {0x07, "event-notification-attributes-tag"},
    {0x08, "resource-attributes-tag"},
    {0x09, "document-attributes-tag"},
    {0x0a, "system-attributes-tag"},
    {0x10, "unsupported"},
    {0x11, "default"},
    {0x12, "unknown"},
    {0x13, "no-value"},
    {0x15, "not-settable"},
    {0x16, "delete-attribute"},
    {0x17, "admin-define"},
    {0x21, "integer"},
    {0x22, "boolean"},
    {0x23, "enum"},
    {0x30, "octetString"},
    {0x31, "dateTime"},
    {0x32, "resolution"},
    {0x33, "rangeOfInteger"},
    {0x34, "collection"},
    {0x35, "textWithLanguage"},
    {0x36, "nameWithLanguage"},
    {0x37, "endCollection"},
    {0x41, "textWithoutLanguage"},
    {0x42, "nameWithoutLanguage"},
    {0x44, "keyword"},
    {0x45, "uri"},
    {0x46, "uriScheme"},
    {0x47, "charset"},
    {0x48, "naturalLanguage"},
    {0x49, "mimeMediaType"},
    {0x4a, "memberAttrName"},
};
static const cups13_par cups13_e_finishings[] = {
    {3, "none"},
    {4, "staple"},
    {5, "punch"},
    {6, "cover"},
    {7, "bind"},
    {8, "saddle-stitch"},
    {9, "edge-stitch"},
    {10, "fold"},
    {11, "trim"},
    {12, "bale"},
    {13, "booklet-maker"},
    {14, "jog-offset"},
    {15, "coat"},
    {16, "laminate"},
    {20, "staple-top-left"},
    {21, "staple-bottom-left"},
    {22, "staple-top-right"},
    {23, "staple-bottom-right"},
    {24, "edge-stitch-left"},
    {25, "edge-stitch-top"},
    {26, "edge-stitch-right"},
    {27, "edge-stitch-bottom"},
    {28, "staple-dual-left"},
    {29, "staple-dual-top"},
    {30, "staple-dual-right"},
    {31, "staple-dual-bottom"},
    {32, "staple-triple-left"},
    {33, "staple-triple-top"},
    {34, "staple-triple-right"},
    {35, "staple-triple-bottom"},
    {50, "bind-left"},
    {51, "bind-top"},
    {52, "bind-right"},
    {53, "bind-bottom"},
    {60, "trim-after-pages"},
    {61, "trim-after-documents"},
    {62, "trim-after-copies"},
    {63, "trim-after-job"},
    {70, "punch-top-left"},
    {71, "punch-bottom-left"},
    {72, "punch-top-right"},
    {73, "punch-bottom-right"},
    {74, "punch-dual-left"},
    {75, "punch-dual-top"},
    {76, "punch-dual-right"},
    {77, "punch-dual-bottom"},
    {78, "punch-triple-left"},
    {79, "punch-triple-top"},
    {80, "punch-triple-right"},
    {81, "punch-triple-bottom"},
    {82, "punch-quad-left"},
    {83, "punch-quad-top"},
    {84, "punch-quad-right"},
    {85, "punch-quad-bottom"},
    {86, "punch-multiple-left"},
    {87, "punch-multiple-top"},
    {88, "punch-multiple-right"},
    {89, "punch-multiple-bottom"},
    {90, "fold-accordion"},
    {91, "fold-double-gate"},
    {92, "fold-gate"},
    {93, "fold-half"},
    {94, "fold-half-z"},
    {95, "fold-left-gate"},
    {96, "fold-letter"},
    {97, "fold-parallel"},
    {98, "fold-poster"},
    {99, "fold-right-gate"},
    {100, "fold-z"},
    {101, "fold-engineering-z"},
};
static const cups13_par cups13_e_docstate[] = {
    {3, "pending"},
    {5, "processing"},
    {6, "processing-stopped"},
    {7, "canceled"},
    {8, "aborted"},
    {9, "completed"},
};
static const cups13_par cups13_e_collation[] = {
    {3, "uncollated-sheets"},
    {4, "collated-documents"},
    {5, "uncollated-documents"},
};
static const cups13_par cups13_e_jobstate[] = {
    {3, "pending"},
    {4, "pending-held"},
    {5, "processing"},
    {6, "processing-stopped"},
    {7, "canceled"},
    {8, "aborted"},
    {9, "completed"},
};
static const cups13_par cups13_e_orient[] = {
    {3, "portrait"},
    {4, "landscape"},
    {5, "reverse-landscape"},
    {6, "reverse-portrait"},
    {7, "none"},
};
static const cups13_par cups13_e_quality[] = {
    {3, "draft"},
    {4, "normal"},
    {5, "high"},
};
static const cups13_par cups13_e_pstate[] = {
    {3, "idle"},
    {4, "processing"},
    {5, "stopped"},
};
static const cups13_par cups13_e_rstate[] = {
    {3, "pending"},
    {4, "available"},
    {5, "installed"},
    {6, "canceled"},
    {7, "aborted"},
};
static const cups13_par cups13_e_sstate[] = {
    {3, "idle"},
    {4, "processing"},
    {5, "stopped"},
};

#define N(t) ((int)(sizeof t / sizeof *t))
static char cups13_numbuf[32];

const char *ippOpString(ipp_op_t op) {
    for (int i = 0; i < N(cups13_ops); i++) if (cups13_ops[i].v == (int)op) return cups13_ops[i].s;
    snprintf(cups13_numbuf, sizeof cups13_numbuf, "0x%04x", (unsigned)op);
    return cups13_numbuf;
}
ipp_op_t ippOpValue(const char *nome) {
    if (!nome) return IPP_OP_CUPS_INVALID;
    if (!strncmp(nome, "0x", 2)) return (ipp_op_t)strtol(nome + 2, 0, 16);
    for (int i = 0; i < N(cups13_ops); i++) if (!strcasecmp(nome, cups13_ops[i].s)) return (ipp_op_t)cups13_ops[i].v;
    if (!strcasecmp(nome, "CUPS-Add-Class")) return IPP_OP_CUPS_ADD_MODIFY_CLASS;       /* nomes antigos */
    if (!strcasecmp(nome, "CUPS-Add-Printer")) return IPP_OP_CUPS_ADD_MODIFY_PRINTER;
    return IPP_OP_CUPS_INVALID;
}

const char *ippErrorString(ipp_status_t e) {
    for (int i = 0; i < N(cups13_erros); i++) if (cups13_erros[i].v == (int)e) return cups13_erros[i].s;
    snprintf(cups13_numbuf, sizeof cups13_numbuf, "0x%04X", (unsigned)e);
    return cups13_numbuf;
}
ipp_status_t ippErrorValue(const char *nome) {
    if (!nome) return (ipp_status_t)-1;
    for (int i = 0; i < N(cups13_erros); i++) {
        const char *s = cups13_erros[i].s;
        if (*s == '(') {                        /* nome obsoleto entre parênteses: compara sem eles */
            size_t L = strlen(s);
            if (strlen(nome) == L - 2 && !strncasecmp(nome, s + 1, L - 2)) return (ipp_status_t)cups13_erros[i].v;
        } else if (!strcasecmp(nome, s)) return (ipp_status_t)cups13_erros[i].v;
    }
    return (ipp_status_t)-1;
}

const char *ippTagString(ipp_tag_t tag) {
    for (int i = 0; i < N(cups13_tags); i++) if (cups13_tags[i].v == (int)tag) return cups13_tags[i].s;
    if ((int)tag >= 0 && (int)tag < 0x4b) {
        snprintf(cups13_numbuf, sizeof cups13_numbuf, "0x%02x", (unsigned)tag);
        return cups13_numbuf;
    }
    return "UNKNOWN";
}
ipp_tag_t ippTagValue(const char *nome) {
    if (!nome) return IPP_TAG_ZERO;
    for (int i = 0; i < N(cups13_tags); i++) if (!strcasecmp(nome, cups13_tags[i].s)) return (ipp_tag_t)cups13_tags[i].v;
    static const struct { const char *n; int v; } apelidos[] = {
        {"operation", IPP_TAG_OPERATION}, {"job", IPP_TAG_JOB}, {"printer", IPP_TAG_PRINTER},
        {"unsupported", IPP_TAG_UNSUPPORTED_GROUP}, {"subscription", IPP_TAG_SUBSCRIPTION},
        {"event", IPP_TAG_EVENT_NOTIFICATION}, {"language", IPP_TAG_LANGUAGE}, {"mimetype", IPP_TAG_MIMETYPE},
        {"name", IPP_TAG_NAME}, {"text", IPP_TAG_TEXT}, {"begCollection", IPP_TAG_BEGIN_COLLECTION},
        {"resource", IPP_TAG_RESOURCE}, {"document", IPP_TAG_DOCUMENT}, {"system", IPP_TAG_SYSTEM},
    };
    for (int i = 0; i < N(apelidos); i++) if (!strcasecmp(nome, apelidos[i].n)) return (ipp_tag_t)apelidos[i].v;
    return IPP_TAG_ZERO;
}

const char *ippStateString(ipp_state_t st) {
    static const char *const nomes[] = {"IPP_STATE_ERROR", "IPP_STATE_IDLE", "IPP_STATE_HEADER", "IPP_STATE_ATTRIBUTE", "IPP_STATE_DATA"};
    return (int)st >= -1 && (int)st <= 3 ? nomes[st + 1] : "UNKNOWN";
}

/* tabela de enum de um atributo; finishings e os -actual/-default/-ready/-supported usam a mesma */
static int tabela_enum(const char *a, const cups13_par **t) {
#define T(nome) do { *t = nome; return N(nome); } while (0)
    if (!strcmp(a, "finishings") || !strcmp(a, "finishings-actual") || !strcmp(a, "finishings-default") ||
        !strcmp(a, "finishings-ready") || !strcmp(a, "finishings-supported") || !strcmp(a, "job-finishings")) T(cups13_e_finishings);
    if (!strcmp(a, "document-state")) T(cups13_e_docstate);
    if (!strcmp(a, "job-collation-type")) T(cups13_e_collation);
    if (!strcmp(a, "job-state")) T(cups13_e_jobstate);
    if (!strncmp(a, "orientation-requested", 21) && (!a[21] || !strcmp(a + 21, "-default") || !strcmp(a + 21, "-supported"))) T(cups13_e_orient);
    if (!strncmp(a, "print-quality", 13) && (!a[13] || !strcmp(a + 13, "-default") || !strcmp(a + 13, "-supported"))) T(cups13_e_quality);
    if (!strcmp(a, "printer-state")) T(cups13_e_pstate);
    if (!strcmp(a, "resource-state")) T(cups13_e_rstate);
    if (!strcmp(a, "system-state")) T(cups13_e_sstate);
#undef T
    *t = 0;
    return 0;
}
const char *ippEnumString(const char *attr, int v) {
    if (attr) {
        if (!strcmp(attr, "operations-supported")) return ippOpString((ipp_op_t)v);
        const cups13_par *t;
        int n = tabela_enum(attr, &t);
        for (int i = 0; i < n; i++) if (t[i].v == v) return t[i].s;
    }
    snprintf(cups13_numbuf, sizeof cups13_numbuf, "%d", v);
    return cups13_numbuf;
}
int ippEnumValue(const char *attr, const char *s) {
    if (!attr || !s) return -1;
    if (*s >= '0' && *s <= '9') return (int)strtol(s, 0, 0);
    if (!strcmp(attr, "operations-supported")) return (int)ippOpValue(s);
    const cups13_par *t;
    int n = tabela_enum(attr, &t);
    for (int i = 0; i < n; i++) if (!strcmp(t[i].s, s)) return t[i].v;
    return -1;
}
