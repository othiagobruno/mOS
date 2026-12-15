/* mOS — Accelerate/LAPACK: DTGEX2/DTGEXC/DTGSEN/DTGSNA e STG* (32 e ILP64).
 * Restaurados após a deduplicação do commit 1638df8f ter apagado os invólucros e os nomes.
 * Incluído depois de x6 (g_tgsen está em x6a) e de x5n. */
void mla5_dtgex2_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16}; g_tgex2(K_D, 4, a); }
void mla5_dtgexc_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15}; g_tgexc(K_D, 4, a); }
void mla5_dtgsen_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19, void *a20, void *a21, void *a22, void *a23, void *a24) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24}; g_tgsen(K_D, 4, a); }
void mla5_dtgsna_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19}; g_tgsna(K_D, 4, a); }
void mla5_stgex2_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16}; g_tgex2(K_S, 4, a); }
void mla5_stgexc_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15}; g_tgexc(K_S, 4, a); }
void mla5_stgsen_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19, void *a20, void *a21, void *a22, void *a23, void *a24) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24}; g_tgsen(K_S, 4, a); }
void mla5_stgsna_32(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19}; g_tgsna(K_S, 4, a); }
void mla5_dtgex2_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16}; g_tgex2(K_D, 8, a); }
void mla5_dtgexc_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15}; g_tgexc(K_D, 8, a); }
void mla5_dtgsen_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19, void *a20, void *a21, void *a22, void *a23, void *a24) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24}; g_tgsen(K_D, 8, a); }
void mla5_dtgsna_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19}; g_tgsna(K_D, 8, a); }
void mla5_stgex2_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16}; g_tgex2(K_S, 8, a); }
void mla5_stgexc_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15}; g_tgexc(K_S, 8, a); }
void mla5_stgsen_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19, void *a20, void *a21, void *a22, void *a23, void *a24) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24}; g_tgsen(K_S, 8, a); }
void mla5_stgsna_64(void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15, void *a16, void *a17, void *a18, void *a19) { void *a[] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19}; g_tgsna(K_S, 8, a); }
MLA_NOME(mla5_r1, "DTGEX2", mla5_dtgex2_32)
MLA_NOME(mla5_r2, "DTGEX2_", mla5_dtgex2_32)
MLA_NOME(mla5_r3, "DTGEXC", mla5_dtgexc_32)
MLA_NOME(mla5_r4, "DTGEXC_", mla5_dtgexc_32)
MLA_NOME(mla5_r5, "DTGSEN", mla5_dtgsen_32)
MLA_NOME(mla5_r6, "DTGSEN_", mla5_dtgsen_32)
MLA_NOME(mla5_r7, "DTGSNA", mla5_dtgsna_32)
MLA_NOME(mla5_r8, "DTGSNA_", mla5_dtgsna_32)
MLA_NOME(mla5_r9, "STGEX2", mla5_stgex2_32)
MLA_NOME(mla5_r10, "STGEX2_", mla5_stgex2_32)
MLA_NOME(mla5_r11, "STGEXC", mla5_stgexc_32)
MLA_NOME(mla5_r12, "STGEXC_", mla5_stgexc_32)
MLA_NOME(mla5_r13, "STGSEN", mla5_stgsen_32)
MLA_NOME(mla5_r14, "STGSEN_", mla5_stgsen_32)
MLA_NOME(mla5_r15, "STGSNA", mla5_stgsna_32)
MLA_NOME(mla5_r16, "STGSNA_", mla5_stgsna_32)
MLA_NOME(mla5_r17, "dtgex2", mla5_dtgex2_32)
MLA_NOME(mla5_r18, "dtgex2$NEWLAPACK", mla5_dtgex2_32)
MLA_NOME(mla5_r19, "dtgex2$NEWLAPACK$ILP64", mla5_dtgex2_64)
MLA_NOME(mla5_r20, "dtgex2_", mla5_dtgex2_32)
MLA_NOME(mla5_r21, "dtgexc", mla5_dtgexc_32)
MLA_NOME(mla5_r22, "dtgexc$NEWLAPACK", mla5_dtgexc_32)
MLA_NOME(mla5_r23, "dtgexc$NEWLAPACK$ILP64", mla5_dtgexc_64)
MLA_NOME(mla5_r24, "dtgexc_", mla5_dtgexc_32)
MLA_NOME(mla5_r25, "dtgsen", mla5_dtgsen_32)
MLA_NOME(mla5_r26, "dtgsen$NEWLAPACK", mla5_dtgsen_32)
MLA_NOME(mla5_r27, "dtgsen$NEWLAPACK$ILP64", mla5_dtgsen_64)
MLA_NOME(mla5_r28, "dtgsen_", mla5_dtgsen_32)
MLA_NOME(mla5_r29, "dtgsna", mla5_dtgsna_32)
MLA_NOME(mla5_r30, "dtgsna$NEWLAPACK", mla5_dtgsna_32)
MLA_NOME(mla5_r31, "dtgsna$NEWLAPACK$ILP64", mla5_dtgsna_64)
MLA_NOME(mla5_r32, "dtgsna_", mla5_dtgsna_32)
MLA_NOME(mla5_r33, "stgex2", mla5_stgex2_32)
MLA_NOME(mla5_r34, "stgex2$NEWLAPACK", mla5_stgex2_32)
MLA_NOME(mla5_r35, "stgex2$NEWLAPACK$ILP64", mla5_stgex2_64)
MLA_NOME(mla5_r36, "stgex2_", mla5_stgex2_32)
MLA_NOME(mla5_r37, "stgexc", mla5_stgexc_32)
MLA_NOME(mla5_r38, "stgexc$NEWLAPACK", mla5_stgexc_32)
MLA_NOME(mla5_r39, "stgexc$NEWLAPACK$ILP64", mla5_stgexc_64)
MLA_NOME(mla5_r40, "stgexc_", mla5_stgexc_32)
MLA_NOME(mla5_r41, "stgsen", mla5_stgsen_32)
MLA_NOME(mla5_r42, "stgsen$NEWLAPACK", mla5_stgsen_32)
MLA_NOME(mla5_r43, "stgsen$NEWLAPACK$ILP64", mla5_stgsen_64)
MLA_NOME(mla5_r44, "stgsen_", mla5_stgsen_32)
MLA_NOME(mla5_r45, "stgsna", mla5_stgsna_32)
MLA_NOME(mla5_r46, "stgsna$NEWLAPACK", mla5_stgsna_32)
MLA_NOME(mla5_r47, "stgsna$NEWLAPACK$ILP64", mla5_stgsna_64)
MLA_NOME(mla5_r48, "stgsna_", mla5_stgsna_32)
