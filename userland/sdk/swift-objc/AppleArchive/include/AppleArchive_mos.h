/*
 * mOS — a parte da API C do AppleArchive (AAHeader, AAFieldKeySet, AAEntryXATBlob, AAPathList, AAByteStream,
 * AAArchiveStream e os campos do AEAContext) que o overlay Swift (../AppleArchiveOnda11*.swift) usa, com os nomes, os
 * tipos e as assinaturas do SDK da Apple. As funções são as do libSystem do mOS (applearchive_onda11.c).
 * Os tipos de objeto são ponteiros de struct opaca marcados swift_private, como no SDK, para o Swift ver __AAHeader,
 * __AAByteStream... como OpaquePointer (é assim que os nomes do overlay da Apple os mangam).
 * Só os overlays Swift leem este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <time.h>

#pragma clang assume_nonnull begin

typedef union { char skey[4]; uint32_t ikey; } AAFieldKey;
typedef uint64_t AAFlagSet;
typedef uint32_t AAEntryMessage;
typedef uint32_t AAFieldType;
typedef uint32_t AAHashFunction;
typedef uint32_t AACompressionAlgorithm;

typedef struct AAHeader_impl *AAHeader __attribute__((swift_private));
typedef struct AAFieldKeySet_impl *AAFieldKeySet __attribute__((swift_private));
typedef struct AAEntryXATBlob_impl *AAEntryXATBlob __attribute__((swift_private));
typedef struct AAPathList_impl *AAPathList __attribute__((swift_private));
typedef struct AAByteStream_impl *AAByteStream __attribute__((swift_private));
typedef struct AAArchiveStream_impl *AAArchiveStream __attribute__((swift_private));
typedef struct AEAContext_impl *AEAContext __attribute__((swift_private));

/* bits: UID=1 GID=2 FLG=4 MOD=8 BTM=16 CTM=32 MTM=64 (o layout do SDK, com a união de campos de bit lida como u32) */
typedef struct {
    uint32_t bits;
    uint32_t uid, gid, flg, mod;
    struct timespec btm, ctm, mtm;
} AAEntryAttributes;

typedef int (*AAEntryMessageProc)(void *_Nullable arg, AAEntryMessage message, const char *path, void *_Nullable data);

/* AAHeader */
AAHeader _Nullable AAHeaderCreate(void);
void AAHeaderDestroy(AAHeader _Nullable header);
AAHeader _Nullable AAHeaderClone(AAHeader header);
int AAHeaderAssign(AAHeader header, AAHeader from);
int AAHeaderClear(AAHeader header);
AAHeader _Nullable AAHeaderCreateWithEncodedData(size_t data_size, const uint8_t *data);
AAHeader _Nullable AAHeaderCreateWithPath(AAFieldKeySet key_set, const char *dir, const char *path, AAFlagSet flags);
uint32_t AAHeaderGetFieldCount(AAHeader header);
int AAHeaderGetKeyIndex(AAHeader header, AAFieldKey key);
int AAHeaderGetFieldType(AAHeader header, uint32_t i);
AAFieldKey AAHeaderGetFieldKey(AAHeader header, uint32_t i);
uint64_t AAHeaderGetPayloadSize(AAHeader header);
int AAHeaderRemoveField(AAHeader header, uint32_t i);
int AAHeaderSetFieldFlag(AAHeader header, uint32_t i, AAFieldKey key);
int AAHeaderSetFieldUInt(AAHeader header, uint32_t i, AAFieldKey key, uint64_t value);
int AAHeaderSetFieldString(AAHeader header, uint32_t i, AAFieldKey key, const char *_Nullable value, size_t length);
int AAHeaderSetFieldHash(AAHeader header, uint32_t i, AAFieldKey key, AAHashFunction hash_function, const uint8_t *value);
int AAHeaderSetFieldTimespec(AAHeader header, uint32_t i, AAFieldKey key, const struct timespec *value);
int AAHeaderSetFieldBlob(AAHeader header, uint32_t i, AAFieldKey key, uint64_t size);
int AAHeaderGetFieldUInt(AAHeader header, uint32_t i, uint64_t *_Nullable value);
int AAHeaderGetFieldString(AAHeader header, uint32_t i, size_t capacity, char *_Nullable value, size_t *_Nullable length);
int AAHeaderGetFieldHash(AAHeader header, uint32_t i, size_t capacity, AAHashFunction *_Nullable hash_function, uint8_t *_Nullable value);
int AAHeaderGetFieldTimespec(AAHeader header, uint32_t i, struct timespec *_Nullable value);
int AAHeaderGetFieldBlob(AAHeader header, uint32_t i, uint64_t *_Nullable size, uint64_t *_Nullable offset);
size_t AAHeaderGetEncodedSize(AAHeader header);
const uint8_t *_Nullable AAHeaderGetEncodedData(AAHeader header);

/* AAFieldKeySet */
AAFieldKeySet _Nullable AAFieldKeySetCreate(void);
AAFieldKeySet _Nullable AAFieldKeySetCreateWithString(const char *s);
AAFieldKeySet _Nullable AAFieldKeySetClone(AAFieldKeySet key_set);
void AAFieldKeySetDestroy(AAFieldKeySet _Nullable key_set);
int AAFieldKeySetClear(AAFieldKeySet key_set);
int AAFieldKeySetContainsKey(AAFieldKeySet key_set, AAFieldKey key);
int AAFieldKeySetInsertKey(AAFieldKeySet key_set, AAFieldKey key);
int AAFieldKeySetRemoveKey(AAFieldKeySet key_set, AAFieldKey key);
int AAFieldKeySetInsertKeySet(AAFieldKeySet key_set, AAFieldKeySet s);
int AAFieldKeySetRemoveKeySet(AAFieldKeySet key_set, AAFieldKeySet s);
int AAFieldKeySetSelectKeySet(AAFieldKeySet key_set, AAFieldKeySet s);
uint32_t AAFieldKeySetGetKeyCount(AAFieldKeySet key_set);
AAFieldKey AAFieldKeySetGetKey(AAFieldKeySet key_set, uint32_t i);
int AAFieldKeySetSerialize(AAFieldKeySet key_set, size_t capacity, char *s);

/* AAEntryXATBlob */
AAEntryXATBlob _Nullable AAEntryXATBlobCreate(void);
AAEntryXATBlob _Nullable AAEntryXATBlobCreateWithEncodedData(const uint8_t *_Nullable data, size_t data_size);
AAEntryXATBlob _Nullable AAEntryXATBlobCreateWithPath(const char *dir, const char *path, AAFlagSet flags);
void AAEntryXATBlobDestroy(AAEntryXATBlob _Nullable xat);
int AAEntryXATBlobClear(AAEntryXATBlob xat);
int AAEntryXATBlobApplyToPath(AAEntryXATBlob xat, const char *dir, const char *path, AAFlagSet flags);
uint32_t AAEntryXATBlobGetEntryCount(AAEntryXATBlob xat);
int AAEntryXATBlobGetEntry(AAEntryXATBlob xat, uint32_t i, size_t key_capacity, char *_Nullable key, size_t *_Nullable key_length,
                           size_t data_capacity, uint8_t *_Nullable data, size_t *_Nullable data_size);
int AAEntryXATBlobSetEntry(AAEntryXATBlob xat, uint32_t i, const char *key, const uint8_t *_Nullable data, size_t data_size);
int AAEntryXATBlobAppendEntry(AAEntryXATBlob xat, const char *key, const uint8_t *_Nullable data, size_t data_size);
int AAEntryXATBlobRemoveEntry(AAEntryXATBlob xat, uint32_t i);
size_t AAEntryXATBlobGetEncodedSize(AAEntryXATBlob xat);
const uint8_t *_Nullable AAEntryXATBlobGetEncodedData(AAEntryXATBlob xat);

/* AAPathList */
AAPathList _Nullable AAPathListCreateWithDirectoryContents(const char *dir, const char *_Nullable path, void *_Nullable msg_data,
                                                           AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
void AAPathListDestroy(AAPathList _Nullable path_list);

/* AAByteStream */
typedef ssize_t (*AAByteStreamWriteProc)(void *_Nullable arg, const void *buf, size_t nbyte);
typedef ssize_t (*AAByteStreamPWriteProc)(void *_Nullable arg, const void *buf, size_t nbyte, off_t offset);
typedef ssize_t (*AAByteStreamReadProc)(void *_Nullable arg, void *buf, size_t nbyte);
typedef ssize_t (*AAByteStreamPReadProc)(void *_Nullable arg, void *buf, size_t nbyte, off_t offset);
typedef off_t (*AAByteStreamSeekProc)(void *_Nullable arg, off_t offset, int whence);
typedef void (*AAByteStreamCancelProc)(void *_Nullable arg);
typedef int (*AAByteStreamCloseProc)(void *_Nullable arg);
AAByteStream _Nullable AACustomByteStreamOpen(void);
void AACustomByteStreamSetData(AAByteStream s, void *_Nullable data);
void AACustomByteStreamSetCloseProc(AAByteStream s, AAByteStreamCloseProc _Nullable proc);
void AACustomByteStreamSetReadProc(AAByteStream s, AAByteStreamReadProc _Nullable proc);
void AACustomByteStreamSetPReadProc(AAByteStream s, AAByteStreamPReadProc _Nullable proc);
void AACustomByteStreamSetWriteProc(AAByteStream s, AAByteStreamWriteProc _Nullable proc);
void AACustomByteStreamSetPWriteProc(AAByteStream s, AAByteStreamPWriteProc _Nullable proc);
void AACustomByteStreamSetSeekProc(AAByteStream s, AAByteStreamSeekProc _Nullable proc);
void AACustomByteStreamSetCancelProc(AAByteStream s, AAByteStreamCancelProc _Nullable proc);
ssize_t AAByteStreamWrite(AAByteStream s, const void *buf, size_t nbyte);
ssize_t AAByteStreamPWrite(AAByteStream s, const void *buf, size_t nbyte, off_t offset);
ssize_t AAByteStreamRead(AAByteStream s, void *buf, size_t nbyte);
ssize_t AAByteStreamPRead(AAByteStream s, void *buf, size_t nbyte, off_t offset);
off_t AAByteStreamSeek(AAByteStream s, off_t offset, int whence);
void AAByteStreamCancel(AAByteStream s);
int AAByteStreamClose(AAByteStream _Nullable s);
off_t AAByteStreamProcess(AAByteStream istream, AAByteStream ostream);
AAByteStream _Nullable AAFileStreamOpenWithFD(int fd, int automatic_close);
AAByteStream _Nullable AAFileStreamOpenWithPath(const char *path, int open_flags, mode_t open_mode);
AAByteStream _Nullable AATempFileStreamOpen(void);
int AASharedBufferPipeOpen(AAByteStream _Nullable *_Nonnull ostream, AAByteStream _Nullable *_Nonnull istream, size_t buffer_capacity);
AAByteStream _Nullable AACompressionOutputStreamOpen(AAByteStream compressed_stream, AACompressionAlgorithm compression_algorithm,
                                                     size_t block_size, AAFlagSet flags, int n_threads);
AAByteStream _Nullable AACompressionOutputStreamOpenExisting(AAByteStream compressed_stream, AAFlagSet flags, int n_threads);
AAByteStream _Nullable AADecompressionInputStreamOpen(AAByteStream compressed_stream, AAFlagSet flags, int n_threads);
AAByteStream _Nullable AADecompressionRandomAccessInputStreamOpen(AAByteStream compressed_stream, size_t alloc_limit, AAFlagSet flags,
                                                                  int n_threads);

/* AAArchiveStream */
typedef int (*AAArchiveStreamWriteHeaderProc)(void *_Nullable arg, AAHeader header);
typedef int (*AAArchiveStreamWriteBlobProc)(void *_Nullable arg, AAFieldKey key, const void *buf, size_t nbyte);
typedef int (*AAArchiveStreamReadHeaderProc)(void *_Nullable arg, AAHeader _Nullable *_Nonnull header);
typedef int (*AAArchiveStreamReadBlobProc)(void *_Nullable arg, AAFieldKey key, void *buf, size_t nbyte);
typedef void (*AAArchiveStreamCancelProc)(void *_Nullable arg);
typedef int (*AAArchiveStreamCloseProc)(void *_Nullable arg);
AAArchiveStream _Nullable AACustomArchiveStreamOpen(void);
void AACustomArchiveStreamSetData(AAArchiveStream s, void *_Nullable data);
void AACustomArchiveStreamSetCloseProc(AAArchiveStream s, AAArchiveStreamCloseProc _Nullable proc);
void AACustomArchiveStreamSetCancelProc(AAArchiveStream s, AAArchiveStreamCancelProc _Nullable proc);
void AACustomArchiveStreamSetWriteHeaderProc(AAArchiveStream s, AAArchiveStreamWriteHeaderProc _Nullable proc);
void AACustomArchiveStreamSetWriteBlobProc(AAArchiveStream s, AAArchiveStreamWriteBlobProc _Nullable proc);
void AACustomArchiveStreamSetReadHeaderProc(AAArchiveStream s, AAArchiveStreamReadHeaderProc _Nullable proc);
void AACustomArchiveStreamSetReadBlobProc(AAArchiveStream s, AAArchiveStreamReadBlobProc _Nullable proc);
int AAArchiveStreamWriteHeader(AAArchiveStream s, AAHeader header);
int AAArchiveStreamWriteBlob(AAArchiveStream s, AAFieldKey key, const void *_Nullable buf, size_t nbyte);
int AAArchiveStreamReadHeader(AAArchiveStream s, AAHeader _Nullable *_Nonnull header);
int AAArchiveStreamReadBlob(AAArchiveStream s, AAFieldKey key, void *_Nullable buf, size_t nbyte);
void AAArchiveStreamCancel(AAArchiveStream s);
int AAArchiveStreamClose(AAArchiveStream _Nullable s);
ssize_t AAArchiveStreamProcess(AAArchiveStream istream, AAArchiveStream ostream, void *_Nullable msg_data,
                               AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
int AAArchiveStreamWritePathList(AAArchiveStream s, AAPathList path_list, AAFieldKeySet key_set, const char *dir,
                                 void *_Nullable msg_data, AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
AAArchiveStream _Nullable AAEncodeArchiveOutputStreamOpen(AAByteStream stream, void *_Nullable msg_data,
                                                          AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
AAArchiveStream _Nullable AADecodeArchiveInputStreamOpen(AAByteStream stream, void *_Nullable msg_data,
                                                         AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
AAArchiveStream _Nullable AAExtractArchiveOutputStreamOpen(const char *dir, void *_Nullable msg_data,
                                                           AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);
AAArchiveStream _Nullable AAConvertArchiveOutputStreamOpen(AAArchiveStream stream, AAFieldKeySet _Nullable insert_key_set,
                                                           AAFieldKeySet _Nullable remove_key_set, void *_Nullable msg_data,
                                                           AAEntryMessageProc _Nullable msg_proc, AAFlagSet flags, int n_threads);

/* AEAContext (só os campos) */
AEAContext _Nullable AEAContextCreateWithProfile(uint32_t profile);
AEAContext _Nullable AEAContextCreateWithEncryptedStream(AAByteStream encrypted_stream);
void AEAContextDestroy(AEAContext _Nullable context);
uint64_t AEAContextGetFieldUInt(AEAContext context, uint32_t field);
int AEAContextSetFieldUInt(AEAContext context, uint32_t field, uint64_t value);
int AEAContextGetFieldBlob(AEAContext context, uint32_t field, uint32_t representation, size_t buf_capacity,
                           uint8_t *_Nullable buf, size_t *_Nullable buf_size);
int AEAContextSetFieldBlob(AEAContext context, uint32_t field, uint32_t representation, const uint8_t *_Nullable buf, size_t buf_size);
int AEAContextGenerateFieldBlob(AEAContext context, uint32_t field);

#pragma clang assume_nonnull end
