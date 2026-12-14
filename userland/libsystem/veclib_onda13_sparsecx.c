/*
 * mOS — vecLib/Sparse (onda 13): as conversões entre os tipos reais e complexos do Sparse Solve
 * (_SparseTo/FromKindComplex, _SparseTo/FromAttributeComplex, _SparseTo/FromStructureComplex) e o
 * _SparseTrap que as macros do SolveImplementation.h chamam num erro de parâmetro.
 *
 * Medido no Accelerate do macOS: os atributos passam só os bits 0..3 (transpose, triangle e os dois
 * bits baixos do kind) e o bit 15 (_allocatedBySparse), nos dois sentidos; o terceiro bit do kind
 * complexo e o conjugate_transpose somem na volta (Hermitian vira Symmetric). Para o SparseKind_t
 * solto, a ida é a identidade e a volta só troca SparseHermitian (7) por SparseSymmetric (3).
 * Código original do mOS (MIT).
 */
#include <stdint.h>

typedef struct { uint32_t bits; } sp_attr_t;   /* SparseAttributes_t e SparseAttributesComplex_t: 4 bytes de campos de bits */
typedef struct {
    int rowCount, columnCount;
    long *columnStarts;
    int *rowIndices;
    sp_attr_t attributes;
    uint8_t blockSize;
} sp_estr_t;   /* SparseMatrixStructure e SparseMatrixStructureComplex têm o mesmo leiaute (32 bytes) */

#define SP_MASCARA 0x800fu

unsigned int _SparseToKindComplex(unsigned int k) { return k; }
unsigned int _SparseFromKindComplex(unsigned int k) { return k == 7u ? 3u : k; }
sp_attr_t _SparseToAttributeComplex(sp_attr_t a) { a.bits &= SP_MASCARA; return a; }
sp_attr_t _SparseFromAttributeComplex(sp_attr_t a) { a.bits &= SP_MASCARA; return a; }
sp_estr_t _SparseToStructureComplex(sp_estr_t s) { s.attributes.bits &= SP_MASCARA; return s; }
sp_estr_t _SparseFromStructureComplex(sp_estr_t s) { s.attributes.bits &= SP_MASCARA; return s; }
void _SparseTrap(void) { __builtin_trap(); }
