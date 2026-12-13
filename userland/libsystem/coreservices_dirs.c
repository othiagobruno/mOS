/*
 * mOS libSystem — libsystem_coreservices: a enumeração de pastas padrão com os nomes antigos
 * (NSSystemDirectories.h) e o nome "private" do sysdir. A tabela e o estado são os do sysdir (foundationsys.c);
 * NSSearchPathDirectory/NSSearchPathDomainMask têm os mesmos valores que sysdir_search_path_*.
 */
#include "sys.h"

u32 sysdir_start_search_path_enumeration(u32 dir, u32 mask);
u32 sysdir_get_next_search_path_enumeration(u32 state, char *path);

u32 NSStartSearchPathEnumeration(u32 dir, u32 mask) { return sysdir_start_search_path_enumeration(dir, mask); }
u32 NSGetNextSearchPathEnumeration(u32 state, char *path) { return sysdir_get_next_search_path_enumeration(state, path); }
/* as variantes "private" aceitam também os domínios internos; o mOS só tem os quatro públicos */
u32 NSStartSearchPathEnumerationPrivate(u32 dir, u32 mask) { return sysdir_start_search_path_enumeration(dir, mask); }
u32 sysdir_start_search_path_enumeration_private(u32 dir, u32 mask) { return sysdir_start_search_path_enumeration(dir, mask); }
