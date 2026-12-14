/*
 * mOS libSystem — declarações do Net-SNMP 5.6.2.1 do macOS (/usr/include/net-snmp do MacOSX.sdk: tipos, constantes
 * e assinaturas, sem os comentários) para os arquivos netsnmp_onda13*.c, que implementam a libnetsnmp.25 e a
 * libnetsnmpagent.25. O Net-SNMP é BSD; o código do mOS é escrito a partir destas declarações, sem copiar o da
 * biblioteca. Os tipos do libc do macOS vêm de tclapr_sis_onda12.h. Os protótipos públicos estão em
 * netsnmp_onda13_p.h (gerado das declarações do SDK).
 */
#ifndef MOS_NETSNMP_ONDA13_H
#define MOS_NETSNMP_ONDA13_H
#include "tclapr_sis_onda12.h"

typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef long long int64_t_ns;
#ifndef MOS_NS13_HOST
typedef struct fd_set { int fds_bits[32]; } fd_set;
#endif
#define NS_FD_SETSIZE 1024
#ifndef FD_SETSIZE
#define FD_SETSIZE NS_FD_SETSIZE
#endif
#ifndef errno
#define errno (*__error())
#endif
#define NS_FD_SET(n, p) ((p)->fds_bits[(unsigned)(n) / 32] |= (int)(1u << ((unsigned)(n) % 32)))
#define NS_FD_CLR(n, p) ((p)->fds_bits[(unsigned)(n) / 32] &= ~(int)(1u << ((unsigned)(n) % 32)))
#define NS_FD_ISSET(n, p) (((p)->fds_bits[(unsigned)(n) / 32] >> ((unsigned)(n) % 32)) & 1)
typedef struct __sFILE FILE;
long ftell(FILE *f);
int fseek(FILE *f, long off, int whence);
char *strcpy(char *d, const char *s);
FILE *fopen(const char *p, const char *m);
FILE *fdopen(int fd, const char *m);
int fclose(FILE *f);
char *fgets(char *b, int n, FILE *f);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
int fprintf(FILE *f, const char *fmt, ...);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int fflush(FILE *f);
int fileno(FILE *f);
int setvbuf(FILE *f, char *b, int mode, size_t n);
int getc(FILE *f);
int ungetc(int c, FILE *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
extern FILE *__stdoutp, *__stderrp;
#define NS_STDOUT __stdoutp
#define NS_STDERR __stderrp
int select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t);
char *strtok_r(char *s, const char *d, char **sv);
char *strcasestr(const char *a, const char *b);
void openlog(const char *ident, int opt, int fac);
void syslog(int pri, const char *fmt, ...);
void closelog(void);
int umask(int m);
struct hostent *gethostbyname(const char *n);
struct mos_ns13_utsname { char sysname[256], nodename[256], release[256], version[256], machine[256]; };
int uname(struct mos_ns13_utsname *u);
void arc4random_buf(void *b, size_t n);
unsigned arc4random(void);
extern int optind;
extern char *optarg;
struct mos_ns13_itimerval { struct timeval it_interval, it_value; };
int setitimer(int which, const struct mos_ns13_itimerval *v, struct mos_ns13_itimerval *o);
void (*signal(int sig, void (*fn)(int)))(int);
char *strerror(int e);
struct passwd *getpwnam(const char *n);
struct group *getgrnam(const char *n);
int getifaddrs(void **ifap);
void freeifaddrs(void *ifa);
int sysctlbyname(const char *n, void *o, size_t *ol, void *ni, size_t nl);
double strtod(const char *s, char **e);
float strtof(const char *s, char **e);
int printf(const char *fmt, ...);
int isatty(int fd);

#define NS_ERRNO (*__error())
static inline unsigned short ns_htons(unsigned short v) { return (unsigned short)((v << 8) | (v >> 8)); }
static inline unsigned ns_htonl(unsigned v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }
#define ns_ntohs ns_htons
#define ns_ntohl ns_htonl
static inline int ns_isdigit(int c) { return c >= '0' && c <= '9'; }
static inline int ns_isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static inline int ns_isalnum(int c) { return ns_isdigit(c) || ns_isalpha(c); }
static inline int ns_isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }
static inline int ns_isxdigit(int c) { return ns_isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static inline int ns_isprint(int c) { return c >= 0x20 && c < 0x7f; }
static inline int ns_tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static inline int ns_hexval(int c) { return ns_isdigit(c) ? c - '0' : (ns_tolower(c) - 'a' + 10); }

/* ------------------------------------------------------------------ net-snmp-config.h / definitions.h */
#define NETSNMP_ENABLE_IPV6 1
#define NETSNMP_WITH_OPAQUE_SPECIAL_TYPES 1
#define NETSNMP_USE_REVERSE_ASNENCODING 1
#define PACKAGE_VERSION "5.6.2.1"
#define NETSNMP_DEFAULT_MIBDIRS "$HOME/.snmp/mibs:/usr/local/share/snmp/mibs:/usr/share/snmp/mibs"
#define NETSNMP_DEFAULT_MIBS ":HOST-RESOURCES-MIB:HOST-RESOURCES-TYPES:UCD-DISKIO-MIB:SNMPv2-MIB:IF-MIB:IP-MIB:TCP-MIB:UDP-MIB:NOTIFICATION-LOG-MIB:DISMAN-EVENT-MIB:DISMAN-SCHEDULE-MIB:UCD-SNMP-MIB:UCD-DEMO-MIB:SNMP-TARGET-MIB:NET-SNMP-AGENT-MIB:SNMP-MPD-MIB:SNMP-USER-BASED-SM-MIB:SNMP-FRAMEWORK-MIB:NET-SNMP-PASS-MIB:NET-SNMP-EXTEND-MIB:UCD-DLMOD-MIB:SNMP-NOTIFICATION-MIB:SNMPv2-TM:NET-SNMP-VACM-MIB"
#define NETSNMP_PERSISTENT_DIRECTORY "/var/db/net-snmp"
#define NETSNMP_TEMP_FILE_PATTERN "/tmp/snmpdXXXXXX"
#define SNMPSHAREPATH "/usr/share/snmp"
#define SNMPCONFPATH "/etc/snmp"
#define SNMPLIBPATH "/usr/lib/snmp"
#define ONE_SEC 1000000L
#define MAX_OID_LEN 128
#define MIN_OID_LEN 2
#define MAX_NAME_LEN MAX_OID_LEN
#define OID_LENGTH(x) (sizeof(x) / sizeof(oid))
#define SNMP_FREE(s) do { if (s) { free((void *)(s)); s = NULL; } } while (0)
#define SNMP_MALLOC_STRUCT(s) (struct s *)calloc(1, sizeof(struct s))
#define SNMP_MALLOC_TYPEDEF(td) (td *)calloc(1, sizeof(td))
#define SNMP_MIN(a, b) ((a) > (b) ? (b) : (a))
#define SNMP_MAX(a, b) ((a) > (b) ? (a) : (b))
#define TRUE 1
#define FALSE 0
#define SPRINT_MAX_LEN 2560
#define COMMUNITY_MAX_LEN 256
#define MAXLABEL 64
#define MAXTOKEN 128
#define STRINGMAX 1024
#define SNMP_MAXBUF_NS (1024 * 4)
#ifndef SNMP_MAXBUF
#define SNMP_MAXBUF (1024 * 4)
#endif
#define SNMP_MAXBUF_MEDIUM 1024
#define SNMP_MAXBUF_SMALL 512
#define SNMP_MAXPATH 1024

typedef u_long oid;
#define MAX_SUBID 0xFFFFFFFFUL

/* ------------------------------------------------------------------ asn1.h */
#define ASN_BOOLEAN ((u_char)0x01)
#define ASN_INTEGER ((u_char)0x02)
#define ASN_BIT_STR ((u_char)0x03)
#define ASN_OCTET_STR ((u_char)0x04)
#define ASN_NULL ((u_char)0x05)
#define ASN_OBJECT_ID ((u_char)0x06)
#define ASN_SEQUENCE ((u_char)0x10)
#define ASN_SET ((u_char)0x11)
#define ASN_UNIVERSAL ((u_char)0x00)
#define ASN_APPLICATION ((u_char)0x40)
#define ASN_CONTEXT ((u_char)0x80)
#define ASN_PRIVATE ((u_char)0xC0)
#define ASN_PRIMITIVE ((u_char)0x00)
#define ASN_CONSTRUCTOR ((u_char)0x20)
#define ASN_LONG_LEN (0x80)
#define ASN_EXTENSION_ID (0x1F)
#define ASN_BIT8 (0x80)
struct counter64 { u_long high; u_long low; };
typedef struct counter64 integer64;
typedef struct counter64 unsigned64;
#define ASN_OPAQUE_TAG1 (ASN_CONTEXT | ASN_EXTENSION_ID)
#define ASN_OPAQUE_TAG2 ((u_char)0x30)
#define ASN_OPAQUE_TAG2U ((u_char)0x2f)
#define ASN_APP_OPAQUE (ASN_APPLICATION | 4)
#define ASN_APP_COUNTER64 (ASN_APPLICATION | 6)
#define ASN_APP_FLOAT (ASN_APPLICATION | 8)
#define ASN_APP_DOUBLE (ASN_APPLICATION | 9)
#define ASN_APP_I64 (ASN_APPLICATION | 10)
#define ASN_APP_U64 (ASN_APPLICATION | 11)
#define ASN_APP_UNION (ASN_PRIVATE | 1)
#define ASN_OPAQUE_COUNTER64 (ASN_OPAQUE_TAG2 + ASN_APP_COUNTER64)
#define ASN_OPAQUE_FLOAT (ASN_OPAQUE_TAG2 + ASN_APP_FLOAT)
#define ASN_OPAQUE_DOUBLE (ASN_OPAQUE_TAG2 + ASN_APP_DOUBLE)
#define ASN_OPAQUE_I64 (ASN_OPAQUE_TAG2 + ASN_APP_I64)
#define ASN_OPAQUE_U64 (ASN_OPAQUE_TAG2 + ASN_APP_U64)
#define ASN_PRIV_INCL_RANGE (ASN_PRIVATE | 2)
#define ASN_PRIV_EXCL_RANGE (ASN_PRIVATE | 3)
#define ASN_PRIV_DELEGATED (ASN_PRIVATE | 5)
#define ASN_PRIV_IMPLIED_OCTET_STR (ASN_PRIVATE | ASN_OCTET_STR)
#define ASN_PRIV_IMPLIED_OBJECT_ID (ASN_PRIVATE | ASN_OBJECT_ID)
#define ASN_PRIV_RETRY (ASN_PRIVATE | 7)
#define ASN_IPADDRESS (ASN_APPLICATION | 0)
#define ASN_COUNTER (ASN_APPLICATION | 1)
#define ASN_GAUGE (ASN_APPLICATION | 2)
#define ASN_UNSIGNED (ASN_APPLICATION | 2)
#define ASN_TIMETICKS (ASN_APPLICATION | 3)
#define ASN_OPAQUE (ASN_APPLICATION | 4)
#define ASN_NSAP (ASN_APPLICATION | 5)
#define ASN_COUNTER64 (ASN_APPLICATION | 6)
#define ASN_UINTEGER (ASN_APPLICATION | 7)
#define ASN_FLOAT (ASN_APPLICATION | 8)
#define ASN_DOUBLE (ASN_APPLICATION | 9)
#define ASN_INTEGER64 (ASN_APPLICATION | 10)
#define ASN_UNSIGNED64 (ASN_APPLICATION | 11)

/* ------------------------------------------------------------------ snmp.h */
#define SNMP_PORT 161
#define SNMP_TRAP_PORT 162
#define SNMP_MAX_LEN 1500
#define SNMP_MIN_MAX_LEN 484
#define SNMP_VERSION_1 0
#define SNMP_VERSION_2c 1
#define SNMP_VERSION_2u 2
#define SNMP_VERSION_3 3
#define SNMP_MSG_GET (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x0)
#define SNMP_MSG_GETNEXT (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x1)
#define SNMP_MSG_RESPONSE (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x2)
#define SNMP_MSG_SET (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x3)
#define SNMP_MSG_TRAP (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x4)
#define SNMP_MSG_GETBULK (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x5)
#define SNMP_MSG_INFORM (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x6)
#define SNMP_MSG_TRAP2 (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x7)
#define SNMP_MSG_REPORT (ASN_CONTEXT | ASN_CONSTRUCTOR | 0x8)
#define SNMP_MSG_INTERNAL_SET_BEGIN -1
#define SNMP_MSG_INTERNAL_SET_RESERVE1 0
#define SNMP_MSG_INTERNAL_SET_RESERVE2 1
#define SNMP_MSG_INTERNAL_SET_ACTION 2
#define SNMP_MSG_INTERNAL_SET_COMMIT 3
#define SNMP_MSG_INTERNAL_SET_FREE 4
#define SNMP_MSG_INTERNAL_SET_UNDO 5
#define SNMP_MSG_INTERNAL_CHECK_VALUE 17
#define SNMP_MSG_INTERNAL_ROW_CREATE 18
#define SNMP_MSG_INTERNAL_UNDO_SETUP 19
#define SNMP_MSG_INTERNAL_SET_VALUE 20
#define SNMP_MSG_INTERNAL_CHECK_CONSISTENCY 21
#define SNMP_MSG_INTERNAL_UNDO_SET 22
#define SNMP_MSG_INTERNAL_COMMIT 23
#define SNMP_MSG_INTERNAL_UNDO_COMMIT 24
#define SNMP_MSG_INTERNAL_IRREVERSIBLE_COMMIT 25
#define SNMP_MSG_INTERNAL_UNDO_CLEANUP 26
#define SNMP_MSG_INTERNAL_PRE_REQUEST 128
#define SNMP_MSG_INTERNAL_OBJECT_LOOKUP 129
#define SNMP_MSG_INTERNAL_POST_REQUEST 130
#define SNMP_MSG_INTERNAL_GET_STASH 131
#define SNMP_CMD_CONFIRMED(c) (c == SNMP_MSG_INFORM || c == SNMP_MSG_GETBULK || c == SNMP_MSG_GETNEXT || c == SNMP_MSG_GET || c == SNMP_MSG_SET)
#define SNMP_NOSUCHOBJECT (ASN_CONTEXT | ASN_PRIMITIVE | 0x0)
#define SNMP_NOSUCHINSTANCE (ASN_CONTEXT | ASN_PRIMITIVE | 0x1)
#define SNMP_ENDOFMIBVIEW (ASN_CONTEXT | ASN_PRIMITIVE | 0x2)
#define SNMP_ERR_NOERROR (0)
#define SNMP_ERR_TOOBIG (1)
#define SNMP_ERR_NOSUCHNAME (2)
#define SNMP_ERR_BADVALUE (3)
#define SNMP_ERR_READONLY (4)
#define SNMP_ERR_GENERR (5)
#define SNMP_ERR_NOACCESS (6)
#define SNMP_ERR_WRONGTYPE (7)
#define SNMP_ERR_WRONGLENGTH (8)
#define SNMP_ERR_WRONGENCODING (9)
#define SNMP_ERR_WRONGVALUE (10)
#define SNMP_ERR_NOCREATION (11)
#define SNMP_ERR_INCONSISTENTVALUE (12)
#define SNMP_ERR_RESOURCEUNAVAILABLE (13)
#define SNMP_ERR_COMMITFAILED (14)
#define SNMP_ERR_UNDOFAILED (15)
#define SNMP_ERR_AUTHORIZATIONERROR (16)
#define SNMP_ERR_NOTWRITABLE (17)
#define SNMP_ERR_INCONSISTENTNAME (18)
#define MAX_SNMP_ERR 18
#define SNMP_TRAP_COLDSTART (0)
#define SNMP_TRAP_WARMSTART (1)
#define SNMP_TRAP_LINKDOWN (2)
#define SNMP_TRAP_LINKUP (3)
#define SNMP_TRAP_AUTHFAIL (4)
#define SNMP_TRAP_EGPNEIGHBORLOSS (5)
#define SNMP_TRAP_ENTERPRISESPECIFIC (6)
#define SNMP_ROW_NONEXISTENT 0
#define SNMP_ROW_ACTIVE 1
#define SNMP_ROW_NOTINSERVICE 2
#define SNMP_ROW_NOTREADY 3
#define SNMP_ROW_CREATEANDGO 4
#define SNMP_ROW_CREATEANDWAIT 5
#define SNMP_ROW_DESTROY 6
#define SNMP_STORAGE_NONE 0
#define SNMP_STORAGE_OTHER 1
#define SNMP_STORAGE_VOLATILE 2
#define SNMP_STORAGE_NONVOLATILE 3
#define SNMP_STORAGE_PERMANENT 4
#define SNMP_STORAGE_READONLY 5
#define ST_NONE 0
#define ST_OTHER 1
#define ST_VOLATILE 2
#define ST_NONVOLATILE 3
#define ST_PERMANENT 4
#define ST_READONLY 5
#define RS_NONEXISTENT 0
#define RS_ACTIVE 1
#define RS_NOTINSERVICE 2
#define RS_NOTREADY 3
#define RS_CREATEANDGO 4
#define RS_CREATEANDWAIT 5
#define RS_DESTROY 6
#define SNMP_MP_MODEL_SNMPv1 0
#define SNMP_MP_MODEL_SNMPv2c 1
#define SNMP_MP_MODEL_SNMPv3 3
#define SNMP_SEC_MODEL_ANY 0
#define SNMP_SEC_MODEL_SNMPv1 1
#define SNMP_SEC_MODEL_SNMPv2c 2
#define SNMP_SEC_MODEL_USM 3
#define SNMP_SEC_MODEL_TSM 4
#define SNMP_SEC_LEVEL_NOAUTH 1
#define SNMP_SEC_LEVEL_AUTHNOPRIV 2
#define SNMP_SEC_LEVEL_AUTHPRIV 3
#define SNMP_MSG_FLAG_AUTH_BIT 0x01
#define SNMP_MSG_FLAG_PRIV_BIT 0x02
#define SNMP_MSG_FLAG_RPRT_BIT 0x04
#define UCD_MSG_FLAG_RESPONSE_PDU 0x100
#define UCD_MSG_FLAG_EXPECT_RESPONSE 0x200
#define UCD_MSG_FLAG_FORCE_PDU_COPY 0x400
#define UCD_MSG_FLAG_ALWAYS_IN_VIEW 0x800
#define UCD_MSG_FLAG_PDU_TIMEOUT 0x1000
#define UCD_MSG_FLAG_ONE_PASS_ONLY 0x2000
#define UCD_MSG_FLAG_TUNNELED 0x4000
#define SNMP_VIEW_INCLUDED 1
#define SNMP_VIEW_EXCLUDED 2

/* ------------------------------------------------------------------ types.h */
typedef union {
    long *integer;
    u_char *string;
    oid *objid;
    u_char *bitstring;
    struct counter64 *counter64;
    float *floatVal;
    double *doubleVal;
} netsnmp_vardata;
typedef struct variable_list {
    struct variable_list *next_variable;
    oid *name;
    size_t name_length;
    u_char type;
    netsnmp_vardata val;
    size_t val_len;
    oid name_loc[MAX_OID_LEN];
    u_char buf[40];
    void *data;
    void (*dataFreeHook)(void *);
    int index;
} netsnmp_variable_list;
typedef struct snmp_pdu {
#define non_repeaters errstat
#define max_repetitions errindex
    long version;
    int command;
    long reqid;
    long msgid;
    long transid;
    long sessid;
    long errstat;
    long errindex;
    u_long time;
    u_long flags;
    int securityModel;
    int securityLevel;
    int msgParseModel;
    void *transport_data;
    int transport_data_length;
    const oid *tDomain;
    size_t tDomainLen;
    netsnmp_variable_list *variables;
    u_char *community;
    size_t community_len;
    oid *enterprise;
    size_t enterprise_length;
    long trap_type;
    long specific_type;
    unsigned char agent_addr[4];
    u_char *contextEngineID;
    size_t contextEngineIDLen;
    char *contextName;
    size_t contextNameLen;
    u_char *securityEngineID;
    size_t securityEngineIDLen;
    char *securityName;
    size_t securityNameLen;
    int priority;
    int range_subid;
    void *securityStateRef;
} netsnmp_pdu;
struct snmp_session;
typedef struct snmp_session netsnmp_session;
#define USM_AUTH_KU_LEN 32
#define USM_PRIV_KU_LEN 32
typedef int (*snmp_callback)(int, netsnmp_session *, int, netsnmp_pdu *, void *);
typedef int (*netsnmp_callback)(int, netsnmp_session *, int, netsnmp_pdu *, void *);
struct netsnmp_container_s;
struct snmp_session {
    long version;
    int retries;
    long timeout;
    u_long flags;
    struct snmp_session *subsession;
    struct snmp_session *next;
    char *peername;
    u_short remote_port;
    char *localname;
    u_short local_port;
    u_char *(*authenticator)(u_char *, size_t *, u_char *, size_t);
    netsnmp_callback callback;
    void *callback_magic;
    int s_errno;
    int s_snmp_errno;
    long sessid;
    u_char *community;
    size_t community_len;
    size_t rcvMsgMaxSize;
    size_t sndMsgMaxSize;
    u_char isAuthoritative;
    u_char *contextEngineID;
    size_t contextEngineIDLen;
    u_int engineBoots;
    u_int engineTime;
    char *contextName;
    size_t contextNameLen;
    u_char *securityEngineID;
    size_t securityEngineIDLen;
    char *securityName;
    size_t securityNameLen;
    oid *securityAuthProto;
    size_t securityAuthProtoLen;
    u_char securityAuthKey[USM_AUTH_KU_LEN];
    size_t securityAuthKeyLen;
    u_char *securityAuthLocalKey;
    size_t securityAuthLocalKeyLen;
    oid *securityPrivProto;
    size_t securityPrivProtoLen;
    u_char securityPrivKey[USM_PRIV_KU_LEN];
    size_t securityPrivKeyLen;
    u_char *securityPrivLocalKey;
    size_t securityPrivLocalKeyLen;
    int securityModel;
    int securityLevel;
    char *paramName;
    void *securityInfo;
    struct netsnmp_container_s *transport_configuration;
    void *myvoid;
};
typedef struct netsnmp_index_s { size_t len; oid *oids; } netsnmp_index;
typedef struct netsnmp_void_array_s { size_t size; void **array; } netsnmp_void_array;
typedef struct netsnmp_ref_void { void *val; } netsnmp_ref_void;
typedef union { u_long ul; u_int ui; u_short us; u_char uc; long sl; int si; short ss; char sc; char *cp; void *vp; } netsnmp_cvalue;
typedef struct netsnmp_ref_size_t_s { size_t val; } *netsnmp_ref_size_t;
typedef struct netsnmp_large_fd_set_s { unsigned lfs_setsize; fd_set *lfs_setptr; fd_set lfs_set; } netsnmp_large_fd_set;

/* ------------------------------------------------------------------ snmp_api.h */
typedef struct request_list {
    struct request_list *next_request;
    long request_id;
    long message_id;
    netsnmp_callback callback;
    void *cb_data;
    int retries;
    u_long timeout;
    struct timeval time;
    struct timeval expire;
    struct snmp_session *session;
    netsnmp_pdu *pdu;
} netsnmp_request_list;
#define SNMP_DEFAULT_COMMUNITY_LEN 0
#define SNMP_DEFAULT_RETRIES -1
#define SNMP_DEFAULT_TIMEOUT -1
#define SNMP_DEFAULT_REMPORT 0
#define SNMP_DEFAULT_REQID -1
#define SNMP_DEFAULT_MSGID -1
#define SNMP_DEFAULT_ERRSTAT -1
#define SNMP_DEFAULT_ERRINDEX -1
#define SNMP_DEFAULT_ADDRESS 0
#define SNMP_DEFAULT_PEERNAME NULL
#define SNMP_DEFAULT_ENTERPRISE_LENGTH 0
#define SNMP_DEFAULT_TIME 0
#define SNMP_DEFAULT_VERSION -1
#define SNMP_DEFAULT_SECMODEL -1
#define SNMP_DEFAULT_CONTEXT ""
#define SNMP_MAX_MSG_SIZE 1472
#define SNMP_MAX_MSG_V3_HDRS (4 + 3 + 4 + 7 + 7 + 3 + 7 + 16)
#define SNMP_MAX_ENG_SIZE 32
#define SNMP_MAX_SEC_NAME_SIZE 256
#define SNMP_MAX_CONTEXT_SIZE 256
#define SNMP_SEC_PARAM_BUF_SIZE 256
#define SNMP_SESS_NONAUTHORITATIVE 0
#define SNMP_SESS_AUTHORITATIVE 1
#define SNMP_SESS_UNKNOWNAUTH 2
#define REPORT_STATS_LEN 9
#define REPORT_STATS_LEN2 8
#define SNMP_DETAIL_SIZE 512
#define SNMP_FLAGS_UDP_BROADCAST 0x800
#define SNMP_FLAGS_RESP_CALLBACK 0x400
#define SNMP_FLAGS_USER_CREATED 0x200
#define SNMP_FLAGS_DONT_PROBE 0x100
#define SNMP_FLAGS_STREAM_SOCKET 0x80
#define SNMP_FLAGS_LISTENING 0x40
#define SNMP_FLAGS_SUBSESSION 0x20
#define SNMP_FLAGS_STRIKE2 0x02
#define SNMP_FLAGS_STRIKE1 0x01
#define SNMPERR_SUCCESS (0)
#define SNMPERR_GENERR (-1)
#define SNMPERR_BAD_LOCPORT (-2)
#define SNMPERR_BAD_ADDRESS (-3)
#define SNMPERR_BAD_SESSION (-4)
#define SNMPERR_TOO_LONG (-5)
#define SNMPERR_NO_SOCKET (-6)
#define SNMPERR_V2_IN_V1 (-7)
#define SNMPERR_V1_IN_V2 (-8)
#define SNMPERR_BAD_REPEATERS (-9)
#define SNMPERR_BAD_REPETITIONS (-10)
#define SNMPERR_BAD_ASN1_BUILD (-11)
#define SNMPERR_BAD_SENDTO (-12)
#define SNMPERR_BAD_PARSE (-13)
#define SNMPERR_BAD_VERSION (-14)
#define SNMPERR_BAD_CONTEXT (-17)
#define SNMPERR_BAD_COMMUNITY (-18)
#define SNMPERR_NOAUTH_DESPRIV (-19)
#define SNMPERR_ABORT (-22)
#define SNMPERR_UNKNOWN_PDU (-23)
#define SNMPERR_TIMEOUT (-24)
#define SNMPERR_BAD_RECVFROM (-25)
#define SNMPERR_BAD_ENG_ID (-26)
#define SNMPERR_BAD_SEC_NAME (-27)
#define SNMPERR_BAD_SEC_LEVEL (-28)
#define SNMPERR_ASN_PARSE_ERR (-29)
#define SNMPERR_UNKNOWN_SEC_MODEL (-30)
#define SNMPERR_INVALID_MSG (-31)
#define SNMPERR_UNKNOWN_ENG_ID (-32)
#define SNMPERR_UNKNOWN_USER_NAME (-33)
#define SNMPERR_UNSUPPORTED_SEC_LEVEL (-34)
#define SNMPERR_AUTHENTICATION_FAILURE (-35)
#define SNMPERR_NOT_IN_TIME_WINDOW (-36)
#define SNMPERR_DECRYPTION_ERR (-37)
#define SNMPERR_SC_GENERAL_FAILURE (-38)
#define SNMPERR_SC_NOT_CONFIGURED (-39)
#define SNMPERR_KT_NOT_AVAILABLE (-40)
#define SNMPERR_UNKNOWN_REPORT (-41)
#define SNMPERR_USM_GENERICERROR (-42)
#define SNMPERR_USM_UNKNOWNSECURITYNAME (-43)
#define SNMPERR_USM_UNSUPPORTEDSECURITYLEVEL (-44)
#define SNMPERR_USM_ENCRYPTIONERROR (-45)
#define SNMPERR_USM_AUTHENTICATIONFAILURE (-46)
#define SNMPERR_USM_PARSEERROR (-47)
#define SNMPERR_USM_UNKNOWNENGINEID (-48)
#define SNMPERR_USM_NOTINTIMEWINDOW (-49)
#define SNMPERR_USM_DECRYPTIONERROR (-50)
#define SNMPERR_NOMIB (-51)
#define SNMPERR_RANGE (-52)
#define SNMPERR_MAX_SUBID (-53)
#define SNMPERR_BAD_SUBID (-54)
#define SNMPERR_LONG_OID (-55)
#define SNMPERR_BAD_NAME (-56)
#define SNMPERR_VALUE (-57)
#define SNMPERR_UNKNOWN_OBJID (-58)
#define SNMPERR_NULL_PDU (-59)
#define SNMPERR_NO_VARS (-60)
#define SNMPERR_VAR_TYPE (-61)
#define SNMPERR_MALLOC (-62)
#define SNMPERR_KRB5 (-63)
#define SNMPERR_PROTOCOL (-64)
#define SNMPERR_OID_NONINCREASING (-65)
#define SNMPERR_JUST_A_CONTEXT_PROBE (-66)
#define SNMPERR_TRANSPORT_NO_CONFIG (-67)
#define SNMPERR_TRANSPORT_CONFIG_ERROR (-68)
#define SNMPERR_TLS_NO_CERTIFICATE (-69)
#define SNMPERR_MAX (-69)
#define NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE 1
#define NETSNMP_CALLBACK_OP_TIMED_OUT 2
#define NETSNMP_CALLBACK_OP_SEND_FAILED 3
#define NETSNMP_CALLBACK_OP_CONNECT 4
#define NETSNMP_CALLBACK_OP_DISCONNECT 5
#define STAT_SNMPUNKNOWNSECURITYMODELS 0
#define STAT_SNMPINVALIDMSGS 1
#define STAT_SNMPUNKNOWNPDUHANDLERS 2
#define STAT_USMSTATSUNSUPPORTEDSECLEVELS 3
#define STAT_USMSTATSNOTINTIMEWINDOWS 4
#define STAT_USMSTATSUNKNOWNUSERNAMES 5
#define STAT_USMSTATSUNKNOWNENGINEIDS 6
#define STAT_USMSTATSWRONGDIGESTS 7
#define STAT_USMSTATSDECRYPTIONERRORS 8
#define STAT_SNMPINPKTS 9
#define STAT_SNMPOUTPKTS 10
#define STAT_SNMPINBADVERSIONS 11
#define STAT_SNMPINBADCOMMUNITYNAMES 12
#define STAT_SNMPINBADCOMMUNITYUSES 13
#define STAT_SNMPINASNPARSEERRS 14
#define STAT_SNMPINTOOBIGS 16
#define STAT_SNMPINNOSUCHNAMES 17
#define STAT_SNMPINBADVALUES 18
#define STAT_SNMPINREADONLYS 19
#define STAT_SNMPINGENERRS 20
#define STAT_SNMPINTOTALREQVARS 21
#define STAT_SNMPINTOTALSETVARS 22
#define STAT_SNMPINGETREQUESTS 23
#define STAT_SNMPINGETNEXTS 24
#define STAT_SNMPINSETREQUESTS 25
#define STAT_SNMPINGETRESPONSES 26
#define STAT_SNMPINTRAPS 27
#define STAT_SNMPOUTTOOBIGS 28
#define STAT_SNMPOUTNOSUCHNAMES 29
#define STAT_SNMPOUTBADVALUES 30
#define STAT_SNMPOUTGENERRS 32
#define STAT_SNMPOUTGETREQUESTS 33
#define STAT_SNMPOUTGETNEXTS 34
#define STAT_SNMPOUTSETREQUESTS 35
#define STAT_SNMPOUTGETRESPONSES 36
#define STAT_SNMPOUTTRAPS 37
#define STAT_SNMPSILENTDROPS 39
#define STAT_SNMPPROXYDROPS 40
#define STAT_SNMPUNAVAILABLECONTEXTS 41
#define STAT_SNMPUNKNOWNCONTEXTS 42
#define NETSNMP_STAT_MAX_STATS 57
#define MAX_STATS NETSNMP_STAT_MAX_STATS
#define NETSNMP_SELECT_NOFLAGS 0x00
#define NETSNMP_SELECT_NOALARMS 0x01

/* ------------------------------------------------------------------ snmp_transport.h */
#define NETSNMP_TRANSPORT_FLAG_STREAM 0x01
#define NETSNMP_TRANSPORT_FLAG_LISTEN 0x02
#define NETSNMP_TRANSPORT_FLAG_TUNNELED 0x04
#define NETSNMP_TRANSPORT_FLAG_TMSTATE 0x08
#define NETSNMP_TRANSPORT_FLAG_EMPTY_PKT 0x10
#define NETSNMP_TRANSPORT_FLAG_OPENED 0x20
#define NETSNMP_TRANSPORT_FLAG_HOSTNAME 0x80
#define NETSNMP_TM_MAX_SECNAME 256
typedef struct netsnmp_addr_pair_s { struct sockaddr_in remote_addr; struct sockaddr_in local_addr; } netsnmp_addr_pair;
typedef struct netsnmp_indexed_addr_pair_s { struct sockaddr_in remote_addr; struct sockaddr_in local_addr; int if_index; } netsnmp_indexed_addr_pair;
typedef struct netsnmp_tmStateReference_s {
    oid transportDomain[MAX_OID_LEN];
    size_t transportDomainLen;
    char securityName[NETSNMP_TM_MAX_SECNAME];
    size_t securityNameLen;
    int requestedSecurityLevel;
    int transportSecurityLevel;
    char sameSecurity;
    char sessionID[8];
    char have_addresses;
    netsnmp_indexed_addr_pair addresses;
    void *otherTransportOpaque;
} netsnmp_tmStateReference;
typedef struct netsnmp_transport_s {
    const oid *domain;
    int domain_length;
    unsigned char *local;
    int local_length;
    unsigned char *remote;
    int remote_length;
    int sock;
    unsigned int flags;
    void *data;
    int data_length;
    size_t msgMaxSize;
    netsnmp_tmStateReference *tmStateRef;
    int (*f_recv)(struct netsnmp_transport_s *, void *, int, void **, int *);
    int (*f_send)(struct netsnmp_transport_s *, void *, int, void **, int *);
    int (*f_close)(struct netsnmp_transport_s *);
    struct netsnmp_transport_s *(*f_open)(struct netsnmp_transport_s *);
    int (*f_accept)(struct netsnmp_transport_s *);
    char *(*f_fmtaddr)(struct netsnmp_transport_s *, void *, int);
    int (*f_config)(struct netsnmp_transport_s *, const char *, const char *);
    int (*f_copy)(struct netsnmp_transport_s *, struct netsnmp_transport_s *);
    int (*f_setup_session)(struct netsnmp_transport_s *, struct snmp_session *);
    u_char *identifier;
} netsnmp_transport;
typedef struct netsnmp_transport_list_s { netsnmp_transport *transport; struct netsnmp_transport_list_s *next; } netsnmp_transport_list;
typedef struct netsnmp_tdomain_s {
    const oid *name;
    size_t name_length;
    const char **prefix;
    netsnmp_transport *(*f_create_from_tstring)(const char *, int);
    netsnmp_transport *(*f_create_from_ostring)(const u_char *, size_t, int);
    struct netsnmp_tdomain_s *next;
    netsnmp_transport *(*f_create_from_tstring_new)(const char *, int, const char *);
} netsnmp_tdomain;
typedef struct netsnmp_transport_config_s { char *key; char *value; } netsnmp_transport_config;
typedef struct netsnmp_callback_pass_s { int return_transport_num; netsnmp_pdu *pdu; struct netsnmp_callback_pass_s *next; } netsnmp_callback_pass;
typedef struct netsnmp_callback_info_s { int linkedto; void *parent_data; netsnmp_callback_pass *data; int callback_num; int pipefds[2]; } netsnmp_callback_info;

/* ------------------------------------------------------------------ default_store.h */
#define NETSNMP_DS_MAX_IDS 3
#define NETSNMP_DS_MAX_SUBIDS 48
#define NETSNMP_DS_LIBRARY_ID 0
#define NETSNMP_DS_APPLICATION_ID 1
#define NETSNMP_DS_TOKEN_ID 2
#define NETSNMP_DS_LIB_MIB_ERRORS 0
#define NETSNMP_DS_LIB_SAVE_MIB_DESCRS 1
#define NETSNMP_DS_LIB_MIB_COMMENT_TERM 2
#define NETSNMP_DS_LIB_MIB_PARSE_LABEL 3
#define NETSNMP_DS_LIB_DUMP_PACKET 4
#define NETSNMP_DS_LIB_LOG_TIMESTAMP 5
#define NETSNMP_DS_LIB_DONT_READ_CONFIGS 6
#define NETSNMP_DS_LIB_MIB_REPLACE 7
#define NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM 8
#define NETSNMP_DS_LIB_PRINT_NUMERIC_OIDS 9
#define NETSNMP_DS_LIB_DONT_BREAKDOWN_OIDS 10
#define NETSNMP_DS_LIB_ALARM_DONT_USE_SIG 11
#define NETSNMP_DS_LIB_PRINT_FULL_OID 12
#define NETSNMP_DS_LIB_QUICK_PRINT 13
#define NETSNMP_DS_LIB_RANDOM_ACCESS 14
#define NETSNMP_DS_LIB_REGEX_ACCESS 15
#define NETSNMP_DS_LIB_DONT_CHECK_RANGE 16
#define NETSNMP_DS_LIB_NO_TOKEN_WARNINGS 17
#define NETSNMP_DS_LIB_NUMERIC_TIMETICKS 18
#define NETSNMP_DS_LIB_ESCAPE_QUOTES 19
#define NETSNMP_DS_LIB_REVERSE_ENCODE 20
#define NETSNMP_DS_LIB_PRINT_BARE_VALUE 21
#define NETSNMP_DS_LIB_EXTENDED_INDEX 22
#define NETSNMP_DS_LIB_PRINT_HEX_TEXT 23
#define NETSNMP_DS_LIB_PRINT_UCD_STYLE_OID 24
#define NETSNMP_DS_LIB_READ_UCD_STYLE_OID 25
#define NETSNMP_DS_LIB_HAVE_READ_PREMIB_CONFIG 26
#define NETSNMP_DS_LIB_HAVE_READ_CONFIG 27
#define NETSNMP_DS_LIB_QUICKE_PRINT 28
#define NETSNMP_DS_LIB_DONT_PRINT_UNITS 29
#define NETSNMP_DS_LIB_NO_DISPLAY_HINT 30
#define NETSNMP_DS_LIB_16BIT_IDS 31
#define NETSNMP_DS_LIB_DONT_PERSIST_STATE 32
#define NETSNMP_DS_LIB_2DIGIT_HEX_OUTPUT 33
#define NETSNMP_DS_LIB_IGNORE_NO_COMMUNITY 34
#define NETSNMP_DS_LIB_DISABLE_PERSISTENT_LOAD 35
#define NETSNMP_DS_LIB_DISABLE_PERSISTENT_SAVE 36
#define NETSNMP_DS_LIB_APPEND_LOGFILES 37
#define NETSNMP_DS_LIB_NO_DISCOVERY 38
#define NETSNMP_DS_LIB_TSM_USE_PREFIX 39
#define NETSNMP_DS_LIB_DONT_LOAD_HOST_FILES 40
#define NETSNMP_DS_LIB_MIB_WARNINGS 0
#define NETSNMP_DS_LIB_SECLEVEL 1
#define NETSNMP_DS_LIB_SNMPVERSION 2
#define NETSNMP_DS_LIB_DEFAULT_PORT 3
#define NETSNMP_DS_LIB_OID_OUTPUT_FORMAT 4
#define NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT 5
#define NETSNMP_DS_LIB_HEX_OUTPUT_LENGTH 6
#define NETSNMP_DS_LIB_SERVERSENDBUF 7
#define NETSNMP_DS_LIB_SERVERRECVBUF 8
#define NETSNMP_DS_LIB_CLIENTSENDBUF 9
#define NETSNMP_DS_LIB_CLIENTRECVBUF 10
#define NETSNMP_DS_SNMP_VERSION_1 128
#define NETSNMP_DS_SNMP_VERSION_2c 1
#define NETSNMP_DS_SNMP_VERSION_3 3
#define NETSNMP_DS_LIB_SECNAME 0
#define NETSNMP_DS_LIB_CONTEXT 1
#define NETSNMP_DS_LIB_PASSPHRASE 2
#define NETSNMP_DS_LIB_AUTHPASSPHRASE 3
#define NETSNMP_DS_LIB_PRIVPASSPHRASE 4
#define NETSNMP_DS_LIB_OPTIONALCONFIG 5
#define NETSNMP_DS_LIB_APPTYPE 6
#define NETSNMP_DS_LIB_COMMUNITY 7
#define NETSNMP_DS_LIB_PERSISTENT_DIR 8
#define NETSNMP_DS_LIB_CONFIGURATION_DIR 9
#define NETSNMP_DS_LIB_SECMODEL 10
#define NETSNMP_DS_LIB_MIBDIRS 11
#define NETSNMP_DS_LIB_OIDSUFFIX 12
#define NETSNMP_DS_LIB_OIDPREFIX 13
#define NETSNMP_DS_LIB_CLIENT_ADDR 14
#define NETSNMP_DS_LIB_TEMP_FILE_PATTERN 15
#define NETSNMP_DS_LIB_AUTHMASTERKEY 16
#define NETSNMP_DS_LIB_PRIVMASTERKEY 17
#define NETSNMP_DS_LIB_AUTHLOCALIZEDKEY 18
#define NETSNMP_DS_LIB_PRIVLOCALIZEDKEY 19
#define NETSNMP_DS_LIB_APPTYPES 20
#define NETSNMP_DS_LIB_HOSTNAME 27
#define ASN_BOOLEAN_DS 1
#define NETSNMP_STRING_OUTPUT_GUESS 1
#define NETSNMP_STRING_OUTPUT_ASCII 2
#define NETSNMP_STRING_OUTPUT_HEX 3
#define NETSNMP_OID_OUTPUT_SUFFIX 1
#define NETSNMP_OID_OUTPUT_MODULE 2
#define NETSNMP_OID_OUTPUT_FULL 3
#define NETSNMP_OID_OUTPUT_NUMERIC 4
#define NETSNMP_OID_OUTPUT_UCD 5
#define NETSNMP_OID_OUTPUT_NONE 6
#define NETSNMP_DS_AGENT_VERBOSE 0
#define NETSNMP_DS_AGENT_ROLE 1
#define NETSNMP_DS_AGENT_NO_ROOT_ACCESS 2
#define NETSNMP_DS_AGENT_AGENTX_MASTER 3
#define NETSNMP_DS_AGENT_QUIT_IMMEDIATELY 4
#define NETSNMP_DS_AGENT_NO_CACHING 8
#define NETSNMP_DS_AGENT_PROGNAME 0
#define NETSNMP_DS_AGENT_X_SOCKET 1
#define NETSNMP_DS_AGENT_PORTS 2
#define NETSNMP_DS_AGENT_INTERNAL_SECNAME 3
#define NETSNMP_DS_AGENT_TRAP_ADDR 7
#define NETSNMP_DS_AGENT_FLAGS 0
#define NETSNMP_DS_AGENT_CACHE_TIMEOUT 10
#define NETSNMP_DS_AGENT_MAX_GETBULKREPEATS 13
#define NETSNMP_DS_AGENT_MAX_GETBULKRESPONSES 14

/* ------------------------------------------------------------------ snmp_logging.h */
#define LOG_EMERG 0
#define LOG_ALERT 1
#define LOG_CRIT 2
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_INFO 6
#define LOG_DEBUG 7
#define LOG_DAEMON (3 << 3)
#define LOG_USER (1 << 3)
struct snmp_log_message { int priority; const char *msg; };
#define NETSNMP_LOGHANDLER_STDOUT 1
#define NETSNMP_LOGHANDLER_STDERR 2
#define NETSNMP_LOGHANDLER_FILE 3
#define NETSNMP_LOGHANDLER_SYSLOG 4
#define NETSNMP_LOGHANDLER_CALLBACK 5
#define NETSNMP_LOGHANDLER_NONE 6
typedef struct netsnmp_log_handler_s netsnmp_log_handler;
typedef int(NetsnmpLogHandler)(netsnmp_log_handler *, int, const char *);
struct netsnmp_log_handler_s {
    int enabled;
    int priority;
    int pri_max;
    int type;
    const char *token;
    NetsnmpLogHandler *handler;
    int imagic;
    void *magic;
    netsnmp_log_handler *next, *prev;
};

/* ------------------------------------------------------------------ callback.h / snmp_alarm.h */
#define MAX_CALLBACK_IDS 2
#define MAX_CALLBACK_SUBIDS 16
#define SNMP_CALLBACK_LIBRARY 0
#define SNMP_CALLBACK_APPLICATION 1
#define SNMP_CALLBACK_POST_READ_CONFIG 0
#define SNMP_CALLBACK_STORE_DATA 1
#define SNMP_CALLBACK_SHUTDOWN 2
#define SNMP_CALLBACK_POST_PREMIB_READ_CONFIG 3
#define SNMP_CALLBACK_LOGGING 4
#define SNMP_CALLBACK_SESSION_INIT 5
#define SNMP_CALLBACK_PRE_READ_CONFIG 7
#define SNMP_CALLBACK_PRE_PREMIB_READ_CONFIG 8
#define NETSNMP_CALLBACK_DEFAULT_PRIORITY 0
typedef int(SNMPCallback)(int majorID, int minorID, void *serverarg, void *clientarg);
struct snmp_gen_callback { SNMPCallback *sc_callback; void *sc_client_arg; int priority; struct snmp_gen_callback *next; };
typedef void(SNMPAlarmCallback)(unsigned int clientreg, void *clientarg);
#define SA_REPEAT 0x01
#define SA_FIRED 0x10
struct snmp_alarm {
    struct timeval t;
    unsigned int flags;
    unsigned int clientreg;
    struct timeval t_last;
    struct timeval t_next;
    void *clientarg;
    SNMPAlarmCallback *thecallback;
    struct snmp_alarm *next;
};
#define RETSIGTYPE void

/* ------------------------------------------------------------------ data_list.h / oid_stash.h */
typedef void(Netsnmp_Free_List_Data)(void *);
typedef int(Netsnmp_Save_List_Data)(char *buf, size_t buf_len, void *);
typedef void *(Netsnmp_Read_List_Data)(char *buf, size_t buf_len);
typedef struct netsnmp_data_list_s { struct netsnmp_data_list_s *next; char *name; void *data; Netsnmp_Free_List_Data *free_func; } netsnmp_data_list;
typedef struct netsnmp_data_list_saveinfo_s {
    netsnmp_data_list **datalist;
    const char *type;
    const char *token;
    Netsnmp_Save_List_Data *data_list_save_ptr;
    Netsnmp_Read_List_Data *data_list_read_ptr;
    Netsnmp_Free_List_Data *data_list_free_ptr;
} netsnmp_data_list_saveinfo;
#define OID_STASH_CHILDREN_SIZE 31
struct netsnmp_oid_stash_node_s;
typedef int(NetSNMPStashDump)(char *, size_t, void *, struct netsnmp_oid_stash_node_s *);
typedef void(NetSNMPStashFreeNode)(void *);
typedef struct netsnmp_oid_stash_node_s {
    oid value;
    struct netsnmp_oid_stash_node_s **children;
    size_t children_size;
    struct netsnmp_oid_stash_node_s *next_sibling;
    struct netsnmp_oid_stash_node_s *prev_sibling;
    struct netsnmp_oid_stash_node_s *parent;
    void *thedata;
} netsnmp_oid_stash_node;

/* ------------------------------------------------------------------ factory.h / container.h */
typedef void *(netsnmp_factory_produce_f)(void);
typedef int(netsnmp_factory_produce_noalloc_f)(void *);
typedef struct netsnmp_factory_s { const char *product; netsnmp_factory_produce_f *produce; netsnmp_factory_produce_noalloc_f *produce_noalloc; } netsnmp_factory;
struct netsnmp_iterator_s;
typedef struct netsnmp_container_s *(netsnmp_container_mod_op)(struct netsnmp_container_s *, void *context, u_int flags);
typedef int(netsnmp_container_option)(struct netsnmp_container_s *, int set, u_int flags);
typedef int(netsnmp_container_rc)(struct netsnmp_container_s *);
typedef struct netsnmp_iterator_s *(netsnmp_container_it)(struct netsnmp_container_s *);
typedef size_t(netsnmp_container_size)(struct netsnmp_container_s *);
typedef int(netsnmp_container_op)(struct netsnmp_container_s *, const void *data);
typedef void *(netsnmp_container_rtn)(struct netsnmp_container_s *, const void *data);
typedef void(netsnmp_container_obj_func)(void *data, void *context);
typedef void(netsnmp_container_func)(struct netsnmp_container_s *, netsnmp_container_obj_func *, void *context);
typedef netsnmp_void_array *(netsnmp_container_set)(struct netsnmp_container_s *, void *data);
typedef int(netsnmp_container_compare)(const void *lhs, const void *rhs);
typedef struct netsnmp_container_s {
    void *container_data;
    netsnmp_container_size *get_size;
    netsnmp_container_rc *init;
    netsnmp_container_rc *cfree;
    netsnmp_container_op *insert;
    netsnmp_container_op *remove;
    netsnmp_container_op *release;
    netsnmp_container_obj_func *free_item;
    netsnmp_container_rtn *find;
    netsnmp_container_rtn *find_next;
    netsnmp_container_set *get_subset;
    netsnmp_container_it *get_iterator;
    netsnmp_container_func *for_each;
    netsnmp_container_func *clear;
    netsnmp_container_op *insert_filter;
    netsnmp_container_mod_op *duplicate;
    netsnmp_container_compare *compare;
    netsnmp_container_compare *ncompare;
    netsnmp_container_option *options;
    char *container_name;
    u_long sync;
    u_int flags;
    struct netsnmp_container_s *next, *prev;
} netsnmp_container;
#define CONTAINER_KEY_ALLOW_DUPLICATES 0x00000001
#define CONTAINER_KEY_UNSORTED 0x00000002
typedef int(netsnmp_iterator_rc)(struct netsnmp_iterator_s *);
typedef void *(netsnmp_iterator_rtn)(struct netsnmp_iterator_s *);
typedef struct netsnmp_iterator_s {
    netsnmp_container *container;
    u_long sync;
    netsnmp_iterator_rc *reset;
    netsnmp_iterator_rc *release;
    netsnmp_iterator_rtn *first;
    netsnmp_iterator_rtn *curr;
    netsnmp_iterator_rtn *last;
    netsnmp_iterator_rtn *next;
    netsnmp_iterator_rc *remove;
} netsnmp_iterator;
#define CONTAINER_ITERATOR(x) ((x)->get_iterator ? (x)->get_iterator(x) : NULL)
#define ITERATOR_FIRST(x) ((x)->first(x))
#define ITERATOR_NEXT(x) ((x)->next(x))
#define ITERATOR_LAST(x) ((x)->last(x))
#define ITERATOR_RELEASE(x) do { (x)->release(x); (x) = NULL; } while (0)
typedef int(Netsnmp_Iterator_Loop_Key)(void *iterator_ctx, netsnmp_ref_void *loop_ctx, netsnmp_ref_void *key);
typedef int(Netsnmp_Iterator_Loop_Data)(void *iterator_ctx, netsnmp_ref_void *loop_ctx, netsnmp_ref_void *data);
typedef int(Netsnmp_Iterator_Ctx)(void *iterator_ctx, netsnmp_ref_void *loop_ctx);
typedef int(Netsnmp_Iterator_Ctx_Dup)(void *iterator_ctx, netsnmp_ref_void *loop_ctx, netsnmp_ref_void *dup_ctx, int reuse);
typedef int(Netsnmp_Iterator_Op)(void *iterator_ctx);
typedef int(Netsnmp_Iterator_Data)(void *iterator_ctx, const void *data);
/* funções inline do container.h, usadas internamente */
int mos_ns13_container_insert(netsnmp_container *x, const void *k);
int mos_ns13_container_remove(netsnmp_container *x, const void *k);
int mos_ns13_container_free(netsnmp_container *x);
void mos_ns13_container_clear(netsnmp_container *x, netsnmp_container_obj_func *f, void *c);
#define CONTAINER_FIRST(x) (x)->find_next(x, NULL)
#define CONTAINER_FIND(x, k) (x)->find(x, k)
#define CONTAINER_NEXT(x, k) (x)->find_next(x, k)
#define CONTAINER_SIZE(x) (x)->get_size(x)
#define CONTAINER_FOR_EACH(x, f, c) (x)->for_each(x, f, c)

/* ------------------------------------------------------------------ read_config.h / snmp_enum.h */
#define NORMAL_CONFIG 0
#define PREMIB_CONFIG 1
#define EITHER_CONFIG 2
struct config_line { char *config_token; void (*parse_line)(const char *, char *); void (*free_func)(void); struct config_line *next; char config_time; char *help; };
struct config_files { char *fileHeader; struct config_line *start; struct config_files *next; };
struct read_config_memory { char *line; struct read_config_memory *next; };
struct snmp_enum_list { struct snmp_enum_list *next; int value; char *label; };
#define SE_MAX_IDS 5
#define SE_MAX_SUBIDS 32
#define SE_OK 0
#define SE_NOMEM 1
#define SE_ALREADY_THERE 2
#define SE_DNE -2

/* ------------------------------------------------------------------ parse.h */
struct enum_list { struct enum_list *next; int value; char *label; };
struct range_list { struct range_list *next; int low, high; };
struct index_list { struct index_list *next; char *ilabel; char isimplied; };
struct varbind_list { struct varbind_list *next; char *vblabel; };
struct tree {
    struct tree *child_list;
    struct tree *next_peer;
    struct tree *next;
    struct tree *parent;
    char *label;
    u_long subid;
    int modid;
    int number_modules;
    int *module_list;
    int tc_index;
    int type;
    int access;
    int status;
    struct enum_list *enums;
    struct range_list *ranges;
    struct index_list *indexes;
    char *augments;
    struct varbind_list *varbinds;
    char *hint;
    char *units;
    int (*printomat)(u_char **, size_t *, size_t *, int, const netsnmp_variable_list *, const struct enum_list *, const char *, const char *);
    void (*printer)(char *, const netsnmp_variable_list *, const struct enum_list *, const char *, const char *);
    char *description;
    char *reference;
    int reported;
    char *defaultValue;
};
struct module_import { char *label; int modid; };
struct module { char *name; char *file; struct module_import *imports; int no_imports; int modid; struct module *next; };
#define TYPE_OTHER 0
#define TYPE_OBJID 1
#define TYPE_OCTETSTR 2
#define TYPE_INTEGER 3
#define TYPE_NETADDR 4
#define TYPE_IPADDR 5
#define TYPE_COUNTER 6
#define TYPE_GAUGE 7
#define TYPE_TIMETICKS 8
#define TYPE_OPAQUE 9
#define TYPE_NULL 10
#define TYPE_COUNTER64 11
#define TYPE_BITSTRING 12
#define TYPE_NSAPADDRESS 13
#define TYPE_UINTEGER 14
#define TYPE_UNSIGNED32 15
#define TYPE_INTEGER32 16
#define TYPE_SIMPLE_LAST 16
#define TYPE_TRAPTYPE 20
#define TYPE_NOTIFTYPE 21
#define TYPE_OBJGROUP 22
#define TYPE_NOTIFGROUP 23
#define TYPE_MODID 24
#define TYPE_AGENTCAP 25
#define TYPE_MODCOMP 26
#define TYPE_OBJIDENTITY 27
#define MODULE_NOT_FOUND 0
#define MODULE_LOADED_OK 1
#define MODULE_ALREADY_LOADED 2
#define MODULE_LOAD_FAILED 3
#define MODULE_SYNTAX_ERROR 4
#define MIB_ACCESS_READONLY 18
#define MIB_ACCESS_READWRITE 19
#define MIB_ACCESS_WRITEONLY 20
#define MIB_ACCESS_NOACCESS 21
#define MIB_ACCESS_NOTIFY 67
#define MIB_ACCESS_CREATE 48
#define MIB_STATUS_MANDATORY 23
#define MIB_STATUS_OPTIONAL 24
#define MIB_STATUS_OBSOLETE 25
#define MIB_STATUS_DEPRECATED 39
#define MIB_STATUS_CURRENT 57

/* ------------------------------------------------------------------ tools.h / int64.h / md5.h / system.h / file_utils.h */
typedef void *marker_t;
typedef const void *const_marker_t;
typedef struct counter64 NS_U64;
typedef struct { unsigned int buffer[4]; unsigned char count[8]; unsigned int done; } MDstruct, *MDptr;
typedef struct netsnmp_file_s { char *name; int fd; int fs_flags; mode_t mode; u_int ns_flags; struct stat *stats; netsnmp_data_list *extras; } netsnmp_file;
typedef struct netsnmp_line_info_s { size_t index; char *line; size_t line_len; size_t line_max; char *start; size_t start_len; } netsnmp_line_info;
struct netsnmp_line_process_info_s;
typedef int(Netsnmp_Process_Text_Line)(netsnmp_line_info *line_info, void *mem, struct netsnmp_line_process_info_s *lpi);
typedef struct netsnmp_line_process_info_s { size_t line_max; size_t mem_size; u_int flags; Netsnmp_Process_Text_Line *process; void *user_context; } netsnmp_line_process_info;
typedef struct netsnmp_token_value_index_s { char *token; netsnmp_cvalue value; size_t index; } netsnmp_token_value_index;
typedef int(netsnmp_directory_filter)(const void *text, void *ctx);
#define NETSNMP_FILE_NO_AUTOCLOSE 0x00000001
#define NETSNMP_FILE_STATS 0x00000002
#define NETSNMP_FILE_AUTO_OPEN 0x00000004
#define PM_SAVE_EVERYTHING 1
#define PM_INDEX_STRING_STRING 2
#define PM_USER_FUNCTION 3
#define PMLP_RC_STOP_PROCESSING -1
#define PMLP_RC_MEMORY_USED 0
#define PMLP_RC_MEMORY_UNUSED 1
#define NETSNMP_PARSE_ARGS_NOLOGGING 0x0001
#define NETSNMP_PARSE_ARGS_NOZERO 0x0002
#define NETSNMP_PARSE_ARGS_SUCCESS 0
#define NETSNMP_PARSE_ARGS_SUCCESS_EXIT -2
#define NETSNMP_PARSE_ARGS_ERROR_USAGE -1
#define NETSNMP_PARSE_ARGS_ERROR -3
#define PMLP_TYPE_UNSIGNED 1
#define PMLP_TYPE_INTEGER 2
#define PMLP_TYPE_STRING 3
#define PMLP_TYPE_BOOLEAN 4
#define PMLP_FLAG_ALLOC_TOKEN 0x00000001
#define PMLP_FLAG_ZERO_TERMINATE 0x00000002
#define NETSNMP_DIR_RECURSE 0x0001
#define NETSNMP_DIR_RELATIVE_PATH 0x0002
#define NETSNMP_DIR_SORTED 0x0004
#define NETSNMP_DIR_NSFILE 0x0010
#define NETSNMP_DIR_NSFILE_STATS 0x0020
#define NETSNMP_DIR_ALLOW_DUPLICATES 0x0040
#define NETSNMP_DIR_EMPTY_OK 0x0080

/* ------------------------------------------------------------------ snmp_client.h / snmp_secmod.h / snmpusm.h / lcd_time.h / vacm.h */
struct synch_state { int waiting; int status; int reqid; netsnmp_pdu *pdu; };
#define STAT_SUCCESS 0
#define STAT_ERROR 1
#define STAT_TIMEOUT 2
struct netsnmp_state_machine_step_s;
struct netsnmp_state_machine_input_s;
typedef int(netsnmp_state_machine_func)(struct netsnmp_state_machine_input_s *input, struct netsnmp_state_machine_step_s *step);
typedef struct netsnmp_state_machine_step_s {
    const char *name;
    u_int sm_flags;
    netsnmp_state_machine_func *run;
    int result;
    struct netsnmp_state_machine_step_s *on_success;
    struct netsnmp_state_machine_step_s *on_error;
    u_int flags;
    void *step_context;
} netsnmp_state_machine_step;
typedef struct netsnmp_state_machine_input_s {
    const char *name;
    int steps_so_far;
    netsnmp_state_machine_step *steps;
    netsnmp_state_machine_step *cleanup;
    netsnmp_state_machine_step *last_run;
    void *input_context;
} netsnmp_state_machine_input;
struct snmp_secmod_def;
struct snmp_secmod_outgoing_params {
    int msgProcModel; u_char *globalData; size_t globalDataLen; int maxMsgSize; int secModel; u_char *secEngineID;
    size_t secEngineIDLen; char *secName; size_t secNameLen; int secLevel; u_char *scopedPdu; size_t scopedPduLen;
    void *secStateRef; u_char *secParams; size_t *secParamsLen; u_char **wholeMsg; size_t *wholeMsgLen;
    size_t *wholeMsgOffset; netsnmp_pdu *pdu; netsnmp_session *session;
};
struct snmp_secmod_incoming_params {
    int msgProcModel; size_t maxMsgSize; u_char *secParams; int secModel; int secLevel; u_char *wholeMsg;
    size_t wholeMsgLen; u_char *secEngineID; size_t *secEngineIDLen; char *secName; size_t *secNameLen;
    u_char **scopedPdu; size_t *scopedPduLen; size_t *maxSizeResponse; void **secStateRef; netsnmp_session *sess;
    netsnmp_pdu *pdu; u_char msg_flags;
};
typedef int(SecmodSessionCallback)(netsnmp_session *);
typedef int(SecmodPduCallback)(netsnmp_pdu *);
typedef int(Secmod2PduCallback)(netsnmp_pdu *, netsnmp_pdu *);
typedef int(SecmodOutMsg)(struct snmp_secmod_outgoing_params *);
typedef int(SecmodInMsg)(struct snmp_secmod_incoming_params *);
typedef void(SecmodFreeState)(void *);
typedef void(SecmodHandleReport)(void *sessp, netsnmp_transport *transport, netsnmp_session *, int result, netsnmp_pdu *origpdu);
typedef int(SecmodDiscoveryMethod)(void *slp, netsnmp_session *session);
typedef int(SecmodSessionSetup)(netsnmp_session *in_session, netsnmp_session *out_session);
struct snmp_secmod_def {
    SecmodSessionCallback *session_open;
    SecmodSessionCallback *session_close;
    SecmodSessionSetup *session_setup;
    SecmodPduCallback *pdu_free;
    Secmod2PduCallback *pdu_clone;
    SecmodPduCallback *pdu_timeout;
    SecmodFreeState *pdu_free_state_ref;
    SecmodOutMsg *encode_reverse;
    SecmodOutMsg *encode_forward;
    SecmodInMsg *decode;
    SecmodHandleReport *handle_report;
    SecmodDiscoveryMethod *probe_engineid;
};
struct usmStateReference {
    char *usr_name; size_t usr_name_length; u_char *usr_engine_id; size_t usr_engine_id_length;
    oid *usr_auth_protocol; size_t usr_auth_protocol_length; u_char *usr_auth_key; size_t usr_auth_key_length;
    oid *usr_priv_protocol; size_t usr_priv_protocol_length; u_char *usr_priv_key; size_t usr_priv_key_length;
    u_int usr_sec_level;
};
struct usmUser {
    u_char *engineID; size_t engineIDLen; char *name; char *secName; oid *cloneFrom; size_t cloneFromLen;
    oid *authProtocol; size_t authProtocolLen; u_char *authKey; size_t authKeyLen; oid *privProtocol;
    size_t privProtocolLen; u_char *privKey; size_t privKeyLen; u_char *userPublicString; size_t userPublicStringLen;
    int userStatus; int userStorageType; void *usmDHUserAuthKeyChange; void *usmDHUserPrivKeyChange;
    struct usmUser *next; struct usmUser *prev;
};
#define USM_LENGTH_OID_TRANSFORM 10
#define USM_TIME_WINDOW 150
#define USM_MD5_AND_SHA_AUTH_LEN 12
#define USM_MAX_ID_LENGTH 1024
#define USM_MAX_SALT_LENGTH 128
#define USM_DES_SALT_LENGTH 64
#define USM_AES_SALT_LENGTH 128
#define USM_LENGTH_EXPANDED_PASSPHRASE (1024 * 1024)
#define USM_LENGTH_KU_HASHBLOCK 64
#define USM_LENGTH_P_MIN 8
typedef struct enginetime_struct {
    u_char *engineID; u_int engineID_len; u_int engineTime; u_int engineBoot; time_t lastReceivedEngineTime;
    u_int authenticatedFlag; struct enginetime_struct *next;
} enginetime, *Enginetime;
#define ETIMELIST_SIZE 23
#define VACM_SUCCESS 0
#define VACM_NOSECNAME 1
#define VACM_NOGROUP 2
#define VACM_NOACCESS 3
#define VACM_NOVIEW 4
#define VACM_NOTINVIEW 5
#define VACM_NOSUCHCONTEXT 6
#define VACM_SUBTREE_UNKNOWN 7
#define VACM_MAX_STRING 32
#define VACMSTRINGLEN 34
#define VACM_VIEW_READ 0
#define VACM_VIEW_WRITE 1
#define VACM_VIEW_NOTIFY 2
#define VACM_MAX_VIEWS 8
#define VACM_MODE_FIND 0
#define VACM_MODE_IGNORE_MASK 1
#define VACM_MODE_CHECK_SUBTREE 2
#define CONTEXT_MATCH_EXACT 1
#define CONTEXT_MATCH_PREFIX 2
struct vacm_groupEntry {
    int securityModel; char securityName[VACMSTRINGLEN]; char groupName[VACMSTRINGLEN]; int storageType; int status;
    u_long bitMask; struct vacm_groupEntry *reserved; struct vacm_groupEntry *next;
};
struct vacm_accessEntry {
    char groupName[VACMSTRINGLEN]; char contextPrefix[VACMSTRINGLEN]; int securityModel; int securityLevel;
    int contextMatch; char views[VACM_MAX_VIEWS][VACMSTRINGLEN]; int storageType; int status; u_long bitMask;
    struct vacm_accessEntry *reserved; struct vacm_accessEntry *next;
};
struct vacm_viewEntry {
    char viewName[VACMSTRINGLEN]; oid viewSubtree[MAX_OID_LEN]; size_t viewSubtreeLen; u_char viewMask[VACMSTRINGLEN];
    size_t viewMaskLen; int viewType; int viewStorageType; int viewStatus; u_long bitMask;
    struct vacm_viewEntry *reserved; struct vacm_viewEntry *next;
};

/* ------------------------------------------------------------------ agente: snmp_agent.h, agent_handler.h, var_struct.h... */
struct netsnmp_agent_request_info_s;
struct netsnmp_request_info_s;
struct netsnmp_subtree_s;
typedef struct netsnmp_request_info_s {
    netsnmp_variable_list *requestvb;
    netsnmp_data_list *parent_data;
    struct netsnmp_agent_request_info_s *agent_req_info;
    oid *range_end;
    size_t range_end_len;
    int delegated;
    int processed;
    int inclusive;
    int status;
    int index;
    int repeat;
    int orig_repeat;
    netsnmp_variable_list *requestvb_start;
    struct netsnmp_request_info_s *next;
    struct netsnmp_request_info_s *prev;
    struct netsnmp_subtree_s *subtree;
} netsnmp_request_info;
typedef struct netsnmp_tree_cache_s { struct netsnmp_subtree_s *subtree; netsnmp_request_info *requests_begin; netsnmp_request_info *requests_end; } netsnmp_tree_cache;
typedef struct netsnmp_agent_request_info_s { int mode; struct netsnmp_agent_session_s *asp; netsnmp_data_list *agent_data; } netsnmp_agent_request_info;
typedef struct netsnmp_cachemap_s { int globalid; int cacheid; struct netsnmp_cachemap_s *next; } netsnmp_cachemap;
typedef struct netsnmp_agent_session_s {
    int mode;
    netsnmp_session *session;
    netsnmp_pdu *pdu;
    netsnmp_pdu *orig_pdu;
    int rw;
    int exact;
    int status;
    int index;
    int oldmode;
    struct netsnmp_agent_session_s *next;
    netsnmp_agent_request_info *reqinfo;
    netsnmp_request_info *requests;
    netsnmp_tree_cache *treecache;
    netsnmp_variable_list **bulkcache;
    int treecache_len;
    int treecache_num;
    netsnmp_cachemap *cache_store;
    int vbcount;
} netsnmp_agent_session;
#define MODE_GET SNMP_MSG_GET
#define MODE_GETNEXT SNMP_MSG_GETNEXT
#define MODE_GETBULK SNMP_MSG_GETBULK
#define MODE_GET_STASH SNMP_MSG_INTERNAL_GET_STASH
#define MODE_SET_BEGIN SNMP_MSG_INTERNAL_SET_BEGIN
#define MODE_SET_RESERVE1 SNMP_MSG_INTERNAL_SET_RESERVE1
#define MODE_SET_RESERVE2 SNMP_MSG_INTERNAL_SET_RESERVE2
#define MODE_SET_ACTION SNMP_MSG_INTERNAL_SET_ACTION
#define MODE_SET_COMMIT SNMP_MSG_INTERNAL_SET_COMMIT
#define MODE_SET_FREE SNMP_MSG_INTERNAL_SET_FREE
#define MODE_SET_UNDO SNMP_MSG_INTERNAL_SET_UNDO
#define MODE_IS_GET(x) ((x) >= 128)
#define MODE_IS_SET(x) ((x) < 128)
#define MIB_HANDLER_AUTO_NEXT 0x00000001
#define MIB_HANDLER_AUTO_NEXT_OVERRIDE_ONCE 0x00000002
#define MIB_HANDLER_INSTANCE 0x00000004
#define MIB_HANDLER_CUSTOM1 0x80000000
#define HANDLER_CAN_GETANDGETNEXT 0x01
#define HANDLER_CAN_SET 0x02
#define HANDLER_CAN_GETBULK 0x04
#define HANDLER_CAN_NOT_CREATE 0x08
#define HANDLER_CAN_BABY_STEP 0x10
#define HANDLER_CAN_STASH 0x20
#define HANDLER_CAN_RONLY (HANDLER_CAN_GETANDGETNEXT)
#define HANDLER_CAN_RWRITE (HANDLER_CAN_GETANDGETNEXT | HANDLER_CAN_SET)
#define HANDLER_CAN_DEFAULT (HANDLER_CAN_RONLY | HANDLER_CAN_NOT_CREATE)
struct netsnmp_handler_registration_s;
typedef struct netsnmp_mib_handler_s {
    char *handler_name;
    void *myvoid;
    int flags;
    int (*access_method)(struct netsnmp_mib_handler_s *, struct netsnmp_handler_registration_s *, struct netsnmp_agent_request_info_s *, struct netsnmp_request_info_s *);
    void (*data_free)(void *myvoid);
    struct netsnmp_mib_handler_s *next;
    struct netsnmp_mib_handler_s *prev;
} netsnmp_mib_handler;
typedef struct netsnmp_handler_registration_s {
    char *handlerName;
    char *contextName;
    oid *rootoid;
    size_t rootoid_len;
    netsnmp_mib_handler *handler;
    int modes;
    int priority;
    int range_subid;
    oid range_ubound;
    int timeout;
    int global_cacheid;
    void *my_reg_void;
} netsnmp_handler_registration;
typedef int(Netsnmp_Node_Handler)(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo, netsnmp_request_info *requests);
typedef struct netsnmp_handler_args_s { netsnmp_mib_handler *handler; netsnmp_handler_registration *reginfo; netsnmp_agent_request_info *reqinfo; netsnmp_request_info *requests; } netsnmp_handler_args;
typedef struct netsnmp_delegated_cache_s {
    int transaction_id; netsnmp_mib_handler *handler; netsnmp_handler_registration *reginfo;
    netsnmp_agent_request_info *reqinfo; netsnmp_request_info *requests; void *localinfo;
} netsnmp_delegated_cache;
#define REQUEST_IS_DELEGATED 1
#define REQUEST_IS_NOT_DELEGATED 0
struct variable;
typedef int(WriteMethod)(int action, u_char *var_val, u_char var_val_type, size_t var_val_len, u_char *statP, oid *name, size_t length);
typedef u_char *(FindVarMethod)(struct variable *vp, oid *name, size_t *length, int exact, size_t *var_len, WriteMethod **write_method);
typedef int(AddVarMethod)(netsnmp_agent_session *asp, netsnmp_variable_list *vbp);
struct variable { u_char magic; char type; u_short acl; FindVarMethod *findVar; u_char namelen; oid name[MAX_OID_LEN]; };
typedef struct netsnmp_subtree_s {
    oid *name_a; u_char namelen; oid *start_a; u_char start_len; oid *end_a; u_char end_len;
    struct variable *variables; int variables_len; int variables_width; char *label_a; netsnmp_session *session;
    u_char flags; u_char priority; int timeout; struct netsnmp_subtree_s *next; struct netsnmp_subtree_s *prev;
    struct netsnmp_subtree_s *children; int range_subid; oid range_ubound; netsnmp_handler_registration *reginfo;
    int cacheid; int global_cacheid; size_t oid_off;
} netsnmp_subtree;
#define FULLY_QUALIFIED_INSTANCE 0x01
#define SUBTREE_ATTACHED 0x02
typedef struct subtree_context_cache_s { const char *context_name; struct netsnmp_subtree_s *first_subtree; struct subtree_context_cache_s *next; } subtree_context_cache;
#define MIB_REGISTERED_OK 0
#define MIB_DUPLICATE_REGISTRATION -1
#define MIB_REGISTRATION_FAILED -2
#define MIB_UNREGISTERED_OK 0
#define MIB_NO_SUCH_REGISTRATION -1
#define MIB_UNREGISTRATION_FAILED -2
#define DEFAULT_MIB_PRIORITY 127
#define NUM_EXTERNAL_SIGS 32
#define SIG_REGISTERED_OK 0
#define SIG_REGISTRATION_FAILED -2
#define SIG_UNREGISTERED_OK 0
#define NUM_EXTERNAL_FDS 32
#define FD_REGISTERED_OK 0
#define FD_REGISTRATION_FAILED -2
#define FD_UNREGISTERED_OK 0
#define FD_NO_SUCH_REGISTRATION -1
struct sysORTable { char *OR_descr; oid *OR_oid; size_t OR_oidlen; netsnmp_session *OR_sess; u_long OR_uptime; };
typedef struct netsnmp_old_api_info_s { struct variable *var; size_t varsize; size_t numvars; netsnmp_session *ss; int flags; } netsnmp_old_api_info;
typedef struct old_opi_cache_s { u_char *data; WriteMethod *write_method; } netsnmp_old_api_cache;
#define ALLOCATE_THIS_INDEX 0x0
#define ALLOCATE_ANY_INDEX 0x1
#define ALLOCATE_NEW_INDEX 0x3
#define INDEX_ERR_GENERR -1
#define INDEX_ERR_WRONG_TYPE -2
#define INDEX_ERR_NOT_ALLOCATED -3
#define INDEX_ERR_WRONG_SESSION -4

typedef struct netsnmp_column_info_t {
    char isRange; char list_count;
    union { unsigned int range[2]; unsigned int *list; } details;
    struct netsnmp_column_info_t *next;
} netsnmp_column_info;
typedef struct netsnmp_table_registration_info_s {
    netsnmp_variable_list *indexes; unsigned int number_indexes; unsigned int min_column; unsigned int max_column;
    netsnmp_column_info *valid_columns;
} netsnmp_table_registration_info;
typedef struct netsnmp_table_request_info_s {
    unsigned int colnum; unsigned int number_indexes; netsnmp_variable_list *indexes; oid index_oid[MAX_OID_LEN];
    size_t index_oid_len; netsnmp_table_registration_info *reg_info;
} netsnmp_table_request_info;
typedef struct netsnmp_table_row_s { netsnmp_variable_list *indexes; oid *index_oid; size_t index_oid_len; void *data; struct netsnmp_table_row_s *next, *prev; } netsnmp_table_row;
typedef struct netsnmp_table_data_s { netsnmp_variable_list *indexes_template; char *name; int flags; int store_indexes; netsnmp_table_row *first_row; netsnmp_table_row *last_row; } netsnmp_table_data;
typedef int(Netsnmp_Value_Change_Ok)(char *old_value, size_t old_value_len, char *new_value, size_t new_value_len, void *mydata);
typedef struct netsnmp_table_data_set_storage_s {
    unsigned int column; char writable; Netsnmp_Value_Change_Ok *change_ok_fn; void *my_change_data; u_char type;
    union { void *voidp; long *integer; u_char *string; oid *objid; u_char *bitstring; struct counter64 *counter64; float *floatVal; double *doubleVal; } data;
    u_long data_len; struct netsnmp_table_data_set_storage_s *next;
} netsnmp_table_data_set_storage;
typedef struct netsnmp_table_data_set_s { netsnmp_table_data *table; netsnmp_table_data_set_storage *default_row; int allow_creation; unsigned int rowstatus_column; } netsnmp_table_data_set;
typedef struct netsnmp_tdata_row_s { netsnmp_index oid_index; netsnmp_variable_list *indexes; void *data; } netsnmp_tdata_row;
typedef struct netsnmp_tdata_s { netsnmp_variable_list *indexes_template; char *name; int flags; netsnmp_container *container; } netsnmp_tdata;
#define TDATA_FLAG_NO_STORE_INDEXES 0x01
#define TDATA_FLAG_NO_CONTAINER 0x02
struct netsnmp_iterator_info_s;
typedef netsnmp_variable_list *(Netsnmp_First_Data_Point)(void **loop_context, void **data_context, netsnmp_variable_list *, struct netsnmp_iterator_info_s *);
typedef netsnmp_variable_list *(Netsnmp_Next_Data_Point)(void **loop_context, void **data_context, netsnmp_variable_list *, struct netsnmp_iterator_info_s *);
typedef void *(Netsnmp_Make_Data_Context)(void *loop_context, struct netsnmp_iterator_info_s *);
typedef void(Netsnmp_Free_Loop_Context)(void *, struct netsnmp_iterator_info_s *);
typedef void(Netsnmp_Free_Data_Context)(void *, struct netsnmp_iterator_info_s *);
typedef struct netsnmp_iterator_info_s {
    Netsnmp_First_Data_Point *get_first_data_point; Netsnmp_Next_Data_Point *get_next_data_point;
    Netsnmp_Make_Data_Context *make_data_context; Netsnmp_Free_Loop_Context *free_loop_context;
    Netsnmp_Free_Data_Context *free_data_context; Netsnmp_Free_Loop_Context *free_loop_context_at_end;
    void *myvoid; int flags; netsnmp_table_registration_info *table_reginfo;
    Netsnmp_First_Data_Point *get_row_indexes; netsnmp_variable_list *indexes;
} netsnmp_iterator_info;
#define NETSNMP_ITERATOR_FLAG_SORTED 0x01
typedef struct netsnmp_request_group_item_s { netsnmp_request_info *ri; netsnmp_table_request_info *tri; struct netsnmp_request_group_item_s *next; } netsnmp_request_group_item;
typedef struct netsnmp_request_group_s {
    netsnmp_index index; netsnmp_container *table; netsnmp_index *existing_row; netsnmp_index *undo_info;
    char row_created; char row_deleted; char fill1; char fill2; netsnmp_request_group_item *list; int status; void *rg_void;
} netsnmp_request_group;
typedef int(Netsnmp_User_Row_Operation_c)(const void *lhs, const void *rhs);
typedef int(Netsnmp_User_Row_Operation)(void *lhs, void *rhs);
typedef int(Netsnmp_User_Get_Processor)(netsnmp_request_info *, netsnmp_index *, netsnmp_table_request_info *);
typedef netsnmp_index *(UserRowMethod)(netsnmp_index *);
typedef int(Netsnmp_User_Row_Action)(netsnmp_index *, netsnmp_index *, netsnmp_request_group *);
typedef void(Netsnmp_User_Group_Method)(netsnmp_request_group *);
typedef struct netsnmp_table_array_callbacks_s {
    Netsnmp_User_Row_Operation *row_copy; Netsnmp_User_Row_Operation_c *row_compare; Netsnmp_User_Get_Processor *get_value;
    Netsnmp_User_Row_Action *can_activate; Netsnmp_User_Row_Action *activated; Netsnmp_User_Row_Action *can_deactivate;
    Netsnmp_User_Row_Action *deactivated; Netsnmp_User_Row_Action *can_delete; UserRowMethod *create_row;
    UserRowMethod *duplicate_row; UserRowMethod *delete_row; Netsnmp_User_Group_Method *set_reserve1;
    Netsnmp_User_Group_Method *set_reserve2; Netsnmp_User_Group_Method *set_action; Netsnmp_User_Group_Method *set_commit;
    Netsnmp_User_Group_Method *set_free; Netsnmp_User_Group_Method *set_undo; netsnmp_container *container; char can_set;
} netsnmp_table_array_callbacks;
#define TABLE_CONTAINER_ROW "table_container:row"
#define TABLE_CONTAINER_CONTAINER "table_container:container"
#define TABLE_CONTAINER_KEY_NETSNMP_INDEX 1
#define TABLE_CONTAINER_KEY_VARBIND_INDEX 2
#define TABLE_CONTAINER_KEY_VARBIND_RAW 3
typedef struct netsnmp_cache_s netsnmp_cache;
typedef int(NetsnmpCacheLoad)(netsnmp_cache *, void *);
typedef void(NetsnmpCacheFree)(netsnmp_cache *, void *);
struct netsnmp_cache_s {
    int flags; int enabled; int valid; char expired; int timeout; marker_t timestamp; u_long timer_id;
    NetsnmpCacheLoad *load_cache; NetsnmpCacheFree *free_cache; void *magic; netsnmp_handler_args *cache_hint;
    netsnmp_cache *next, *prev; oid *rootoid; int rootoid_len;
};
#define NETSNMP_CACHE_DONT_INVALIDATE_ON_SET 0x0001
#define NETSNMP_CACHE_DONT_FREE_BEFORE_LOAD 0x0002
#define NETSNMP_CACHE_DONT_FREE_EXPIRED 0x0004
#define NETSNMP_CACHE_DONT_AUTO_RELEASE 0x0008
#define NETSNMP_CACHE_PRELOAD 0x0010
#define NETSNMP_CACHE_AUTO_RELOAD 0x0020
#define NETSNMP_CACHE_HINT_HANDLER_ARGS 0x1000
#define WATCHER_FIXED_SIZE 0x01
#define WATCHER_MAX_SIZE 0x02
#define WATCHER_SIZE_IS_PTR 0x04
#define WATCHER_SIZE_STRLEN 0x08
#define WATCHER_SIZE_UNIT_OIDS 0x10
typedef struct netsnmp_watcher_info_s { void *data; size_t data_size; size_t max_size; u_char type; int flags; size_t *data_size_p; } netsnmp_watcher_info;
typedef struct netsnmp_scalar_group_s { oid lbound; oid ubound; } netsnmp_scalar_group;
typedef struct netsnmp_stash_cache_info_s { int cache_valid; marker_t cache_time; netsnmp_oid_stash_node *cache; int cache_length; } netsnmp_stash_cache_info;
typedef struct netsnmp_stash_cache_data_s { void *data; size_t data_len; u_char data_type; } netsnmp_stash_cache_data;
typedef struct netsnmp_row_merge_status_x { char count; char rows; char current; char reserved; netsnmp_request_info **saved_requests; char *saved_status; } netsnmp_row_merge_status;
typedef struct netsnmp_baby_steps_modes_s { u_int registered; u_int completed; } netsnmp_baby_steps_modes;
typedef struct netsnmp_baby_steps_access_methods_s {
    Netsnmp_Node_Handler *pre_request, *object_lookup, *get_values, *object_syntax_checks, *row_creation, *undo_setup,
        *set_values, *consistency_checks, *commit, *undo_sets, *undo_cleanup, *undo_commit, *irreversible_commit, *post_request;
    void *my_access_void;
} netsnmp_baby_steps_access_methods;
#define BABY_STEP_NONE 0
#define BABY_STEP_PRE_REQUEST (0x1 << 1)
#define BABY_STEP_OBJECT_LOOKUP (0x1 << 2)
#define BABY_STEP_CHECK_VALUE (0x1 << 3)
#define BABY_STEP_ROW_CREATE (0x1 << 4)
#define BABY_STEP_UNDO_SETUP (0x1 << 5)
#define BABY_STEP_SET_VALUE (0x1 << 6)
#define BABY_STEP_CHECK_CONSISTENCY (0x1 << 7)
#define BABY_STEP_UNDO_SET (0x1 << 8)
#define BABY_STEP_COMMIT (0x1 << 9)
#define BABY_STEP_UNDO_COMMIT (0x1 << 10)
#define BABY_STEP_IRREVERSIBLE_COMMIT (0x1 << 11)
#define BABY_STEP_UNDO_CLEANUP (0x1 << 12)
#define BABY_STEP_POST_REQUEST (0x1 << 13)
#define BABY_STEP_ALL (0xffffffff)
typedef struct netsnmp_mode_handler_list_s { struct netsnmp_mode_handler_list_s *next; int mode; netsnmp_mib_handler *callback_handler; } netsnmp_mode_handler_list;
#define NETSNMP_MODE_END_ALL_MODES -999
/* snmp_impl.h: fases da API antiga */
#define READ 1
#define WRITE 0
#define RESERVE1 0
#define RESERVE2 1
#define ACTION 2
#define COMMIT 3
#define FREE 4
#define UNDO 5
#define FINISHED_SUCCESS 9
#define FINISHED_FAILURE 10
#define SNMP_AUTHENTICATED_TRAPS_ENABLED 1
#define SNMP_AUTHENTICATED_TRAPS_DISABLED 2
/* agent_callbacks.h, agent_registry.h, ds_agent.h e os nomes das listas de dados dos helpers */
#define SNMPD_CALLBACK_ACM_CHECK 0
#define SNMPD_CALLBACK_REGISTER_OID 1
#define SNMPD_CALLBACK_UNREGISTER_OID 2
#define SNMPD_CALLBACK_REG_SYSOR 3
#define SNMPD_CALLBACK_UNREG_SYSOR 4
#define SNMPD_CALLBACK_ACM_CHECK_INITIAL 5
#define SNMPD_CALLBACK_SEND_TRAP1 6
#define SNMPD_CALLBACK_SEND_TRAP2 7
#define SNMPD_CALLBACK_REGISTER_NOTIFICATIONS 8
#define SNMPD_CALLBACK_PRE_UPDATE_CONFIG 9
#define SNMPD_CALLBACK_INDEX_START 10
#define SNMPD_CALLBACK_INDEX_STOP 11
#define SNMPD_CALLBACK_ACM_CHECK_SUBTREE 12
#define SNMPD_CALLBACK_REQ_REG_SYSOR 13
#define SNMPD_CALLBACK_REQ_UNREG_SYSOR 14
#define SNMPD_CALLBACK_REQ_UNREG_SYSOR_SESS 15
struct view_parameters { netsnmp_pdu *pdu; oid *name; size_t namelen; int test; int errorcode; int check_subtree; };
struct register_parameters {
    oid *name; size_t namelen; int priority; int range_subid; oid range_ubound; int timeout; u_char flags;
    const char *contextName; netsnmp_session *session; netsnmp_handler_registration *reginfo;
};
#define MASTER_AGENT 0
#define SUB_AGENT 1
#define NETSNMP_DS_AGENT_LEAVE_PIDFILE 7
#define NETSNMP_DS_AGENT_USERID 1
#define NETSNMP_DS_AGENT_GROUPID 2
#define MODE_BSTEP_PRE_REQUEST SNMP_MSG_INTERNAL_PRE_REQUEST
#define MODE_BSTEP_POST_REQUEST SNMP_MSG_INTERNAL_POST_REQUEST
#define MODE_BSTEP_OBJECT_LOOKUP SNMP_MSG_INTERNAL_OBJECT_LOOKUP
#define MODE_BSTEP_CHECK_VALUE SNMP_MSG_INTERNAL_CHECK_VALUE
#define MODE_BSTEP_ROW_CREATE SNMP_MSG_INTERNAL_ROW_CREATE
#define MODE_BSTEP_UNDO_SETUP SNMP_MSG_INTERNAL_UNDO_SETUP
#define MODE_BSTEP_SET_VALUE SNMP_MSG_INTERNAL_SET_VALUE
#define MODE_BSTEP_CHECK_CONSISTENCY SNMP_MSG_INTERNAL_CHECK_CONSISTENCY
#define MODE_BSTEP_UNDO_SET SNMP_MSG_INTERNAL_UNDO_SET
#define MODE_BSTEP_COMMIT SNMP_MSG_INTERNAL_COMMIT
#define MODE_BSTEP_UNDO_COMMIT SNMP_MSG_INTERNAL_UNDO_COMMIT
#define MODE_BSTEP_IRREVERSIBLE_COMMIT SNMP_MSG_INTERNAL_IRREVERSIBLE_COMMIT
#define MODE_BSTEP_UNDO_CLEANUP SNMP_MSG_INTERNAL_UNDO_CLEANUP
#define SYS_ORTABLE_REGISTERED_OK 0
#define SYS_ORTABLE_REGISTRATION_FAILED -1
#define SYS_ORTABLE_UNREGISTERED_OK 0
#define SYS_ORTABLE_NO_SUCH_REGISTRATION -1
#define CACHE_NAME "cache_info"
#define STASH_CACHE_NAME "stash_cache"
#define TABLE_HANDLER_NAME "table"
#define TABLE_DATA_NAME "table_data"
#define TABLE_DATA_ROW "table_data"
#define TABLE_DATA_TABLE "table_data_table"
#define TABLE_DATA_SET_NAME "netsnmp_table_data_set"
#define TABLE_TDATA_NAME "table_tdata"
#define TABLE_TDATA_ROW "table_tdata"
#define TABLE_TDATA_TABLE "table_tdata_table"
#define TABLE_ARRAY_NAME "table_array"
#define TABLE_ITERATOR_NAME "table_iterator"
typedef struct netsnmp_mib_handler_methods_s { netsnmp_mib_handler *get_handler, *getnext_handler, *getbulk_handler, *set_handler; } netsnmp_mib_handler_methods;

/* ------------------------------------------------------------------ dados públicos */
extern int snmp_errno;
extern oid nullOid[];
extern int nullOidLen;
extern long long_return;
extern u_char return_buf[];
extern int log_addresses;
extern int external_readfd[NUM_EXTERNAL_FDS], external_readfdlen;
extern int external_writefd[NUM_EXTERNAL_FDS], external_writefdlen;
extern int external_exceptfd[NUM_EXTERNAL_FDS], external_exceptfdlen;
extern void (*external_readfdfunc[NUM_EXTERNAL_FDS])(int, void *);
extern void (*external_writefdfunc[NUM_EXTERNAL_FDS])(int, void *);
extern void (*external_exceptfdfunc[NUM_EXTERNAL_FDS])(int, void *);
extern void *external_readfd_data[NUM_EXTERNAL_FDS];
extern void *external_writefd_data[NUM_EXTERNAL_FDS];
extern void *external_exceptfd_data[NUM_EXTERNAL_FDS];
extern int external_signal_scheduled[NUM_EXTERNAL_SIGS];
extern void (*external_signal_handler[NUM_EXTERNAL_SIGS])(int);
extern oid usmNoAuthProtocol[10], usmHMACMD5AuthProtocol[10], usmHMACSHA1AuthProtocol[10];
extern oid usmNoPrivProtocol[10], usmDESPrivProtocol[10], usmAESPrivProtocol[10], usmAES128PrivProtocol[10];
extern oid netsnmpUDPDomain[], netsnmp_UDPIPv6Domain[], netsnmp_snmpTCPDomain[], netsnmp_TCPIPv6Domain[];
extern oid netsnmp_UnixDomain[], netsnmp_snmpALIASDomain[], netsnmpCLNSDomain[], netsnmpCONSDomain[];
extern oid netsnmpDDPDomain[], netsnmpIPXDomain[];
extern size_t netsnmpUDPDomain_len, netsnmpCLNSDomain_len, netsnmpCONSDomain_len, netsnmpDDPDomain_len, netsnmpIPXDomain_len;

#include "netsnmp_onda13_p.h"

/* protótipos que o gerador não pegou */
struct tree *netsnmp_sprint_realloc_objid_tree(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, int *buf_overflow, const oid *objid, size_t objidlen);
void netsnmp_large_fd_setfd(int fd, netsnmp_large_fd_set *fdset);
int set_enginetime(const u_char *engineID, u_int engineID_len, u_int engine_boot, u_int engine_time, u_int authenticated);
int get_enginetime(const u_char *engineID, u_int engineID_len, u_int *engine_boot, u_int *engine_time, u_int authenticated);
void init_snmp_logging(void);
void netsnmp_large_fd_clr(int fd, netsnmp_large_fd_set *fdset);
int netsnmp_large_fd_is_set(int fd, netsnmp_large_fd_set *fdset);

/* ------------------------------------------------------------------ internos compartilhados entre os arquivos */
char *mos_ns13_strdup(const char *s);
void *mos_ns13_memdup(const void *p, size_t n);
int mos_ns13_append(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *s, size_t n);
int mos_ns13_appendf(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *fmt, ...);
void mos_ns13_now(struct timeval *tv);
extern char mos_ns13_detail[SNMP_DETAIL_SIZE];
extern int mos_ns13_detail_set;
struct tree *mos_ns13_tree_head(void);
void mos_ns13_free_state_ref(netsnmp_pdu *pdu);
#endif
