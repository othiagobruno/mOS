/* mOS libSystem — IOKit: tipos, códigos de retorno e a ponte entre iokit_registro.c, iokit_hid.c e iokit_energia.c.
 *
 * O registro de dispositivos do processo fica em iokit_registro.c. Os dispositivos HID (iokit_hid.c) e o domínio de
 * energia (iokit_energia.c) são entradas desse registro, achadas pelas funções iok_* abaixo. */
#pragma once
#include "foundation.h"
#include "libc.h"

typedef int IOReturn;
typedef u32 io_object_t;

#define IOK_ERR(x) ((IOReturn)(0xe0000000u | (u32)(x)))
#define kIOReturnSuccess         0
#define kIOReturnError           IOK_ERR(0x2bc)
#define kIOReturnNoMemory        IOK_ERR(0x2bd)
#define kIOReturnNoResources     IOK_ERR(0x2be)
#define kIOReturnNoDevice        IOK_ERR(0x2c0)
#define kIOReturnNotPrivileged   IOK_ERR(0x2c1)
#define kIOReturnBadArgument     IOK_ERR(0x2c2)
#define kIOReturnExclusiveAccess IOK_ERR(0x2c5)
#define kIOReturnUnsupported     IOK_ERR(0x2c7)
#define kIOReturnNotOpen         IOK_ERR(0x2cd)
#define kIOReturnNotReadable     IOK_ERR(0x2ce)
#define kIOReturnNotWritable     IOK_ERR(0x2cf)
#define kIOReturnBusy            IOK_ERR(0x2d5)
#define kIOReturnTimeout         IOK_ERR(0x2d6)
#define kIOReturnNotReady        IOK_ERR(0x2d8)
#define kIOReturnNoSpace         IOK_ERR(0x2db)
#define kIOReturnNotPermitted    IOK_ERR(0x2e2)
#define kIOReturnUnderrun        IOK_ERR(0x2e7)
#define kIOReturnNotFound        IOK_ERR(0x2f0)
#define kIOReturnInvalid         IOK_ERR(0x1)
#define IOK_KERN_INVALID_ARGUMENT 4
#define IOK_KERN_INVALID_NAME     15

id objc_retain(id o);
void objc_release(id o);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strncpy(char *d, const char *s, size_t n);
id CFDataCreate(void *alloc, const u8 *bytes, long n);
u64 CFGetTypeID(id o);

/* dicionário CF mutável novo (+1) e valores CF (+1) */
id iok_dict(void);
id iok_str(const char *s);
id iok_num(i64 v);
id iok_bool(int v);
id iok_data(const void *p, long n);
/* igualdade de valores de propriedade: números pelo valor inteiro, o resto por -isEqual: */
int iok_value_equal(id a, id b);
/* valor inteiro de um CFNumber/CFBoolean; *ok = 0 quando não é número */
i64 iok_int_of(id v, int *ok);

/* registro (iokit_registro.c) */
int iok_node_of(io_object_t h);                 /* índice da entrada ou -1 */
io_object_t iok_node_handle(int n);
id iok_node_props(int n);                       /* dicionário da entrada (sem +1) */
u64 iok_node_id(int n);
const char *iok_node_name(int n);
int iok_node_conforms(int n, const char *cls);
int iok_node_matches(int n, id matching);
int iok_node_by_id(u64 entry_id);
int iok_node_by_class(const char *cls, int nth);  /* n-ésima entrada (0, 1...) que conforma a cls; -1 = fim */
void iok_node_retain(int n);                    /* +1 na contagem do usuário (IOObjectRetain) */
int iok_connect_node(io_object_t connect);      /* entrada de uma conexão de IOServiceOpen ou -1 */
id iok_connect_property(io_object_t connect, id name);   /* gravado por IOConnectSetCFProperty (sem +1) */

/* registry IDs dos serviços HID: os mesmos de iohid_eventsystem.c */
#define IOK_HID_KEYBOARD_ID 0x100000501ULL
#define IOK_HID_POINTER_ID  0x100000502ULL
