/*
 * mOS libSystem — FileProvider.framework: as páginas iniciais da enumeração (NSFileProviderPage é um NSData).
 * O app recebe uma delas em -enumerateItemsForObserver:startingAtPage: e compara com isEqual: para saber a ordem
 * pedida. Os bytes são próprios do mOS (a Apple não documenta o conteúdo); o que vale é serem dois NSData distintos
 * e constantes. São objetos estáticos sem cabeçalho de contagem: imortais, como as constantes do macOS.
 * As outras constantes do framework (NSFileProviderErrorDomain, os identificadores de contêiner...) estão em corpus2.c
 * e as classes em classes_corpus.c.
 */
#include "foundation.h"

extern cx_class_t NSData_fp __asm__("OBJC_CLASS_$_NSData");
typedef struct { cx_class_t *isa; const u8 *bytes; u64 len; } fp_page_t;   /* = nsdata_t de appkit.c */
static const u8 fp_by_date[] = "mOS.NSFileProviderInitialPageSortedByDate";
static const u8 fp_by_name[] = "mOS.NSFileProviderInitialPageSortedByName";
static fp_page_t fp_page_date = {&NSData_fp, fp_by_date, sizeof fp_by_date - 1};
static fp_page_t fp_page_name = {&NSData_fp, fp_by_name, sizeof fp_by_name - 1};
id NSFileProviderInitialPageSortedByDate = (id)&fp_page_date;
id NSFileProviderInitialPageSortedByName = (id)&fp_page_name;
