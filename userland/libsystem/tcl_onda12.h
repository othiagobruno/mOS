/*
 * mOS libSystem — declarações públicas do Tcl 8.5 do macOS (tcl.h, tclDecls.h, tclPlatDecls.h, tclTomMath.h,
 * tclTomMathDecls.h do MacOSX.sdk), só tipos, constantes e assinaturas, sem os comentários, para os arquivos
 * tcl_onda12*.c. Os tipos do libc do macOS (struct stat de 144 bytes...) vêm de tclapr_sis_onda12.h.
 * As macros que têm o nome de uma função exportada (Tcl_EvalObj, Tcl_InitMemory...) são desfeitas no fim.
 */
#ifndef MOS_TCL_ONDA12_H
#define MOS_TCL_ONDA12_H
#include "tclapr_sis_onda12.h"
#define _TCL 
#define TCL_ALPHA_RELEASE 0
#define TCL_BETA_RELEASE 1
#define TCL_FINAL_RELEASE 2
#define TCL_MAJOR_VERSION 8
#define TCL_MINOR_VERSION 5
#define TCL_RELEASE_LEVEL TCL_FINAL_RELEASE
#define TCL_RELEASE_SERIAL 9
#define TCL_VERSION "8.5"
#define TCL_PATCH_LEVEL "8.5.9"
#define STRINGIFY(x) STRINGIFY1(x)
#define STRINGIFY1(x) #x
#define JOIN(a,b) JOIN1(a,b)
#define JOIN1(a,b) a##b
#define TCL_DECLARE_MUTEX(name) static Tcl_Mutex name;
#define TCL_VARARGS(type,name) (type name, ...)
#define TCL_VARARGS_DEF(type,name) (type name, ...)
#define TCL_VARARGS_START(type,name,list) (va_start(list, name), name)
#define DLLIMPORT 
#define DLLEXPORT __attribute__ ((visibility("default")))
#define CRTIMPORT 
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#undef _ANSI_ARGS_
#undef CONST
#define INLINE 
#define CONST const
#define _ANSI_ARGS_(x) x
#define CONST84 CONST
#define CONST84_RETURN CONST
#define EXTERN extern TCL_STORAGE_CLASS
#define VOID void
 typedef void *ClientData;
#define _CLIENTDATA 
#undef TCL_WIDE_INT_TYPE
#define TCL_WIDE_INT_IS_LONG 1
#define TCL_CFG_DO64BIT 1
#undef HAVE_STRUCT_STAT64
#undef TCL_WIDE_INT_TYPE
#define TCL_WIDE_INT_TYPE long
typedef long Tcl_WideInt;
typedef unsigned long Tcl_WideUInt;
typedef struct stat Tcl_StatBuf;
#define Tcl_WideAsLong(val) ((long)(val))
#define Tcl_LongAsWide(val) ((long)(val))
#define Tcl_WideAsDouble(val) ((double)((long)(val)))
#define Tcl_DoubleAsWide(val) ((long)((double)(val)))
#define TCL_LL_MODIFIER "l"
typedef struct Tcl_Interp {
    char *result;
    void (*freeProc) (char *blockPtr);
    int errorLine;
} Tcl_Interp;
typedef struct Tcl_AsyncHandler_ *Tcl_AsyncHandler;
typedef struct Tcl_Channel_ *Tcl_Channel;
typedef struct Tcl_ChannelTypeVersion_ *Tcl_ChannelTypeVersion;
typedef struct Tcl_Command_ *Tcl_Command;
typedef struct Tcl_Condition_ *Tcl_Condition;
typedef struct Tcl_Dict_ *Tcl_Dict;
typedef struct Tcl_EncodingState_ *Tcl_EncodingState;
typedef struct Tcl_Encoding_ *Tcl_Encoding;
typedef struct Tcl_Event Tcl_Event;
typedef struct Tcl_InterpState_ *Tcl_InterpState;
typedef struct Tcl_LoadHandle_ *Tcl_LoadHandle;
typedef struct Tcl_Mutex_ *Tcl_Mutex;
typedef struct Tcl_Pid_ *Tcl_Pid;
typedef struct Tcl_RegExp_ *Tcl_RegExp;
typedef struct Tcl_ThreadDataKey_ *Tcl_ThreadDataKey;
typedef struct Tcl_ThreadId_ *Tcl_ThreadId;
typedef struct Tcl_TimerToken_ *Tcl_TimerToken;
typedef struct Tcl_Trace_ *Tcl_Trace;
typedef struct Tcl_Var_ *Tcl_Var;
typedef void (Tcl_ThreadCreateProc) (ClientData clientData);
#define Tcl_ThreadCreateType void
#define TCL_THREAD_CREATE_RETURN 
#define TCL_THREAD_STACK_DEFAULT (0)
#define TCL_THREAD_NOFLAGS (0000)
#define TCL_THREAD_JOINABLE (0001)
#define TCL_MATCH_NOCASE (1<<0)
#define TCL_REG_BASIC 000000
#define TCL_REG_EXTENDED 000001
#define TCL_REG_ADVF 000002
#define TCL_REG_ADVANCED 000003
#define TCL_REG_QUOTE 000004
#define TCL_REG_NOCASE 000010
#define TCL_REG_NOSUB 000020
#define TCL_REG_EXPANDED 000040
#define TCL_REG_NLSTOP 000100
#define TCL_REG_NLANCH 000200
#define TCL_REG_NEWLINE 000300
#define TCL_REG_CANMATCH 001000
#define TCL_REG_NOTBOL 0001
#define TCL_REG_NOTEOL 0002
typedef struct Tcl_RegExpIndices {
    long start;
    long end;
} Tcl_RegExpIndices;
typedef struct Tcl_RegExpInfo {
    int nsubs;
    Tcl_RegExpIndices *matches;
    long extendStart;
    long reserved;
} Tcl_RegExpInfo;
typedef Tcl_StatBuf *Tcl_Stat_;
typedef struct stat *Tcl_OldStat_;
#define TCL_OK 0
#define TCL_ERROR 1
#define TCL_RETURN 2
#define TCL_BREAK 3
#define TCL_CONTINUE 4
#define TCL_RESULT_SIZE 200
#define TCL_SUBST_COMMANDS 001
#define TCL_SUBST_VARIABLES 002
#define TCL_SUBST_BACKSLASHES 004
#define TCL_SUBST_ALL 007
typedef enum {
    TCL_INT, TCL_DOUBLE, TCL_EITHER, TCL_WIDE_INT
} Tcl_ValueType;
typedef struct Tcl_Value {
    Tcl_ValueType type;
    long intValue;
    double doubleValue;
    Tcl_WideInt wideValue;
} Tcl_Value;
struct Tcl_Obj;
typedef int (Tcl_AppInitProc) (Tcl_Interp *interp);
typedef int (Tcl_AsyncProc) (ClientData clientData, Tcl_Interp *interp, int code);
typedef void (Tcl_ChannelProc) (ClientData clientData, int mask);
typedef void (Tcl_CloseProc) (ClientData data);
typedef void (Tcl_CmdDeleteProc) (ClientData clientData);
typedef int (Tcl_CmdProc) (ClientData clientData, Tcl_Interp *interp, int argc, const char *argv[]);
typedef void (Tcl_CmdTraceProc) (ClientData clientData, Tcl_Interp *interp, int level, char *command, Tcl_CmdProc *proc, ClientData cmdClientData, int argc, const char *argv[]);
typedef int (Tcl_CmdObjTraceProc) (ClientData clientData, Tcl_Interp *interp, int level, const char *command, Tcl_Command commandInfo, int objc, struct Tcl_Obj * const * objv);
typedef void (Tcl_CmdObjTraceDeleteProc) (ClientData clientData);
typedef void (Tcl_DupInternalRepProc) (struct Tcl_Obj *srcPtr, struct Tcl_Obj *dupPtr);
typedef int (Tcl_EncodingConvertProc)(ClientData clientData, const char *src, int srcLen, int flags, Tcl_EncodingState *statePtr, char *dst, int dstLen, int *srcReadPtr, int *dstWrotePtr, int *dstCharsPtr);
typedef void (Tcl_EncodingFreeProc)(ClientData clientData);
typedef int (Tcl_EventProc) (Tcl_Event *evPtr, int flags);
typedef void (Tcl_EventCheckProc) (ClientData clientData, int flags);
typedef int (Tcl_EventDeleteProc) (Tcl_Event *evPtr, ClientData clientData);
typedef void (Tcl_EventSetupProc) (ClientData clientData, int flags);
typedef void (Tcl_ExitProc) (ClientData clientData);
typedef void (Tcl_FileProc) (ClientData clientData, int mask);
typedef void (Tcl_FileFreeProc) (ClientData clientData);
typedef void (Tcl_FreeInternalRepProc) (struct Tcl_Obj *objPtr);
typedef void (Tcl_FreeProc) (char *blockPtr);
typedef void (Tcl_IdleProc) (ClientData clientData);
typedef void (Tcl_InterpDeleteProc) (ClientData clientData, Tcl_Interp *interp);
typedef int (Tcl_MathProc) (ClientData clientData, Tcl_Interp *interp, Tcl_Value *args, Tcl_Value *resultPtr);
typedef void (Tcl_NamespaceDeleteProc) (ClientData clientData);
typedef int (Tcl_ObjCmdProc) (ClientData clientData, Tcl_Interp *interp, int objc, struct Tcl_Obj * const * objv);
typedef int (Tcl_PackageInitProc) (Tcl_Interp *interp);
typedef int (Tcl_PackageUnloadProc) (Tcl_Interp *interp, int flags);
typedef void (Tcl_PanicProc) (const char *format, ...);
typedef void (Tcl_TcpAcceptProc) (ClientData callbackData, Tcl_Channel chan, char *address, int port);
typedef void (Tcl_TimerProc) (ClientData clientData);
typedef int (Tcl_SetFromAnyProc) (Tcl_Interp *interp, struct Tcl_Obj *objPtr);
typedef void (Tcl_UpdateStringProc) (struct Tcl_Obj *objPtr);
typedef char *(Tcl_VarTraceProc) (ClientData clientData, Tcl_Interp *interp, const char *part1, const char *part2, int flags);
typedef void (Tcl_CommandTraceProc) (ClientData clientData, Tcl_Interp *interp, const char *oldName, const char *newName, int flags);
typedef void (Tcl_CreateFileHandlerProc) (int fd, int mask, Tcl_FileProc *proc, ClientData clientData);
typedef void (Tcl_DeleteFileHandlerProc) (int fd);
typedef void (Tcl_AlertNotifierProc) (ClientData clientData);
typedef void (Tcl_ServiceModeHookProc) (int mode);
typedef ClientData (Tcl_InitNotifierProc) (void);
typedef void (Tcl_FinalizeNotifierProc) (ClientData clientData);
typedef void (Tcl_MainLoopProc) (void);
typedef struct Tcl_ObjType {
    char *name;
    Tcl_FreeInternalRepProc *freeIntRepProc;
    Tcl_DupInternalRepProc *dupIntRepProc;
    Tcl_UpdateStringProc *updateStringProc;
    Tcl_SetFromAnyProc *setFromAnyProc;
} Tcl_ObjType;
typedef struct Tcl_Obj {
    int refCount;
    char *bytes;
    int length;
    Tcl_ObjType *typePtr;
    union {
 long longValue;
 double doubleValue;
 void *otherValuePtr;
 Tcl_WideInt wideValue;
 struct {
     void *ptr1;
     void *ptr2;
 } twoPtrValue;
 struct {
     void *ptr;
     unsigned long value;
 } ptrAndLongRep;
    } internalRep;
} Tcl_Obj;
void Tcl_IncrRefCount (Tcl_Obj *objPtr);
void Tcl_DecrRefCount (Tcl_Obj *objPtr);
int Tcl_IsShared (Tcl_Obj *objPtr);
typedef struct Tcl_SavedResult {
    char *result;
    Tcl_FreeProc *freeProc;
    Tcl_Obj *objResultPtr;
    char *appendResult;
    int appendAvl;
    int appendUsed;
    char resultSpace[200 +1];
} Tcl_SavedResult;
typedef struct Tcl_Namespace {
    char *name;
    char *fullName;
    ClientData clientData;
    Tcl_NamespaceDeleteProc *deleteProc;
    struct Tcl_Namespace *parentPtr;
} Tcl_Namespace;
typedef struct Tcl_CallFrame {
    Tcl_Namespace *nsPtr;
    int dummy1;
    int dummy2;
    void *dummy3;
    void *dummy4;
    void *dummy5;
    int dummy6;
    void *dummy7;
    void *dummy8;
    int dummy9;
    void *dummy10;
    void *dummy11;
    void *dummy12;
    void *dummy13;
} Tcl_CallFrame;
typedef struct Tcl_CmdInfo {
    int isNativeObjectProc;
    Tcl_ObjCmdProc *objProc;
    ClientData objClientData;
    Tcl_CmdProc *proc;
    ClientData clientData;
    Tcl_CmdDeleteProc *deleteProc;
    ClientData deleteData;
    Tcl_Namespace *namespacePtr;
} Tcl_CmdInfo;
#define TCL_DSTRING_STATIC_SIZE 200
typedef struct Tcl_DString {
    char *string;
    int length;
    int spaceAvl;
    char staticSpace[200];
} Tcl_DString;
#define Tcl_DStringLength(dsPtr) ((dsPtr)->length)
#define Tcl_DStringValue(dsPtr) ((dsPtr)->string)
#define Tcl_DStringTrunc Tcl_DStringSetLength
#define TCL_MAX_PREC 17
#define TCL_DOUBLE_SPACE (TCL_MAX_PREC+10)
#define TCL_INTEGER_SPACE 24
#define TCL_DONT_USE_BRACES 1
#define TCL_DONT_QUOTE_HASH 8
#define TCL_EXACT 1
#define TCL_NO_EVAL 0x10000
#define TCL_EVAL_GLOBAL 0x20000
#define TCL_EVAL_DIRECT 0x40000
#define TCL_EVAL_INVOKE 0x80000
#define TCL_VOLATILE ((Tcl_FreeProc *) 1)
#define TCL_STATIC ((Tcl_FreeProc *) 0)
#define TCL_DYNAMIC ((Tcl_FreeProc *) 3)
#define TCL_GLOBAL_ONLY 1
#define TCL_NAMESPACE_ONLY 2
#define TCL_APPEND_VALUE 4
#define TCL_LIST_ELEMENT 8
#define TCL_TRACE_READS 0x10
#define TCL_TRACE_WRITES 0x20
#define TCL_TRACE_UNSETS 0x40
#define TCL_TRACE_DESTROYED 0x80
#define TCL_INTERP_DESTROYED 0x100
#define TCL_LEAVE_ERR_MSG 0x200
#define TCL_TRACE_ARRAY 0x800
#define TCL_TRACE_OLD_STYLE 0x1000
#define TCL_TRACE_RESULT_DYNAMIC 0x8000
#define TCL_TRACE_RESULT_OBJECT 0x10000
#define TCL_ENSEMBLE_PREFIX 0x02
#define TCL_TRACE_RENAME 0x2000
#define TCL_TRACE_DELETE 0x4000
#define TCL_ALLOW_INLINE_COMPILATION 0x20000
#define TCL_PARSE_PART1 0x400
#define TCL_LINK_INT 1
#define TCL_LINK_DOUBLE 2
#define TCL_LINK_BOOLEAN 3
#define TCL_LINK_STRING 4
#define TCL_LINK_WIDE_INT 5
#define TCL_LINK_CHAR 6
#define TCL_LINK_UCHAR 7
#define TCL_LINK_SHORT 8
#define TCL_LINK_USHORT 9
#define TCL_LINK_UINT 10
#define TCL_LINK_LONG 11
#define TCL_LINK_ULONG 12
#define TCL_LINK_FLOAT 13
#define TCL_LINK_WIDE_UINT 14
#define TCL_LINK_READ_ONLY 0x80
typedef struct Tcl_HashKeyType Tcl_HashKeyType;
typedef struct Tcl_HashTable Tcl_HashTable;
typedef struct Tcl_HashEntry Tcl_HashEntry;
typedef unsigned int (Tcl_HashKeyProc) (Tcl_HashTable *tablePtr, void *keyPtr);
typedef int (Tcl_CompareHashKeysProc) (void *keyPtr, Tcl_HashEntry *hPtr);
typedef Tcl_HashEntry *(Tcl_AllocHashEntryProc) ( Tcl_HashTable *tablePtr, void *keyPtr);
typedef void (Tcl_FreeHashEntryProc) (Tcl_HashEntry *hPtr);
#define TCL_HASH_KEY_STORE_HASH 1
struct Tcl_HashEntry {
    Tcl_HashEntry *nextPtr;
    Tcl_HashTable *tablePtr;
    void *hash;
    ClientData clientData;
    union {
 char *oneWordValue;
 Tcl_Obj *objPtr;
 int words[1];
 char string[1];
    } key;
};
#define TCL_HASH_KEY_RANDOMIZE_HASH 0x1
#define TCL_HASH_KEY_SYSTEM_HASH 0x2
#define TCL_HASH_KEY_TYPE_VERSION 1
struct Tcl_HashKeyType {
    int version;
    int flags;
    Tcl_HashKeyProc *hashKeyProc;
    Tcl_CompareHashKeysProc *compareKeysProc;
    Tcl_AllocHashEntryProc *allocEntryProc;
    Tcl_FreeHashEntryProc *freeEntryProc;
};
#define TCL_SMALL_HASH_TABLE 4
struct Tcl_HashTable {
    Tcl_HashEntry **buckets;
    Tcl_HashEntry *staticBuckets[4];
    int numBuckets;
    int numEntries;
    int rebuildSize;
    int downShift;
    int mask;
    int keyType;
    Tcl_HashEntry *(*findProc) (Tcl_HashTable *tablePtr, const char *key);
    Tcl_HashEntry *(*createProc) (Tcl_HashTable *tablePtr, const char *key, int *newPtr);
    Tcl_HashKeyType *typePtr;
};
typedef struct Tcl_HashSearch {
    Tcl_HashTable *tablePtr;
    int nextIndex;
    Tcl_HashEntry *nextEntryPtr;
} Tcl_HashSearch;
#define TCL_STRING_KEYS 0
#define TCL_ONE_WORD_KEYS 1
#define TCL_CUSTOM_TYPE_KEYS -2
#define TCL_CUSTOM_PTR_KEYS -1
typedef struct {
    void *next;
    int epoch;
    Tcl_Dict dictionaryPtr;
} Tcl_DictSearch;
#define TCL_DONT_WAIT (1<<1)
#define TCL_WINDOW_EVENTS (1<<2)
#define TCL_FILE_EVENTS (1<<3)
#define TCL_TIMER_EVENTS (1<<4)
#define TCL_IDLE_EVENTS (1<<5)
#define TCL_ALL_EVENTS (~TCL_DONT_WAIT)
struct Tcl_Event {
    Tcl_EventProc *proc;
    struct Tcl_Event *nextPtr;
};
typedef enum {
    TCL_QUEUE_TAIL, TCL_QUEUE_HEAD, TCL_QUEUE_MARK
} Tcl_QueuePosition;
#define TCL_SERVICE_NONE 0
#define TCL_SERVICE_ALL 1
typedef struct Tcl_Time {
    long sec;
    long usec;
} Tcl_Time;
typedef void (Tcl_SetTimerProc) (Tcl_Time *timePtr);
typedef int (Tcl_WaitForEventProc) (Tcl_Time *timePtr);
typedef void (Tcl_GetTimeProc) (Tcl_Time *timebuf, ClientData clientData);
typedef void (Tcl_ScaleTimeProc) (Tcl_Time *timebuf, ClientData clientData);
#define TCL_READABLE (1<<1)
#define TCL_WRITABLE (1<<2)
#define TCL_EXCEPTION (1<<3)
#define TCL_STDIN (1<<1)
#define TCL_STDOUT (1<<2)
#define TCL_STDERR (1<<3)
#define TCL_ENFORCE_MODE (1<<4)
#define TCL_CLOSE_READ (1<<1)
#define TCL_CLOSE_WRITE (1<<2)
#define TCL_CLOSE2PROC ((Tcl_DriverCloseProc *) 1)
#define TCL_CHANNEL_VERSION_1 ((Tcl_ChannelTypeVersion) 0x1)
#define TCL_CHANNEL_VERSION_2 ((Tcl_ChannelTypeVersion) 0x2)
#define TCL_CHANNEL_VERSION_3 ((Tcl_ChannelTypeVersion) 0x3)
#define TCL_CHANNEL_VERSION_4 ((Tcl_ChannelTypeVersion) 0x4)
#define TCL_CHANNEL_VERSION_5 ((Tcl_ChannelTypeVersion) 0x5)
#define TCL_CHANNEL_THREAD_INSERT (0)
#define TCL_CHANNEL_THREAD_REMOVE (1)
typedef int (Tcl_DriverBlockModeProc) ( ClientData instanceData, int mode);
typedef int (Tcl_DriverCloseProc) (ClientData instanceData, Tcl_Interp *interp);
typedef int (Tcl_DriverClose2Proc) (ClientData instanceData, Tcl_Interp *interp, int flags);
typedef int (Tcl_DriverInputProc) (ClientData instanceData, char *buf, int toRead, int *errorCodePtr);
typedef int (Tcl_DriverOutputProc) (ClientData instanceData, const char *buf, int toWrite, int *errorCodePtr);
typedef int (Tcl_DriverSeekProc) (ClientData instanceData, long offset, int mode, int *errorCodePtr);
typedef int (Tcl_DriverSetOptionProc) ( ClientData instanceData, Tcl_Interp *interp, const char *optionName, const char *value);
typedef int (Tcl_DriverGetOptionProc) ( ClientData instanceData, Tcl_Interp *interp, const char *optionName, Tcl_DString *dsPtr);
typedef void (Tcl_DriverWatchProc) ( ClientData instanceData, int mask);
typedef int (Tcl_DriverGetHandleProc) ( ClientData instanceData, int direction, ClientData *handlePtr);
typedef int (Tcl_DriverFlushProc) (ClientData instanceData);
typedef int (Tcl_DriverHandlerProc) ( ClientData instanceData, int interestMask);
typedef Tcl_WideInt (Tcl_DriverWideSeekProc) ( ClientData instanceData, Tcl_WideInt offset, int mode, int *errorCodePtr);
typedef void (Tcl_DriverThreadActionProc) ( ClientData instanceData, int action);
typedef int (Tcl_DriverTruncateProc) ( ClientData instanceData, Tcl_WideInt length);
typedef struct Tcl_ChannelType {
    char *typeName;
    Tcl_ChannelTypeVersion version;
    Tcl_DriverCloseProc *closeProc;
    Tcl_DriverInputProc *inputProc;
    Tcl_DriverOutputProc *outputProc;
    Tcl_DriverSeekProc *seekProc;
    Tcl_DriverSetOptionProc *setOptionProc;
    Tcl_DriverGetOptionProc *getOptionProc;
    Tcl_DriverWatchProc *watchProc;
    Tcl_DriverGetHandleProc *getHandleProc;
    Tcl_DriverClose2Proc *close2Proc;
    Tcl_DriverBlockModeProc *blockModeProc;
    Tcl_DriverFlushProc *flushProc;
    Tcl_DriverHandlerProc *handlerProc;
    Tcl_DriverWideSeekProc *wideSeekProc;
    Tcl_DriverThreadActionProc *threadActionProc;
    Tcl_DriverTruncateProc *truncateProc;
} Tcl_ChannelType;
#define TCL_MODE_BLOCKING 0
#define TCL_MODE_NONBLOCKING 1
typedef enum Tcl_PathType {
    TCL_PATH_ABSOLUTE,
    TCL_PATH_RELATIVE,
    TCL_PATH_VOLUME_RELATIVE
} Tcl_PathType;
typedef struct Tcl_GlobTypeData {
    int type;
    int perm;
    Tcl_Obj *macType;
    Tcl_Obj *macCreator;
} Tcl_GlobTypeData;
#define TCL_GLOB_TYPE_BLOCK (1<<0)
#define TCL_GLOB_TYPE_CHAR (1<<1)
#define TCL_GLOB_TYPE_DIR (1<<2)
#define TCL_GLOB_TYPE_PIPE (1<<3)
#define TCL_GLOB_TYPE_FILE (1<<4)
#define TCL_GLOB_TYPE_LINK (1<<5)
#define TCL_GLOB_TYPE_SOCK (1<<6)
#define TCL_GLOB_TYPE_MOUNT (1<<7)
#define TCL_GLOB_PERM_RONLY (1<<0)
#define TCL_GLOB_PERM_HIDDEN (1<<1)
#define TCL_GLOB_PERM_R (1<<2)
#define TCL_GLOB_PERM_W (1<<3)
#define TCL_GLOB_PERM_X (1<<4)
#define TCL_UNLOAD_DETACH_FROM_INTERPRETER (1<<0)
#define TCL_UNLOAD_DETACH_FROM_PROCESS (1<<1)
typedef int (Tcl_FSStatProc) (Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
typedef int (Tcl_FSAccessProc) (Tcl_Obj *pathPtr, int mode);
typedef Tcl_Channel (Tcl_FSOpenFileChannelProc) ( Tcl_Interp *interp, Tcl_Obj *pathPtr, int mode, int permissions);
typedef int (Tcl_FSMatchInDirectoryProc) (Tcl_Interp *interp, Tcl_Obj *result, Tcl_Obj *pathPtr, const char *pattern, Tcl_GlobTypeData * types);
typedef Tcl_Obj * (Tcl_FSGetCwdProc) (Tcl_Interp *interp);
typedef int (Tcl_FSChdirProc) (Tcl_Obj *pathPtr);
typedef int (Tcl_FSLstatProc) (Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
typedef int (Tcl_FSCreateDirectoryProc) (Tcl_Obj *pathPtr);
typedef int (Tcl_FSDeleteFileProc) (Tcl_Obj *pathPtr);
typedef int (Tcl_FSCopyDirectoryProc) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr, Tcl_Obj **errorPtr);
typedef int (Tcl_FSCopyFileProc) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr);
typedef int (Tcl_FSRemoveDirectoryProc) (Tcl_Obj *pathPtr, int recursive, Tcl_Obj **errorPtr);
typedef int (Tcl_FSRenameFileProc) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr);
typedef void (Tcl_FSUnloadFileProc) (Tcl_LoadHandle loadHandle);
typedef Tcl_Obj * (Tcl_FSListVolumesProc) (void);
struct utimbuf;
typedef int (Tcl_FSUtimeProc) (Tcl_Obj *pathPtr, struct utimbuf *tval);
typedef int (Tcl_FSNormalizePathProc) (Tcl_Interp *interp, Tcl_Obj *pathPtr, int nextCheckpoint);
typedef int (Tcl_FSFileAttrsGetProc) (Tcl_Interp *interp, int index, Tcl_Obj *pathPtr, Tcl_Obj **objPtrRef);
typedef const char ** (Tcl_FSFileAttrStringsProc) ( Tcl_Obj *pathPtr, Tcl_Obj **objPtrRef);
typedef int (Tcl_FSFileAttrsSetProc) (Tcl_Interp *interp, int index, Tcl_Obj *pathPtr, Tcl_Obj *objPtr);
typedef Tcl_Obj * (Tcl_FSLinkProc) (Tcl_Obj *pathPtr, Tcl_Obj *toPtr, int linkType);
typedef int (Tcl_FSLoadFileProc) (Tcl_Interp * interp, Tcl_Obj *pathPtr, Tcl_LoadHandle *handlePtr, Tcl_FSUnloadFileProc **unloadProcPtr);
typedef int (Tcl_FSPathInFilesystemProc) (Tcl_Obj *pathPtr, ClientData *clientDataPtr);
typedef Tcl_Obj * (Tcl_FSFilesystemPathTypeProc) ( Tcl_Obj *pathPtr);
typedef Tcl_Obj * (Tcl_FSFilesystemSeparatorProc) ( Tcl_Obj *pathPtr);
typedef void (Tcl_FSFreeInternalRepProc) (ClientData clientData);
typedef ClientData (Tcl_FSDupInternalRepProc) ( ClientData clientData);
typedef Tcl_Obj * (Tcl_FSInternalToNormalizedProc) ( ClientData clientData);
typedef ClientData (Tcl_FSCreateInternalRepProc) ( Tcl_Obj *pathPtr);
typedef struct Tcl_FSVersion_ *Tcl_FSVersion;
#define TCL_FILESYSTEM_VERSION_1 ((Tcl_FSVersion) 0x1)
typedef struct Tcl_Filesystem {
    const char *typeName;
    int structureLength;
    Tcl_FSVersion version;
    Tcl_FSPathInFilesystemProc *pathInFilesystemProc;
    Tcl_FSDupInternalRepProc *dupInternalRepProc;
    Tcl_FSFreeInternalRepProc *freeInternalRepProc;
    Tcl_FSInternalToNormalizedProc *internalToNormalizedProc;
    Tcl_FSCreateInternalRepProc *createInternalRepProc;
    Tcl_FSNormalizePathProc *normalizePathProc;
    Tcl_FSFilesystemPathTypeProc *filesystemPathTypeProc;
    Tcl_FSFilesystemSeparatorProc *filesystemSeparatorProc;
    Tcl_FSStatProc *statProc;
    Tcl_FSAccessProc *accessProc;
    Tcl_FSOpenFileChannelProc *openFileChannelProc;
    Tcl_FSMatchInDirectoryProc *matchInDirectoryProc;
    Tcl_FSUtimeProc *utimeProc;
    Tcl_FSLinkProc *linkProc;
    Tcl_FSListVolumesProc *listVolumesProc;
    Tcl_FSFileAttrStringsProc *fileAttrStringsProc;
    Tcl_FSFileAttrsGetProc *fileAttrsGetProc;
    Tcl_FSFileAttrsSetProc *fileAttrsSetProc;
    Tcl_FSCreateDirectoryProc *createDirectoryProc;
    Tcl_FSRemoveDirectoryProc *removeDirectoryProc;
    Tcl_FSDeleteFileProc *deleteFileProc;
    Tcl_FSCopyFileProc *copyFileProc;
    Tcl_FSRenameFileProc *renameFileProc;
    Tcl_FSCopyDirectoryProc *copyDirectoryProc;
    Tcl_FSLstatProc *lstatProc;
    Tcl_FSLoadFileProc *loadFileProc;
    Tcl_FSGetCwdProc *getCwdProc;
    Tcl_FSChdirProc *chdirProc;
} Tcl_Filesystem;
#define TCL_CREATE_SYMBOLIC_LINK 0x01
#define TCL_CREATE_HARD_LINK 0x02
typedef struct Tcl_NotifierProcs {
    Tcl_SetTimerProc *setTimerProc;
    Tcl_WaitForEventProc *waitForEventProc;
    Tcl_CreateFileHandlerProc *createFileHandlerProc;
    Tcl_DeleteFileHandlerProc *deleteFileHandlerProc;
    Tcl_InitNotifierProc *initNotifierProc;
    Tcl_FinalizeNotifierProc *finalizeNotifierProc;
    Tcl_AlertNotifierProc *alertNotifierProc;
    Tcl_ServiceModeHookProc *serviceModeHookProc;
} Tcl_NotifierProcs;
typedef struct Tcl_EncodingType {
    const char *encodingName;
    Tcl_EncodingConvertProc *toUtfProc;
    Tcl_EncodingConvertProc *fromUtfProc;
    Tcl_EncodingFreeProc *freeProc;
    ClientData clientData;
    int nullSize;
} Tcl_EncodingType;
#define TCL_ENCODING_START 0x01
#define TCL_ENCODING_END 0x02
#define TCL_ENCODING_STOPONERROR 0x04
typedef struct Tcl_Token {
    int type;
    const char *start;
    int size;
    int numComponents;
} Tcl_Token;
#define TCL_TOKEN_WORD 1
#define TCL_TOKEN_SIMPLE_WORD 2
#define TCL_TOKEN_TEXT 4
#define TCL_TOKEN_BS 8
#define TCL_TOKEN_COMMAND 16
#define TCL_TOKEN_VARIABLE 32
#define TCL_TOKEN_SUB_EXPR 64
#define TCL_TOKEN_OPERATOR 128
#define TCL_TOKEN_EXPAND_WORD 256
#define TCL_PARSE_SUCCESS 0
#define TCL_PARSE_QUOTE_EXTRA 1
#define TCL_PARSE_BRACE_EXTRA 2
#define TCL_PARSE_MISSING_BRACE 3
#define TCL_PARSE_MISSING_BRACKET 4
#define TCL_PARSE_MISSING_PAREN 5
#define TCL_PARSE_MISSING_QUOTE 6
#define TCL_PARSE_MISSING_VAR_BRACE 7
#define TCL_PARSE_SYNTAX 8
#define TCL_PARSE_BAD_NUMBER 9
#define NUM_STATIC_TOKENS 20
typedef struct Tcl_Parse {
    const char *commentStart;
    int commentSize;
    const char *commandStart;
    int commandSize;
    int numWords;
    Tcl_Token *tokenPtr;
    int numTokens;
    int tokensAvailable;
    int errorType;
    const char *string;
    const char *end;
    Tcl_Interp *interp;
    const char *term;
    int incomplete;
    Tcl_Token staticTokens[20];
} Tcl_Parse;
#define TCL_CONVERT_MULTIBYTE -1
#define TCL_CONVERT_SYNTAX -2
#define TCL_CONVERT_UNKNOWN -3
#define TCL_CONVERT_NOSPACE -4
#define TCL_UTF_MAX 3
typedef unsigned short Tcl_UniChar;
typedef struct Tcl_Config {
    const char *key;
    const char *value;
} Tcl_Config;
#define TCL_LIMIT_COMMANDS 0x01
#define TCL_LIMIT_TIME 0x02
typedef void (Tcl_LimitHandlerProc) (ClientData clientData, Tcl_Interp *interp);
typedef void (Tcl_LimitHandlerDeleteProc) (ClientData clientData);
typedef struct mp_int mp_int;
#define MP_INT_DECLARED 
typedef unsigned int mp_digit;
#define MP_DIGIT_DECLARED 
#define TCL_STUB_MAGIC ((int) 0xFCA3BACF)
extern const char * Tcl_InitStubs (Tcl_Interp *interp, const char *version, int exact);
extern const char * TclTomMathInitializeStubs ( Tcl_Interp *interp, const char *version, int epoch, int revision);
#define Tcl_InitStubs(interp,version,exact) Tcl_PkgInitStubsCheck(interp, version, exact)
extern void Tcl_Main (int argc, char **argv, Tcl_AppInitProc *appInitProc);
extern const char * Tcl_PkgInitStubsCheck (Tcl_Interp *interp, const char *version, int exact);
extern void Tcl_GetMemoryInfo (Tcl_DString *dsPtr);
#define _TCLDECLS 
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define Tcl_PkgProvideEx_TCL_DECLARED 
extern int Tcl_PkgProvideEx(Tcl_Interp *interp,
    const char *name, const char *version,
    ClientData clientData);
#define Tcl_PkgRequireEx_TCL_DECLARED 
extern const char * Tcl_PkgRequireEx(Tcl_Interp *interp,
    const char *name, const char *version,
    int exact, ClientData *clientDataPtr);
#define Tcl_Panic_TCL_DECLARED 
extern void Tcl_Panic(const char *format, ...);
#define Tcl_Alloc_TCL_DECLARED 
extern char * Tcl_Alloc(unsigned int size);
#define Tcl_Free_TCL_DECLARED 
extern void Tcl_Free(char *ptr);
#define Tcl_Realloc_TCL_DECLARED 
extern char * Tcl_Realloc(char *ptr, unsigned int size);
#define Tcl_DbCkalloc_TCL_DECLARED 
extern char * Tcl_DbCkalloc(unsigned int size, const char *file,
    int line);
#define Tcl_DbCkfree_TCL_DECLARED 
extern int Tcl_DbCkfree(char *ptr, const char *file, int line);
#define Tcl_DbCkrealloc_TCL_DECLARED 
extern char * Tcl_DbCkrealloc(char *ptr, unsigned int size,
    const char *file, int line);
#define Tcl_CreateFileHandler_TCL_DECLARED 
extern void Tcl_CreateFileHandler(int fd, int mask,
    Tcl_FileProc *proc, ClientData clientData);
#define Tcl_DeleteFileHandler_TCL_DECLARED 
extern void Tcl_DeleteFileHandler(int fd);
#define Tcl_SetTimer_TCL_DECLARED 
extern void Tcl_SetTimer(Tcl_Time *timePtr);
#define Tcl_Sleep_TCL_DECLARED 
extern void Tcl_Sleep(int ms);
#define Tcl_WaitForEvent_TCL_DECLARED 
extern int Tcl_WaitForEvent(Tcl_Time *timePtr);
#define Tcl_AppendAllObjTypes_TCL_DECLARED 
extern int Tcl_AppendAllObjTypes(Tcl_Interp *interp,
    Tcl_Obj *objPtr);
#define Tcl_AppendStringsToObj_TCL_DECLARED 
extern void Tcl_AppendStringsToObj(Tcl_Obj *objPtr, ...);
#define Tcl_AppendToObj_TCL_DECLARED 
extern void Tcl_AppendToObj(Tcl_Obj *objPtr, const char *bytes,
    int length);
#define Tcl_ConcatObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_ConcatObj(int objc, Tcl_Obj *const objv[]);
#define Tcl_ConvertToType_TCL_DECLARED 
extern int Tcl_ConvertToType(Tcl_Interp *interp,
    Tcl_Obj *objPtr, Tcl_ObjType *typePtr);
#define Tcl_DbDecrRefCount_TCL_DECLARED 
extern void Tcl_DbDecrRefCount(Tcl_Obj *objPtr, const char *file,
    int line);
#define Tcl_DbIncrRefCount_TCL_DECLARED 
extern void Tcl_DbIncrRefCount(Tcl_Obj *objPtr, const char *file,
    int line);
#define Tcl_DbIsShared_TCL_DECLARED 
extern int Tcl_DbIsShared(Tcl_Obj *objPtr, const char *file,
    int line);
#define Tcl_DbNewBooleanObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewBooleanObj(int boolValue, const char *file,
    int line);
#define Tcl_DbNewByteArrayObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewByteArrayObj(const unsigned char *bytes,
    int length, const char *file, int line);
#define Tcl_DbNewDoubleObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewDoubleObj(double doubleValue,
    const char *file, int line);
#define Tcl_DbNewListObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewListObj(int objc, Tcl_Obj *const *objv,
    const char *file, int line);
#define Tcl_DbNewLongObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewLongObj(long longValue, const char *file,
    int line);
#define Tcl_DbNewObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewObj(const char *file, int line);
#define Tcl_DbNewStringObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewStringObj(const char *bytes, int length,
    const char *file, int line);
#define Tcl_DuplicateObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DuplicateObj(Tcl_Obj *objPtr);
#define TclFreeObj_TCL_DECLARED 
extern void TclFreeObj(Tcl_Obj *objPtr);
#define Tcl_GetBoolean_TCL_DECLARED 
extern int Tcl_GetBoolean(Tcl_Interp *interp, const char *src,
    int *boolPtr);
#define Tcl_GetBooleanFromObj_TCL_DECLARED 
extern int Tcl_GetBooleanFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, int *boolPtr);
#define Tcl_GetByteArrayFromObj_TCL_DECLARED 
extern unsigned char * Tcl_GetByteArrayFromObj(Tcl_Obj *objPtr,
    int *lengthPtr);
#define Tcl_GetDouble_TCL_DECLARED 
extern int Tcl_GetDouble(Tcl_Interp *interp, const char *src,
    double *doublePtr);
#define Tcl_GetDoubleFromObj_TCL_DECLARED 
extern int Tcl_GetDoubleFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, double *doublePtr);
#define Tcl_GetIndexFromObj_TCL_DECLARED 
extern int Tcl_GetIndexFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, const char **tablePtr,
    const char *msg, int flags, int *indexPtr);
#define Tcl_GetInt_TCL_DECLARED 
extern int Tcl_GetInt(Tcl_Interp *interp, const char *src,
    int *intPtr);
#define Tcl_GetIntFromObj_TCL_DECLARED 
extern int Tcl_GetIntFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, int *intPtr);
#define Tcl_GetLongFromObj_TCL_DECLARED 
extern int Tcl_GetLongFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, long *longPtr);
#define Tcl_GetObjType_TCL_DECLARED 
extern Tcl_ObjType * Tcl_GetObjType(const char *typeName);
#define Tcl_GetStringFromObj_TCL_DECLARED 
extern char * Tcl_GetStringFromObj(Tcl_Obj *objPtr, int *lengthPtr);
#define Tcl_InvalidateStringRep_TCL_DECLARED 
extern void Tcl_InvalidateStringRep(Tcl_Obj *objPtr);
#define Tcl_ListObjAppendList_TCL_DECLARED 
extern int Tcl_ListObjAppendList(Tcl_Interp *interp,
    Tcl_Obj *listPtr, Tcl_Obj *elemListPtr);
#define Tcl_ListObjAppendElement_TCL_DECLARED 
extern int Tcl_ListObjAppendElement(Tcl_Interp *interp,
    Tcl_Obj *listPtr, Tcl_Obj *objPtr);
#define Tcl_ListObjGetElements_TCL_DECLARED 
extern int Tcl_ListObjGetElements(Tcl_Interp *interp,
    Tcl_Obj *listPtr, int *objcPtr,
    Tcl_Obj ***objvPtr);
#define Tcl_ListObjIndex_TCL_DECLARED 
extern int Tcl_ListObjIndex(Tcl_Interp *interp,
    Tcl_Obj *listPtr, int index,
    Tcl_Obj **objPtrPtr);
#define Tcl_ListObjLength_TCL_DECLARED 
extern int Tcl_ListObjLength(Tcl_Interp *interp,
    Tcl_Obj *listPtr, int *lengthPtr);
#define Tcl_ListObjReplace_TCL_DECLARED 
extern int Tcl_ListObjReplace(Tcl_Interp *interp,
    Tcl_Obj *listPtr, int first, int count,
    int objc, Tcl_Obj *const objv[]);
#define Tcl_NewBooleanObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewBooleanObj(int boolValue);
#define Tcl_NewByteArrayObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewByteArrayObj(const unsigned char *bytes,
    int length);
#define Tcl_NewDoubleObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewDoubleObj(double doubleValue);
#define Tcl_NewIntObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewIntObj(int intValue);
#define Tcl_NewListObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewListObj(int objc, Tcl_Obj *const objv[]);
#define Tcl_NewLongObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewLongObj(long longValue);
#define Tcl_NewObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewObj(void);
#define Tcl_NewStringObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewStringObj(const char *bytes, int length);
#define Tcl_SetBooleanObj_TCL_DECLARED 
extern void Tcl_SetBooleanObj(Tcl_Obj *objPtr, int boolValue);
#define Tcl_SetByteArrayLength_TCL_DECLARED 
extern unsigned char * Tcl_SetByteArrayLength(Tcl_Obj *objPtr, int length);
#define Tcl_SetByteArrayObj_TCL_DECLARED 
extern void Tcl_SetByteArrayObj(Tcl_Obj *objPtr,
    const unsigned char *bytes, int length);
#define Tcl_SetDoubleObj_TCL_DECLARED 
extern void Tcl_SetDoubleObj(Tcl_Obj *objPtr, double doubleValue);
#define Tcl_SetIntObj_TCL_DECLARED 
extern void Tcl_SetIntObj(Tcl_Obj *objPtr, int intValue);
#define Tcl_SetListObj_TCL_DECLARED 
extern void Tcl_SetListObj(Tcl_Obj *objPtr, int objc,
    Tcl_Obj *const objv[]);
#define Tcl_SetLongObj_TCL_DECLARED 
extern void Tcl_SetLongObj(Tcl_Obj *objPtr, long longValue);
#define Tcl_SetObjLength_TCL_DECLARED 
extern void Tcl_SetObjLength(Tcl_Obj *objPtr, int length);
#define Tcl_SetStringObj_TCL_DECLARED 
extern void Tcl_SetStringObj(Tcl_Obj *objPtr, const char *bytes,
    int length);
#define Tcl_AddErrorInfo_TCL_DECLARED 
extern void Tcl_AddErrorInfo(Tcl_Interp *interp,
    const char *message);
#define Tcl_AddObjErrorInfo_TCL_DECLARED 
extern void Tcl_AddObjErrorInfo(Tcl_Interp *interp,
    const char *message, int length);
#define Tcl_AllowExceptions_TCL_DECLARED 
extern void Tcl_AllowExceptions(Tcl_Interp *interp);
#define Tcl_AppendElement_TCL_DECLARED 
extern void Tcl_AppendElement(Tcl_Interp *interp,
    const char *element);
#define Tcl_AppendResult_TCL_DECLARED 
extern void Tcl_AppendResult(Tcl_Interp *interp, ...);
#define Tcl_AsyncCreate_TCL_DECLARED 
extern Tcl_AsyncHandler Tcl_AsyncCreate(Tcl_AsyncProc *proc,
    ClientData clientData);
#define Tcl_AsyncDelete_TCL_DECLARED 
extern void Tcl_AsyncDelete(Tcl_AsyncHandler async);
#define Tcl_AsyncInvoke_TCL_DECLARED 
extern int Tcl_AsyncInvoke(Tcl_Interp *interp, int code);
#define Tcl_AsyncMark_TCL_DECLARED 
extern void Tcl_AsyncMark(Tcl_AsyncHandler async);
#define Tcl_AsyncReady_TCL_DECLARED 
extern int Tcl_AsyncReady(void);
#define Tcl_BackgroundError_TCL_DECLARED 
extern void Tcl_BackgroundError(Tcl_Interp *interp);
#define Tcl_Backslash_TCL_DECLARED 
extern char Tcl_Backslash(const char *src, int *readPtr);
#define Tcl_BadChannelOption_TCL_DECLARED 
extern int Tcl_BadChannelOption(Tcl_Interp *interp,
    const char *optionName,
    const char *optionList);
#define Tcl_CallWhenDeleted_TCL_DECLARED 
extern void Tcl_CallWhenDeleted(Tcl_Interp *interp,
    Tcl_InterpDeleteProc *proc,
    ClientData clientData);
#define Tcl_CancelIdleCall_TCL_DECLARED 
extern void Tcl_CancelIdleCall(Tcl_IdleProc *idleProc,
    ClientData clientData);
#define Tcl_Close_TCL_DECLARED 
extern int Tcl_Close(Tcl_Interp *interp, Tcl_Channel chan);
#define Tcl_CommandComplete_TCL_DECLARED 
extern int Tcl_CommandComplete(const char *cmd);
#define Tcl_Concat_TCL_DECLARED 
extern char * Tcl_Concat(int argc, const char *const *argv);
#define Tcl_ConvertElement_TCL_DECLARED 
extern int Tcl_ConvertElement(const char *src, char *dst,
    int flags);
#define Tcl_ConvertCountedElement_TCL_DECLARED 
extern int Tcl_ConvertCountedElement(const char *src,
    int length, char *dst, int flags);
#define Tcl_CreateAlias_TCL_DECLARED 
extern int Tcl_CreateAlias(Tcl_Interp *slave,
    const char *slaveCmd, Tcl_Interp *target,
    const char *targetCmd, int argc,
    const char *const *argv);
#define Tcl_CreateAliasObj_TCL_DECLARED 
extern int Tcl_CreateAliasObj(Tcl_Interp *slave,
    const char *slaveCmd, Tcl_Interp *target,
    const char *targetCmd, int objc,
    Tcl_Obj *const objv[]);
#define Tcl_CreateChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_CreateChannel(Tcl_ChannelType *typePtr,
    const char *chanName,
    ClientData instanceData, int mask);
#define Tcl_CreateChannelHandler_TCL_DECLARED 
extern void Tcl_CreateChannelHandler(Tcl_Channel chan, int mask,
    Tcl_ChannelProc *proc, ClientData clientData);
#define Tcl_CreateCloseHandler_TCL_DECLARED 
extern void Tcl_CreateCloseHandler(Tcl_Channel chan,
    Tcl_CloseProc *proc, ClientData clientData);
#define Tcl_CreateCommand_TCL_DECLARED 
extern Tcl_Command Tcl_CreateCommand(Tcl_Interp *interp,
    const char *cmdName, Tcl_CmdProc *proc,
    ClientData clientData,
    Tcl_CmdDeleteProc *deleteProc);
#define Tcl_CreateEventSource_TCL_DECLARED 
extern void Tcl_CreateEventSource(Tcl_EventSetupProc *setupProc,
    Tcl_EventCheckProc *checkProc,
    ClientData clientData);
#define Tcl_CreateExitHandler_TCL_DECLARED 
extern void Tcl_CreateExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
#define Tcl_CreateInterp_TCL_DECLARED 
extern Tcl_Interp * Tcl_CreateInterp(void);
#define Tcl_CreateMathFunc_TCL_DECLARED 
extern void Tcl_CreateMathFunc(Tcl_Interp *interp,
    const char *name, int numArgs,
    Tcl_ValueType *argTypes, Tcl_MathProc *proc,
    ClientData clientData);
#define Tcl_CreateObjCommand_TCL_DECLARED 
extern Tcl_Command Tcl_CreateObjCommand(Tcl_Interp *interp,
    const char *cmdName, Tcl_ObjCmdProc *proc,
    ClientData clientData,
    Tcl_CmdDeleteProc *deleteProc);
#define Tcl_CreateSlave_TCL_DECLARED 
extern Tcl_Interp * Tcl_CreateSlave(Tcl_Interp *interp,
    const char *slaveName, int isSafe);
#define Tcl_CreateTimerHandler_TCL_DECLARED 
extern Tcl_TimerToken Tcl_CreateTimerHandler(int milliseconds,
    Tcl_TimerProc *proc, ClientData clientData);
#define Tcl_CreateTrace_TCL_DECLARED 
extern Tcl_Trace Tcl_CreateTrace(Tcl_Interp *interp, int level,
    Tcl_CmdTraceProc *proc,
    ClientData clientData);
#define Tcl_DeleteAssocData_TCL_DECLARED 
extern void Tcl_DeleteAssocData(Tcl_Interp *interp,
    const char *name);
#define Tcl_DeleteChannelHandler_TCL_DECLARED 
extern void Tcl_DeleteChannelHandler(Tcl_Channel chan,
    Tcl_ChannelProc *proc, ClientData clientData);
#define Tcl_DeleteCloseHandler_TCL_DECLARED 
extern void Tcl_DeleteCloseHandler(Tcl_Channel chan,
    Tcl_CloseProc *proc, ClientData clientData);
#define Tcl_DeleteCommand_TCL_DECLARED 
extern int Tcl_DeleteCommand(Tcl_Interp *interp,
    const char *cmdName);
#define Tcl_DeleteCommandFromToken_TCL_DECLARED 
extern int Tcl_DeleteCommandFromToken(Tcl_Interp *interp,
    Tcl_Command command);
#define Tcl_DeleteEvents_TCL_DECLARED 
extern void Tcl_DeleteEvents(Tcl_EventDeleteProc *proc,
    ClientData clientData);
#define Tcl_DeleteEventSource_TCL_DECLARED 
extern void Tcl_DeleteEventSource(Tcl_EventSetupProc *setupProc,
    Tcl_EventCheckProc *checkProc,
    ClientData clientData);
#define Tcl_DeleteExitHandler_TCL_DECLARED 
extern void Tcl_DeleteExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
#define Tcl_DeleteHashEntry_TCL_DECLARED 
extern void Tcl_DeleteHashEntry(Tcl_HashEntry *entryPtr);
#define Tcl_DeleteHashTable_TCL_DECLARED 
extern void Tcl_DeleteHashTable(Tcl_HashTable *tablePtr);
#define Tcl_DeleteInterp_TCL_DECLARED 
extern void Tcl_DeleteInterp(Tcl_Interp *interp);
#define Tcl_DetachPids_TCL_DECLARED 
extern void Tcl_DetachPids(int numPids, Tcl_Pid *pidPtr);
#define Tcl_DeleteTimerHandler_TCL_DECLARED 
extern void Tcl_DeleteTimerHandler(Tcl_TimerToken token);
#define Tcl_DeleteTrace_TCL_DECLARED 
extern void Tcl_DeleteTrace(Tcl_Interp *interp, Tcl_Trace trace);
#define Tcl_DontCallWhenDeleted_TCL_DECLARED 
extern void Tcl_DontCallWhenDeleted(Tcl_Interp *interp,
    Tcl_InterpDeleteProc *proc,
    ClientData clientData);
#define Tcl_DoOneEvent_TCL_DECLARED 
extern int Tcl_DoOneEvent(int flags);
#define Tcl_DoWhenIdle_TCL_DECLARED 
extern void Tcl_DoWhenIdle(Tcl_IdleProc *proc,
    ClientData clientData);
#define Tcl_DStringAppend_TCL_DECLARED 
extern char * Tcl_DStringAppend(Tcl_DString *dsPtr,
    const char *bytes, int length);
#define Tcl_DStringAppendElement_TCL_DECLARED 
extern char * Tcl_DStringAppendElement(Tcl_DString *dsPtr,
    const char *element);
#define Tcl_DStringEndSublist_TCL_DECLARED 
extern void Tcl_DStringEndSublist(Tcl_DString *dsPtr);
#define Tcl_DStringFree_TCL_DECLARED 
extern void Tcl_DStringFree(Tcl_DString *dsPtr);
#define Tcl_DStringGetResult_TCL_DECLARED 
extern void Tcl_DStringGetResult(Tcl_Interp *interp,
    Tcl_DString *dsPtr);
#define Tcl_DStringInit_TCL_DECLARED 
extern void Tcl_DStringInit(Tcl_DString *dsPtr);
#define Tcl_DStringResult_TCL_DECLARED 
extern void Tcl_DStringResult(Tcl_Interp *interp,
    Tcl_DString *dsPtr);
#define Tcl_DStringSetLength_TCL_DECLARED 
extern void Tcl_DStringSetLength(Tcl_DString *dsPtr, int length);
#define Tcl_DStringStartSublist_TCL_DECLARED 
extern void Tcl_DStringStartSublist(Tcl_DString *dsPtr);
#define Tcl_Eof_TCL_DECLARED 
extern int Tcl_Eof(Tcl_Channel chan);
#define Tcl_ErrnoId_TCL_DECLARED 
extern const char * Tcl_ErrnoId(void);
#define Tcl_ErrnoMsg_TCL_DECLARED 
extern const char * Tcl_ErrnoMsg(int err);
#define Tcl_Eval_TCL_DECLARED 
extern int Tcl_Eval(Tcl_Interp *interp, const char *script);
#define Tcl_EvalFile_TCL_DECLARED 
extern int Tcl_EvalFile(Tcl_Interp *interp,
    const char *fileName);
#define Tcl_EvalObj_TCL_DECLARED 
extern int Tcl_EvalObj(Tcl_Interp *interp, Tcl_Obj *objPtr);
#define Tcl_EventuallyFree_TCL_DECLARED 
extern void Tcl_EventuallyFree(ClientData clientData,
    Tcl_FreeProc *freeProc);
#define Tcl_Exit_TCL_DECLARED 
extern void Tcl_Exit(int status);
#define Tcl_ExposeCommand_TCL_DECLARED 
extern int Tcl_ExposeCommand(Tcl_Interp *interp,
    const char *hiddenCmdToken,
    const char *cmdName);
#define Tcl_ExprBoolean_TCL_DECLARED 
extern int Tcl_ExprBoolean(Tcl_Interp *interp, const char *expr,
    int *ptr);
#define Tcl_ExprBooleanObj_TCL_DECLARED 
extern int Tcl_ExprBooleanObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, int *ptr);
#define Tcl_ExprDouble_TCL_DECLARED 
extern int Tcl_ExprDouble(Tcl_Interp *interp, const char *expr,
    double *ptr);
#define Tcl_ExprDoubleObj_TCL_DECLARED 
extern int Tcl_ExprDoubleObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, double *ptr);
#define Tcl_ExprLong_TCL_DECLARED 
extern int Tcl_ExprLong(Tcl_Interp *interp, const char *expr,
    long *ptr);
#define Tcl_ExprLongObj_TCL_DECLARED 
extern int Tcl_ExprLongObj(Tcl_Interp *interp, Tcl_Obj *objPtr,
    long *ptr);
#define Tcl_ExprObj_TCL_DECLARED 
extern int Tcl_ExprObj(Tcl_Interp *interp, Tcl_Obj *objPtr,
    Tcl_Obj **resultPtrPtr);
#define Tcl_ExprString_TCL_DECLARED 
extern int Tcl_ExprString(Tcl_Interp *interp, const char *expr);
#define Tcl_Finalize_TCL_DECLARED 
extern void Tcl_Finalize(void);
#define Tcl_FindExecutable_TCL_DECLARED 
extern void Tcl_FindExecutable(const char *argv0);
#define Tcl_FirstHashEntry_TCL_DECLARED 
extern Tcl_HashEntry * Tcl_FirstHashEntry(Tcl_HashTable *tablePtr,
    Tcl_HashSearch *searchPtr);
#define Tcl_Flush_TCL_DECLARED 
extern int Tcl_Flush(Tcl_Channel chan);
#define Tcl_FreeResult_TCL_DECLARED 
extern void Tcl_FreeResult(Tcl_Interp *interp);
#define Tcl_GetAlias_TCL_DECLARED 
extern int Tcl_GetAlias(Tcl_Interp *interp,
    const char *slaveCmd,
    Tcl_Interp **targetInterpPtr,
    const char **targetCmdPtr, int *argcPtr,
    const char ***argvPtr);
#define Tcl_GetAliasObj_TCL_DECLARED 
extern int Tcl_GetAliasObj(Tcl_Interp *interp,
    const char *slaveCmd,
    Tcl_Interp **targetInterpPtr,
    const char **targetCmdPtr, int *objcPtr,
    Tcl_Obj ***objv);
#define Tcl_GetAssocData_TCL_DECLARED 
extern ClientData Tcl_GetAssocData(Tcl_Interp *interp,
    const char *name,
    Tcl_InterpDeleteProc **procPtr);
#define Tcl_GetChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_GetChannel(Tcl_Interp *interp,
    const char *chanName, int *modePtr);
#define Tcl_GetChannelBufferSize_TCL_DECLARED 
extern int Tcl_GetChannelBufferSize(Tcl_Channel chan);
#define Tcl_GetChannelHandle_TCL_DECLARED 
extern int Tcl_GetChannelHandle(Tcl_Channel chan, int direction,
    ClientData *handlePtr);
#define Tcl_GetChannelInstanceData_TCL_DECLARED 
extern ClientData Tcl_GetChannelInstanceData(Tcl_Channel chan);
#define Tcl_GetChannelMode_TCL_DECLARED 
extern int Tcl_GetChannelMode(Tcl_Channel chan);
#define Tcl_GetChannelName_TCL_DECLARED 
extern const char * Tcl_GetChannelName(Tcl_Channel chan);
#define Tcl_GetChannelOption_TCL_DECLARED 
extern int Tcl_GetChannelOption(Tcl_Interp *interp,
    Tcl_Channel chan, const char *optionName,
    Tcl_DString *dsPtr);
#define Tcl_GetChannelType_TCL_DECLARED 
extern Tcl_ChannelType * Tcl_GetChannelType(Tcl_Channel chan);
#define Tcl_GetCommandInfo_TCL_DECLARED 
extern int Tcl_GetCommandInfo(Tcl_Interp *interp,
    const char *cmdName, Tcl_CmdInfo *infoPtr);
#define Tcl_GetCommandName_TCL_DECLARED 
extern const char * Tcl_GetCommandName(Tcl_Interp *interp,
    Tcl_Command command);
#define Tcl_GetErrno_TCL_DECLARED 
extern int Tcl_GetErrno(void);
#define Tcl_GetHostName_TCL_DECLARED 
extern const char * Tcl_GetHostName(void);
#define Tcl_GetInterpPath_TCL_DECLARED 
extern int Tcl_GetInterpPath(Tcl_Interp *askInterp,
    Tcl_Interp *slaveInterp);
#define Tcl_GetMaster_TCL_DECLARED 
extern Tcl_Interp * Tcl_GetMaster(Tcl_Interp *interp);
#define Tcl_GetNameOfExecutable_TCL_DECLARED 
extern const char * Tcl_GetNameOfExecutable(void);
#define Tcl_GetObjResult_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetObjResult(Tcl_Interp *interp);
#define Tcl_GetOpenFile_TCL_DECLARED 
extern int Tcl_GetOpenFile(Tcl_Interp *interp,
    const char *chanID, int forWriting,
    int checkUsage, ClientData *filePtr);
#define Tcl_GetPathType_TCL_DECLARED 
extern Tcl_PathType Tcl_GetPathType(const char *path);
#define Tcl_Gets_TCL_DECLARED 
extern int Tcl_Gets(Tcl_Channel chan, Tcl_DString *dsPtr);
#define Tcl_GetsObj_TCL_DECLARED 
extern int Tcl_GetsObj(Tcl_Channel chan, Tcl_Obj *objPtr);
#define Tcl_GetServiceMode_TCL_DECLARED 
extern int Tcl_GetServiceMode(void);
#define Tcl_GetSlave_TCL_DECLARED 
extern Tcl_Interp * Tcl_GetSlave(Tcl_Interp *interp,
    const char *slaveName);
#define Tcl_GetStdChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_GetStdChannel(int type);
#define Tcl_GetStringResult_TCL_DECLARED 
extern const char * Tcl_GetStringResult(Tcl_Interp *interp);
#define Tcl_GetVar_TCL_DECLARED 
extern const char * Tcl_GetVar(Tcl_Interp *interp,
    const char *varName, int flags);
#define Tcl_GetVar2_TCL_DECLARED 
extern const char * Tcl_GetVar2(Tcl_Interp *interp,
    const char *part1, const char *part2,
    int flags);
#define Tcl_GlobalEval_TCL_DECLARED 
extern int Tcl_GlobalEval(Tcl_Interp *interp,
    const char *command);
#define Tcl_GlobalEvalObj_TCL_DECLARED 
extern int Tcl_GlobalEvalObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr);
#define Tcl_HideCommand_TCL_DECLARED 
extern int Tcl_HideCommand(Tcl_Interp *interp,
    const char *cmdName,
    const char *hiddenCmdToken);
#define Tcl_Init_TCL_DECLARED 
extern int Tcl_Init(Tcl_Interp *interp);
#define Tcl_InitHashTable_TCL_DECLARED 
extern void Tcl_InitHashTable(Tcl_HashTable *tablePtr,
    int keyType);
#define Tcl_InputBlocked_TCL_DECLARED 
extern int Tcl_InputBlocked(Tcl_Channel chan);
#define Tcl_InputBuffered_TCL_DECLARED 
extern int Tcl_InputBuffered(Tcl_Channel chan);
#define Tcl_InterpDeleted_TCL_DECLARED 
extern int Tcl_InterpDeleted(Tcl_Interp *interp);
#define Tcl_IsSafe_TCL_DECLARED 
extern int Tcl_IsSafe(Tcl_Interp *interp);
#define Tcl_JoinPath_TCL_DECLARED 
extern char * Tcl_JoinPath(int argc, const char *const *argv,
    Tcl_DString *resultPtr);
#define Tcl_LinkVar_TCL_DECLARED 
extern int Tcl_LinkVar(Tcl_Interp *interp, const char *varName,
    char *addr, int type);
#define Tcl_MakeFileChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_MakeFileChannel(ClientData handle, int mode);
#define Tcl_MakeSafe_TCL_DECLARED 
extern int Tcl_MakeSafe(Tcl_Interp *interp);
#define Tcl_MakeTcpClientChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_MakeTcpClientChannel(ClientData tcpSocket);
#define Tcl_Merge_TCL_DECLARED 
extern char * Tcl_Merge(int argc, const char *const *argv);
#define Tcl_NextHashEntry_TCL_DECLARED 
extern Tcl_HashEntry * Tcl_NextHashEntry(Tcl_HashSearch *searchPtr);
#define Tcl_NotifyChannel_TCL_DECLARED 
extern void Tcl_NotifyChannel(Tcl_Channel channel, int mask);
#define Tcl_ObjGetVar2_TCL_DECLARED 
extern Tcl_Obj * Tcl_ObjGetVar2(Tcl_Interp *interp, Tcl_Obj *part1Ptr,
    Tcl_Obj *part2Ptr, int flags);
#define Tcl_ObjSetVar2_TCL_DECLARED 
extern Tcl_Obj * Tcl_ObjSetVar2(Tcl_Interp *interp, Tcl_Obj *part1Ptr,
    Tcl_Obj *part2Ptr, Tcl_Obj *newValuePtr,
    int flags);
#define Tcl_OpenCommandChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_OpenCommandChannel(Tcl_Interp *interp, int argc,
    const char **argv, int flags);
#define Tcl_OpenFileChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_OpenFileChannel(Tcl_Interp *interp,
    const char *fileName, const char *modeString,
    int permissions);
#define Tcl_OpenTcpClient_TCL_DECLARED 
extern Tcl_Channel Tcl_OpenTcpClient(Tcl_Interp *interp, int port,
    const char *address, const char *myaddr,
    int myport, int async);
#define Tcl_OpenTcpServer_TCL_DECLARED 
extern Tcl_Channel Tcl_OpenTcpServer(Tcl_Interp *interp, int port,
    const char *host,
    Tcl_TcpAcceptProc *acceptProc,
    ClientData callbackData);
#define Tcl_Preserve_TCL_DECLARED 
extern void Tcl_Preserve(ClientData data);
#define Tcl_PrintDouble_TCL_DECLARED 
extern void Tcl_PrintDouble(Tcl_Interp *interp, double value,
    char *dst);
#define Tcl_PutEnv_TCL_DECLARED 
extern int Tcl_PutEnv(const char *assignment);
#define Tcl_PosixError_TCL_DECLARED 
extern const char * Tcl_PosixError(Tcl_Interp *interp);
#define Tcl_QueueEvent_TCL_DECLARED 
extern void Tcl_QueueEvent(Tcl_Event *evPtr,
    Tcl_QueuePosition position);
#define Tcl_Read_TCL_DECLARED 
extern int Tcl_Read(Tcl_Channel chan, char *bufPtr, int toRead);
#define Tcl_ReapDetachedProcs_TCL_DECLARED 
extern void Tcl_ReapDetachedProcs(void);
#define Tcl_RecordAndEval_TCL_DECLARED 
extern int Tcl_RecordAndEval(Tcl_Interp *interp,
    const char *cmd, int flags);
#define Tcl_RecordAndEvalObj_TCL_DECLARED 
extern int Tcl_RecordAndEvalObj(Tcl_Interp *interp,
    Tcl_Obj *cmdPtr, int flags);
#define Tcl_RegisterChannel_TCL_DECLARED 
extern void Tcl_RegisterChannel(Tcl_Interp *interp,
    Tcl_Channel chan);
#define Tcl_RegisterObjType_TCL_DECLARED 
extern void Tcl_RegisterObjType(Tcl_ObjType *typePtr);
#define Tcl_RegExpCompile_TCL_DECLARED 
extern Tcl_RegExp Tcl_RegExpCompile(Tcl_Interp *interp,
    const char *pattern);
#define Tcl_RegExpExec_TCL_DECLARED 
extern int Tcl_RegExpExec(Tcl_Interp *interp, Tcl_RegExp regexp,
    const char *text, const char *start);
#define Tcl_RegExpMatch_TCL_DECLARED 
extern int Tcl_RegExpMatch(Tcl_Interp *interp, const char *text,
    const char *pattern);
#define Tcl_RegExpRange_TCL_DECLARED 
extern void Tcl_RegExpRange(Tcl_RegExp regexp, int index,
    const char **startPtr,
    const char **endPtr);
#define Tcl_Release_TCL_DECLARED 
extern void Tcl_Release(ClientData clientData);
#define Tcl_ResetResult_TCL_DECLARED 
extern void Tcl_ResetResult(Tcl_Interp *interp);
#define Tcl_ScanElement_TCL_DECLARED 
extern int Tcl_ScanElement(const char *str, int *flagPtr);
#define Tcl_ScanCountedElement_TCL_DECLARED 
extern int Tcl_ScanCountedElement(const char *str, int length,
    int *flagPtr);
#define Tcl_SeekOld_TCL_DECLARED 
extern int Tcl_SeekOld(Tcl_Channel chan, int offset, int mode);
#define Tcl_ServiceAll_TCL_DECLARED 
extern int Tcl_ServiceAll(void);
#define Tcl_ServiceEvent_TCL_DECLARED 
extern int Tcl_ServiceEvent(int flags);
#define Tcl_SetAssocData_TCL_DECLARED 
extern void Tcl_SetAssocData(Tcl_Interp *interp,
    const char *name, Tcl_InterpDeleteProc *proc,
    ClientData clientData);
#define Tcl_SetChannelBufferSize_TCL_DECLARED 
extern void Tcl_SetChannelBufferSize(Tcl_Channel chan, int sz);
#define Tcl_SetChannelOption_TCL_DECLARED 
extern int Tcl_SetChannelOption(Tcl_Interp *interp,
    Tcl_Channel chan, const char *optionName,
    const char *newValue);
#define Tcl_SetCommandInfo_TCL_DECLARED 
extern int Tcl_SetCommandInfo(Tcl_Interp *interp,
    const char *cmdName,
    const Tcl_CmdInfo *infoPtr);
#define Tcl_SetErrno_TCL_DECLARED 
extern void Tcl_SetErrno(int err);
#define Tcl_SetErrorCode_TCL_DECLARED 
extern void Tcl_SetErrorCode(Tcl_Interp *interp, ...);
#define Tcl_SetMaxBlockTime_TCL_DECLARED 
extern void Tcl_SetMaxBlockTime(Tcl_Time *timePtr);
#define Tcl_SetPanicProc_TCL_DECLARED 
extern void Tcl_SetPanicProc(Tcl_PanicProc *panicProc);
#define Tcl_SetRecursionLimit_TCL_DECLARED 
extern int Tcl_SetRecursionLimit(Tcl_Interp *interp, int depth);
#define Tcl_SetResult_TCL_DECLARED 
extern void Tcl_SetResult(Tcl_Interp *interp, char *result,
    Tcl_FreeProc *freeProc);
#define Tcl_SetServiceMode_TCL_DECLARED 
extern int Tcl_SetServiceMode(int mode);
#define Tcl_SetObjErrorCode_TCL_DECLARED 
extern void Tcl_SetObjErrorCode(Tcl_Interp *interp,
    Tcl_Obj *errorObjPtr);
#define Tcl_SetObjResult_TCL_DECLARED 
extern void Tcl_SetObjResult(Tcl_Interp *interp,
    Tcl_Obj *resultObjPtr);
#define Tcl_SetStdChannel_TCL_DECLARED 
extern void Tcl_SetStdChannel(Tcl_Channel channel, int type);
#define Tcl_SetVar_TCL_DECLARED 
extern const char * Tcl_SetVar(Tcl_Interp *interp,
    const char *varName, const char *newValue,
    int flags);
#define Tcl_SetVar2_TCL_DECLARED 
extern const char * Tcl_SetVar2(Tcl_Interp *interp,
    const char *part1, const char *part2,
    const char *newValue, int flags);
#define Tcl_SignalId_TCL_DECLARED 
extern const char * Tcl_SignalId(int sig);
#define Tcl_SignalMsg_TCL_DECLARED 
extern const char * Tcl_SignalMsg(int sig);
#define Tcl_SourceRCFile_TCL_DECLARED 
extern void Tcl_SourceRCFile(Tcl_Interp *interp);
#define Tcl_SplitList_TCL_DECLARED 
extern int Tcl_SplitList(Tcl_Interp *interp,
    const char *listStr, int *argcPtr,
    const char ***argvPtr);
#define Tcl_SplitPath_TCL_DECLARED 
extern void Tcl_SplitPath(const char *path, int *argcPtr,
    const char ***argvPtr);
#define Tcl_StaticPackage_TCL_DECLARED 
extern void Tcl_StaticPackage(Tcl_Interp *interp,
    const char *pkgName,
    Tcl_PackageInitProc *initProc,
    Tcl_PackageInitProc *safeInitProc);
#define Tcl_StringMatch_TCL_DECLARED 
extern int Tcl_StringMatch(const char *str, const char *pattern);
#define Tcl_TellOld_TCL_DECLARED 
extern int Tcl_TellOld(Tcl_Channel chan);
#define Tcl_TraceVar_TCL_DECLARED 
extern int Tcl_TraceVar(Tcl_Interp *interp, const char *varName,
    int flags, Tcl_VarTraceProc *proc,
    ClientData clientData);
#define Tcl_TraceVar2_TCL_DECLARED 
extern int Tcl_TraceVar2(Tcl_Interp *interp, const char *part1,
    const char *part2, int flags,
    Tcl_VarTraceProc *proc,
    ClientData clientData);
#define Tcl_TranslateFileName_TCL_DECLARED 
extern char * Tcl_TranslateFileName(Tcl_Interp *interp,
    const char *name, Tcl_DString *bufferPtr);
#define Tcl_Ungets_TCL_DECLARED 
extern int Tcl_Ungets(Tcl_Channel chan, const char *str,
    int len, int atHead);
#define Tcl_UnlinkVar_TCL_DECLARED 
extern void Tcl_UnlinkVar(Tcl_Interp *interp,
    const char *varName);
#define Tcl_UnregisterChannel_TCL_DECLARED 
extern int Tcl_UnregisterChannel(Tcl_Interp *interp,
    Tcl_Channel chan);
#define Tcl_UnsetVar_TCL_DECLARED 
extern int Tcl_UnsetVar(Tcl_Interp *interp, const char *varName,
    int flags);
#define Tcl_UnsetVar2_TCL_DECLARED 
extern int Tcl_UnsetVar2(Tcl_Interp *interp, const char *part1,
    const char *part2, int flags);
#define Tcl_UntraceVar_TCL_DECLARED 
extern void Tcl_UntraceVar(Tcl_Interp *interp,
    const char *varName, int flags,
    Tcl_VarTraceProc *proc,
    ClientData clientData);
#define Tcl_UntraceVar2_TCL_DECLARED 
extern void Tcl_UntraceVar2(Tcl_Interp *interp,
    const char *part1, const char *part2,
    int flags, Tcl_VarTraceProc *proc,
    ClientData clientData);
#define Tcl_UpdateLinkedVar_TCL_DECLARED 
extern void Tcl_UpdateLinkedVar(Tcl_Interp *interp,
    const char *varName);
#define Tcl_UpVar_TCL_DECLARED 
extern int Tcl_UpVar(Tcl_Interp *interp, const char *frameName,
    const char *varName, const char *localName,
    int flags);
#define Tcl_UpVar2_TCL_DECLARED 
extern int Tcl_UpVar2(Tcl_Interp *interp, const char *frameName,
    const char *part1, const char *part2,
    const char *localName, int flags);
#define Tcl_VarEval_TCL_DECLARED 
extern int Tcl_VarEval(Tcl_Interp *interp, ...);
#define Tcl_VarTraceInfo_TCL_DECLARED 
extern ClientData Tcl_VarTraceInfo(Tcl_Interp *interp,
    const char *varName, int flags,
    Tcl_VarTraceProc *procPtr,
    ClientData prevClientData);
#define Tcl_VarTraceInfo2_TCL_DECLARED 
extern ClientData Tcl_VarTraceInfo2(Tcl_Interp *interp,
    const char *part1, const char *part2,
    int flags, Tcl_VarTraceProc *procPtr,
    ClientData prevClientData);
#define Tcl_Write_TCL_DECLARED 
extern int Tcl_Write(Tcl_Channel chan, const char *s, int slen);
#define Tcl_WrongNumArgs_TCL_DECLARED 
extern void Tcl_WrongNumArgs(Tcl_Interp *interp, int objc,
    Tcl_Obj *const objv[], const char *message);
#define Tcl_DumpActiveMemory_TCL_DECLARED 
extern int Tcl_DumpActiveMemory(const char *fileName);
#define Tcl_ValidateAllMemory_TCL_DECLARED 
extern void Tcl_ValidateAllMemory(const char *file, int line);
#define Tcl_AppendResultVA_TCL_DECLARED 
extern void Tcl_AppendResultVA(Tcl_Interp *interp,
    va_list argList);
#define Tcl_AppendStringsToObjVA_TCL_DECLARED 
extern void Tcl_AppendStringsToObjVA(Tcl_Obj *objPtr,
    va_list argList);
#define Tcl_HashStats_TCL_DECLARED 
extern char * Tcl_HashStats(Tcl_HashTable *tablePtr);
#define Tcl_ParseVar_TCL_DECLARED 
extern const char * Tcl_ParseVar(Tcl_Interp *interp,
    const char *start, const char **termPtr);
#define Tcl_PkgPresent_TCL_DECLARED 
extern const char * Tcl_PkgPresent(Tcl_Interp *interp,
    const char *name, const char *version,
    int exact);
#define Tcl_PkgPresentEx_TCL_DECLARED 
extern const char * Tcl_PkgPresentEx(Tcl_Interp *interp,
    const char *name, const char *version,
    int exact, ClientData *clientDataPtr);
#define Tcl_PkgProvide_TCL_DECLARED 
extern int Tcl_PkgProvide(Tcl_Interp *interp, const char *name,
    const char *version);
#define Tcl_PkgRequire_TCL_DECLARED 
extern const char * Tcl_PkgRequire(Tcl_Interp *interp,
    const char *name, const char *version,
    int exact);
#define Tcl_SetErrorCodeVA_TCL_DECLARED 
extern void Tcl_SetErrorCodeVA(Tcl_Interp *interp,
    va_list argList);
#define Tcl_VarEvalVA_TCL_DECLARED 
extern int Tcl_VarEvalVA(Tcl_Interp *interp, va_list argList);
#define Tcl_WaitPid_TCL_DECLARED 
extern Tcl_Pid Tcl_WaitPid(Tcl_Pid pid, int *statPtr, int options);
#define Tcl_PanicVA_TCL_DECLARED 
extern void Tcl_PanicVA(const char *format, va_list argList);
#define Tcl_GetVersion_TCL_DECLARED 
extern void Tcl_GetVersion(int *major, int *minor,
    int *patchLevel, int *type);
#define Tcl_InitMemory_TCL_DECLARED 
extern void Tcl_InitMemory(Tcl_Interp *interp);
#define Tcl_StackChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_StackChannel(Tcl_Interp *interp,
    Tcl_ChannelType *typePtr,
    ClientData instanceData, int mask,
    Tcl_Channel prevChan);
#define Tcl_UnstackChannel_TCL_DECLARED 
extern int Tcl_UnstackChannel(Tcl_Interp *interp,
    Tcl_Channel chan);
#define Tcl_GetStackedChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_GetStackedChannel(Tcl_Channel chan);
#define Tcl_SetMainLoop_TCL_DECLARED 
extern void Tcl_SetMainLoop(Tcl_MainLoopProc *proc);
#define Tcl_AppendObjToObj_TCL_DECLARED 
extern void Tcl_AppendObjToObj(Tcl_Obj *objPtr,
    Tcl_Obj *appendObjPtr);
#define Tcl_CreateEncoding_TCL_DECLARED 
extern Tcl_Encoding Tcl_CreateEncoding(const Tcl_EncodingType *typePtr);
#define Tcl_CreateThreadExitHandler_TCL_DECLARED 
extern void Tcl_CreateThreadExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
#define Tcl_DeleteThreadExitHandler_TCL_DECLARED 
extern void Tcl_DeleteThreadExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
#define Tcl_DiscardResult_TCL_DECLARED 
extern void Tcl_DiscardResult(Tcl_SavedResult *statePtr);
#define Tcl_EvalEx_TCL_DECLARED 
extern int Tcl_EvalEx(Tcl_Interp *interp, const char *script,
    int numBytes, int flags);
#define Tcl_EvalObjv_TCL_DECLARED 
extern int Tcl_EvalObjv(Tcl_Interp *interp, int objc,
    Tcl_Obj *const objv[], int flags);
#define Tcl_EvalObjEx_TCL_DECLARED 
extern int Tcl_EvalObjEx(Tcl_Interp *interp, Tcl_Obj *objPtr,
    int flags);
#define Tcl_ExitThread_TCL_DECLARED 
extern void Tcl_ExitThread(int status);
#define Tcl_ExternalToUtf_TCL_DECLARED 
extern int Tcl_ExternalToUtf(Tcl_Interp *interp,
    Tcl_Encoding encoding, const char *src,
    int srcLen, int flags,
    Tcl_EncodingState *statePtr, char *dst,
    int dstLen, int *srcReadPtr,
    int *dstWrotePtr, int *dstCharsPtr);
#define Tcl_ExternalToUtfDString_TCL_DECLARED 
extern char * Tcl_ExternalToUtfDString(Tcl_Encoding encoding,
    const char *src, int srcLen,
    Tcl_DString *dsPtr);
#define Tcl_FinalizeThread_TCL_DECLARED 
extern void Tcl_FinalizeThread(void);
#define Tcl_FinalizeNotifier_TCL_DECLARED 
extern void Tcl_FinalizeNotifier(ClientData clientData);
#define Tcl_FreeEncoding_TCL_DECLARED 
extern void Tcl_FreeEncoding(Tcl_Encoding encoding);
#define Tcl_GetCurrentThread_TCL_DECLARED 
extern Tcl_ThreadId Tcl_GetCurrentThread(void);
#define Tcl_GetEncoding_TCL_DECLARED 
extern Tcl_Encoding Tcl_GetEncoding(Tcl_Interp *interp, const char *name);
#define Tcl_GetEncodingName_TCL_DECLARED 
extern const char * Tcl_GetEncodingName(Tcl_Encoding encoding);
#define Tcl_GetEncodingNames_TCL_DECLARED 
extern void Tcl_GetEncodingNames(Tcl_Interp *interp);
#define Tcl_GetIndexFromObjStruct_TCL_DECLARED 
extern int Tcl_GetIndexFromObjStruct(Tcl_Interp *interp,
    Tcl_Obj *objPtr, const void *tablePtr,
    int offset, const char *msg, int flags,
    int *indexPtr);
#define Tcl_GetThreadData_TCL_DECLARED 
extern void * Tcl_GetThreadData(Tcl_ThreadDataKey *keyPtr,
    int size);
#define Tcl_GetVar2Ex_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetVar2Ex(Tcl_Interp *interp, const char *part1,
    const char *part2, int flags);
#define Tcl_InitNotifier_TCL_DECLARED 
extern ClientData Tcl_InitNotifier(void);
#define Tcl_MutexLock_TCL_DECLARED 
extern void Tcl_MutexLock(Tcl_Mutex *mutexPtr);
#define Tcl_MutexUnlock_TCL_DECLARED 
extern void Tcl_MutexUnlock(Tcl_Mutex *mutexPtr);
#define Tcl_ConditionNotify_TCL_DECLARED 
extern void Tcl_ConditionNotify(Tcl_Condition *condPtr);
#define Tcl_ConditionWait_TCL_DECLARED 
extern void Tcl_ConditionWait(Tcl_Condition *condPtr,
    Tcl_Mutex *mutexPtr, Tcl_Time *timePtr);
#define Tcl_NumUtfChars_TCL_DECLARED 
extern int Tcl_NumUtfChars(const char *src, int length);
#define Tcl_ReadChars_TCL_DECLARED 
extern int Tcl_ReadChars(Tcl_Channel channel, Tcl_Obj *objPtr,
    int charsToRead, int appendFlag);
#define Tcl_RestoreResult_TCL_DECLARED 
extern void Tcl_RestoreResult(Tcl_Interp *interp,
    Tcl_SavedResult *statePtr);
#define Tcl_SaveResult_TCL_DECLARED 
extern void Tcl_SaveResult(Tcl_Interp *interp,
    Tcl_SavedResult *statePtr);
#define Tcl_SetSystemEncoding_TCL_DECLARED 
extern int Tcl_SetSystemEncoding(Tcl_Interp *interp,
    const char *name);
#define Tcl_SetVar2Ex_TCL_DECLARED 
extern Tcl_Obj * Tcl_SetVar2Ex(Tcl_Interp *interp, const char *part1,
    const char *part2, Tcl_Obj *newValuePtr,
    int flags);
#define Tcl_ThreadAlert_TCL_DECLARED 
extern void Tcl_ThreadAlert(Tcl_ThreadId threadId);
#define Tcl_ThreadQueueEvent_TCL_DECLARED 
extern void Tcl_ThreadQueueEvent(Tcl_ThreadId threadId,
    Tcl_Event *evPtr, Tcl_QueuePosition position);
#define Tcl_UniCharAtIndex_TCL_DECLARED 
extern Tcl_UniChar Tcl_UniCharAtIndex(const char *src, int index);
#define Tcl_UniCharToLower_TCL_DECLARED 
extern Tcl_UniChar Tcl_UniCharToLower(int ch);
#define Tcl_UniCharToTitle_TCL_DECLARED 
extern Tcl_UniChar Tcl_UniCharToTitle(int ch);
#define Tcl_UniCharToUpper_TCL_DECLARED 
extern Tcl_UniChar Tcl_UniCharToUpper(int ch);
#define Tcl_UniCharToUtf_TCL_DECLARED 
extern int Tcl_UniCharToUtf(int ch, char *buf);
#define Tcl_UtfAtIndex_TCL_DECLARED 
extern const char * Tcl_UtfAtIndex(const char *src, int index);
#define Tcl_UtfCharComplete_TCL_DECLARED 
extern int Tcl_UtfCharComplete(const char *src, int length);
#define Tcl_UtfBackslash_TCL_DECLARED 
extern int Tcl_UtfBackslash(const char *src, int *readPtr,
    char *dst);
#define Tcl_UtfFindFirst_TCL_DECLARED 
extern const char * Tcl_UtfFindFirst(const char *src, int ch);
#define Tcl_UtfFindLast_TCL_DECLARED 
extern const char * Tcl_UtfFindLast(const char *src, int ch);
#define Tcl_UtfNext_TCL_DECLARED 
extern const char * Tcl_UtfNext(const char *src);
#define Tcl_UtfPrev_TCL_DECLARED 
extern const char * Tcl_UtfPrev(const char *src, const char *start);
#define Tcl_UtfToExternal_TCL_DECLARED 
extern int Tcl_UtfToExternal(Tcl_Interp *interp,
    Tcl_Encoding encoding, const char *src,
    int srcLen, int flags,
    Tcl_EncodingState *statePtr, char *dst,
    int dstLen, int *srcReadPtr,
    int *dstWrotePtr, int *dstCharsPtr);
#define Tcl_UtfToExternalDString_TCL_DECLARED 
extern char * Tcl_UtfToExternalDString(Tcl_Encoding encoding,
    const char *src, int srcLen,
    Tcl_DString *dsPtr);
#define Tcl_UtfToLower_TCL_DECLARED 
extern int Tcl_UtfToLower(char *src);
#define Tcl_UtfToTitle_TCL_DECLARED 
extern int Tcl_UtfToTitle(char *src);
#define Tcl_UtfToUniChar_TCL_DECLARED 
extern int Tcl_UtfToUniChar(const char *src, Tcl_UniChar *chPtr);
#define Tcl_UtfToUpper_TCL_DECLARED 
extern int Tcl_UtfToUpper(char *src);
#define Tcl_WriteChars_TCL_DECLARED 
extern int Tcl_WriteChars(Tcl_Channel chan, const char *src,
    int srcLen);
#define Tcl_WriteObj_TCL_DECLARED 
extern int Tcl_WriteObj(Tcl_Channel chan, Tcl_Obj *objPtr);
#define Tcl_GetString_TCL_DECLARED 
extern char * Tcl_GetString(Tcl_Obj *objPtr);
#define Tcl_GetDefaultEncodingDir_TCL_DECLARED 
extern const char * Tcl_GetDefaultEncodingDir(void);
#define Tcl_SetDefaultEncodingDir_TCL_DECLARED 
extern void Tcl_SetDefaultEncodingDir(const char *path);
#define Tcl_AlertNotifier_TCL_DECLARED 
extern void Tcl_AlertNotifier(ClientData clientData);
#define Tcl_ServiceModeHook_TCL_DECLARED 
extern void Tcl_ServiceModeHook(int mode);
#define Tcl_UniCharIsAlnum_TCL_DECLARED 
extern int Tcl_UniCharIsAlnum(int ch);
#define Tcl_UniCharIsAlpha_TCL_DECLARED 
extern int Tcl_UniCharIsAlpha(int ch);
#define Tcl_UniCharIsDigit_TCL_DECLARED 
extern int Tcl_UniCharIsDigit(int ch);
#define Tcl_UniCharIsLower_TCL_DECLARED 
extern int Tcl_UniCharIsLower(int ch);
#define Tcl_UniCharIsSpace_TCL_DECLARED 
extern int Tcl_UniCharIsSpace(int ch);
#define Tcl_UniCharIsUpper_TCL_DECLARED 
extern int Tcl_UniCharIsUpper(int ch);
#define Tcl_UniCharIsWordChar_TCL_DECLARED 
extern int Tcl_UniCharIsWordChar(int ch);
#define Tcl_UniCharLen_TCL_DECLARED 
extern int Tcl_UniCharLen(const Tcl_UniChar *uniStr);
#define Tcl_UniCharNcmp_TCL_DECLARED 
extern int Tcl_UniCharNcmp(const Tcl_UniChar *ucs,
    const Tcl_UniChar *uct,
    unsigned long numChars);
#define Tcl_UniCharToUtfDString_TCL_DECLARED 
extern char * Tcl_UniCharToUtfDString(const Tcl_UniChar *uniStr,
    int uniLength, Tcl_DString *dsPtr);
#define Tcl_UtfToUniCharDString_TCL_DECLARED 
extern Tcl_UniChar * Tcl_UtfToUniCharDString(const char *src, int length,
    Tcl_DString *dsPtr);
#define Tcl_GetRegExpFromObj_TCL_DECLARED 
extern Tcl_RegExp Tcl_GetRegExpFromObj(Tcl_Interp *interp,
    Tcl_Obj *patObj, int flags);
#define Tcl_EvalTokens_TCL_DECLARED 
extern Tcl_Obj * Tcl_EvalTokens(Tcl_Interp *interp,
    Tcl_Token *tokenPtr, int count);
#define Tcl_FreeParse_TCL_DECLARED 
extern void Tcl_FreeParse(Tcl_Parse *parsePtr);
#define Tcl_LogCommandInfo_TCL_DECLARED 
extern void Tcl_LogCommandInfo(Tcl_Interp *interp,
    const char *script, const char *command,
    int length);
#define Tcl_ParseBraces_TCL_DECLARED 
extern int Tcl_ParseBraces(Tcl_Interp *interp,
    const char *start, int numBytes,
    Tcl_Parse *parsePtr, int append,
    const char **termPtr);
#define Tcl_ParseCommand_TCL_DECLARED 
extern int Tcl_ParseCommand(Tcl_Interp *interp,
    const char *start, int numBytes, int nested,
    Tcl_Parse *parsePtr);
#define Tcl_ParseExpr_TCL_DECLARED 
extern int Tcl_ParseExpr(Tcl_Interp *interp, const char *start,
    int numBytes, Tcl_Parse *parsePtr);
#define Tcl_ParseQuotedString_TCL_DECLARED 
extern int Tcl_ParseQuotedString(Tcl_Interp *interp,
    const char *start, int numBytes,
    Tcl_Parse *parsePtr, int append,
    const char **termPtr);
#define Tcl_ParseVarName_TCL_DECLARED 
extern int Tcl_ParseVarName(Tcl_Interp *interp,
    const char *start, int numBytes,
    Tcl_Parse *parsePtr, int append);
#define Tcl_GetCwd_TCL_DECLARED 
extern char * Tcl_GetCwd(Tcl_Interp *interp, Tcl_DString *cwdPtr);
#define Tcl_Chdir_TCL_DECLARED 
extern int Tcl_Chdir(const char *dirName);
#define Tcl_Access_TCL_DECLARED 
extern int Tcl_Access(const char *path, int mode);
#define Tcl_Stat_TCL_DECLARED 
extern int Tcl_Stat(const char *path, struct stat *bufPtr);
#define Tcl_UtfNcmp_TCL_DECLARED 
extern int Tcl_UtfNcmp(const char *s1, const char *s2,
    unsigned long n);
#define Tcl_UtfNcasecmp_TCL_DECLARED 
extern int Tcl_UtfNcasecmp(const char *s1, const char *s2,
    unsigned long n);
#define Tcl_StringCaseMatch_TCL_DECLARED 
extern int Tcl_StringCaseMatch(const char *str,
    const char *pattern, int nocase);
#define Tcl_UniCharIsControl_TCL_DECLARED 
extern int Tcl_UniCharIsControl(int ch);
#define Tcl_UniCharIsGraph_TCL_DECLARED 
extern int Tcl_UniCharIsGraph(int ch);
#define Tcl_UniCharIsPrint_TCL_DECLARED 
extern int Tcl_UniCharIsPrint(int ch);
#define Tcl_UniCharIsPunct_TCL_DECLARED 
extern int Tcl_UniCharIsPunct(int ch);
#define Tcl_RegExpExecObj_TCL_DECLARED 
extern int Tcl_RegExpExecObj(Tcl_Interp *interp,
    Tcl_RegExp regexp, Tcl_Obj *textObj,
    int offset, int nmatches, int flags);
#define Tcl_RegExpGetInfo_TCL_DECLARED 
extern void Tcl_RegExpGetInfo(Tcl_RegExp regexp,
    Tcl_RegExpInfo *infoPtr);
#define Tcl_NewUnicodeObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewUnicodeObj(const Tcl_UniChar *unicode,
    int numChars);
#define Tcl_SetUnicodeObj_TCL_DECLARED 
extern void Tcl_SetUnicodeObj(Tcl_Obj *objPtr,
    const Tcl_UniChar *unicode, int numChars);
#define Tcl_GetCharLength_TCL_DECLARED 
extern int Tcl_GetCharLength(Tcl_Obj *objPtr);
#define Tcl_GetUniChar_TCL_DECLARED 
extern Tcl_UniChar Tcl_GetUniChar(Tcl_Obj *objPtr, int index);
#define Tcl_GetUnicode_TCL_DECLARED 
extern Tcl_UniChar * Tcl_GetUnicode(Tcl_Obj *objPtr);
#define Tcl_GetRange_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetRange(Tcl_Obj *objPtr, int first, int last);
#define Tcl_AppendUnicodeToObj_TCL_DECLARED 
extern void Tcl_AppendUnicodeToObj(Tcl_Obj *objPtr,
    const Tcl_UniChar *unicode, int length);
#define Tcl_RegExpMatchObj_TCL_DECLARED 
extern int Tcl_RegExpMatchObj(Tcl_Interp *interp,
    Tcl_Obj *textObj, Tcl_Obj *patternObj);
#define Tcl_SetNotifier_TCL_DECLARED 
extern void Tcl_SetNotifier(Tcl_NotifierProcs *notifierProcPtr);
#define Tcl_GetAllocMutex_TCL_DECLARED 
extern Tcl_Mutex * Tcl_GetAllocMutex(void);
#define Tcl_GetChannelNames_TCL_DECLARED 
extern int Tcl_GetChannelNames(Tcl_Interp *interp);
#define Tcl_GetChannelNamesEx_TCL_DECLARED 
extern int Tcl_GetChannelNamesEx(Tcl_Interp *interp,
    const char *pattern);
#define Tcl_ProcObjCmd_TCL_DECLARED 
extern int Tcl_ProcObjCmd(ClientData clientData,
    Tcl_Interp *interp, int objc,
    Tcl_Obj *const objv[]);
#define Tcl_ConditionFinalize_TCL_DECLARED 
extern void Tcl_ConditionFinalize(Tcl_Condition *condPtr);
#define Tcl_MutexFinalize_TCL_DECLARED 
extern void Tcl_MutexFinalize(Tcl_Mutex *mutex);
#define Tcl_CreateThread_TCL_DECLARED 
extern int Tcl_CreateThread(Tcl_ThreadId *idPtr,
    Tcl_ThreadCreateProc proc,
    ClientData clientData, int stackSize,
    int flags);
#define Tcl_ReadRaw_TCL_DECLARED 
extern int Tcl_ReadRaw(Tcl_Channel chan, char *dst,
    int bytesToRead);
#define Tcl_WriteRaw_TCL_DECLARED 
extern int Tcl_WriteRaw(Tcl_Channel chan, const char *src,
    int srcLen);
#define Tcl_GetTopChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_GetTopChannel(Tcl_Channel chan);
#define Tcl_ChannelBuffered_TCL_DECLARED 
extern int Tcl_ChannelBuffered(Tcl_Channel chan);
#define Tcl_ChannelName_TCL_DECLARED 
extern const char * Tcl_ChannelName(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelVersion_TCL_DECLARED 
extern Tcl_ChannelTypeVersion Tcl_ChannelVersion(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelBlockModeProc_TCL_DECLARED 
extern Tcl_DriverBlockModeProc * Tcl_ChannelBlockModeProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelCloseProc_TCL_DECLARED 
extern Tcl_DriverCloseProc * Tcl_ChannelCloseProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelClose2Proc_TCL_DECLARED 
extern Tcl_DriverClose2Proc * Tcl_ChannelClose2Proc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelInputProc_TCL_DECLARED 
extern Tcl_DriverInputProc * Tcl_ChannelInputProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelOutputProc_TCL_DECLARED 
extern Tcl_DriverOutputProc * Tcl_ChannelOutputProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelSeekProc_TCL_DECLARED 
extern Tcl_DriverSeekProc * Tcl_ChannelSeekProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelSetOptionProc_TCL_DECLARED 
extern Tcl_DriverSetOptionProc * Tcl_ChannelSetOptionProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelGetOptionProc_TCL_DECLARED 
extern Tcl_DriverGetOptionProc * Tcl_ChannelGetOptionProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelWatchProc_TCL_DECLARED 
extern Tcl_DriverWatchProc * Tcl_ChannelWatchProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelGetHandleProc_TCL_DECLARED 
extern Tcl_DriverGetHandleProc * Tcl_ChannelGetHandleProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelFlushProc_TCL_DECLARED 
extern Tcl_DriverFlushProc * Tcl_ChannelFlushProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_ChannelHandlerProc_TCL_DECLARED 
extern Tcl_DriverHandlerProc * Tcl_ChannelHandlerProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_JoinThread_TCL_DECLARED 
extern int Tcl_JoinThread(Tcl_ThreadId threadId, int *result);
#define Tcl_IsChannelShared_TCL_DECLARED 
extern int Tcl_IsChannelShared(Tcl_Channel channel);
#define Tcl_IsChannelRegistered_TCL_DECLARED 
extern int Tcl_IsChannelRegistered(Tcl_Interp *interp,
    Tcl_Channel channel);
#define Tcl_CutChannel_TCL_DECLARED 
extern void Tcl_CutChannel(Tcl_Channel channel);
#define Tcl_SpliceChannel_TCL_DECLARED 
extern void Tcl_SpliceChannel(Tcl_Channel channel);
#define Tcl_ClearChannelHandlers_TCL_DECLARED 
extern void Tcl_ClearChannelHandlers(Tcl_Channel channel);
#define Tcl_IsChannelExisting_TCL_DECLARED 
extern int Tcl_IsChannelExisting(const char *channelName);
#define Tcl_UniCharNcasecmp_TCL_DECLARED 
extern int Tcl_UniCharNcasecmp(const Tcl_UniChar *ucs,
    const Tcl_UniChar *uct,
    unsigned long numChars);
#define Tcl_UniCharCaseMatch_TCL_DECLARED 
extern int Tcl_UniCharCaseMatch(const Tcl_UniChar *uniStr,
    const Tcl_UniChar *uniPattern, int nocase);
#define Tcl_FindHashEntry_TCL_DECLARED 
extern Tcl_HashEntry * Tcl_FindHashEntry(Tcl_HashTable *tablePtr,
    const char *key);
#define Tcl_CreateHashEntry_TCL_DECLARED 
extern Tcl_HashEntry * Tcl_CreateHashEntry(Tcl_HashTable *tablePtr,
    const char *key, int *newPtr);
#define Tcl_InitCustomHashTable_TCL_DECLARED 
extern void Tcl_InitCustomHashTable(Tcl_HashTable *tablePtr,
    int keyType, Tcl_HashKeyType *typePtr);
#define Tcl_InitObjHashTable_TCL_DECLARED 
extern void Tcl_InitObjHashTable(Tcl_HashTable *tablePtr);
#define Tcl_CommandTraceInfo_TCL_DECLARED 
extern ClientData Tcl_CommandTraceInfo(Tcl_Interp *interp,
    const char *varName, int flags,
    Tcl_CommandTraceProc *procPtr,
    ClientData prevClientData);
#define Tcl_TraceCommand_TCL_DECLARED 
extern int Tcl_TraceCommand(Tcl_Interp *interp,
    const char *varName, int flags,
    Tcl_CommandTraceProc *proc,
    ClientData clientData);
#define Tcl_UntraceCommand_TCL_DECLARED 
extern void Tcl_UntraceCommand(Tcl_Interp *interp,
    const char *varName, int flags,
    Tcl_CommandTraceProc *proc,
    ClientData clientData);
#define Tcl_AttemptAlloc_TCL_DECLARED 
extern char * Tcl_AttemptAlloc(unsigned int size);
#define Tcl_AttemptDbCkalloc_TCL_DECLARED 
extern char * Tcl_AttemptDbCkalloc(unsigned int size,
    const char *file, int line);
#define Tcl_AttemptRealloc_TCL_DECLARED 
extern char * Tcl_AttemptRealloc(char *ptr, unsigned int size);
#define Tcl_AttemptDbCkrealloc_TCL_DECLARED 
extern char * Tcl_AttemptDbCkrealloc(char *ptr, unsigned int size,
    const char *file, int line);
#define Tcl_AttemptSetObjLength_TCL_DECLARED 
extern int Tcl_AttemptSetObjLength(Tcl_Obj *objPtr, int length);
#define Tcl_GetChannelThread_TCL_DECLARED 
extern Tcl_ThreadId Tcl_GetChannelThread(Tcl_Channel channel);
#define Tcl_GetUnicodeFromObj_TCL_DECLARED 
extern Tcl_UniChar * Tcl_GetUnicodeFromObj(Tcl_Obj *objPtr,
    int *lengthPtr);
#define Tcl_GetMathFuncInfo_TCL_DECLARED 
extern int Tcl_GetMathFuncInfo(Tcl_Interp *interp,
    const char *name, int *numArgsPtr,
    Tcl_ValueType **argTypesPtr,
    Tcl_MathProc **procPtr,
    ClientData *clientDataPtr);
#define Tcl_ListMathFuncs_TCL_DECLARED 
extern Tcl_Obj * Tcl_ListMathFuncs(Tcl_Interp *interp,
    const char *pattern);
#define Tcl_SubstObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_SubstObj(Tcl_Interp *interp, Tcl_Obj *objPtr,
    int flags);
#define Tcl_DetachChannel_TCL_DECLARED 
extern int Tcl_DetachChannel(Tcl_Interp *interp,
    Tcl_Channel channel);
#define Tcl_IsStandardChannel_TCL_DECLARED 
extern int Tcl_IsStandardChannel(Tcl_Channel channel);
#define Tcl_FSCopyFile_TCL_DECLARED 
extern int Tcl_FSCopyFile(Tcl_Obj *srcPathPtr,
    Tcl_Obj *destPathPtr);
#define Tcl_FSCopyDirectory_TCL_DECLARED 
extern int Tcl_FSCopyDirectory(Tcl_Obj *srcPathPtr,
    Tcl_Obj *destPathPtr, Tcl_Obj **errorPtr);
#define Tcl_FSCreateDirectory_TCL_DECLARED 
extern int Tcl_FSCreateDirectory(Tcl_Obj *pathPtr);
#define Tcl_FSDeleteFile_TCL_DECLARED 
extern int Tcl_FSDeleteFile(Tcl_Obj *pathPtr);
#define Tcl_FSLoadFile_TCL_DECLARED 
extern int Tcl_FSLoadFile(Tcl_Interp *interp, Tcl_Obj *pathPtr,
    const char *sym1, const char *sym2,
    Tcl_PackageInitProc **proc1Ptr,
    Tcl_PackageInitProc **proc2Ptr,
    Tcl_LoadHandle *handlePtr,
    Tcl_FSUnloadFileProc **unloadProcPtr);
#define Tcl_FSMatchInDirectory_TCL_DECLARED 
extern int Tcl_FSMatchInDirectory(Tcl_Interp *interp,
    Tcl_Obj *result, Tcl_Obj *pathPtr,
    const char *pattern, Tcl_GlobTypeData *types);
#define Tcl_FSLink_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSLink(Tcl_Obj *pathPtr, Tcl_Obj *toPtr,
    int linkAction);
#define Tcl_FSRemoveDirectory_TCL_DECLARED 
extern int Tcl_FSRemoveDirectory(Tcl_Obj *pathPtr,
    int recursive, Tcl_Obj **errorPtr);
#define Tcl_FSRenameFile_TCL_DECLARED 
extern int Tcl_FSRenameFile(Tcl_Obj *srcPathPtr,
    Tcl_Obj *destPathPtr);
#define Tcl_FSLstat_TCL_DECLARED 
extern int Tcl_FSLstat(Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
#define Tcl_FSUtime_TCL_DECLARED 
extern int Tcl_FSUtime(Tcl_Obj *pathPtr, struct utimbuf *tval);
#define Tcl_FSFileAttrsGet_TCL_DECLARED 
extern int Tcl_FSFileAttrsGet(Tcl_Interp *interp, int index,
    Tcl_Obj *pathPtr, Tcl_Obj **objPtrRef);
#define Tcl_FSFileAttrsSet_TCL_DECLARED 
extern int Tcl_FSFileAttrsSet(Tcl_Interp *interp, int index,
    Tcl_Obj *pathPtr, Tcl_Obj *objPtr);
#define Tcl_FSFileAttrStrings_TCL_DECLARED 
extern const char ** Tcl_FSFileAttrStrings(Tcl_Obj *pathPtr,
    Tcl_Obj **objPtrRef);
#define Tcl_FSStat_TCL_DECLARED 
extern int Tcl_FSStat(Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
#define Tcl_FSAccess_TCL_DECLARED 
extern int Tcl_FSAccess(Tcl_Obj *pathPtr, int mode);
#define Tcl_FSOpenFileChannel_TCL_DECLARED 
extern Tcl_Channel Tcl_FSOpenFileChannel(Tcl_Interp *interp,
    Tcl_Obj *pathPtr, const char *modeString,
    int permissions);
#define Tcl_FSGetCwd_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSGetCwd(Tcl_Interp *interp);
#define Tcl_FSChdir_TCL_DECLARED 
extern int Tcl_FSChdir(Tcl_Obj *pathPtr);
#define Tcl_FSConvertToPathType_TCL_DECLARED 
extern int Tcl_FSConvertToPathType(Tcl_Interp *interp,
    Tcl_Obj *pathPtr);
#define Tcl_FSJoinPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSJoinPath(Tcl_Obj *listObj, int elements);
#define Tcl_FSSplitPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSSplitPath(Tcl_Obj *pathPtr, int *lenPtr);
#define Tcl_FSEqualPaths_TCL_DECLARED 
extern int Tcl_FSEqualPaths(Tcl_Obj *firstPtr,
    Tcl_Obj *secondPtr);
#define Tcl_FSGetNormalizedPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSGetNormalizedPath(Tcl_Interp *interp,
    Tcl_Obj *pathPtr);
#define Tcl_FSJoinToPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSJoinToPath(Tcl_Obj *pathPtr, int objc,
    Tcl_Obj *const objv[]);
#define Tcl_FSGetInternalRep_TCL_DECLARED 
extern ClientData Tcl_FSGetInternalRep(Tcl_Obj *pathPtr,
    Tcl_Filesystem *fsPtr);
#define Tcl_FSGetTranslatedPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSGetTranslatedPath(Tcl_Interp *interp,
    Tcl_Obj *pathPtr);
#define Tcl_FSEvalFile_TCL_DECLARED 
extern int Tcl_FSEvalFile(Tcl_Interp *interp, Tcl_Obj *fileName);
#define Tcl_FSNewNativePath_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSNewNativePath(Tcl_Filesystem *fromFilesystem,
    ClientData clientData);
#define Tcl_FSGetNativePath_TCL_DECLARED 
extern const char * Tcl_FSGetNativePath(Tcl_Obj *pathPtr);
#define Tcl_FSFileSystemInfo_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSFileSystemInfo(Tcl_Obj *pathPtr);
#define Tcl_FSPathSeparator_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSPathSeparator(Tcl_Obj *pathPtr);
#define Tcl_FSListVolumes_TCL_DECLARED 
extern Tcl_Obj * Tcl_FSListVolumes(void);
#define Tcl_FSRegister_TCL_DECLARED 
extern int Tcl_FSRegister(ClientData clientData,
    Tcl_Filesystem *fsPtr);
#define Tcl_FSUnregister_TCL_DECLARED 
extern int Tcl_FSUnregister(Tcl_Filesystem *fsPtr);
#define Tcl_FSData_TCL_DECLARED 
extern ClientData Tcl_FSData(Tcl_Filesystem *fsPtr);
#define Tcl_FSGetTranslatedStringPath_TCL_DECLARED 
extern const char * Tcl_FSGetTranslatedStringPath(Tcl_Interp *interp,
    Tcl_Obj *pathPtr);
#define Tcl_FSGetFileSystemForPath_TCL_DECLARED 
extern Tcl_Filesystem * Tcl_FSGetFileSystemForPath(Tcl_Obj *pathPtr);
#define Tcl_FSGetPathType_TCL_DECLARED 
extern Tcl_PathType Tcl_FSGetPathType(Tcl_Obj *pathPtr);
#define Tcl_OutputBuffered_TCL_DECLARED 
extern int Tcl_OutputBuffered(Tcl_Channel chan);
#define Tcl_FSMountsChanged_TCL_DECLARED 
extern void Tcl_FSMountsChanged(Tcl_Filesystem *fsPtr);
#define Tcl_EvalTokensStandard_TCL_DECLARED 
extern int Tcl_EvalTokensStandard(Tcl_Interp *interp,
    Tcl_Token *tokenPtr, int count);
#define Tcl_GetTime_TCL_DECLARED 
extern void Tcl_GetTime(Tcl_Time *timeBuf);
#define Tcl_CreateObjTrace_TCL_DECLARED 
extern Tcl_Trace Tcl_CreateObjTrace(Tcl_Interp *interp, int level,
    int flags, Tcl_CmdObjTraceProc *objProc,
    ClientData clientData,
    Tcl_CmdObjTraceDeleteProc *delProc);
#define Tcl_GetCommandInfoFromToken_TCL_DECLARED 
extern int Tcl_GetCommandInfoFromToken(Tcl_Command token,
    Tcl_CmdInfo *infoPtr);
#define Tcl_SetCommandInfoFromToken_TCL_DECLARED 
extern int Tcl_SetCommandInfoFromToken(Tcl_Command token,
    const Tcl_CmdInfo *infoPtr);
#define Tcl_DbNewWideIntObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewWideIntObj(Tcl_WideInt wideValue,
    const char *file, int line);
#define Tcl_GetWideIntFromObj_TCL_DECLARED 
extern int Tcl_GetWideIntFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, Tcl_WideInt *widePtr);
#define Tcl_NewWideIntObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewWideIntObj(Tcl_WideInt wideValue);
#define Tcl_SetWideIntObj_TCL_DECLARED 
extern void Tcl_SetWideIntObj(Tcl_Obj *objPtr,
    Tcl_WideInt wideValue);
#define Tcl_AllocStatBuf_TCL_DECLARED 
extern Tcl_StatBuf * Tcl_AllocStatBuf(void);
#define Tcl_Seek_TCL_DECLARED 
extern Tcl_WideInt Tcl_Seek(Tcl_Channel chan, Tcl_WideInt offset,
    int mode);
#define Tcl_Tell_TCL_DECLARED 
extern Tcl_WideInt Tcl_Tell(Tcl_Channel chan);
#define Tcl_ChannelWideSeekProc_TCL_DECLARED 
extern Tcl_DriverWideSeekProc * Tcl_ChannelWideSeekProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_DictObjPut_TCL_DECLARED 
extern int Tcl_DictObjPut(Tcl_Interp *interp, Tcl_Obj *dictPtr,
    Tcl_Obj *keyPtr, Tcl_Obj *valuePtr);
#define Tcl_DictObjGet_TCL_DECLARED 
extern int Tcl_DictObjGet(Tcl_Interp *interp, Tcl_Obj *dictPtr,
    Tcl_Obj *keyPtr, Tcl_Obj **valuePtrPtr);
#define Tcl_DictObjRemove_TCL_DECLARED 
extern int Tcl_DictObjRemove(Tcl_Interp *interp,
    Tcl_Obj *dictPtr, Tcl_Obj *keyPtr);
#define Tcl_DictObjSize_TCL_DECLARED 
extern int Tcl_DictObjSize(Tcl_Interp *interp, Tcl_Obj *dictPtr,
    int *sizePtr);
#define Tcl_DictObjFirst_TCL_DECLARED 
extern int Tcl_DictObjFirst(Tcl_Interp *interp,
    Tcl_Obj *dictPtr, Tcl_DictSearch *searchPtr,
    Tcl_Obj **keyPtrPtr, Tcl_Obj **valuePtrPtr,
    int *donePtr);
#define Tcl_DictObjNext_TCL_DECLARED 
extern void Tcl_DictObjNext(Tcl_DictSearch *searchPtr,
    Tcl_Obj **keyPtrPtr, Tcl_Obj **valuePtrPtr,
    int *donePtr);
#define Tcl_DictObjDone_TCL_DECLARED 
extern void Tcl_DictObjDone(Tcl_DictSearch *searchPtr);
#define Tcl_DictObjPutKeyList_TCL_DECLARED 
extern int Tcl_DictObjPutKeyList(Tcl_Interp *interp,
    Tcl_Obj *dictPtr, int keyc,
    Tcl_Obj *const *keyv, Tcl_Obj *valuePtr);
#define Tcl_DictObjRemoveKeyList_TCL_DECLARED 
extern int Tcl_DictObjRemoveKeyList(Tcl_Interp *interp,
    Tcl_Obj *dictPtr, int keyc,
    Tcl_Obj *const *keyv);
#define Tcl_NewDictObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewDictObj(void);
#define Tcl_DbNewDictObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewDictObj(const char *file, int line);
#define Tcl_RegisterConfig_TCL_DECLARED 
extern void Tcl_RegisterConfig(Tcl_Interp *interp,
    const char *pkgName,
    Tcl_Config *configuration,
    const char *valEncoding);
#define Tcl_CreateNamespace_TCL_DECLARED 
extern Tcl_Namespace * Tcl_CreateNamespace(Tcl_Interp *interp,
    const char *name, ClientData clientData,
    Tcl_NamespaceDeleteProc *deleteProc);
#define Tcl_DeleteNamespace_TCL_DECLARED 
extern void Tcl_DeleteNamespace(Tcl_Namespace *nsPtr);
#define Tcl_AppendExportList_TCL_DECLARED 
extern int Tcl_AppendExportList(Tcl_Interp *interp,
    Tcl_Namespace *nsPtr, Tcl_Obj *objPtr);
#define Tcl_Export_TCL_DECLARED 
extern int Tcl_Export(Tcl_Interp *interp, Tcl_Namespace *nsPtr,
    const char *pattern, int resetListFirst);
#define Tcl_Import_TCL_DECLARED 
extern int Tcl_Import(Tcl_Interp *interp, Tcl_Namespace *nsPtr,
    const char *pattern, int allowOverwrite);
#define Tcl_ForgetImport_TCL_DECLARED 
extern int Tcl_ForgetImport(Tcl_Interp *interp,
    Tcl_Namespace *nsPtr, const char *pattern);
#define Tcl_GetCurrentNamespace_TCL_DECLARED 
extern Tcl_Namespace * Tcl_GetCurrentNamespace(Tcl_Interp *interp);
#define Tcl_GetGlobalNamespace_TCL_DECLARED 
extern Tcl_Namespace * Tcl_GetGlobalNamespace(Tcl_Interp *interp);
#define Tcl_FindNamespace_TCL_DECLARED 
extern Tcl_Namespace * Tcl_FindNamespace(Tcl_Interp *interp,
    const char *name,
    Tcl_Namespace *contextNsPtr, int flags);
#define Tcl_FindCommand_TCL_DECLARED 
extern Tcl_Command Tcl_FindCommand(Tcl_Interp *interp, const char *name,
    Tcl_Namespace *contextNsPtr, int flags);
#define Tcl_GetCommandFromObj_TCL_DECLARED 
extern Tcl_Command Tcl_GetCommandFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr);
#define Tcl_GetCommandFullName_TCL_DECLARED 
extern void Tcl_GetCommandFullName(Tcl_Interp *interp,
    Tcl_Command command, Tcl_Obj *objPtr);
#define Tcl_FSEvalFileEx_TCL_DECLARED 
extern int Tcl_FSEvalFileEx(Tcl_Interp *interp,
    Tcl_Obj *fileName, const char *encodingName);
#define Tcl_SetExitProc_TCL_DECLARED 
extern Tcl_ExitProc * Tcl_SetExitProc(Tcl_ExitProc *proc);
#define Tcl_LimitAddHandler_TCL_DECLARED 
extern void Tcl_LimitAddHandler(Tcl_Interp *interp, int type,
    Tcl_LimitHandlerProc *handlerProc,
    ClientData clientData,
    Tcl_LimitHandlerDeleteProc *deleteProc);
#define Tcl_LimitRemoveHandler_TCL_DECLARED 
extern void Tcl_LimitRemoveHandler(Tcl_Interp *interp, int type,
    Tcl_LimitHandlerProc *handlerProc,
    ClientData clientData);
#define Tcl_LimitReady_TCL_DECLARED 
extern int Tcl_LimitReady(Tcl_Interp *interp);
#define Tcl_LimitCheck_TCL_DECLARED 
extern int Tcl_LimitCheck(Tcl_Interp *interp);
#define Tcl_LimitExceeded_TCL_DECLARED 
extern int Tcl_LimitExceeded(Tcl_Interp *interp);
#define Tcl_LimitSetCommands_TCL_DECLARED 
extern void Tcl_LimitSetCommands(Tcl_Interp *interp,
    int commandLimit);
#define Tcl_LimitSetTime_TCL_DECLARED 
extern void Tcl_LimitSetTime(Tcl_Interp *interp,
    Tcl_Time *timeLimitPtr);
#define Tcl_LimitSetGranularity_TCL_DECLARED 
extern void Tcl_LimitSetGranularity(Tcl_Interp *interp, int type,
    int granularity);
#define Tcl_LimitTypeEnabled_TCL_DECLARED 
extern int Tcl_LimitTypeEnabled(Tcl_Interp *interp, int type);
#define Tcl_LimitTypeExceeded_TCL_DECLARED 
extern int Tcl_LimitTypeExceeded(Tcl_Interp *interp, int type);
#define Tcl_LimitTypeSet_TCL_DECLARED 
extern void Tcl_LimitTypeSet(Tcl_Interp *interp, int type);
#define Tcl_LimitTypeReset_TCL_DECLARED 
extern void Tcl_LimitTypeReset(Tcl_Interp *interp, int type);
#define Tcl_LimitGetCommands_TCL_DECLARED 
extern int Tcl_LimitGetCommands(Tcl_Interp *interp);
#define Tcl_LimitGetTime_TCL_DECLARED 
extern void Tcl_LimitGetTime(Tcl_Interp *interp,
    Tcl_Time *timeLimitPtr);
#define Tcl_LimitGetGranularity_TCL_DECLARED 
extern int Tcl_LimitGetGranularity(Tcl_Interp *interp, int type);
#define Tcl_SaveInterpState_TCL_DECLARED 
extern Tcl_InterpState Tcl_SaveInterpState(Tcl_Interp *interp, int status);
#define Tcl_RestoreInterpState_TCL_DECLARED 
extern int Tcl_RestoreInterpState(Tcl_Interp *interp,
    Tcl_InterpState state);
#define Tcl_DiscardInterpState_TCL_DECLARED 
extern void Tcl_DiscardInterpState(Tcl_InterpState state);
#define Tcl_SetReturnOptions_TCL_DECLARED 
extern int Tcl_SetReturnOptions(Tcl_Interp *interp,
    Tcl_Obj *options);
#define Tcl_GetReturnOptions_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetReturnOptions(Tcl_Interp *interp, int result);
#define Tcl_IsEnsemble_TCL_DECLARED 
extern int Tcl_IsEnsemble(Tcl_Command token);
#define Tcl_CreateEnsemble_TCL_DECLARED 
extern Tcl_Command Tcl_CreateEnsemble(Tcl_Interp *interp,
    const char *name,
    Tcl_Namespace *namespacePtr, int flags);
#define Tcl_FindEnsemble_TCL_DECLARED 
extern Tcl_Command Tcl_FindEnsemble(Tcl_Interp *interp,
    Tcl_Obj *cmdNameObj, int flags);
#define Tcl_SetEnsembleSubcommandList_TCL_DECLARED 
extern int Tcl_SetEnsembleSubcommandList(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj *subcmdList);
#define Tcl_SetEnsembleMappingDict_TCL_DECLARED 
extern int Tcl_SetEnsembleMappingDict(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj *mapDict);
#define Tcl_SetEnsembleUnknownHandler_TCL_DECLARED 
extern int Tcl_SetEnsembleUnknownHandler(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj *unknownList);
#define Tcl_SetEnsembleFlags_TCL_DECLARED 
extern int Tcl_SetEnsembleFlags(Tcl_Interp *interp,
    Tcl_Command token, int flags);
#define Tcl_GetEnsembleSubcommandList_TCL_DECLARED 
extern int Tcl_GetEnsembleSubcommandList(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj **subcmdListPtr);
#define Tcl_GetEnsembleMappingDict_TCL_DECLARED 
extern int Tcl_GetEnsembleMappingDict(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj **mapDictPtr);
#define Tcl_GetEnsembleUnknownHandler_TCL_DECLARED 
extern int Tcl_GetEnsembleUnknownHandler(Tcl_Interp *interp,
    Tcl_Command token, Tcl_Obj **unknownListPtr);
#define Tcl_GetEnsembleFlags_TCL_DECLARED 
extern int Tcl_GetEnsembleFlags(Tcl_Interp *interp,
    Tcl_Command token, int *flagsPtr);
#define Tcl_GetEnsembleNamespace_TCL_DECLARED 
extern int Tcl_GetEnsembleNamespace(Tcl_Interp *interp,
    Tcl_Command token,
    Tcl_Namespace **namespacePtrPtr);
#define Tcl_SetTimeProc_TCL_DECLARED 
extern void Tcl_SetTimeProc(Tcl_GetTimeProc *getProc,
    Tcl_ScaleTimeProc *scaleProc,
    ClientData clientData);
#define Tcl_QueryTimeProc_TCL_DECLARED 
extern void Tcl_QueryTimeProc(Tcl_GetTimeProc **getProc,
    Tcl_ScaleTimeProc **scaleProc,
    ClientData *clientData);
#define Tcl_ChannelThreadActionProc_TCL_DECLARED 
extern Tcl_DriverThreadActionProc * Tcl_ChannelThreadActionProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_NewBignumObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_NewBignumObj(mp_int *value);
#define Tcl_DbNewBignumObj_TCL_DECLARED 
extern Tcl_Obj * Tcl_DbNewBignumObj(mp_int *value, const char *file,
    int line);
#define Tcl_SetBignumObj_TCL_DECLARED 
extern void Tcl_SetBignumObj(Tcl_Obj *obj, mp_int *value);
#define Tcl_GetBignumFromObj_TCL_DECLARED 
extern int Tcl_GetBignumFromObj(Tcl_Interp *interp,
    Tcl_Obj *obj, mp_int *value);
#define Tcl_TakeBignumFromObj_TCL_DECLARED 
extern int Tcl_TakeBignumFromObj(Tcl_Interp *interp,
    Tcl_Obj *obj, mp_int *value);
#define Tcl_TruncateChannel_TCL_DECLARED 
extern int Tcl_TruncateChannel(Tcl_Channel chan,
    Tcl_WideInt length);
#define Tcl_ChannelTruncateProc_TCL_DECLARED 
extern Tcl_DriverTruncateProc * Tcl_ChannelTruncateProc(
    const Tcl_ChannelType *chanTypePtr);
#define Tcl_SetChannelErrorInterp_TCL_DECLARED 
extern void Tcl_SetChannelErrorInterp(Tcl_Interp *interp,
    Tcl_Obj *msg);
#define Tcl_GetChannelErrorInterp_TCL_DECLARED 
extern void Tcl_GetChannelErrorInterp(Tcl_Interp *interp,
    Tcl_Obj **msg);
#define Tcl_SetChannelError_TCL_DECLARED 
extern void Tcl_SetChannelError(Tcl_Channel chan, Tcl_Obj *msg);
#define Tcl_GetChannelError_TCL_DECLARED 
extern void Tcl_GetChannelError(Tcl_Channel chan, Tcl_Obj **msg);
#define Tcl_InitBignumFromDouble_TCL_DECLARED 
extern int Tcl_InitBignumFromDouble(Tcl_Interp *interp,
    double initval, mp_int *toInit);
#define Tcl_GetNamespaceUnknownHandler_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetNamespaceUnknownHandler(Tcl_Interp *interp,
    Tcl_Namespace *nsPtr);
#define Tcl_SetNamespaceUnknownHandler_TCL_DECLARED 
extern int Tcl_SetNamespaceUnknownHandler(Tcl_Interp *interp,
    Tcl_Namespace *nsPtr, Tcl_Obj *handlerPtr);
#define Tcl_GetEncodingFromObj_TCL_DECLARED 
extern int Tcl_GetEncodingFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, Tcl_Encoding *encodingPtr);
#define Tcl_GetEncodingSearchPath_TCL_DECLARED 
extern Tcl_Obj * Tcl_GetEncodingSearchPath(void);
#define Tcl_SetEncodingSearchPath_TCL_DECLARED 
extern int Tcl_SetEncodingSearchPath(Tcl_Obj *searchPath);
#define Tcl_GetEncodingNameFromEnvironment_TCL_DECLARED 
extern const char * Tcl_GetEncodingNameFromEnvironment(
    Tcl_DString *bufPtr);
#define Tcl_PkgRequireProc_TCL_DECLARED 
extern int Tcl_PkgRequireProc(Tcl_Interp *interp,
    const char *name, int objc,
    Tcl_Obj *const objv[],
    ClientData *clientDataPtr);
#define Tcl_AppendObjToErrorInfo_TCL_DECLARED 
extern void Tcl_AppendObjToErrorInfo(Tcl_Interp *interp,
    Tcl_Obj *objPtr);
#define Tcl_AppendLimitedToObj_TCL_DECLARED 
extern void Tcl_AppendLimitedToObj(Tcl_Obj *objPtr,
    const char *bytes, int length, int limit,
    const char *ellipsis);
#define Tcl_Format_TCL_DECLARED 
extern Tcl_Obj * Tcl_Format(Tcl_Interp *interp, const char *format,
    int objc, Tcl_Obj *const objv[]);
#define Tcl_AppendFormatToObj_TCL_DECLARED 
extern int Tcl_AppendFormatToObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, const char *format,
    int objc, Tcl_Obj *const objv[]);
#define Tcl_ObjPrintf_TCL_DECLARED 
extern Tcl_Obj * Tcl_ObjPrintf(const char *format, ...);
#define Tcl_AppendPrintfToObj_TCL_DECLARED 
extern void Tcl_AppendPrintfToObj(Tcl_Obj *objPtr,
    const char *format, ...);
typedef struct TclStubHooks {
    struct TclPlatStubs *tclPlatStubs;
    struct TclIntStubs *tclIntStubs;
    struct TclIntPlatStubs *tclIntPlatStubs;
} TclStubHooks;
typedef struct TclStubs {
    int magic;
    struct TclStubHooks *hooks;
    int (*tcl_PkgProvideEx) (Tcl_Interp *interp, const char *name, const char *version, ClientData clientData);
    const char * (*tcl_PkgRequireEx) (Tcl_Interp *interp, const char *name, const char *version, int exact, ClientData *clientDataPtr);
    void (*tcl_Panic) (const char *format, ...);
    char * (*tcl_Alloc) (unsigned int size);
    void (*tcl_Free) (char *ptr);
    char * (*tcl_Realloc) (char *ptr, unsigned int size);
    char * (*tcl_DbCkalloc) (unsigned int size, const char *file, int line);
    int (*tcl_DbCkfree) (char *ptr, const char *file, int line);
    char * (*tcl_DbCkrealloc) (char *ptr, unsigned int size, const char *file, int line);
    void (*tcl_CreateFileHandler) (int fd, int mask, Tcl_FileProc *proc, ClientData clientData);
    void (*tcl_DeleteFileHandler) (int fd);
    void (*tcl_SetTimer) (Tcl_Time *timePtr);
    void (*tcl_Sleep) (int ms);
    int (*tcl_WaitForEvent) (Tcl_Time *timePtr);
    int (*tcl_AppendAllObjTypes) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    void (*tcl_AppendStringsToObj) (Tcl_Obj *objPtr, ...);
    void (*tcl_AppendToObj) (Tcl_Obj *objPtr, const char *bytes, int length);
    Tcl_Obj * (*tcl_ConcatObj) (int objc, Tcl_Obj *const objv[]);
    int (*tcl_ConvertToType) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tcl_ObjType *typePtr);
    void (*tcl_DbDecrRefCount) (Tcl_Obj *objPtr, const char *file, int line);
    void (*tcl_DbIncrRefCount) (Tcl_Obj *objPtr, const char *file, int line);
    int (*tcl_DbIsShared) (Tcl_Obj *objPtr, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewBooleanObj) (int boolValue, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewByteArrayObj) (const unsigned char *bytes, int length, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewDoubleObj) (double doubleValue, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewListObj) (int objc, Tcl_Obj *const *objv, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewLongObj) (long longValue, const char *file, int line);
    Tcl_Obj * (*tcl_DbNewObj) (const char *file, int line);
    Tcl_Obj * (*tcl_DbNewStringObj) (const char *bytes, int length, const char *file, int line);
    Tcl_Obj * (*tcl_DuplicateObj) (Tcl_Obj *objPtr);
    void (*tclFreeObj) (Tcl_Obj *objPtr);
    int (*tcl_GetBoolean) (Tcl_Interp *interp, const char *src, int *boolPtr);
    int (*tcl_GetBooleanFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, int *boolPtr);
    unsigned char * (*tcl_GetByteArrayFromObj) (Tcl_Obj *objPtr, int *lengthPtr);
    int (*tcl_GetDouble) (Tcl_Interp *interp, const char *src, double *doublePtr);
    int (*tcl_GetDoubleFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, double *doublePtr);
    int (*tcl_GetIndexFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, const char **tablePtr, const char *msg, int flags, int *indexPtr);
    int (*tcl_GetInt) (Tcl_Interp *interp, const char *src, int *intPtr);
    int (*tcl_GetIntFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, int *intPtr);
    int (*tcl_GetLongFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, long *longPtr);
    Tcl_ObjType * (*tcl_GetObjType) (const char *typeName);
    char * (*tcl_GetStringFromObj) (Tcl_Obj *objPtr, int *lengthPtr);
    void (*tcl_InvalidateStringRep) (Tcl_Obj *objPtr);
    int (*tcl_ListObjAppendList) (Tcl_Interp *interp, Tcl_Obj *listPtr, Tcl_Obj *elemListPtr);
    int (*tcl_ListObjAppendElement) (Tcl_Interp *interp, Tcl_Obj *listPtr, Tcl_Obj *objPtr);
    int (*tcl_ListObjGetElements) (Tcl_Interp *interp, Tcl_Obj *listPtr, int *objcPtr, Tcl_Obj ***objvPtr);
    int (*tcl_ListObjIndex) (Tcl_Interp *interp, Tcl_Obj *listPtr, int index, Tcl_Obj **objPtrPtr);
    int (*tcl_ListObjLength) (Tcl_Interp *interp, Tcl_Obj *listPtr, int *lengthPtr);
    int (*tcl_ListObjReplace) (Tcl_Interp *interp, Tcl_Obj *listPtr, int first, int count, int objc, Tcl_Obj *const objv[]);
    Tcl_Obj * (*tcl_NewBooleanObj) (int boolValue);
    Tcl_Obj * (*tcl_NewByteArrayObj) (const unsigned char *bytes, int length);
    Tcl_Obj * (*tcl_NewDoubleObj) (double doubleValue);
    Tcl_Obj * (*tcl_NewIntObj) (int intValue);
    Tcl_Obj * (*tcl_NewListObj) (int objc, Tcl_Obj *const objv[]);
    Tcl_Obj * (*tcl_NewLongObj) (long longValue);
    Tcl_Obj * (*tcl_NewObj) (void);
    Tcl_Obj * (*tcl_NewStringObj) (const char *bytes, int length);
    void (*tcl_SetBooleanObj) (Tcl_Obj *objPtr, int boolValue);
    unsigned char * (*tcl_SetByteArrayLength) (Tcl_Obj *objPtr, int length);
    void (*tcl_SetByteArrayObj) (Tcl_Obj *objPtr, const unsigned char *bytes, int length);
    void (*tcl_SetDoubleObj) (Tcl_Obj *objPtr, double doubleValue);
    void (*tcl_SetIntObj) (Tcl_Obj *objPtr, int intValue);
    void (*tcl_SetListObj) (Tcl_Obj *objPtr, int objc, Tcl_Obj *const objv[]);
    void (*tcl_SetLongObj) (Tcl_Obj *objPtr, long longValue);
    void (*tcl_SetObjLength) (Tcl_Obj *objPtr, int length);
    void (*tcl_SetStringObj) (Tcl_Obj *objPtr, const char *bytes, int length);
    void (*tcl_AddErrorInfo) (Tcl_Interp *interp, const char *message);
    void (*tcl_AddObjErrorInfo) (Tcl_Interp *interp, const char *message, int length);
    void (*tcl_AllowExceptions) (Tcl_Interp *interp);
    void (*tcl_AppendElement) (Tcl_Interp *interp, const char *element);
    void (*tcl_AppendResult) (Tcl_Interp *interp, ...);
    Tcl_AsyncHandler (*tcl_AsyncCreate) (Tcl_AsyncProc *proc, ClientData clientData);
    void (*tcl_AsyncDelete) (Tcl_AsyncHandler async);
    int (*tcl_AsyncInvoke) (Tcl_Interp *interp, int code);
    void (*tcl_AsyncMark) (Tcl_AsyncHandler async);
    int (*tcl_AsyncReady) (void);
    void (*tcl_BackgroundError) (Tcl_Interp *interp);
    char (*tcl_Backslash) (const char *src, int *readPtr);
    int (*tcl_BadChannelOption) (Tcl_Interp *interp, const char *optionName, const char *optionList);
    void (*tcl_CallWhenDeleted) (Tcl_Interp *interp, Tcl_InterpDeleteProc *proc, ClientData clientData);
    void (*tcl_CancelIdleCall) (Tcl_IdleProc *idleProc, ClientData clientData);
    int (*tcl_Close) (Tcl_Interp *interp, Tcl_Channel chan);
    int (*tcl_CommandComplete) (const char *cmd);
    char * (*tcl_Concat) (int argc, const char *const *argv);
    int (*tcl_ConvertElement) (const char *src, char *dst, int flags);
    int (*tcl_ConvertCountedElement) (const char *src, int length, char *dst, int flags);
    int (*tcl_CreateAlias) (Tcl_Interp *slave, const char *slaveCmd, Tcl_Interp *target, const char *targetCmd, int argc, const char *const *argv);
    int (*tcl_CreateAliasObj) (Tcl_Interp *slave, const char *slaveCmd, Tcl_Interp *target, const char *targetCmd, int objc, Tcl_Obj *const objv[]);
    Tcl_Channel (*tcl_CreateChannel) (Tcl_ChannelType *typePtr, const char *chanName, ClientData instanceData, int mask);
    void (*tcl_CreateChannelHandler) (Tcl_Channel chan, int mask, Tcl_ChannelProc *proc, ClientData clientData);
    void (*tcl_CreateCloseHandler) (Tcl_Channel chan, Tcl_CloseProc *proc, ClientData clientData);
    Tcl_Command (*tcl_CreateCommand) (Tcl_Interp *interp, const char *cmdName, Tcl_CmdProc *proc, ClientData clientData, Tcl_CmdDeleteProc *deleteProc);
    void (*tcl_CreateEventSource) (Tcl_EventSetupProc *setupProc, Tcl_EventCheckProc *checkProc, ClientData clientData);
    void (*tcl_CreateExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    Tcl_Interp * (*tcl_CreateInterp) (void);
    void (*tcl_CreateMathFunc) (Tcl_Interp *interp, const char *name, int numArgs, Tcl_ValueType *argTypes, Tcl_MathProc *proc, ClientData clientData);
    Tcl_Command (*tcl_CreateObjCommand) (Tcl_Interp *interp, const char *cmdName, Tcl_ObjCmdProc *proc, ClientData clientData, Tcl_CmdDeleteProc *deleteProc);
    Tcl_Interp * (*tcl_CreateSlave) (Tcl_Interp *interp, const char *slaveName, int isSafe);
    Tcl_TimerToken (*tcl_CreateTimerHandler) (int milliseconds, Tcl_TimerProc *proc, ClientData clientData);
    Tcl_Trace (*tcl_CreateTrace) (Tcl_Interp *interp, int level, Tcl_CmdTraceProc *proc, ClientData clientData);
    void (*tcl_DeleteAssocData) (Tcl_Interp *interp, const char *name);
    void (*tcl_DeleteChannelHandler) (Tcl_Channel chan, Tcl_ChannelProc *proc, ClientData clientData);
    void (*tcl_DeleteCloseHandler) (Tcl_Channel chan, Tcl_CloseProc *proc, ClientData clientData);
    int (*tcl_DeleteCommand) (Tcl_Interp *interp, const char *cmdName);
    int (*tcl_DeleteCommandFromToken) (Tcl_Interp *interp, Tcl_Command command);
    void (*tcl_DeleteEvents) (Tcl_EventDeleteProc *proc, ClientData clientData);
    void (*tcl_DeleteEventSource) (Tcl_EventSetupProc *setupProc, Tcl_EventCheckProc *checkProc, ClientData clientData);
    void (*tcl_DeleteExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    void (*tcl_DeleteHashEntry) (Tcl_HashEntry *entryPtr);
    void (*tcl_DeleteHashTable) (Tcl_HashTable *tablePtr);
    void (*tcl_DeleteInterp) (Tcl_Interp *interp);
    void (*tcl_DetachPids) (int numPids, Tcl_Pid *pidPtr);
    void (*tcl_DeleteTimerHandler) (Tcl_TimerToken token);
    void (*tcl_DeleteTrace) (Tcl_Interp *interp, Tcl_Trace trace);
    void (*tcl_DontCallWhenDeleted) (Tcl_Interp *interp, Tcl_InterpDeleteProc *proc, ClientData clientData);
    int (*tcl_DoOneEvent) (int flags);
    void (*tcl_DoWhenIdle) (Tcl_IdleProc *proc, ClientData clientData);
    char * (*tcl_DStringAppend) (Tcl_DString *dsPtr, const char *bytes, int length);
    char * (*tcl_DStringAppendElement) (Tcl_DString *dsPtr, const char *element);
    void (*tcl_DStringEndSublist) (Tcl_DString *dsPtr);
    void (*tcl_DStringFree) (Tcl_DString *dsPtr);
    void (*tcl_DStringGetResult) (Tcl_Interp *interp, Tcl_DString *dsPtr);
    void (*tcl_DStringInit) (Tcl_DString *dsPtr);
    void (*tcl_DStringResult) (Tcl_Interp *interp, Tcl_DString *dsPtr);
    void (*tcl_DStringSetLength) (Tcl_DString *dsPtr, int length);
    void (*tcl_DStringStartSublist) (Tcl_DString *dsPtr);
    int (*tcl_Eof) (Tcl_Channel chan);
    const char * (*tcl_ErrnoId) (void);
    const char * (*tcl_ErrnoMsg) (int err);
    int (*tcl_Eval) (Tcl_Interp *interp, const char *script);
    int (*tcl_EvalFile) (Tcl_Interp *interp, const char *fileName);
    int (*tcl_EvalObj) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    void (*tcl_EventuallyFree) (ClientData clientData, Tcl_FreeProc *freeProc);
    void (*tcl_Exit) (int status);
    int (*tcl_ExposeCommand) (Tcl_Interp *interp, const char *hiddenCmdToken, const char *cmdName);
    int (*tcl_ExprBoolean) (Tcl_Interp *interp, const char *expr, int *ptr);
    int (*tcl_ExprBooleanObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, int *ptr);
    int (*tcl_ExprDouble) (Tcl_Interp *interp, const char *expr, double *ptr);
    int (*tcl_ExprDoubleObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, double *ptr);
    int (*tcl_ExprLong) (Tcl_Interp *interp, const char *expr, long *ptr);
    int (*tcl_ExprLongObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, long *ptr);
    int (*tcl_ExprObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tcl_Obj **resultPtrPtr);
    int (*tcl_ExprString) (Tcl_Interp *interp, const char *expr);
    void (*tcl_Finalize) (void);
    void (*tcl_FindExecutable) (const char *argv0);
    Tcl_HashEntry * (*tcl_FirstHashEntry) (Tcl_HashTable *tablePtr, Tcl_HashSearch *searchPtr);
    int (*tcl_Flush) (Tcl_Channel chan);
    void (*tcl_FreeResult) (Tcl_Interp *interp);
    int (*tcl_GetAlias) (Tcl_Interp *interp, const char *slaveCmd, Tcl_Interp **targetInterpPtr, const char **targetCmdPtr, int *argcPtr, const char ***argvPtr);
    int (*tcl_GetAliasObj) (Tcl_Interp *interp, const char *slaveCmd, Tcl_Interp **targetInterpPtr, const char **targetCmdPtr, int *objcPtr, Tcl_Obj ***objv);
    ClientData (*tcl_GetAssocData) (Tcl_Interp *interp, const char *name, Tcl_InterpDeleteProc **procPtr);
    Tcl_Channel (*tcl_GetChannel) (Tcl_Interp *interp, const char *chanName, int *modePtr);
    int (*tcl_GetChannelBufferSize) (Tcl_Channel chan);
    int (*tcl_GetChannelHandle) (Tcl_Channel chan, int direction, ClientData *handlePtr);
    ClientData (*tcl_GetChannelInstanceData) (Tcl_Channel chan);
    int (*tcl_GetChannelMode) (Tcl_Channel chan);
    const char * (*tcl_GetChannelName) (Tcl_Channel chan);
    int (*tcl_GetChannelOption) (Tcl_Interp *interp, Tcl_Channel chan, const char *optionName, Tcl_DString *dsPtr);
    Tcl_ChannelType * (*tcl_GetChannelType) (Tcl_Channel chan);
    int (*tcl_GetCommandInfo) (Tcl_Interp *interp, const char *cmdName, Tcl_CmdInfo *infoPtr);
    const char * (*tcl_GetCommandName) (Tcl_Interp *interp, Tcl_Command command);
    int (*tcl_GetErrno) (void);
    const char * (*tcl_GetHostName) (void);
    int (*tcl_GetInterpPath) (Tcl_Interp *askInterp, Tcl_Interp *slaveInterp);
    Tcl_Interp * (*tcl_GetMaster) (Tcl_Interp *interp);
    const char * (*tcl_GetNameOfExecutable) (void);
    Tcl_Obj * (*tcl_GetObjResult) (Tcl_Interp *interp);
    int (*tcl_GetOpenFile) (Tcl_Interp *interp, const char *chanID, int forWriting, int checkUsage, ClientData *filePtr);
    Tcl_PathType (*tcl_GetPathType) (const char *path);
    int (*tcl_Gets) (Tcl_Channel chan, Tcl_DString *dsPtr);
    int (*tcl_GetsObj) (Tcl_Channel chan, Tcl_Obj *objPtr);
    int (*tcl_GetServiceMode) (void);
    Tcl_Interp * (*tcl_GetSlave) (Tcl_Interp *interp, const char *slaveName);
    Tcl_Channel (*tcl_GetStdChannel) (int type);
    const char * (*tcl_GetStringResult) (Tcl_Interp *interp);
    const char * (*tcl_GetVar) (Tcl_Interp *interp, const char *varName, int flags);
    const char * (*tcl_GetVar2) (Tcl_Interp *interp, const char *part1, const char *part2, int flags);
    int (*tcl_GlobalEval) (Tcl_Interp *interp, const char *command);
    int (*tcl_GlobalEvalObj) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    int (*tcl_HideCommand) (Tcl_Interp *interp, const char *cmdName, const char *hiddenCmdToken);
    int (*tcl_Init) (Tcl_Interp *interp);
    void (*tcl_InitHashTable) (Tcl_HashTable *tablePtr, int keyType);
    int (*tcl_InputBlocked) (Tcl_Channel chan);
    int (*tcl_InputBuffered) (Tcl_Channel chan);
    int (*tcl_InterpDeleted) (Tcl_Interp *interp);
    int (*tcl_IsSafe) (Tcl_Interp *interp);
    char * (*tcl_JoinPath) (int argc, const char *const *argv, Tcl_DString *resultPtr);
    int (*tcl_LinkVar) (Tcl_Interp *interp, const char *varName, char *addr, int type);
    void *reserved188;
    Tcl_Channel (*tcl_MakeFileChannel) (ClientData handle, int mode);
    int (*tcl_MakeSafe) (Tcl_Interp *interp);
    Tcl_Channel (*tcl_MakeTcpClientChannel) (ClientData tcpSocket);
    char * (*tcl_Merge) (int argc, const char *const *argv);
    Tcl_HashEntry * (*tcl_NextHashEntry) (Tcl_HashSearch *searchPtr);
    void (*tcl_NotifyChannel) (Tcl_Channel channel, int mask);
    Tcl_Obj * (*tcl_ObjGetVar2) (Tcl_Interp *interp, Tcl_Obj *part1Ptr, Tcl_Obj *part2Ptr, int flags);
    Tcl_Obj * (*tcl_ObjSetVar2) (Tcl_Interp *interp, Tcl_Obj *part1Ptr, Tcl_Obj *part2Ptr, Tcl_Obj *newValuePtr, int flags);
    Tcl_Channel (*tcl_OpenCommandChannel) (Tcl_Interp *interp, int argc, const char **argv, int flags);
    Tcl_Channel (*tcl_OpenFileChannel) (Tcl_Interp *interp, const char *fileName, const char *modeString, int permissions);
    Tcl_Channel (*tcl_OpenTcpClient) (Tcl_Interp *interp, int port, const char *address, const char *myaddr, int myport, int async);
    Tcl_Channel (*tcl_OpenTcpServer) (Tcl_Interp *interp, int port, const char *host, Tcl_TcpAcceptProc *acceptProc, ClientData callbackData);
    void (*tcl_Preserve) (ClientData data);
    void (*tcl_PrintDouble) (Tcl_Interp *interp, double value, char *dst);
    int (*tcl_PutEnv) (const char *assignment);
    const char * (*tcl_PosixError) (Tcl_Interp *interp);
    void (*tcl_QueueEvent) (Tcl_Event *evPtr, Tcl_QueuePosition position);
    int (*tcl_Read) (Tcl_Channel chan, char *bufPtr, int toRead);
    void (*tcl_ReapDetachedProcs) (void);
    int (*tcl_RecordAndEval) (Tcl_Interp *interp, const char *cmd, int flags);
    int (*tcl_RecordAndEvalObj) (Tcl_Interp *interp, Tcl_Obj *cmdPtr, int flags);
    void (*tcl_RegisterChannel) (Tcl_Interp *interp, Tcl_Channel chan);
    void (*tcl_RegisterObjType) (Tcl_ObjType *typePtr);
    Tcl_RegExp (*tcl_RegExpCompile) (Tcl_Interp *interp, const char *pattern);
    int (*tcl_RegExpExec) (Tcl_Interp *interp, Tcl_RegExp regexp, const char *text, const char *start);
    int (*tcl_RegExpMatch) (Tcl_Interp *interp, const char *text, const char *pattern);
    void (*tcl_RegExpRange) (Tcl_RegExp regexp, int index, const char **startPtr, const char **endPtr);
    void (*tcl_Release) (ClientData clientData);
    void (*tcl_ResetResult) (Tcl_Interp *interp);
    int (*tcl_ScanElement) (const char *str, int *flagPtr);
    int (*tcl_ScanCountedElement) (const char *str, int length, int *flagPtr);
    int (*tcl_SeekOld) (Tcl_Channel chan, int offset, int mode);
    int (*tcl_ServiceAll) (void);
    int (*tcl_ServiceEvent) (int flags);
    void (*tcl_SetAssocData) (Tcl_Interp *interp, const char *name, Tcl_InterpDeleteProc *proc, ClientData clientData);
    void (*tcl_SetChannelBufferSize) (Tcl_Channel chan, int sz);
    int (*tcl_SetChannelOption) (Tcl_Interp *interp, Tcl_Channel chan, const char *optionName, const char *newValue);
    int (*tcl_SetCommandInfo) (Tcl_Interp *interp, const char *cmdName, const Tcl_CmdInfo *infoPtr);
    void (*tcl_SetErrno) (int err);
    void (*tcl_SetErrorCode) (Tcl_Interp *interp, ...);
    void (*tcl_SetMaxBlockTime) (Tcl_Time *timePtr);
    void (*tcl_SetPanicProc) (Tcl_PanicProc *panicProc);
    int (*tcl_SetRecursionLimit) (Tcl_Interp *interp, int depth);
    void (*tcl_SetResult) (Tcl_Interp *interp, char *result, Tcl_FreeProc *freeProc);
    int (*tcl_SetServiceMode) (int mode);
    void (*tcl_SetObjErrorCode) (Tcl_Interp *interp, Tcl_Obj *errorObjPtr);
    void (*tcl_SetObjResult) (Tcl_Interp *interp, Tcl_Obj *resultObjPtr);
    void (*tcl_SetStdChannel) (Tcl_Channel channel, int type);
    const char * (*tcl_SetVar) (Tcl_Interp *interp, const char *varName, const char *newValue, int flags);
    const char * (*tcl_SetVar2) (Tcl_Interp *interp, const char *part1, const char *part2, const char *newValue, int flags);
    const char * (*tcl_SignalId) (int sig);
    const char * (*tcl_SignalMsg) (int sig);
    void (*tcl_SourceRCFile) (Tcl_Interp *interp);
    int (*tcl_SplitList) (Tcl_Interp *interp, const char *listStr, int *argcPtr, const char ***argvPtr);
    void (*tcl_SplitPath) (const char *path, int *argcPtr, const char ***argvPtr);
    void (*tcl_StaticPackage) (Tcl_Interp *interp, const char *pkgName, Tcl_PackageInitProc *initProc, Tcl_PackageInitProc *safeInitProc);
    int (*tcl_StringMatch) (const char *str, const char *pattern);
    int (*tcl_TellOld) (Tcl_Channel chan);
    int (*tcl_TraceVar) (Tcl_Interp *interp, const char *varName, int flags, Tcl_VarTraceProc *proc, ClientData clientData);
    int (*tcl_TraceVar2) (Tcl_Interp *interp, const char *part1, const char *part2, int flags, Tcl_VarTraceProc *proc, ClientData clientData);
    char * (*tcl_TranslateFileName) (Tcl_Interp *interp, const char *name, Tcl_DString *bufferPtr);
    int (*tcl_Ungets) (Tcl_Channel chan, const char *str, int len, int atHead);
    void (*tcl_UnlinkVar) (Tcl_Interp *interp, const char *varName);
    int (*tcl_UnregisterChannel) (Tcl_Interp *interp, Tcl_Channel chan);
    int (*tcl_UnsetVar) (Tcl_Interp *interp, const char *varName, int flags);
    int (*tcl_UnsetVar2) (Tcl_Interp *interp, const char *part1, const char *part2, int flags);
    void (*tcl_UntraceVar) (Tcl_Interp *interp, const char *varName, int flags, Tcl_VarTraceProc *proc, ClientData clientData);
    void (*tcl_UntraceVar2) (Tcl_Interp *interp, const char *part1, const char *part2, int flags, Tcl_VarTraceProc *proc, ClientData clientData);
    void (*tcl_UpdateLinkedVar) (Tcl_Interp *interp, const char *varName);
    int (*tcl_UpVar) (Tcl_Interp *interp, const char *frameName, const char *varName, const char *localName, int flags);
    int (*tcl_UpVar2) (Tcl_Interp *interp, const char *frameName, const char *part1, const char *part2, const char *localName, int flags);
    int (*tcl_VarEval) (Tcl_Interp *interp, ...);
    ClientData (*tcl_VarTraceInfo) (Tcl_Interp *interp, const char *varName, int flags, Tcl_VarTraceProc *procPtr, ClientData prevClientData);
    ClientData (*tcl_VarTraceInfo2) (Tcl_Interp *interp, const char *part1, const char *part2, int flags, Tcl_VarTraceProc *procPtr, ClientData prevClientData);
    int (*tcl_Write) (Tcl_Channel chan, const char *s, int slen);
    void (*tcl_WrongNumArgs) (Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], const char *message);
    int (*tcl_DumpActiveMemory) (const char *fileName);
    void (*tcl_ValidateAllMemory) (const char *file, int line);
    void (*tcl_AppendResultVA) (Tcl_Interp *interp, va_list argList);
    void (*tcl_AppendStringsToObjVA) (Tcl_Obj *objPtr, va_list argList);
    char * (*tcl_HashStats) (Tcl_HashTable *tablePtr);
    const char * (*tcl_ParseVar) (Tcl_Interp *interp, const char *start, const char **termPtr);
    const char * (*tcl_PkgPresent) (Tcl_Interp *interp, const char *name, const char *version, int exact);
    const char * (*tcl_PkgPresentEx) (Tcl_Interp *interp, const char *name, const char *version, int exact, ClientData *clientDataPtr);
    int (*tcl_PkgProvide) (Tcl_Interp *interp, const char *name, const char *version);
    const char * (*tcl_PkgRequire) (Tcl_Interp *interp, const char *name, const char *version, int exact);
    void (*tcl_SetErrorCodeVA) (Tcl_Interp *interp, va_list argList);
    int (*tcl_VarEvalVA) (Tcl_Interp *interp, va_list argList);
    Tcl_Pid (*tcl_WaitPid) (Tcl_Pid pid, int *statPtr, int options);
    void (*tcl_PanicVA) (const char *format, va_list argList);
    void (*tcl_GetVersion) (int *major, int *minor, int *patchLevel, int *type);
    void (*tcl_InitMemory) (Tcl_Interp *interp);
    Tcl_Channel (*tcl_StackChannel) (Tcl_Interp *interp, Tcl_ChannelType *typePtr, ClientData instanceData, int mask, Tcl_Channel prevChan);
    int (*tcl_UnstackChannel) (Tcl_Interp *interp, Tcl_Channel chan);
    Tcl_Channel (*tcl_GetStackedChannel) (Tcl_Channel chan);
    void (*tcl_SetMainLoop) (Tcl_MainLoopProc *proc);
    void *reserved285;
    void (*tcl_AppendObjToObj) (Tcl_Obj *objPtr, Tcl_Obj *appendObjPtr);
    Tcl_Encoding (*tcl_CreateEncoding) (const Tcl_EncodingType *typePtr);
    void (*tcl_CreateThreadExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    void (*tcl_DeleteThreadExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    void (*tcl_DiscardResult) (Tcl_SavedResult *statePtr);
    int (*tcl_EvalEx) (Tcl_Interp *interp, const char *script, int numBytes, int flags);
    int (*tcl_EvalObjv) (Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int flags);
    int (*tcl_EvalObjEx) (Tcl_Interp *interp, Tcl_Obj *objPtr, int flags);
    void (*tcl_ExitThread) (int status);
    int (*tcl_ExternalToUtf) (Tcl_Interp *interp, Tcl_Encoding encoding, const char *src, int srcLen, int flags, Tcl_EncodingState *statePtr, char *dst, int dstLen, int *srcReadPtr, int *dstWrotePtr, int *dstCharsPtr);
    char * (*tcl_ExternalToUtfDString) (Tcl_Encoding encoding, const char *src, int srcLen, Tcl_DString *dsPtr);
    void (*tcl_FinalizeThread) (void);
    void (*tcl_FinalizeNotifier) (ClientData clientData);
    void (*tcl_FreeEncoding) (Tcl_Encoding encoding);
    Tcl_ThreadId (*tcl_GetCurrentThread) (void);
    Tcl_Encoding (*tcl_GetEncoding) (Tcl_Interp *interp, const char *name);
    const char * (*tcl_GetEncodingName) (Tcl_Encoding encoding);
    void (*tcl_GetEncodingNames) (Tcl_Interp *interp);
    int (*tcl_GetIndexFromObjStruct) (Tcl_Interp *interp, Tcl_Obj *objPtr, const void *tablePtr, int offset, const char *msg, int flags, int *indexPtr);
    void * (*tcl_GetThreadData) (Tcl_ThreadDataKey *keyPtr, int size);
    Tcl_Obj * (*tcl_GetVar2Ex) (Tcl_Interp *interp, const char *part1, const char *part2, int flags);
    ClientData (*tcl_InitNotifier) (void);
    void (*tcl_MutexLock) (Tcl_Mutex *mutexPtr);
    void (*tcl_MutexUnlock) (Tcl_Mutex *mutexPtr);
    void (*tcl_ConditionNotify) (Tcl_Condition *condPtr);
    void (*tcl_ConditionWait) (Tcl_Condition *condPtr, Tcl_Mutex *mutexPtr, Tcl_Time *timePtr);
    int (*tcl_NumUtfChars) (const char *src, int length);
    int (*tcl_ReadChars) (Tcl_Channel channel, Tcl_Obj *objPtr, int charsToRead, int appendFlag);
    void (*tcl_RestoreResult) (Tcl_Interp *interp, Tcl_SavedResult *statePtr);
    void (*tcl_SaveResult) (Tcl_Interp *interp, Tcl_SavedResult *statePtr);
    int (*tcl_SetSystemEncoding) (Tcl_Interp *interp, const char *name);
    Tcl_Obj * (*tcl_SetVar2Ex) (Tcl_Interp *interp, const char *part1, const char *part2, Tcl_Obj *newValuePtr, int flags);
    void (*tcl_ThreadAlert) (Tcl_ThreadId threadId);
    void (*tcl_ThreadQueueEvent) (Tcl_ThreadId threadId, Tcl_Event *evPtr, Tcl_QueuePosition position);
    Tcl_UniChar (*tcl_UniCharAtIndex) (const char *src, int index);
    Tcl_UniChar (*tcl_UniCharToLower) (int ch);
    Tcl_UniChar (*tcl_UniCharToTitle) (int ch);
    Tcl_UniChar (*tcl_UniCharToUpper) (int ch);
    int (*tcl_UniCharToUtf) (int ch, char *buf);
    const char * (*tcl_UtfAtIndex) (const char *src, int index);
    int (*tcl_UtfCharComplete) (const char *src, int length);
    int (*tcl_UtfBackslash) (const char *src, int *readPtr, char *dst);
    const char * (*tcl_UtfFindFirst) (const char *src, int ch);
    const char * (*tcl_UtfFindLast) (const char *src, int ch);
    const char * (*tcl_UtfNext) (const char *src);
    const char * (*tcl_UtfPrev) (const char *src, const char *start);
    int (*tcl_UtfToExternal) (Tcl_Interp *interp, Tcl_Encoding encoding, const char *src, int srcLen, int flags, Tcl_EncodingState *statePtr, char *dst, int dstLen, int *srcReadPtr, int *dstWrotePtr, int *dstCharsPtr);
    char * (*tcl_UtfToExternalDString) (Tcl_Encoding encoding, const char *src, int srcLen, Tcl_DString *dsPtr);
    int (*tcl_UtfToLower) (char *src);
    int (*tcl_UtfToTitle) (char *src);
    int (*tcl_UtfToUniChar) (const char *src, Tcl_UniChar *chPtr);
    int (*tcl_UtfToUpper) (char *src);
    int (*tcl_WriteChars) (Tcl_Channel chan, const char *src, int srcLen);
    int (*tcl_WriteObj) (Tcl_Channel chan, Tcl_Obj *objPtr);
    char * (*tcl_GetString) (Tcl_Obj *objPtr);
    const char * (*tcl_GetDefaultEncodingDir) (void);
    void (*tcl_SetDefaultEncodingDir) (const char *path);
    void (*tcl_AlertNotifier) (ClientData clientData);
    void (*tcl_ServiceModeHook) (int mode);
    int (*tcl_UniCharIsAlnum) (int ch);
    int (*tcl_UniCharIsAlpha) (int ch);
    int (*tcl_UniCharIsDigit) (int ch);
    int (*tcl_UniCharIsLower) (int ch);
    int (*tcl_UniCharIsSpace) (int ch);
    int (*tcl_UniCharIsUpper) (int ch);
    int (*tcl_UniCharIsWordChar) (int ch);
    int (*tcl_UniCharLen) (const Tcl_UniChar *uniStr);
    int (*tcl_UniCharNcmp) (const Tcl_UniChar *ucs, const Tcl_UniChar *uct, unsigned long numChars);
    char * (*tcl_UniCharToUtfDString) (const Tcl_UniChar *uniStr, int uniLength, Tcl_DString *dsPtr);
    Tcl_UniChar * (*tcl_UtfToUniCharDString) (const char *src, int length, Tcl_DString *dsPtr);
    Tcl_RegExp (*tcl_GetRegExpFromObj) (Tcl_Interp *interp, Tcl_Obj *patObj, int flags);
    Tcl_Obj * (*tcl_EvalTokens) (Tcl_Interp *interp, Tcl_Token *tokenPtr, int count);
    void (*tcl_FreeParse) (Tcl_Parse *parsePtr);
    void (*tcl_LogCommandInfo) (Tcl_Interp *interp, const char *script, const char *command, int length);
    int (*tcl_ParseBraces) (Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *parsePtr, int append, const char **termPtr);
    int (*tcl_ParseCommand) (Tcl_Interp *interp, const char *start, int numBytes, int nested, Tcl_Parse *parsePtr);
    int (*tcl_ParseExpr) (Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *parsePtr);
    int (*tcl_ParseQuotedString) (Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *parsePtr, int append, const char **termPtr);
    int (*tcl_ParseVarName) (Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *parsePtr, int append);
    char * (*tcl_GetCwd) (Tcl_Interp *interp, Tcl_DString *cwdPtr);
    int (*tcl_Chdir) (const char *dirName);
    int (*tcl_Access) (const char *path, int mode);
    int (*tcl_Stat) (const char *path, struct stat *bufPtr);
    int (*tcl_UtfNcmp) (const char *s1, const char *s2, unsigned long n);
    int (*tcl_UtfNcasecmp) (const char *s1, const char *s2, unsigned long n);
    int (*tcl_StringCaseMatch) (const char *str, const char *pattern, int nocase);
    int (*tcl_UniCharIsControl) (int ch);
    int (*tcl_UniCharIsGraph) (int ch);
    int (*tcl_UniCharIsPrint) (int ch);
    int (*tcl_UniCharIsPunct) (int ch);
    int (*tcl_RegExpExecObj) (Tcl_Interp *interp, Tcl_RegExp regexp, Tcl_Obj *textObj, int offset, int nmatches, int flags);
    void (*tcl_RegExpGetInfo) (Tcl_RegExp regexp, Tcl_RegExpInfo *infoPtr);
    Tcl_Obj * (*tcl_NewUnicodeObj) (const Tcl_UniChar *unicode, int numChars);
    void (*tcl_SetUnicodeObj) (Tcl_Obj *objPtr, const Tcl_UniChar *unicode, int numChars);
    int (*tcl_GetCharLength) (Tcl_Obj *objPtr);
    Tcl_UniChar (*tcl_GetUniChar) (Tcl_Obj *objPtr, int index);
    Tcl_UniChar * (*tcl_GetUnicode) (Tcl_Obj *objPtr);
    Tcl_Obj * (*tcl_GetRange) (Tcl_Obj *objPtr, int first, int last);
    void (*tcl_AppendUnicodeToObj) (Tcl_Obj *objPtr, const Tcl_UniChar *unicode, int length);
    int (*tcl_RegExpMatchObj) (Tcl_Interp *interp, Tcl_Obj *textObj, Tcl_Obj *patternObj);
    void (*tcl_SetNotifier) (Tcl_NotifierProcs *notifierProcPtr);
    Tcl_Mutex * (*tcl_GetAllocMutex) (void);
    int (*tcl_GetChannelNames) (Tcl_Interp *interp);
    int (*tcl_GetChannelNamesEx) (Tcl_Interp *interp, const char *pattern);
    int (*tcl_ProcObjCmd) (ClientData clientData, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
    void (*tcl_ConditionFinalize) (Tcl_Condition *condPtr);
    void (*tcl_MutexFinalize) (Tcl_Mutex *mutex);
    int (*tcl_CreateThread) (Tcl_ThreadId *idPtr, Tcl_ThreadCreateProc proc, ClientData clientData, int stackSize, int flags);
    int (*tcl_ReadRaw) (Tcl_Channel chan, char *dst, int bytesToRead);
    int (*tcl_WriteRaw) (Tcl_Channel chan, const char *src, int srcLen);
    Tcl_Channel (*tcl_GetTopChannel) (Tcl_Channel chan);
    int (*tcl_ChannelBuffered) (Tcl_Channel chan);
    const char * (*tcl_ChannelName) (const Tcl_ChannelType *chanTypePtr);
    Tcl_ChannelTypeVersion (*tcl_ChannelVersion) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverBlockModeProc * (*tcl_ChannelBlockModeProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverCloseProc * (*tcl_ChannelCloseProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverClose2Proc * (*tcl_ChannelClose2Proc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverInputProc * (*tcl_ChannelInputProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverOutputProc * (*tcl_ChannelOutputProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverSeekProc * (*tcl_ChannelSeekProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverSetOptionProc * (*tcl_ChannelSetOptionProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverGetOptionProc * (*tcl_ChannelGetOptionProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverWatchProc * (*tcl_ChannelWatchProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverGetHandleProc * (*tcl_ChannelGetHandleProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverFlushProc * (*tcl_ChannelFlushProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_DriverHandlerProc * (*tcl_ChannelHandlerProc) (const Tcl_ChannelType *chanTypePtr);
    int (*tcl_JoinThread) (Tcl_ThreadId threadId, int *result);
    int (*tcl_IsChannelShared) (Tcl_Channel channel);
    int (*tcl_IsChannelRegistered) (Tcl_Interp *interp, Tcl_Channel channel);
    void (*tcl_CutChannel) (Tcl_Channel channel);
    void (*tcl_SpliceChannel) (Tcl_Channel channel);
    void (*tcl_ClearChannelHandlers) (Tcl_Channel channel);
    int (*tcl_IsChannelExisting) (const char *channelName);
    int (*tcl_UniCharNcasecmp) (const Tcl_UniChar *ucs, const Tcl_UniChar *uct, unsigned long numChars);
    int (*tcl_UniCharCaseMatch) (const Tcl_UniChar *uniStr, const Tcl_UniChar *uniPattern, int nocase);
    Tcl_HashEntry * (*tcl_FindHashEntry) (Tcl_HashTable *tablePtr, const char *key);
    Tcl_HashEntry * (*tcl_CreateHashEntry) (Tcl_HashTable *tablePtr, const char *key, int *newPtr);
    void (*tcl_InitCustomHashTable) (Tcl_HashTable *tablePtr, int keyType, Tcl_HashKeyType *typePtr);
    void (*tcl_InitObjHashTable) (Tcl_HashTable *tablePtr);
    ClientData (*tcl_CommandTraceInfo) (Tcl_Interp *interp, const char *varName, int flags, Tcl_CommandTraceProc *procPtr, ClientData prevClientData);
    int (*tcl_TraceCommand) (Tcl_Interp *interp, const char *varName, int flags, Tcl_CommandTraceProc *proc, ClientData clientData);
    void (*tcl_UntraceCommand) (Tcl_Interp *interp, const char *varName, int flags, Tcl_CommandTraceProc *proc, ClientData clientData);
    char * (*tcl_AttemptAlloc) (unsigned int size);
    char * (*tcl_AttemptDbCkalloc) (unsigned int size, const char *file, int line);
    char * (*tcl_AttemptRealloc) (char *ptr, unsigned int size);
    char * (*tcl_AttemptDbCkrealloc) (char *ptr, unsigned int size, const char *file, int line);
    int (*tcl_AttemptSetObjLength) (Tcl_Obj *objPtr, int length);
    Tcl_ThreadId (*tcl_GetChannelThread) (Tcl_Channel channel);
    Tcl_UniChar * (*tcl_GetUnicodeFromObj) (Tcl_Obj *objPtr, int *lengthPtr);
    int (*tcl_GetMathFuncInfo) (Tcl_Interp *interp, const char *name, int *numArgsPtr, Tcl_ValueType **argTypesPtr, Tcl_MathProc **procPtr, ClientData *clientDataPtr);
    Tcl_Obj * (*tcl_ListMathFuncs) (Tcl_Interp *interp, const char *pattern);
    Tcl_Obj * (*tcl_SubstObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, int flags);
    int (*tcl_DetachChannel) (Tcl_Interp *interp, Tcl_Channel channel);
    int (*tcl_IsStandardChannel) (Tcl_Channel channel);
    int (*tcl_FSCopyFile) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr);
    int (*tcl_FSCopyDirectory) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr, Tcl_Obj **errorPtr);
    int (*tcl_FSCreateDirectory) (Tcl_Obj *pathPtr);
    int (*tcl_FSDeleteFile) (Tcl_Obj *pathPtr);
    int (*tcl_FSLoadFile) (Tcl_Interp *interp, Tcl_Obj *pathPtr, const char *sym1, const char *sym2, Tcl_PackageInitProc **proc1Ptr, Tcl_PackageInitProc **proc2Ptr, Tcl_LoadHandle *handlePtr, Tcl_FSUnloadFileProc **unloadProcPtr);
    int (*tcl_FSMatchInDirectory) (Tcl_Interp *interp, Tcl_Obj *result, Tcl_Obj *pathPtr, const char *pattern, Tcl_GlobTypeData *types);
    Tcl_Obj * (*tcl_FSLink) (Tcl_Obj *pathPtr, Tcl_Obj *toPtr, int linkAction);
    int (*tcl_FSRemoveDirectory) (Tcl_Obj *pathPtr, int recursive, Tcl_Obj **errorPtr);
    int (*tcl_FSRenameFile) (Tcl_Obj *srcPathPtr, Tcl_Obj *destPathPtr);
    int (*tcl_FSLstat) (Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
    int (*tcl_FSUtime) (Tcl_Obj *pathPtr, struct utimbuf *tval);
    int (*tcl_FSFileAttrsGet) (Tcl_Interp *interp, int index, Tcl_Obj *pathPtr, Tcl_Obj **objPtrRef);
    int (*tcl_FSFileAttrsSet) (Tcl_Interp *interp, int index, Tcl_Obj *pathPtr, Tcl_Obj *objPtr);
    const char ** (*tcl_FSFileAttrStrings) (Tcl_Obj *pathPtr, Tcl_Obj **objPtrRef);
    int (*tcl_FSStat) (Tcl_Obj *pathPtr, Tcl_StatBuf *buf);
    int (*tcl_FSAccess) (Tcl_Obj *pathPtr, int mode);
    Tcl_Channel (*tcl_FSOpenFileChannel) (Tcl_Interp *interp, Tcl_Obj *pathPtr, const char *modeString, int permissions);
    Tcl_Obj * (*tcl_FSGetCwd) (Tcl_Interp *interp);
    int (*tcl_FSChdir) (Tcl_Obj *pathPtr);
    int (*tcl_FSConvertToPathType) (Tcl_Interp *interp, Tcl_Obj *pathPtr);
    Tcl_Obj * (*tcl_FSJoinPath) (Tcl_Obj *listObj, int elements);
    Tcl_Obj * (*tcl_FSSplitPath) (Tcl_Obj *pathPtr, int *lenPtr);
    int (*tcl_FSEqualPaths) (Tcl_Obj *firstPtr, Tcl_Obj *secondPtr);
    Tcl_Obj * (*tcl_FSGetNormalizedPath) (Tcl_Interp *interp, Tcl_Obj *pathPtr);
    Tcl_Obj * (*tcl_FSJoinToPath) (Tcl_Obj *pathPtr, int objc, Tcl_Obj *const objv[]);
    ClientData (*tcl_FSGetInternalRep) (Tcl_Obj *pathPtr, Tcl_Filesystem *fsPtr);
    Tcl_Obj * (*tcl_FSGetTranslatedPath) (Tcl_Interp *interp, Tcl_Obj *pathPtr);
    int (*tcl_FSEvalFile) (Tcl_Interp *interp, Tcl_Obj *fileName);
    Tcl_Obj * (*tcl_FSNewNativePath) (Tcl_Filesystem *fromFilesystem, ClientData clientData);
    const char * (*tcl_FSGetNativePath) (Tcl_Obj *pathPtr);
    Tcl_Obj * (*tcl_FSFileSystemInfo) (Tcl_Obj *pathPtr);
    Tcl_Obj * (*tcl_FSPathSeparator) (Tcl_Obj *pathPtr);
    Tcl_Obj * (*tcl_FSListVolumes) (void);
    int (*tcl_FSRegister) (ClientData clientData, Tcl_Filesystem *fsPtr);
    int (*tcl_FSUnregister) (Tcl_Filesystem *fsPtr);
    ClientData (*tcl_FSData) (Tcl_Filesystem *fsPtr);
    const char * (*tcl_FSGetTranslatedStringPath) (Tcl_Interp *interp, Tcl_Obj *pathPtr);
    Tcl_Filesystem * (*tcl_FSGetFileSystemForPath) (Tcl_Obj *pathPtr);
    Tcl_PathType (*tcl_FSGetPathType) (Tcl_Obj *pathPtr);
    int (*tcl_OutputBuffered) (Tcl_Channel chan);
    void (*tcl_FSMountsChanged) (Tcl_Filesystem *fsPtr);
    int (*tcl_EvalTokensStandard) (Tcl_Interp *interp, Tcl_Token *tokenPtr, int count);
    void (*tcl_GetTime) (Tcl_Time *timeBuf);
    Tcl_Trace (*tcl_CreateObjTrace) (Tcl_Interp *interp, int level, int flags, Tcl_CmdObjTraceProc *objProc, ClientData clientData, Tcl_CmdObjTraceDeleteProc *delProc);
    int (*tcl_GetCommandInfoFromToken) (Tcl_Command token, Tcl_CmdInfo *infoPtr);
    int (*tcl_SetCommandInfoFromToken) (Tcl_Command token, const Tcl_CmdInfo *infoPtr);
    Tcl_Obj * (*tcl_DbNewWideIntObj) (Tcl_WideInt wideValue, const char *file, int line);
    int (*tcl_GetWideIntFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tcl_WideInt *widePtr);
    Tcl_Obj * (*tcl_NewWideIntObj) (Tcl_WideInt wideValue);
    void (*tcl_SetWideIntObj) (Tcl_Obj *objPtr, Tcl_WideInt wideValue);
    Tcl_StatBuf * (*tcl_AllocStatBuf) (void);
    Tcl_WideInt (*tcl_Seek) (Tcl_Channel chan, Tcl_WideInt offset, int mode);
    Tcl_WideInt (*tcl_Tell) (Tcl_Channel chan);
    Tcl_DriverWideSeekProc * (*tcl_ChannelWideSeekProc) (const Tcl_ChannelType *chanTypePtr);
    int (*tcl_DictObjPut) (Tcl_Interp *interp, Tcl_Obj *dictPtr, Tcl_Obj *keyPtr, Tcl_Obj *valuePtr);
    int (*tcl_DictObjGet) (Tcl_Interp *interp, Tcl_Obj *dictPtr, Tcl_Obj *keyPtr, Tcl_Obj **valuePtrPtr);
    int (*tcl_DictObjRemove) (Tcl_Interp *interp, Tcl_Obj *dictPtr, Tcl_Obj *keyPtr);
    int (*tcl_DictObjSize) (Tcl_Interp *interp, Tcl_Obj *dictPtr, int *sizePtr);
    int (*tcl_DictObjFirst) (Tcl_Interp *interp, Tcl_Obj *dictPtr, Tcl_DictSearch *searchPtr, Tcl_Obj **keyPtrPtr, Tcl_Obj **valuePtrPtr, int *donePtr);
    void (*tcl_DictObjNext) (Tcl_DictSearch *searchPtr, Tcl_Obj **keyPtrPtr, Tcl_Obj **valuePtrPtr, int *donePtr);
    void (*tcl_DictObjDone) (Tcl_DictSearch *searchPtr);
    int (*tcl_DictObjPutKeyList) (Tcl_Interp *interp, Tcl_Obj *dictPtr, int keyc, Tcl_Obj *const *keyv, Tcl_Obj *valuePtr);
    int (*tcl_DictObjRemoveKeyList) (Tcl_Interp *interp, Tcl_Obj *dictPtr, int keyc, Tcl_Obj *const *keyv);
    Tcl_Obj * (*tcl_NewDictObj) (void);
    Tcl_Obj * (*tcl_DbNewDictObj) (const char *file, int line);
    void (*tcl_RegisterConfig) (Tcl_Interp *interp, const char *pkgName, Tcl_Config *configuration, const char *valEncoding);
    Tcl_Namespace * (*tcl_CreateNamespace) (Tcl_Interp *interp, const char *name, ClientData clientData, Tcl_NamespaceDeleteProc *deleteProc);
    void (*tcl_DeleteNamespace) (Tcl_Namespace *nsPtr);
    int (*tcl_AppendExportList) (Tcl_Interp *interp, Tcl_Namespace *nsPtr, Tcl_Obj *objPtr);
    int (*tcl_Export) (Tcl_Interp *interp, Tcl_Namespace *nsPtr, const char *pattern, int resetListFirst);
    int (*tcl_Import) (Tcl_Interp *interp, Tcl_Namespace *nsPtr, const char *pattern, int allowOverwrite);
    int (*tcl_ForgetImport) (Tcl_Interp *interp, Tcl_Namespace *nsPtr, const char *pattern);
    Tcl_Namespace * (*tcl_GetCurrentNamespace) (Tcl_Interp *interp);
    Tcl_Namespace * (*tcl_GetGlobalNamespace) (Tcl_Interp *interp);
    Tcl_Namespace * (*tcl_FindNamespace) (Tcl_Interp *interp, const char *name, Tcl_Namespace *contextNsPtr, int flags);
    Tcl_Command (*tcl_FindCommand) (Tcl_Interp *interp, const char *name, Tcl_Namespace *contextNsPtr, int flags);
    Tcl_Command (*tcl_GetCommandFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    void (*tcl_GetCommandFullName) (Tcl_Interp *interp, Tcl_Command command, Tcl_Obj *objPtr);
    int (*tcl_FSEvalFileEx) (Tcl_Interp *interp, Tcl_Obj *fileName, const char *encodingName);
    Tcl_ExitProc * (*tcl_SetExitProc) (Tcl_ExitProc *proc);
    void (*tcl_LimitAddHandler) (Tcl_Interp *interp, int type, Tcl_LimitHandlerProc *handlerProc, ClientData clientData, Tcl_LimitHandlerDeleteProc *deleteProc);
    void (*tcl_LimitRemoveHandler) (Tcl_Interp *interp, int type, Tcl_LimitHandlerProc *handlerProc, ClientData clientData);
    int (*tcl_LimitReady) (Tcl_Interp *interp);
    int (*tcl_LimitCheck) (Tcl_Interp *interp);
    int (*tcl_LimitExceeded) (Tcl_Interp *interp);
    void (*tcl_LimitSetCommands) (Tcl_Interp *interp, int commandLimit);
    void (*tcl_LimitSetTime) (Tcl_Interp *interp, Tcl_Time *timeLimitPtr);
    void (*tcl_LimitSetGranularity) (Tcl_Interp *interp, int type, int granularity);
    int (*tcl_LimitTypeEnabled) (Tcl_Interp *interp, int type);
    int (*tcl_LimitTypeExceeded) (Tcl_Interp *interp, int type);
    void (*tcl_LimitTypeSet) (Tcl_Interp *interp, int type);
    void (*tcl_LimitTypeReset) (Tcl_Interp *interp, int type);
    int (*tcl_LimitGetCommands) (Tcl_Interp *interp);
    void (*tcl_LimitGetTime) (Tcl_Interp *interp, Tcl_Time *timeLimitPtr);
    int (*tcl_LimitGetGranularity) (Tcl_Interp *interp, int type);
    Tcl_InterpState (*tcl_SaveInterpState) (Tcl_Interp *interp, int status);
    int (*tcl_RestoreInterpState) (Tcl_Interp *interp, Tcl_InterpState state);
    void (*tcl_DiscardInterpState) (Tcl_InterpState state);
    int (*tcl_SetReturnOptions) (Tcl_Interp *interp, Tcl_Obj *options);
    Tcl_Obj * (*tcl_GetReturnOptions) (Tcl_Interp *interp, int result);
    int (*tcl_IsEnsemble) (Tcl_Command token);
    Tcl_Command (*tcl_CreateEnsemble) (Tcl_Interp *interp, const char *name, Tcl_Namespace *namespacePtr, int flags);
    Tcl_Command (*tcl_FindEnsemble) (Tcl_Interp *interp, Tcl_Obj *cmdNameObj, int flags);
    int (*tcl_SetEnsembleSubcommandList) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj *subcmdList);
    int (*tcl_SetEnsembleMappingDict) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj *mapDict);
    int (*tcl_SetEnsembleUnknownHandler) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj *unknownList);
    int (*tcl_SetEnsembleFlags) (Tcl_Interp *interp, Tcl_Command token, int flags);
    int (*tcl_GetEnsembleSubcommandList) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj **subcmdListPtr);
    int (*tcl_GetEnsembleMappingDict) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj **mapDictPtr);
    int (*tcl_GetEnsembleUnknownHandler) (Tcl_Interp *interp, Tcl_Command token, Tcl_Obj **unknownListPtr);
    int (*tcl_GetEnsembleFlags) (Tcl_Interp *interp, Tcl_Command token, int *flagsPtr);
    int (*tcl_GetEnsembleNamespace) (Tcl_Interp *interp, Tcl_Command token, Tcl_Namespace **namespacePtrPtr);
    void (*tcl_SetTimeProc) (Tcl_GetTimeProc *getProc, Tcl_ScaleTimeProc *scaleProc, ClientData clientData);
    void (*tcl_QueryTimeProc) (Tcl_GetTimeProc **getProc, Tcl_ScaleTimeProc **scaleProc, ClientData *clientData);
    Tcl_DriverThreadActionProc * (*tcl_ChannelThreadActionProc) (const Tcl_ChannelType *chanTypePtr);
    Tcl_Obj * (*tcl_NewBignumObj) (mp_int *value);
    Tcl_Obj * (*tcl_DbNewBignumObj) (mp_int *value, const char *file, int line);
    void (*tcl_SetBignumObj) (Tcl_Obj *obj, mp_int *value);
    int (*tcl_GetBignumFromObj) (Tcl_Interp *interp, Tcl_Obj *obj, mp_int *value);
    int (*tcl_TakeBignumFromObj) (Tcl_Interp *interp, Tcl_Obj *obj, mp_int *value);
    int (*tcl_TruncateChannel) (Tcl_Channel chan, Tcl_WideInt length);
    Tcl_DriverTruncateProc * (*tcl_ChannelTruncateProc) (const Tcl_ChannelType *chanTypePtr);
    void (*tcl_SetChannelErrorInterp) (Tcl_Interp *interp, Tcl_Obj *msg);
    void (*tcl_GetChannelErrorInterp) (Tcl_Interp *interp, Tcl_Obj **msg);
    void (*tcl_SetChannelError) (Tcl_Channel chan, Tcl_Obj *msg);
    void (*tcl_GetChannelError) (Tcl_Channel chan, Tcl_Obj **msg);
    int (*tcl_InitBignumFromDouble) (Tcl_Interp *interp, double initval, mp_int *toInit);
    Tcl_Obj * (*tcl_GetNamespaceUnknownHandler) (Tcl_Interp *interp, Tcl_Namespace *nsPtr);
    int (*tcl_SetNamespaceUnknownHandler) (Tcl_Interp *interp, Tcl_Namespace *nsPtr, Tcl_Obj *handlerPtr);
    int (*tcl_GetEncodingFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tcl_Encoding *encodingPtr);
    Tcl_Obj * (*tcl_GetEncodingSearchPath) (void);
    int (*tcl_SetEncodingSearchPath) (Tcl_Obj *searchPath);
    const char * (*tcl_GetEncodingNameFromEnvironment) (Tcl_DString *bufPtr);
    int (*tcl_PkgRequireProc) (Tcl_Interp *interp, const char *name, int objc, Tcl_Obj *const objv[], ClientData *clientDataPtr);
    void (*tcl_AppendObjToErrorInfo) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    void (*tcl_AppendLimitedToObj) (Tcl_Obj *objPtr, const char *bytes, int length, int limit, const char *ellipsis);
    Tcl_Obj * (*tcl_Format) (Tcl_Interp *interp, const char *format, int objc, Tcl_Obj *const objv[]);
    int (*tcl_AppendFormatToObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, const char *format, int objc, Tcl_Obj *const objv[]);
    Tcl_Obj * (*tcl_ObjPrintf) (const char *format, ...);
    void (*tcl_AppendPrintfToObj) (Tcl_Obj *objPtr, const char *format, ...);
} TclStubs;
extern TclStubs *tclStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define _TCLPLATDECLS 
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define Tcl_MacOSXOpenBundleResources_TCL_DECLARED 
extern int Tcl_MacOSXOpenBundleResources(Tcl_Interp *interp,
    const char *bundleName, int hasResourceFile,
    int maxPathLen, char *libraryPath);
#define Tcl_MacOSXOpenVersionedBundleResources_TCL_DECLARED 
extern int Tcl_MacOSXOpenVersionedBundleResources(
    Tcl_Interp *interp, const char *bundleName,
    const char *bundleVersion,
    int hasResourceFile, int maxPathLen,
    char *libraryPath);
typedef struct TclPlatStubs {
    int magic;
    struct TclPlatStubHooks *hooks;
    int (*tcl_MacOSXOpenBundleResources) (Tcl_Interp *interp, const char *bundleName, int hasResourceFile, int maxPathLen, char *libraryPath);
    int (*tcl_MacOSXOpenVersionedBundleResources) (Tcl_Interp *interp, const char *bundleName, const char *bundleVersion, int hasResourceFile, int maxPathLen, char *libraryPath);
} TclPlatStubs;
extern TclPlatStubs *tclPlatStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define ckalloc(x) Tcl_Alloc(x)
#define ckfree(x) Tcl_Free(x)
#define ckrealloc(x,y) Tcl_Realloc(x,y)
#define attemptckalloc(x) Tcl_AttemptAlloc(x)
#define attemptckrealloc(x,y) Tcl_AttemptRealloc(x,y)
#undef Tcl_InitMemory
#define Tcl_InitMemory(x) 
#undef Tcl_DumpActiveMemory
#define Tcl_DumpActiveMemory(x) 
#undef Tcl_ValidateAllMemory
#define Tcl_ValidateAllMemory(x,y) 
#define Tcl_IncrRefCount(objPtr) ++(objPtr)->refCount
#define Tcl_DecrRefCount(objPtr) do { if (--(objPtr)->refCount <= 0) TclFreeObj(objPtr); } while(0)
#define Tcl_IsShared(objPtr) ((objPtr)->refCount > 1)
#define Tcl_GetHashValue(h) ((h)->clientData)
#define Tcl_SetHashValue(h,value) ((h)->clientData = (ClientData) (value))
#define Tcl_GetHashKey(tablePtr,h) ((char *) (((tablePtr)->keyType == TCL_ONE_WORD_KEYS || (tablePtr)->keyType == TCL_CUSTOM_PTR_KEYS) ? (h)->key.oneWordValue : (h)->key.string))
#undef Tcl_FindHashEntry
#define Tcl_FindHashEntry(tablePtr,key) (*((tablePtr)->findProc))(tablePtr, key)
#undef Tcl_CreateHashEntry
#define Tcl_CreateHashEntry(tablePtr,key,newPtr) (*((tablePtr)->createProc))(tablePtr, key, newPtr)
#undef Tcl_EvalObj
#define Tcl_EvalObj(interp,objPtr) Tcl_EvalObjEx((interp),(objPtr),0)
#undef Tcl_GlobalEvalObj
#define Tcl_GlobalEvalObj(interp,objPtr) Tcl_EvalObjEx((interp),(objPtr),TCL_EVAL_GLOBAL)
#define Tcl_Ckalloc Tcl_Alloc
#define Tcl_Ckfree Tcl_Free
#define Tcl_Ckrealloc Tcl_Realloc
#define Tcl_Return Tcl_SetResult
#define Tcl_TildeSubst Tcl_TranslateFileName
#define panic Tcl_Panic
#define panicVA Tcl_PanicVA
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS 
extern int Tcl_AppInit (Tcl_Interp *interp);
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define BN_H_ 
#define _TCLTOMMATHDECLS 
#define TCLTOMMATH_EPOCH 0
#define TCLTOMMATH_REVISION 0
#define Tcl_TomMath_InitStubs(interp,version) (TclTomMathInitializeStubs((interp),(version), TCLTOMMATH_EPOCH,TCLTOMMATH_REVISION))
#define TclBNAlloc(s) ((void*)ckalloc((size_t)(s)))
#define TclBNRealloc(x,s) ((void*)ckrealloc((char*)(x),(size_t)(s)))
#define TclBNFree(x) (ckfree((char*)(x)))
#define XMALLOC(x) TclBNAlloc(x)
#define XFREE(x) TclBNFree(x)
#define XREALLOC(x,n) TclBNRealloc(x,n)
#define XCALLOC(n,x) TclBNCalloc(n,x)
#define KARATSUBA_MUL_CUTOFF TclBNKaratsubaMulCutoff
#define KARATSUBA_SQR_CUTOFF TclBNKaratsubaSqrCutoff
#define TOOM_MUL_CUTOFF TclBNToomMulCutoff
#define TOOM_SQR_CUTOFF TclBNToomSqrCutoff
#define bn_reverse TclBN_reverse
#define fast_s_mp_mul_digs TclBN_fast_s_mp_mul_digs
#define fast_s_mp_sqr TclBN_fast_s_mp_sqr
#define mp_add TclBN_mp_add
#define mp_add_d TclBN_mp_add_d
#define mp_and TclBN_mp_and
#define mp_clamp TclBN_mp_clamp
#define mp_clear TclBN_mp_clear
#define mp_clear_multi TclBN_mp_clear_multi
#define mp_cmp TclBN_mp_cmp
#define mp_cmp_d TclBN_mp_cmp_d
#define mp_cmp_mag TclBN_mp_cmp_mag
#define mp_copy TclBN_mp_copy
#define mp_count_bits TclBN_mp_count_bits
#define mp_div TclBN_mp_div
#define mp_div_2 TclBN_mp_div_2
#define mp_div_2d TclBN_mp_div_2d
#define mp_div_3 TclBN_mp_div_3
#define mp_div_d TclBN_mp_div_d
#define mp_exch TclBN_mp_exch
#define mp_expt_d TclBN_mp_expt_d
#define mp_grow TclBN_mp_grow
#define mp_init TclBN_mp_init
#define mp_init_copy TclBN_mp_init_copy
#define mp_init_multi TclBN_mp_init_multi
#define mp_init_set TclBN_mp_init_set
#define mp_init_size TclBN_mp_init_size
#define mp_karatsuba_mul TclBN_mp_karatsuba_mul
#define mp_karatsuba_sqr TclBN_mp_karatsuba_sqr
#define mp_lshd TclBN_mp_lshd
#define mp_mod TclBN_mp_mod
#define mp_mod_2d TclBN_mp_mod_2d
#define mp_mul TclBN_mp_mul
#define mp_mul_2 TclBN_mp_mul_2
#define mp_mul_2d TclBN_mp_mul_2d
#define mp_mul_d TclBN_mp_mul_d
#define mp_neg TclBN_mp_neg
#define mp_or TclBN_mp_or
#define mp_radix_size TclBN_mp_radix_size
#define mp_read_radix TclBN_mp_read_radix
#define mp_rshd TclBN_mp_rshd
#define mp_s_rmap TclBNMpSRmap
#define mp_set TclBN_mp_set
#define mp_shrink TclBN_mp_shrink
#define mp_sqr TclBN_mp_sqr
#define mp_sqrt TclBN_mp_sqrt
#define mp_sub TclBN_mp_sub
#define mp_sub_d TclBN_mp_sub_d
#define mp_to_unsigned_bin TclBN_mp_to_unsigned_bin
#define mp_to_unsigned_bin_n TclBN_mp_to_unsigned_bin_n
#define mp_toom_mul TclBN_mp_toom_mul
#define mp_toom_sqr TclBN_mp_toom_sqr
#define mp_toradix_n TclBN_mp_toradix_n
#define mp_unsigned_bin_size TclBN_mp_unsigned_bin_size
#define mp_xor TclBN_mp_xor
#define mp_zero TclBN_mp_zero
#define s_mp_add TclBN_s_mp_add
#define s_mp_mul_digs TclBN_s_mp_mul_digs
#define s_mp_sqr TclBN_s_mp_sqr
#define s_mp_sub TclBN_s_mp_sub
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define TclBN_epoch_TCL_DECLARED 
extern int TclBN_epoch(void);
#define TclBN_revision_TCL_DECLARED 
extern int TclBN_revision(void);
#define TclBN_mp_add_TCL_DECLARED 
extern int TclBN_mp_add(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_add_d_TCL_DECLARED 
extern int TclBN_mp_add_d(mp_int *a, mp_digit b, mp_int *c);
#define TclBN_mp_and_TCL_DECLARED 
extern int TclBN_mp_and(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_clamp_TCL_DECLARED 
extern void TclBN_mp_clamp(mp_int *a);
#define TclBN_mp_clear_TCL_DECLARED 
extern void TclBN_mp_clear(mp_int *a);
#define TclBN_mp_clear_multi_TCL_DECLARED 
extern void TclBN_mp_clear_multi(mp_int *a, ...);
#define TclBN_mp_cmp_TCL_DECLARED 
extern int TclBN_mp_cmp(mp_int *a, mp_int *b);
#define TclBN_mp_cmp_d_TCL_DECLARED 
extern int TclBN_mp_cmp_d(mp_int *a, mp_digit b);
#define TclBN_mp_cmp_mag_TCL_DECLARED 
extern int TclBN_mp_cmp_mag(mp_int *a, mp_int *b);
#define TclBN_mp_copy_TCL_DECLARED 
extern int TclBN_mp_copy(mp_int *a, mp_int *b);
#define TclBN_mp_count_bits_TCL_DECLARED 
extern int TclBN_mp_count_bits(mp_int *a);
#define TclBN_mp_div_TCL_DECLARED 
extern int TclBN_mp_div(mp_int *a, mp_int *b, mp_int *q,
    mp_int *r);
#define TclBN_mp_div_d_TCL_DECLARED 
extern int TclBN_mp_div_d(mp_int *a, mp_digit b, mp_int *q,
    mp_digit *r);
#define TclBN_mp_div_2_TCL_DECLARED 
extern int TclBN_mp_div_2(mp_int *a, mp_int *q);
#define TclBN_mp_div_2d_TCL_DECLARED 
extern int TclBN_mp_div_2d(mp_int *a, int b, mp_int *q,
    mp_int *r);
#define TclBN_mp_div_3_TCL_DECLARED 
extern int TclBN_mp_div_3(mp_int *a, mp_int *q, mp_digit *r);
#define TclBN_mp_exch_TCL_DECLARED 
extern void TclBN_mp_exch(mp_int *a, mp_int *b);
#define TclBN_mp_expt_d_TCL_DECLARED 
extern int TclBN_mp_expt_d(mp_int *a, mp_digit b, mp_int *c);
#define TclBN_mp_grow_TCL_DECLARED 
extern int TclBN_mp_grow(mp_int *a, int size);
#define TclBN_mp_init_TCL_DECLARED 
extern int TclBN_mp_init(mp_int *a);
#define TclBN_mp_init_copy_TCL_DECLARED 
extern int TclBN_mp_init_copy(mp_int *a, mp_int *b);
#define TclBN_mp_init_multi_TCL_DECLARED 
extern int TclBN_mp_init_multi(mp_int *a, ...);
#define TclBN_mp_init_set_TCL_DECLARED 
extern int TclBN_mp_init_set(mp_int *a, mp_digit b);
#define TclBN_mp_init_size_TCL_DECLARED 
extern int TclBN_mp_init_size(mp_int *a, int size);
#define TclBN_mp_lshd_TCL_DECLARED 
extern int TclBN_mp_lshd(mp_int *a, int shift);
#define TclBN_mp_mod_TCL_DECLARED 
extern int TclBN_mp_mod(mp_int *a, mp_int *b, mp_int *r);
#define TclBN_mp_mod_2d_TCL_DECLARED 
extern int TclBN_mp_mod_2d(mp_int *a, int b, mp_int *r);
#define TclBN_mp_mul_TCL_DECLARED 
extern int TclBN_mp_mul(mp_int *a, mp_int *b, mp_int *p);
#define TclBN_mp_mul_d_TCL_DECLARED 
extern int TclBN_mp_mul_d(mp_int *a, mp_digit b, mp_int *p);
#define TclBN_mp_mul_2_TCL_DECLARED 
extern int TclBN_mp_mul_2(mp_int *a, mp_int *p);
#define TclBN_mp_mul_2d_TCL_DECLARED 
extern int TclBN_mp_mul_2d(mp_int *a, int d, mp_int *p);
#define TclBN_mp_neg_TCL_DECLARED 
extern int TclBN_mp_neg(mp_int *a, mp_int *b);
#define TclBN_mp_or_TCL_DECLARED 
extern int TclBN_mp_or(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_radix_size_TCL_DECLARED 
extern int TclBN_mp_radix_size(mp_int *a, int radix, int *size);
#define TclBN_mp_read_radix_TCL_DECLARED 
extern int TclBN_mp_read_radix(mp_int *a, const char *str,
    int radix);
#define TclBN_mp_rshd_TCL_DECLARED 
extern void TclBN_mp_rshd(mp_int *a, int shift);
#define TclBN_mp_shrink_TCL_DECLARED 
extern int TclBN_mp_shrink(mp_int *a);
#define TclBN_mp_set_TCL_DECLARED 
extern void TclBN_mp_set(mp_int *a, mp_digit b);
#define TclBN_mp_sqr_TCL_DECLARED 
extern int TclBN_mp_sqr(mp_int *a, mp_int *b);
#define TclBN_mp_sqrt_TCL_DECLARED 
extern int TclBN_mp_sqrt(mp_int *a, mp_int *b);
#define TclBN_mp_sub_TCL_DECLARED 
extern int TclBN_mp_sub(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_sub_d_TCL_DECLARED 
extern int TclBN_mp_sub_d(mp_int *a, mp_digit b, mp_int *c);
#define TclBN_mp_to_unsigned_bin_TCL_DECLARED 
extern int TclBN_mp_to_unsigned_bin(mp_int *a, unsigned char *b);
#define TclBN_mp_to_unsigned_bin_n_TCL_DECLARED 
extern int TclBN_mp_to_unsigned_bin_n(mp_int *a,
    unsigned char *b, unsigned long *outlen);
#define TclBN_mp_toradix_n_TCL_DECLARED 
extern int TclBN_mp_toradix_n(mp_int *a, char *str, int radix,
    int maxlen);
#define TclBN_mp_unsigned_bin_size_TCL_DECLARED 
extern int TclBN_mp_unsigned_bin_size(mp_int *a);
#define TclBN_mp_xor_TCL_DECLARED 
extern int TclBN_mp_xor(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_zero_TCL_DECLARED 
extern void TclBN_mp_zero(mp_int *a);
#define TclBN_reverse_TCL_DECLARED 
extern void TclBN_reverse(unsigned char *s, int len);
#define TclBN_fast_s_mp_mul_digs_TCL_DECLARED 
extern int TclBN_fast_s_mp_mul_digs(mp_int *a, mp_int *b,
    mp_int *c, int digs);
#define TclBN_fast_s_mp_sqr_TCL_DECLARED 
extern int TclBN_fast_s_mp_sqr(mp_int *a, mp_int *b);
#define TclBN_mp_karatsuba_mul_TCL_DECLARED 
extern int TclBN_mp_karatsuba_mul(mp_int *a, mp_int *b,
    mp_int *c);
#define TclBN_mp_karatsuba_sqr_TCL_DECLARED 
extern int TclBN_mp_karatsuba_sqr(mp_int *a, mp_int *b);
#define TclBN_mp_toom_mul_TCL_DECLARED 
extern int TclBN_mp_toom_mul(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_mp_toom_sqr_TCL_DECLARED 
extern int TclBN_mp_toom_sqr(mp_int *a, mp_int *b);
#define TclBN_s_mp_add_TCL_DECLARED 
extern int TclBN_s_mp_add(mp_int *a, mp_int *b, mp_int *c);
#define TclBN_s_mp_mul_digs_TCL_DECLARED 
extern int TclBN_s_mp_mul_digs(mp_int *a, mp_int *b, mp_int *c,
    int digs);
#define TclBN_s_mp_sqr_TCL_DECLARED 
extern int TclBN_s_mp_sqr(mp_int *a, mp_int *b);
#define TclBN_s_mp_sub_TCL_DECLARED 
extern int TclBN_s_mp_sub(mp_int *a, mp_int *b, mp_int *c);
typedef struct TclTomMathStubs {
    int magic;
    struct TclTomMathStubHooks *hooks;
    int (*tclBN_epoch) (void);
    int (*tclBN_revision) (void);
    int (*tclBN_mp_add) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_mp_add_d) (mp_int *a, mp_digit b, mp_int *c);
    int (*tclBN_mp_and) (mp_int *a, mp_int *b, mp_int *c);
    void (*tclBN_mp_clamp) (mp_int *a);
    void (*tclBN_mp_clear) (mp_int *a);
    void (*tclBN_mp_clear_multi) (mp_int *a, ...);
    int (*tclBN_mp_cmp) (mp_int *a, mp_int *b);
    int (*tclBN_mp_cmp_d) (mp_int *a, mp_digit b);
    int (*tclBN_mp_cmp_mag) (mp_int *a, mp_int *b);
    int (*tclBN_mp_copy) (mp_int *a, mp_int *b);
    int (*tclBN_mp_count_bits) (mp_int *a);
    int (*tclBN_mp_div) (mp_int *a, mp_int *b, mp_int *q, mp_int *r);
    int (*tclBN_mp_div_d) (mp_int *a, mp_digit b, mp_int *q, mp_digit *r);
    int (*tclBN_mp_div_2) (mp_int *a, mp_int *q);
    int (*tclBN_mp_div_2d) (mp_int *a, int b, mp_int *q, mp_int *r);
    int (*tclBN_mp_div_3) (mp_int *a, mp_int *q, mp_digit *r);
    void (*tclBN_mp_exch) (mp_int *a, mp_int *b);
    int (*tclBN_mp_expt_d) (mp_int *a, mp_digit b, mp_int *c);
    int (*tclBN_mp_grow) (mp_int *a, int size);
    int (*tclBN_mp_init) (mp_int *a);
    int (*tclBN_mp_init_copy) (mp_int *a, mp_int *b);
    int (*tclBN_mp_init_multi) (mp_int *a, ...);
    int (*tclBN_mp_init_set) (mp_int *a, mp_digit b);
    int (*tclBN_mp_init_size) (mp_int *a, int size);
    int (*tclBN_mp_lshd) (mp_int *a, int shift);
    int (*tclBN_mp_mod) (mp_int *a, mp_int *b, mp_int *r);
    int (*tclBN_mp_mod_2d) (mp_int *a, int b, mp_int *r);
    int (*tclBN_mp_mul) (mp_int *a, mp_int *b, mp_int *p);
    int (*tclBN_mp_mul_d) (mp_int *a, mp_digit b, mp_int *p);
    int (*tclBN_mp_mul_2) (mp_int *a, mp_int *p);
    int (*tclBN_mp_mul_2d) (mp_int *a, int d, mp_int *p);
    int (*tclBN_mp_neg) (mp_int *a, mp_int *b);
    int (*tclBN_mp_or) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_mp_radix_size) (mp_int *a, int radix, int *size);
    int (*tclBN_mp_read_radix) (mp_int *a, const char *str, int radix);
    void (*tclBN_mp_rshd) (mp_int *a, int shift);
    int (*tclBN_mp_shrink) (mp_int *a);
    void (*tclBN_mp_set) (mp_int *a, mp_digit b);
    int (*tclBN_mp_sqr) (mp_int *a, mp_int *b);
    int (*tclBN_mp_sqrt) (mp_int *a, mp_int *b);
    int (*tclBN_mp_sub) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_mp_sub_d) (mp_int *a, mp_digit b, mp_int *c);
    int (*tclBN_mp_to_unsigned_bin) (mp_int *a, unsigned char *b);
    int (*tclBN_mp_to_unsigned_bin_n) (mp_int *a, unsigned char *b, unsigned long *outlen);
    int (*tclBN_mp_toradix_n) (mp_int *a, char *str, int radix, int maxlen);
    int (*tclBN_mp_unsigned_bin_size) (mp_int *a);
    int (*tclBN_mp_xor) (mp_int *a, mp_int *b, mp_int *c);
    void (*tclBN_mp_zero) (mp_int *a);
    void (*tclBN_reverse) (unsigned char *s, int len);
    int (*tclBN_fast_s_mp_mul_digs) (mp_int *a, mp_int *b, mp_int *c, int digs);
    int (*tclBN_fast_s_mp_sqr) (mp_int *a, mp_int *b);
    int (*tclBN_mp_karatsuba_mul) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_mp_karatsuba_sqr) (mp_int *a, mp_int *b);
    int (*tclBN_mp_toom_mul) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_mp_toom_sqr) (mp_int *a, mp_int *b);
    int (*tclBN_s_mp_add) (mp_int *a, mp_int *b, mp_int *c);
    int (*tclBN_s_mp_mul_digs) (mp_int *a, mp_int *b, mp_int *c, int digs);
    int (*tclBN_s_mp_sqr) (mp_int *a, mp_int *b);
    int (*tclBN_s_mp_sub) (mp_int *a, mp_int *b, mp_int *c);
} TclTomMathStubs;
extern TclTomMathStubs *tclTomMathStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define MODULE_SCOPE extern __attribute__((__visibility__("hidden")))
#define MIN(x,y) ((x)<(y)?(x):(y))
#define MAX(x,y) ((x)>(y)?(x):(y))
#define OPT_CAST(x) 
      typedef unsigned long long ulong64;
      typedef signed long long long64;
   typedef ulong64 mp_word;
#define DIGIT_BIT 28
#define MP_28BIT 
#define MP_DIGIT_BIT DIGIT_BIT
#define MP_MASK ((((mp_digit)1)<<((mp_digit)DIGIT_BIT))-((mp_digit)1))
#define MP_DIGIT_MAX MP_MASK
#define MP_LT -1
#define MP_EQ 0
#define MP_GT 1
#define MP_ZPOS 0
#define MP_NEG 1
#define MP_OKAY 0
#define MP_MEM -2
#define MP_VAL -3
#define MP_RANGE MP_VAL
#define MP_YES 1
#define MP_NO 0
#define LTM_PRIME_BBS 0x0001
#define LTM_PRIME_SAFE 0x0002
#define LTM_PRIME_2MSB_ON 0x0008
typedef int mp_err;
extern __attribute__((__visibility__("hidden"))) int TclBNKaratsubaMulCutoff,
           TclBNKaratsubaSqrCutoff,
           TclBNToomMulCutoff,
           TclBNToomSqrCutoff;
#define MP_PREC 4
#define MP_WARRAY (1 << (sizeof(mp_word) * CHAR_BIT - 2 * DIGIT_BIT + 1))
struct mp_int {
    int used, alloc, sign;
    mp_digit *dp;
};
typedef int ltm_prime_callback(unsigned char *dst, int len, void *dat);
#define USED(m) ((m)->used)
#define DIGIT(m,k) ((m)->dp[(k)])
#define SIGN(m) ((m)->sign)
#define mp_iszero(a) (((a)->used == 0) ? MP_YES : MP_NO)
#define mp_iseven(a) (((a)->used == 0 || (((a)->dp[0] & 1) == 0)) ? MP_YES : MP_NO)
#define mp_isodd(a) (((a)->used > 0 && (((a)->dp[0] & 1) == 1)) ? MP_YES : MP_NO)
unsigned long mp_get_int(mp_int * a);
#define PRIME_SIZE 256
extern __attribute__((__visibility__("hidden"))) const mp_digit ltm_prime_tab[];
#define mp_prime_random(a,t,size,bbs,cb,dat) mp_prime_random_ex(a, t, ((size) * 8) + 1, (bbs==1)?LTM_PRIME_BBS:0, cb, dat)
#define mp_read_raw(mp,str,len) mp_read_signed_bin((mp), (str), (len))
#define mp_raw_size(mp) mp_signed_bin_size(mp)
#define mp_toraw(mp,str) mp_to_signed_bin((mp), (str))
#define mp_read_mag(mp,str,len) mp_read_unsigned_bin((mp), (str), (len))
#define mp_mag_size(mp) mp_unsigned_bin_size(mp)
#define mp_tomag(mp,str) mp_to_unsigned_bin((mp), (str))
#define mp_tobinary(M,S) mp_toradix((M), (S), 2)
#define mp_tooctal(M,S) mp_toradix((M), (S), 8)
#define mp_todecimal(M,S) mp_toradix((M), (S), 10)
#define mp_tohex(M,S) mp_toradix((M), (S), 16)
#define s_mp_mul(a,b,c) s_mp_mul_digs(a, b, c, (a)->used + (b)->used + 1)
extern __attribute__((__visibility__("hidden"))) const char *TclBNMpSRmap;
#undef Tcl_EvalObj
#undef Tcl_GlobalEvalObj
#undef Tcl_InitMemory
#undef Tcl_DumpActiveMemory
#undef Tcl_ValidateAllMemory
#undef Tcl_FindHashEntry
#undef Tcl_CreateHashEntry
#undef Tcl_InitStubs

/* ---- declarações do tclIntDecls.h (tcl-private do SDK) com nome Tcl_ que o Tcl.framework exporta */
typedef struct Tcl_ResolvedVarInfo Tcl_ResolvedVarInfo;
typedef int (Tcl_ResolveCmdProc)(Tcl_Interp *interp, const char *name, Tcl_Namespace *context, int flags,
                                 Tcl_Command *rPtr);
typedef int (Tcl_ResolveVarProc)(Tcl_Interp *interp, const char *name, Tcl_Namespace *context, int flags,
                                 Tcl_Var *rPtr);
typedef int (Tcl_ResolveCompiledVarProc)(Tcl_Interp *interp, const char *name, int length, Tcl_Namespace *context,
                                         Tcl_ResolvedVarInfo **rPtr);
typedef struct Tcl_ResolverInfo {
    Tcl_ResolveCmdProc *cmdResProc;
    Tcl_ResolveVarProc *varResProc;
    Tcl_ResolveCompiledVarProc *compiledVarResProc;
} Tcl_ResolverInfo;
void Tcl_AddInterpResolvers(Tcl_Interp *interp, const char *name, Tcl_ResolveCmdProc *cmdProc,
                            Tcl_ResolveVarProc *varProc, Tcl_ResolveCompiledVarProc *compiledVarProc);
int Tcl_GetInterpResolvers(Tcl_Interp *interp, const char *name, Tcl_ResolverInfo *resInfo);
int Tcl_RemoveInterpResolvers(Tcl_Interp *interp, const char *name);
void Tcl_SetNamespaceResolvers(Tcl_Namespace *namespacePtr, Tcl_ResolveCmdProc *cmdProc, Tcl_ResolveVarProc *varProc,
                               Tcl_ResolveCompiledVarProc *compiledVarProc);
int Tcl_GetNamespaceResolvers(Tcl_Namespace *namespacePtr, Tcl_ResolverInfo *resInfo);
Tcl_Var Tcl_FindNamespaceVar(Tcl_Interp *interp, const char *name, Tcl_Namespace *contextNsPtr, int flags);
void Tcl_GetVariableFullName(Tcl_Interp *interp, Tcl_Var variable, Tcl_Obj *objPtr);
int Tcl_PushCallFrame(Tcl_Interp *interp, Tcl_CallFrame *framePtr, Tcl_Namespace *nsPtr, int isProcCallFrame);
void Tcl_PopCallFrame(Tcl_Interp *interp);
Tcl_Obj *Tcl_GetStartupScript(const char **encodingNamePtr);
void Tcl_SetStartupScript(Tcl_Obj *pathPtr, const char *encodingName);

/* ---- contrato entre os arquivos tcl_onda12*.c (nomes mos_tcl12_*, exportados só para os outros arquivos)
 * tcl_onda12_interp.c (o interpretador) chama, no fim do Tcl_CreateInterp, os registros de comandos dos outros
 * arquivos e o Tcl_PkgProvideEx(interp, "Tcl", TCL_PATCH_LEVEL, tclStubsPtr). */
void mos_tcl12_cmds_expr(Tcl_Interp *interp);     /* tcl_onda12_expr.c: expr, string, listas, dict, regexp, format... */
void mos_tcl12_cmds_es(Tcl_Interp *interp);       /* tcl_onda12_es.c: canais, eventos, exec, encoding... */
void mos_tcl12_cmds_fs(Tcl_Interp *interp);       /* tcl_onda12_fs.c: file, glob, source, package, interp, clock... */
/* Vaga por interpretador para o estado de um módulo (sem busca em hash: o laço do eval consulta os limites a cada
 * comando). Começa NULL; quem guarda limpa no Tcl_CallWhenDeleted ou num Tcl_SetAssocData. */
enum { MOS_TCL12_VAGA_LIMITE, MOS_TCL12_VAGA_INTERP, MOS_TCL12_VAGA_ES, MOS_TCL12_VAGA_PKG, MOS_TCL12_VAGA_FS,
       MOS_TCL12_VAGA_EXPR, MOS_TCL12_NVAGAS = 8 };
void **mos_tcl12_vaga(Tcl_Interp *interp, int qual);
/* comandos ocultos (interp invokehidden / interp hidden): tcl_onda12_interp.c */
int mos_tcl12_invoca_oculto(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int global);
Tcl_Obj *mos_tcl12_lista_ocultos(Tcl_Interp *interp);
#endif
