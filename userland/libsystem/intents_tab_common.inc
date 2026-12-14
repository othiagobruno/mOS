/* Intents e Core Spotlight — tabela comum gerada: trampolins por assinatura, seletores de init/fábrica com os
 * tipos e as chaves, apelidos de acessores. Não edite à mão (cabeçalho de intents_classes.c). */
static id TH_n_v(id s, SEL c) {
    return inc_new(s, c, 0, 0);
}
static id TH_n_B(id s, SEL c, BOOL a0) {
    inc_arg_t v[1];
    v[0].b = a0;
    return inc_new(s, c, v, 1);
}
static id TH_n_d(id s, SEL c, double a0) {
    inc_arg_t v[1];
    v[0].d = a0;
    return inc_new(s, c, v, 1);
}
static id TH_n_o(id s, SEL c, id a0) {
    inc_arg_t v[1];
    v[0].o = a0;
    return inc_new(s, c, v, 1);
}
static id TH_n_oq(id s, SEL c, id a0, long a1) {
    inc_arg_t v[2];
    v[0].o = a0;
    v[1].q = a1;
    return inc_new(s, c, v, 2);
}
static id TH_n_q(id s, SEL c, long a0) {
    inc_arg_t v[1];
    v[0].q = a0;
    return inc_new(s, c, v, 1);
}
static id TH_i_Roo(id s, SEL c, inc_range_t a0, id a1, id a2) {
    inc_arg_t v[3];
    v[0].r = a0;
    v[1].o = a1;
    v[2].o = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_o(id s, SEL c, id a0) {
    inc_arg_t v[1];
    v[0].o = a0;
    return inc_init(s, c, v, 1);
}
static id TH_i_oo(id s, SEL c, id a0, id a1) {
    inc_arg_t v[2];
    v[0].o = a0;
    v[1].o = a1;
    return inc_init(s, c, v, 2);
}
static id TH_i_ooo(id s, SEL c, id a0, id a1, id a2) {
    inc_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_oooo(id s, SEL c, id a0, id a1, id a2, id a3) {
    inc_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_ooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4) {
    inc_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_oooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_oooooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5, id a6, id a7) {
    inc_arg_t v[8];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_oooooq(id s, SEL c, id a0, id a1, id a2, id a3, id a4, long a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].q = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_oooooqo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, long a5, id a6) {
    inc_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    return inc_init(s, c, v, 7);
}
static id TH_i_ooooq(id s, SEL c, id a0, id a1, id a2, id a3, long a4) {
    inc_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].q = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_ooooqooqoqq(id s, SEL c, id a0, id a1, id a2, id a3, long a4, id a5, id a6, long a7, id a8, long a9, long a10) {
    inc_arg_t v[11];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].q = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].q = a7;
    v[8].o = a8;
    v[9].q = a9;
    v[10].q = a10;
    return inc_init(s, c, v, 11);
}
static id TH_i_ooooqooqoqqo(id s, SEL c, id a0, id a1, id a2, id a3, long a4, id a5, id a6, long a7, id a8, long a9, long a10, id a11) {
    inc_arg_t v[12];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].q = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].q = a7;
    v[8].o = a8;
    v[9].q = a9;
    v[10].q = a10;
    v[11].o = a11;
    return inc_init(s, c, v, 12);
}
static id TH_i_ooooqqo(id s, SEL c, id a0, id a1, id a2, id a3, long a4, long a5, id a6) {
    inc_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].q = a4;
    v[5].q = a5;
    v[6].o = a6;
    return inc_init(s, c, v, 7);
}
static id TH_i_oooqo(id s, SEL c, id a0, id a1, id a2, long a3, id a4) {
    inc_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_oooqoooo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, id a5, id a6, id a7) {
    inc_arg_t v[8];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_oooqooooo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, id a5, id a6, id a7, id a8) {
    inc_arg_t v[9];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].o = a8;
    return inc_init(s, c, v, 9);
}
static id TH_i_oooqoooooo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, id a5, id a6, id a7, id a8, id a9) {
    inc_arg_t v[10];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].o = a8;
    v[9].o = a9;
    return inc_init(s, c, v, 10);
}
static id TH_i_oooqooooooo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, id a5, id a6, id a7, id a8, id a9, id a10) {
    inc_arg_t v[11];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].o = a8;
    v[9].o = a9;
    v[10].o = a10;
    return inc_init(s, c, v, 11);
}
static id TH_i_oooqoq(id s, SEL c, id a0, id a1, id a2, long a3, id a4, long a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_oooqoqo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, long a5, id a6) {
    inc_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    return inc_init(s, c, v, 7);
}
static id TH_i_oooqoqoo(id s, SEL c, id a0, id a1, id a2, long a3, id a4, long a5, id a6, id a7) {
    inc_arg_t v[8];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    v[7].o = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_ooq(id s, SEL c, id a0, id a1, long a2) {
    inc_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_ooqo(id s, SEL c, id a0, id a1, long a2, id a3) {
    inc_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_ooqoo(id s, SEL c, id a0, id a1, long a2, id a3, id a4) {
    inc_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_ooqooo(id s, SEL c, id a0, id a1, long a2, id a3, id a4, id a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_ooqoooo(id s, SEL c, id a0, id a1, long a2, id a3, id a4, id a5, id a6) {
    inc_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    return inc_init(s, c, v, 7);
}
static id TH_i_ooqooqo(id s, SEL c, id a0, id a1, long a2, id a3, id a4, long a5, id a6) {
    inc_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    return inc_init(s, c, v, 7);
}
static id TH_i_ooqqo(id s, SEL c, id a0, id a1, long a2, long a3, id a4) {
    inc_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_ooqqoo(id s, SEL c, id a0, id a1, long a2, long a3, id a4, id a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].o = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_ooqqoqoq(id s, SEL c, id a0, id a1, long a2, long a3, id a4, long a5, id a6, long a7) {
    inc_arg_t v[8];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    v[7].q = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_ooqqoqoqo(id s, SEL c, id a0, id a1, long a2, long a3, id a4, long a5, id a6, long a7, id a8) {
    inc_arg_t v[9];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    v[7].q = a7;
    v[8].o = a8;
    return inc_init(s, c, v, 9);
}
static id TH_i_ooqqoqoqqqo(id s, SEL c, id a0, id a1, long a2, long a3, id a4, long a5, id a6, long a7, long a8, long a9, id a10) {
    inc_arg_t v[11];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].q = a5;
    v[6].o = a6;
    v[7].q = a7;
    v[8].q = a8;
    v[9].q = a9;
    v[10].o = a10;
    return inc_init(s, c, v, 11);
}
static id TH_i_oq(id s, SEL c, id a0, long a1) {
    inc_arg_t v[2];
    v[0].o = a0;
    v[1].q = a1;
    return inc_init(s, c, v, 2);
}
static id TH_i_oqo(id s, SEL c, id a0, long a1, id a2) {
    inc_arg_t v[3];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_oqoo(id s, SEL c, id a0, long a1, id a2, id a3) {
    inc_arg_t v[4];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_oqoooo(id s, SEL c, id a0, long a1, id a2, id a3, id a4, id a5) {
    inc_arg_t v[6];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return inc_init(s, c, v, 6);
}
static id TH_i_oqoq(id s, SEL c, id a0, long a1, id a2, long a3) {
    inc_arg_t v[4];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].q = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_oqq(id s, SEL c, id a0, long a1, long a2) {
    inc_arg_t v[3];
    v[0].o = a0;
    v[1].q = a1;
    v[2].q = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_oqqooooo(id s, SEL c, id a0, long a1, long a2, id a3, id a4, id a5, id a6, id a7) {
    inc_arg_t v[8];
    v[0].o = a0;
    v[1].q = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_oqqoooooq(id s, SEL c, id a0, long a1, long a2, id a3, id a4, id a5, id a6, id a7, long a8) {
    inc_arg_t v[9];
    v[0].o = a0;
    v[1].q = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].q = a8;
    return inc_init(s, c, v, 9);
}
static id TH_i_q(id s, SEL c, long a0) {
    inc_arg_t v[1];
    v[0].q = a0;
    return inc_init(s, c, v, 1);
}
static id TH_i_qo(id s, SEL c, long a0, id a1) {
    inc_arg_t v[2];
    v[0].q = a0;
    v[1].o = a1;
    return inc_init(s, c, v, 2);
}
static id TH_i_qoo(id s, SEL c, long a0, id a1, id a2) {
    inc_arg_t v[3];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    return inc_init(s, c, v, 3);
}
static id TH_i_qooo(id s, SEL c, long a0, id a1, id a2, id a3) {
    inc_arg_t v[4];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_qoooo(id s, SEL c, long a0, id a1, id a2, id a3, id a4) {
    inc_arg_t v[5];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    return inc_init(s, c, v, 5);
}
static id TH_i_qooq(id s, SEL c, long a0, id a1, id a2, long a3) {
    inc_arg_t v[4];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_qoqo(id s, SEL c, long a0, id a1, long a2, id a3) {
    inc_arg_t v[4];
    v[0].q = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    return inc_init(s, c, v, 4);
}
static id TH_i_qq(id s, SEL c, long a0, long a1) {
    inc_arg_t v[2];
    v[0].q = a0;
    v[1].q = a1;
    return inc_init(s, c, v, 2);
}
static id TH_i_qqoooooo(id s, SEL c, long a0, long a1, id a2, id a3, id a4, id a5, id a6, id a7) {
    inc_arg_t v[8];
    v[0].q = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return inc_init(s, c, v, 8);
}
static id TH_i_qqooooooqo(id s, SEL c, long a0, long a1, id a2, id a3, id a4, id a5, id a6, id a7, long a8, id a9) {
    inc_arg_t v[10];
    v[0].q = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].q = a8;
    v[9].o = a9;
    return inc_init(s, c, v, 10);
}
static id TH_i_qqq(id s, SEL c, long a0, long a1, long a2) {
    inc_arg_t v[3];
    v[0].q = a0;
    v[1].q = a1;
    v[2].q = a2;
    return inc_init(s, c, v, 3);
}

static const inc_desc_t INC_DESC[] = {
    {"applePayPaymentMethod", 0, "", "", 0},
    {"canceledByService", 0, "", "", "canceled=1"},
    {"canceledByUser", 0, "", "", "canceled=1"},
    {"canceledMissedPickup", 0, "", "", "canceled=1,missedPickup=1"},
    {"completed", 0, "", "", "completed=1"},
    {"completedWithOutstandingFeedbackType:", 0, "q", "feedbackType", "completed=1"},
    {"completedWithOutstandingPaymentAmount:", 0, "o", "paymentAmount", "completed=1,outstanding=1"},
    {"completedWithSettledPaymentAmount:", 0, "o", "paymentAmount", "completed=1,outstanding=0"},
    {"confirmationRequiredWithAccountTypeToConfirm:", 0, "q", "accountTypeToConfirm", 0},
    {"confirmationRequiredWithBalanceTypeToConfirm:", 0, "q", "balanceTypeToConfirm", 0},
    {"confirmationRequiredWithBillPayeeToConfirm:", 0, "o", "billPayeeToConfirm", 0},
    {"confirmationRequiredWithBillTypeToConfirm:", 0, "q", "billTypeToConfirm", 0},
    {"confirmationRequiredWithCallCapabilityToConfirm:", 0, "q", "callCapabilityToConfirm", 0},
    {"confirmationRequiredWithCallDestinationTypeToConfirm:", 0, "q", "callDestinationTypeToConfirm", 0},
    {"confirmationRequiredWithCallRecordToConfirm:", 0, "o", "callRecordToConfirm", 0},
    {"confirmationRequiredWithCallRecordTypeOptionsToConfirm:", 0, "q", "callRecordTypeOptionsToConfirm", 0},
    {"confirmationRequiredWithCallRecordTypeToConfirm:", 0, "q", "callRecordTypeToConfirm", 0},
    {"confirmationRequiredWithCarAirCirculationModeToConfirm:", 0, "q", "carAirCirculationModeToConfirm", 0},
    {"confirmationRequiredWithCarAudioSourceToConfirm:", 0, "q", "carAudioSourceToConfirm", 0},
    {"confirmationRequiredWithCarDefrosterToConfirm:", 0, "q", "carDefrosterToConfirm", 0},
    {"confirmationRequiredWithCarSeatToConfirm:", 0, "q", "carSeatToConfirm", 0},
    {"confirmationRequiredWithCarSignalOptionsToConfirm:", 0, "q", "carSignalOptionsToConfirm", 0},
    {"confirmationRequiredWithCurrencyAmountToConfirm:", 0, "o", "currencyAmountToConfirm", 0},
    {"confirmationRequiredWithDateComponentsToConfirm:", 0, "o", "dateComponentsToConfirm", 0},
    {"confirmationRequiredWithDateSearchTypeToConfirm:", 0, "q", "dateSearchTypeToConfirm", 0},
    {"confirmationRequiredWithEnergyToConfirm:", 0, "o", "energyToConfirm", 0},
    {"confirmationRequiredWithFileToConfirm:", 0, "o", "fileToConfirm", 0},
    {"confirmationRequiredWithLengthToConfirm:", 0, "o", "lengthToConfirm", 0},
    {"confirmationRequiredWithLocationSearchTypeToConfirm:", 0, "q", "locationSearchTypeToConfirm", 0},
    {"confirmationRequiredWithMassToConfirm:", 0, "o", "massToConfirm", 0},
    {"confirmationRequiredWithMediaAffinityTypeToConfirm:", 0, "q", "mediaAffinityTypeToConfirm", 0},
    {"confirmationRequiredWithMediaDestinationToConfirm:", 0, "o", "mediaDestinationToConfirm", 0},
    {"confirmationRequiredWithMediaItemToConfirm:", 0, "o", "mediaItemToConfirm", 0},
    {"confirmationRequiredWithMessageAttributeOptionsToConfirm:", 0, "q", "messageAttributeOptionsToConfirm", 0},
    {"confirmationRequiredWithMessageAttributeToConfirm:", 0, "q", "messageAttributeToConfirm", 0},
    {"confirmationRequiredWithNoteContentToConfirm:", 0, "o", "noteContentToConfirm", 0},
    {"confirmationRequiredWithNoteContentTypeToConfirm:", 0, "q", "noteContentTypeToConfirm", 0},
    {"confirmationRequiredWithNoteToConfirm:", 0, "o", "noteToConfirm", 0},
    {"confirmationRequiredWithNotebookItemTypeToConfirm:", 0, "q", "notebookItemTypeToConfirm", 0},
    {"confirmationRequiredWithOutgoingMessageTypeToConfirm:", 0, "q", "outgoingMessageTypeToConfirm", 0},
    {"confirmationRequiredWithPaymentAccountToConfirm:", 0, "o", "paymentAccountToConfirm", 0},
    {"confirmationRequiredWithPaymentAmountToConfirm:", 0, "o", "paymentAmountToConfirm", 0},
    {"confirmationRequiredWithPaymentMethodToConfirm:", 0, "o", "paymentMethodToConfirm", 0},
    {"confirmationRequiredWithPaymentStatusToConfirm:", 0, "q", "paymentStatusToConfirm", 0},
    {"confirmationRequiredWithPlacemarkToConfirm:", 0, "o", "placemarkToConfirm", 0},
    {"confirmationRequiredWithPlaybackQueueLocationToConfirm:", 0, "q", "playbackQueueLocationToConfirm", 0},
    {"confirmationRequiredWithPlaybackRepeatModeToConfirm:", 0, "q", "playbackRepeatModeToConfirm", 0},
    {"confirmationRequiredWithRadioTypeToConfirm:", 0, "q", "radioTypeToConfirm", 0},
    {"confirmationRequiredWithRelativeReferenceToConfirm:", 0, "q", "relativeReferenceToConfirm", 0},
    {"confirmationRequiredWithRelativeSettingToConfirm:", 0, "q", "relativeSettingToConfirm", 0},
    {"confirmationRequiredWithRestaurantGuestToConfirm:", 0, "o", "restaurantGuestToConfirm", 0},
    {"confirmationRequiredWithRestaurantToConfirm:", 0, "o", "restaurantToConfirm", 0},
    {"confirmationRequiredWithSpatialEventTriggerToConfirm:", 0, "o", "spatialEventTriggerToConfirm", 0},
    {"confirmationRequiredWithSpeedToConfirm:", 0, "o", "speedToConfirm", 0},
    {"confirmationRequiredWithStringToConfirm:", 0, "o", "stringToConfirm", 0},
    {"confirmationRequiredWithTaskListToConfirm:", 0, "o", "taskListToConfirm", 0},
    {"confirmationRequiredWithTaskListToConfirm:forReason:", 0, "oq", "taskListToConfirm,reason", 0},
    {"confirmationRequiredWithTaskPriorityToConfirm:", 0, "q", "taskPriorityToConfirm", 0},
    {"confirmationRequiredWithTaskStatusToConfirm:", 0, "q", "taskStatusToConfirm", 0},
    {"confirmationRequiredWithTaskToConfirm:", 0, "o", "taskToConfirm", 0},
    {"confirmationRequiredWithTemperatureToConfirm:", 0, "o", "temperatureToConfirm", 0},
    {"confirmationRequiredWithTemporalEventTriggerToConfirm:", 0, "o", "temporalEventTriggerToConfirm", 0},
    {"confirmationRequiredWithTemporalEventTriggerTypeOptionsToConfirm:", 0, "q", "temporalEventTriggerTypeOptionsToConfirm", 0},
    {"confirmationRequiredWithURLToConfirm:", 0, "o", "urlToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INAccountTypeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INBillTypeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INBooleanResolutionResult", "o", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INCarAirCirculationModeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INCarAudioSourceResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INCarDefrosterResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INCarSeatResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INCarSignalOptionsResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INDoubleResolutionResult", "o", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INMessageAttributeOptionsResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INMessageAttributeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INPaymentStatusResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INRadioTypeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INRelativeReferenceResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INRelativeSettingResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INWorkoutGoalUnitTypeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithValueToConfirm:", "INWorkoutLocationTypeResolutionResult", "q", "valueToConfirm", 0},
    {"confirmationRequiredWithVisualCodeTypeToConfirm:", 0, "q", "visualCodeTypeToConfirm", 0},
    {"confirmationRequiredWithVolumeToConfirm:", 0, "o", "volumeToConfirm", 0},
    {"confirmationRequiredWithWorkoutGoalUnitTypeToConfirm:", 0, "q", "workoutGoalUnitTypeToConfirm", 0},
    {"confirmationRequiredWithWorkoutLocationTypeToConfirm:", 0, "q", "workoutLocationTypeToConfirm", 0},
    {"disambiguationWithBillPayeesToDisambiguate:", 0, "o", "billPayeesToDisambiguate", 0},
    {"disambiguationWithCallRecordsToDisambiguate:", 0, "o", "callRecordsToDisambiguate", 0},
    {"disambiguationWithCurrencyAmountsToDisambiguate:", 0, "o", "currencyAmountsToDisambiguate", 0},
    {"disambiguationWithDateComponentsToDisambiguate:", 0, "o", "dateComponentsToDisambiguate", 0},
    {"disambiguationWithEnergyToDisambiguate:", 0, "o", "energyToDisambiguate", 0},
    {"disambiguationWithFilesToDisambiguate:", 0, "o", "filesToDisambiguate", 0},
    {"disambiguationWithLengthsToDisambiguate:", 0, "o", "lengthsToDisambiguate", 0},
    {"disambiguationWithMassToDisambiguate:", 0, "o", "massToDisambiguate", 0},
    {"disambiguationWithMediaDestinationsToDisambiguate:", 0, "o", "mediaDestinationsToDisambiguate", 0},
    {"disambiguationWithMediaItemsToDisambiguate:", 0, "o", "mediaItemsToDisambiguate", 0},
    {"disambiguationWithNoteContentsToDisambiguate:", 0, "o", "noteContentsToDisambiguate", 0},
    {"disambiguationWithNotebookItemTypesToDisambiguate:", 0, "o", "notebookItemTypesToDisambiguate", 0},
    {"disambiguationWithNotesToDisambiguate:", 0, "o", "notesToDisambiguate", 0},
    {"disambiguationWithPaymentAccountsToDisambiguate:", 0, "o", "paymentAccountsToDisambiguate", 0},
    {"disambiguationWithPaymentAmountsToDisambiguate:", 0, "o", "paymentAmountsToDisambiguate", 0},
    {"disambiguationWithPaymentMethodsToDisambiguate:", 0, "o", "paymentMethodsToDisambiguate", 0},
    {"disambiguationWithPlacemarksToDisambiguate:", 0, "o", "placemarksToDisambiguate", 0},
    {"disambiguationWithRestaurantGuestsToDisambiguate:", 0, "o", "restaurantGuestsToDisambiguate", 0},
    {"disambiguationWithRestaurantsToDisambiguate:", 0, "o", "restaurantsToDisambiguate", 0},
    {"disambiguationWithSpatialEventTriggersToDisambiguate:", 0, "o", "spatialEventTriggersToDisambiguate", 0},
    {"disambiguationWithSpeedToDisambiguate:", 0, "o", "speedToDisambiguate", 0},
    {"disambiguationWithStringsToDisambiguate:", 0, "o", "stringsToDisambiguate", 0},
    {"disambiguationWithTaskListsToDisambiguate:", 0, "o", "taskListsToDisambiguate", 0},
    {"disambiguationWithTasksToDisambiguate:", 0, "o", "tasksToDisambiguate", 0},
    {"disambiguationWithTemperaturesToDisambiguate:", 0, "o", "temperaturesToDisambiguate", 0},
    {"disambiguationWithTemporalEventTriggersToDisambiguate:", 0, "o", "temporalEventTriggersToDisambiguate", 0},
    {"disambiguationWithURLsToDisambiguate:", 0, "o", "urlsToDisambiguate", 0},
    {"disambiguationWithVolumeToDisambiguate:", 0, "o", "volumeToDisambiguate", 0},
    {"initWithAccountNickname:accountType:organizationName:requestedBalanceType:", 0, "oqoq", "accountNickname,accountType,organizationName,requestedBalanceType", 0},
    {"initWithAirline:flightNumber:boardingTime:flightDuration:departureAirportGate:arrivalAirportGate:", 0, "oooooo", "airline,flightNumber,boardingTime,flightDuration,departureAirportGate,arrivalAirportGate", 0},
    {"initWithAirport:terminal:gate:", 0, "ooo", "airport,terminal,gate", 0},
    {"initWithAmount:balanceType:", 0, "oq", "amount,balanceType", 0},
    {"initWithAmount:currencyCode:", 0, "oo", "amount,currencyCode", 0},
    {"initWithAmountType:amount:", 0, "qo", "amountType,amount", 0},
    {"initWithAudioRoute:callIdentifier:", 0, "qo", "audioRoute,callIdentifier", 0},
    {"initWithAudioSource:relativeAudioSourceReference:", 0, "qq", "audioSource,relativeAudioSourceReference", 0},
    {"initWithAvailableBookings:code:userActivity:", 0, "oqo", "availableBookings,code,userActivity", 0},
    {"initWithBillPayee:fromAccount:transactionAmount:transactionScheduledDate:transactionNote:billType:dueDate:", 0, "oooooqo", "billPayee,fromAccount,transactionAmount,transactionScheduledDate,transactionNote,billType,dueDate", 0},
    {"initWithBillPayee:paymentDateRange:billType:status:dueDateRange:", 0, "ooqqo", "billPayee,paymentDateRange,billType,status,dueDateRange", 0},
    {"initWithBillType:paymentStatus:billPayee:amountDue:minimumDue:lateFee:dueDate:paymentDate:", 0, "qqoooooo", "billType,paymentStatus,billPayee,amountDue,minimumDue,lateFee,dueDate,paymentDate", 0},
    {"initWithBluetoothIdentifier:iAP2Identifier:", 0, "oo", "bluetoothIdentifier,iAP2Identifier", 0},
    {"initWithCallIdentifier:", 0, "o", "callIdentifier", 0},
    {"initWithCallRecordResolutionResult:", 0, "o", "<copy", 0},
    {"initWithCallType:dateCreated:recipient:callCapabilities:", 0, "qooq", "callType,dateCreated,recipient,callCapabilities", 0},
    {"initWithCarIdentifier:displayName:year:make:model:color:headUnit:supportedChargingConnectors:", 0, "oooooooo", "carIdentifier,displayName,year,make,model,color,headUnit,supportedChargingConnectors", 0},
    {"initWithCarName:", 0, "o", "carName", 0},
    {"initWithCarName:signals:", 0, "oq", "carName,signals", 0},
    {"initWithCategory:name:eventDuration:location:", 0, "qooo", "category,name,eventDuration,location", 0},
    {"initWithCode:userActivity:", 0, "qo", "code,userActivity", 0},
    {"initWithCurrencyAmountResolutionResult:", 0, "o", "<copy", 0},
    {"initWithDateComponentsRange:", 0, "o", "dateComponentsRange", 0},
    {"initWithDateCreated:locationCreated:albumName:searchTerms:includedAttributes:excludedAttributes:peopleInPhoto:", 0, "ooooqqo", "dateCreated,locationCreated,albumName,searchTerms,includedAttributes,excludedAttributes,peopleInPhoto", 0},
    {"initWithDateCreated:recipient:callCapabilities:callTypes:unseen:", 0, "ooqqo", "dateCreated,recipient,callCapabilities,callTypes,unseen", 0},
    {"initWithDefaultPartySize:defaultBookingDate:code:userActivity:", 0, "qoqo", "defaultPartySize,defaultBookingDate,code,userActivity", 0},
    {"initWithDisplayName:handles:handleIdentifier:", 0, "ooo", "displayName,handles,handleIdentifier", 0},
    {"initWithDoubleResolutionResult:", 0, "o", "<copy", 0},
    {"initWithEnable:defroster:", 0, "oq", "enable,defroster", 0},
    {"initWithEnable:defroster:carName:", 0, "oqo", "enable,defroster,carName", 0},
    {"initWithEnableFan:enableAirConditioner:enableClimateControl:enableAutoMode:airCirculationMode:fanSpeedIndex:fanSpeedPercentage:relativeFanSpeedSetting:temperature:relativeTemperatureSetting:climateZone:", 0, "ooooqooqoqq", "enableFan,enableAirConditioner,enableClimateControl,enableAutoMode,airCirculationMode,fanSpeedIndex,fanSpeedPercentage,relativeFanSpeedSetting,temperature,relativeTemperatureSetting,climateZone", 0},
    {"initWithEnableFan:enableAirConditioner:enableClimateControl:enableAutoMode:airCirculationMode:fanSpeedIndex:fanSpeedPercentage:relativeFanSpeedSetting:temperature:relativeTemperatureSetting:climateZone:carName:", 0, "ooooqooqoqqo", "enableFan,enableAirConditioner,enableClimateControl,enableAutoMode,airCirculationMode,fanSpeedIndex,fanSpeedPercentage,relativeFanSpeedSetting,temperature,relativeTemperatureSetting,climateZone,carName", 0},
    {"initWithEnableHeating:enableCooling:enableMassage:seat:level:relativeLevelSetting:", 0, "oooqoq", "enableHeating,enableCooling,enableMassage,seat,level,relativeLevelSetting", 0},
    {"initWithEnableHeating:enableCooling:enableMassage:seat:level:relativeLevelSetting:carName:", 0, "oooqoqo", "enableHeating,enableCooling,enableMassage,seat,level,relativeLevelSetting,carName", 0},
    {"initWithFocusStatus:", 0, "o", "focusStatus", 0},
    {"initWithFromAccount:toAccount:transactionAmount:transactionScheduledDate:transactionNote:", 0, "ooooo", "fromAccount,toAccount,transactionAmount,transactionScheduledDate,transactionNote", 0},
    {"initWithGroupName:groupId:", 0, "oo", "groupName,groupId", 0},
    {"initWithIdentifier:title:type:artwork:", 0, "ooqo", "identifier,title,type,artwork", 0},
    {"initWithIdentifier:title:type:artwork:artist:", 0, "ooqoo", "identifier,title,type,artwork,artist", 0},
    {"initWithImage:", 0, "o", "image", 0},
    {"initWithIntent:", 0, "o", "intent", 0},
    {"initWithInterval:frequency:", 0, "qq", "interval,frequency", 0},
    {"initWithInterval:frequency:weeklyRecurrenceDays:", 0, "qqq", "interval,frequency,weeklyRecurrenceDays", 0},
    {"initWithIsFocused:", 0, "o", "isFocused", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:lodgingBusinessLocation:reservationDuration:numberOfAdults:numberOfChildren:", 0, "oooqooooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,lodgingBusinessLocation,reservationDuration,numberOfAdults,numberOfChildren", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:rentalCar:rentalDuration:pickupLocation:dropOffLocation:", 0, "oooqooooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,rentalCar,rentalDuration,pickupLocation,dropOffLocation", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservationDuration:partySize:restaurantLocation:", 0, "oooqoooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservationDuration,partySize,restaurantLocation", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservedSeat:boatTrip:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservedSeat,boatTrip", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservedSeat:busTrip:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservedSeat,busTrip", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservedSeat:event:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservedSeat,event", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservedSeat:flight:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservedSeat,flight", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:URL:reservedSeat:trainTrip:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,URL,reservedSeat,trainTrip", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:lodgingBusinessLocation:reservationDuration:numberOfAdults:numberOfChildren:", 0, "oooqoooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,lodgingBusinessLocation,reservationDuration,numberOfAdults,numberOfChildren", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:rentalCar:rentalDuration:pickupLocation:dropOffLocation:", 0, "oooqoooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,rentalCar,rentalDuration,pickupLocation,dropOffLocation", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:reservationDuration:partySize:restaurantLocation:", 0, "oooqooooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,reservationDuration,partySize,restaurantLocation", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:reservedSeat:event:", 0, "oooqoooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,reservedSeat,event", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:reservedSeat:flight:", 0, "oooqoooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,reservedSeat,flight", 0},
    {"initWithItemReference:reservationNumber:bookingTime:reservationStatus:reservationHolderName:actions:reservedSeat:trainTrip:", 0, "oooqoooo", "itemReference,reservationNumber,bookingTime,reservationStatus,reservationHolderName,actions,reservedSeat,trainTrip", 0},
    {"initWithLocalizedTermsAndConditionsText:privacyPolicyURL:termsAndConditionsURL:", 0, "ooo", "localizedTermsAndConditionsText,privacyPolicyURL,termsAndConditionsURL", 0},
    {"initWithLocation:name:vendorIdentifier:restaurantIdentifier:", 0, "oooo", "location,name,vendorIdentifier,restaurantIdentifier", 0},
    {"initWithLocked:carName:", 0, "oo", "locked,carName", 0},
    {"initWithMaximumPrice:currencyCode:", 0, "oo", "maximumPrice,currencyCode", 0},
    {"initWithMediaDestinationResolutionResult:", 0, "o", "<copy", 0},
    {"initWithMediaItemResolutionResult:", 0, "o", "<copy", 0},
    {"initWithMediaItems:mediaContainer:playShuffled:playbackRepeatMode:resumePlayback:", 0, "oooqo", "mediaItems,mediaContainer,playShuffled,playbackRepeatMode,resumePlayback", 0},
    {"initWithMediaItems:mediaContainer:playShuffled:playbackRepeatMode:resumePlayback:playbackQueueLocation:playbackSpeed:mediaSearch:", 0, "oooqoqoo", "mediaItems,mediaContainer,playShuffled,playbackRepeatMode,resumePlayback,playbackQueueLocation,playbackSpeed,mediaSearch", 0},
    {"initWithMediaItems:mediaSearch:", 0, "oo", "mediaItems,mediaSearch", 0},
    {"initWithMediaItems:mediaSearch:affinityType:", 0, "ooq", "mediaItems,mediaSearch,affinityType", 0},
    {"initWithMediaItems:mediaSearch:mediaDestination:", 0, "ooo", "mediaItems,mediaSearch,mediaDestination", 0},
    {"initWithMediaType:sortOrder:mediaName:artistName:albumName:genreNames:moodNames:releaseDate:reference:mediaIdentifier:", 0, "qqooooooqo", "mediaType,sortOrder,mediaName,artistName,albumName,genreNames,moodNames,releaseDate,reference,mediaIdentifier", 0},
    {"initWithMessageIdentifier:editedContent:", 0, "oo", "messageIdentifier,editedContent", 0},
    {"initWithMessageIdentifiers:", 0, "o", "messageIdentifiers", 0},
    {"initWithMinimumPrice:currencyCode:", 0, "oo", "minimumPrice,currencyCode", 0},
    {"initWithName:estimatedPickupDate:", 0, "oo", "name,estimatedPickupDate", 0},
    {"initWithName:iataCode:icaoCode:", 0, "ooo", "name,iataCode,icaoCode", 0},
    {"initWithNameComponents:phoneNumber:emailAddress:", 0, "ooo", "nameComponents,phoneNumber,emailAddress", 0},
    {"initWithNickname:number:accountType:organizationName:", 0, "ooqo", "nickname,accountNumber,accountType,organizationName", 0},
    {"initWithNickname:number:accountType:organizationName:balance:secondaryBalance:", 0, "ooqooo", "nickname,accountNumber,accountType,organizationName,balance,secondaryBalance", 0},
    {"initWithNickname:number:organizationName:", 0, "ooo", "nickname,accountNumber,organizationName", 0},
    {"initWithParticipants:callTypes:callCapability:", 0, "oqq", "participants,callTypes,callCapability", 0},
    {"initWithPartySizeRange:sizeDescription:priceRange:", 0, "Roo", "partySizeRange,sizeDescription,priceRange", 0},
    {"initWithPayee:currencyAmount:note:", 0, "ooo", "payee,currencyAmount,note", 0},
    {"initWithPayee:payer:currencyAmount:paymentMethod:note:status:", 0, "oooooq", "payee,payer,currencyAmount,paymentMethod,note,status", 0},
    {"initWithPayee:payer:currencyAmount:paymentMethod:note:status:feeAmount:", 0, "oooooqo", "payee,payer,currencyAmount,paymentMethod,note,status,feeAmount", 0},
    {"initWithPayer:currencyAmount:note:", 0, "ooo", "payer,currencyAmount,note", 0},
    {"initWithPersonHandle:nameComponents:displayName:image:rating:phoneNumber:", 0, "oooooo", "personHandle,nameComponents,displayName,image,rating,phoneNumber", 0},
    {"initWithPersonResolutionResult:", 0, "o", "<copy", 0},
    {"initWithPhoneNumber:nameComponents:displayName:image:rating:", 0, "ooooo", "phoneNumber,nameComponents,displayName,image,rating", 0},
    {"initWithPickupLocation:dropOffLocation:", 0, "oo", "pickupLocation,dropOffLocation", 0},
    {"initWithPickupLocation:dropOffLocation:rideOptionName:partySize:paymentMethod:", 0, "ooooo", "pickupLocation,dropOffLocation,rideOptionName,partySize,paymentMethod", 0},
    {"initWithPickupLocation:dropOffLocation:rideOptionName:partySize:paymentMethod:scheduledPickupTime:", 0, "oooooo", "pickupLocation,dropOffLocation,rideOptionName,partySize,paymentMethod,scheduledPickupTime", 0},
    {"initWithPlacemark:event:", 0, "oq", "placemark,event", 0},
    {"initWithPrice:currencyCode:", 0, "oo", "minimumPrice+maximumPrice,currencyCode", 0},
    {"initWithProfileNumber:profileLabel:", 0, "oo", "profileNumber,profileLabel", 0},
    {"initWithProfileNumber:profileLabel:defaultProfile:", 0, "ooo", "profileNumber,profileLabel,defaultProfile", 0},
    {"initWithProfileNumber:profileName:", 0, "oo", "profileNumber,profileName", 0},
    {"initWithProfileNumber:profileName:defaultProfile:", 0, "ooo", "profileNumber,profileName,defaultProfile", 0},
    {"initWithProfileNumber:profileName:defaultProfile:carName:", 0, "oooo", "profileNumber,profileName,defaultProfile,carName", 0},
    {"initWithProvider:boatName:boatNumber:tripDuration:departureBoatTerminalLocation:arrivalBoatTerminalLocation:", 0, "oooooo", "provider,boatName,boatNumber,tripDuration,departureBoatTerminalLocation,arrivalBoatTerminalLocation", 0},
    {"initWithProvider:busName:busNumber:tripDuration:departureBusStopLocation:departurePlatform:arrivalBusStopLocation:arrivalPlatform:", 0, "oooooooo", "provider,busName,busNumber,tripDuration,departureBusStopLocation,departurePlatform,arrivalBusStopLocation,arrivalPlatform", 0},
    {"initWithProvider:trainName:trainNumber:tripDuration:departureStationLocation:departurePlatform:arrivalStationLocation:arrivalPlatform:", 0, "oooooooo", "provider,trainName,trainNumber,tripDuration,departureStationLocation,departurePlatform,arrivalStationLocation,arrivalPlatform", 0},
    {"initWithRadioType:frequency:stationName:channel:presetNumber:", 0, "qoooo", "radioType,frequency,stationName,channel,presetNumber", 0},
    {"initWithReactionType:reactionDescription:emoji:", 0, "qoo", "reactionType,reactionDescription,emoji", 0},
    {"initWithRegion:", 0, "o", "region", 0},
    {"initWithRentalCompanyName:type:make:model:rentalCarDescription:", 0, "ooooo", "rentalCompanyName,type,make,model,rentalCarDescription", 0},
    {"initWithReservationContainerReference:reservationItemReferences:", 0, "oo", "reservationContainerReference,reservationItemReferences", 0},
    {"initWithRestaurant:", 0, "o", "restaurant", 0},
    {"initWithRestaurant:bookingDate:partySize:bookingIdentifier:", 0, "ooqo", "restaurant,bookingDate,partySize,bookingIdentifier", 0},
    {"initWithRestaurant:bookingDate:partySize:bookingIdentifier:guest:status:dateStatusModified:", 0, "ooqooqo", "restaurant,bookingDate,partySize,bookingIdentifier,guest,status,dateStatusModified", 0},
    {"initWithRestaurant:bookingDateComponents:partySize:bookingIdentifier:guest:selectedOffer:guestProvidedSpecialRequestText:", 0, "ooqoooo", "restaurant,bookingDateComponents,partySize,bookingIdentifier,guest,selectedOffer,guestProvidedSpecialRequestText", 0},
    {"initWithRestaurant:partySize:preferredBookingDateComponents:maximumNumberOfResults:earliestBookingDateForResults:latestBookingDateForResults:", 0, "oqoooo", "restaurant,partySize,preferredBookingDateComponents,maximumNumberOfResults,earliestBookingDateForResults,latestBookingDateForResults", 0},
    {"initWithRestaurant:reservationIdentifier:maximumNumberOfResults:earliestBookingDateForResults:", 0, "oooo", "restaurant,reservationIdentifier,maximumNumberOfResults,earliestBookingDateForResults", 0},
    {"initWithRideIdentifier:", 0, "o", "rideIdentifier", 0},
    {"initWithSeatSection:seatRow:seatNumber:seatingType:", 0, "oooo", "seatSection,seatRow,seatNumber,seatingType", 0},
    {"initWithSiteName:summary:title:openGraphType:linkURL:", 0, "ooooo", "siteName,summary,title,openGraphType,linkURL", 0},
    {"initWithSituation:", 0, "q", "situation", 0},
    {"initWithStartDateComponents:endDateComponents:", 0, "oo", "startDateComponents,endDateComponents", 0},
    {"initWithStartDateComponents:endDateComponents:recurrenceRule:", 0, "ooo", "startDateComponents,endDateComponents,recurrenceRule", 0},
    {"initWithTargetNote:content:", 0, "oo", "targetNote,content", 0},
    {"initWithTargetTask:status:spatialEventTrigger:temporalEventTrigger:", 0, "oqoo", "targetTask,status,spatialEventTrigger,temporalEventTrigger", 0},
    {"initWithTargetTask:taskTitle:status:priority:spatialEventTrigger:temporalEventTrigger:", 0, "ooqqoo", "targetTask,taskTitle,status,priority,spatialEventTrigger,temporalEventTrigger", 0},
    {"initWithTargetTaskList:taskTitles:spatialEventTrigger:temporalEventTrigger:", 0, "oooo", "targetTaskList,taskTitles,spatialEventTrigger,temporalEventTrigger", 0},
    {"initWithTargetTaskList:taskTitles:spatialEventTrigger:temporalEventTrigger:priority:", 0, "ooooq", "targetTaskList,taskTitles,spatialEventTrigger,temporalEventTrigger,priority", 0},
    {"initWithTaskList:tasks:all:", 0, "ooo", "taskList,tasks,all", 0},
    {"initWithTaskListResolutionResult:", 0, "o", "<copy", 0},
    {"initWithTaskResolutionResult:", 0, "o", "<copy", 0},
    {"initWithTasks:nextTriggerTime:all:", 0, "ooo", "tasks,nextTriggerTime,all", 0},
    {"initWithTemporalEventTriggerResolutionResult:", 0, "o", "<copy", 0},
    {"initWithText:", 0, "o", "text", 0},
    {"initWithTitle:", 0, "o", "title", 0},
    {"initWithTitle:content:groupName:", 0, "ooo", "title,content,groupName", 0},
    {"initWithTitle:content:itemType:status:location:locationSearchType:dateTime:dateSearchType:", 0, "ooqqoqoq", "title,content,itemType,status,location,locationSearchType,dateTime,dateSearchType", 0},
    {"initWithTitle:content:itemType:status:location:locationSearchType:dateTime:dateSearchType:notebookItemIdentifier:", 0, "ooqqoqoqo", "title,content,itemType,status,location,locationSearchType,dateTime,dateSearchType,notebookItemIdentifier", 0},
    {"initWithTitle:content:itemType:status:location:locationSearchType:dateTime:dateSearchType:temporalEventTriggerTypes:taskPriority:notebookItemIdentifier:", 0, "ooqqoqoqqqo", "title,content,itemType,status,location,locationSearchType,dateTime,dateSearchType,temporalEventTriggerTypes,taskPriority,notebookItemIdentifier", 0},
    {"initWithTitle:contents:groupName:createdDateComponents:modifiedDateComponents:identifier:", 0, "oooooo", "title,contents,groupName,createdDateComponents,modifiedDateComponents,identifier", 0},
    {"initWithTitle:items:", 0, "oo", "title,items", 0},
    {"initWithTitle:price:currencyCode:", 0, "ooo", "title,price,currencyCode", 0},
    {"initWithTitle:status:taskType:spatialEventTrigger:temporalEventTrigger:createdDateComponents:modifiedDateComponents:identifier:", 0, "oqqooooo", "title,status,taskType,spatialEventTrigger,temporalEventTrigger,createdDateComponents,modifiedDateComponents,identifier", 0},
    {"initWithTitle:status:taskType:spatialEventTrigger:temporalEventTrigger:createdDateComponents:modifiedDateComponents:identifier:priority:", 0, "oqqoooooq", "title,status,taskType,spatialEventTrigger,temporalEventTrigger,createdDateComponents,modifiedDateComponents,identifier,priority", 0},
    {"initWithTitle:taskTitles:groupName:", 0, "ooo", "title,taskTitles,groupName", 0},
    {"initWithTitle:tasks:groupName:createdDateComponents:modifiedDateComponents:identifier:", 0, "oooooo", "title,tasks,groupName,createdDateComponents,modifiedDateComponents,identifier", 0},
    {"initWithType:emoji:", 0, "qo", "type,emoji", 0},
    {"initWithType:name:identificationHint:icon:", 0, "qooo", "type,name,identificationHint,icon", 0},
    {"initWithType:validDuration:userActivity:", 0, "qoo", "type,validDuration,userActivity", 0},
    {"initWithUserActivity:", 0, "o", "userActivity", 0},
    {"initWithUserCurrentBookings:code:userActivity:", 0, "oqo", "userCurrentBookings,code,userActivity", 0},
    {"initWithVisualCodeType:", 0, "q", "visualCodeType", 0},
    {"initWithWorkoutName:", 0, "o", "workoutName", 0},
    {"initWithWorkoutName:goalValue:workoutGoalUnitType:workoutLocationType:isOpenEnded:", 0, "ooqqo", "workoutName,goalValue,workoutGoalUnitType,workoutLocationType,isOpenEnded", 0},
    {"libraryDestination", 0, "", "", 0},
    {"playlistDestinationWithName:", 0, "o", "playlistName", 0},
    {"successWithResolvedAccountType:", 0, "q", "resolvedAccountType", 0},
    {"successWithResolvedBalanceType:", 0, "q", "resolvedBalanceType", 0},
    {"successWithResolvedBillPayee:", 0, "o", "resolvedBillPayee", 0},
    {"successWithResolvedBillType:", 0, "q", "resolvedBillType", 0},
    {"successWithResolvedCallCapability:", 0, "q", "resolvedCallCapability", 0},
    {"successWithResolvedCallDestinationType:", 0, "q", "resolvedCallDestinationType", 0},
    {"successWithResolvedCallRecord:", 0, "o", "resolvedCallRecord", 0},
    {"successWithResolvedCallRecordType:", 0, "q", "resolvedCallRecordType", 0},
    {"successWithResolvedCallRecordTypeOptions:", 0, "q", "resolvedCallRecordTypeOptions", 0},
    {"successWithResolvedCarAirCirculationMode:", 0, "q", "resolvedCarAirCirculationMode", 0},
    {"successWithResolvedCarAudioSource:", 0, "q", "resolvedCarAudioSource", 0},
    {"successWithResolvedCarDefroster:", 0, "q", "resolvedCarDefroster", 0},
    {"successWithResolvedCarSeat:", 0, "q", "resolvedCarSeat", 0},
    {"successWithResolvedCarSignalOptions:", 0, "q", "resolvedCarSignalOptions", 0},
    {"successWithResolvedCurrencyAmount:", 0, "o", "resolvedCurrencyAmount", 0},
    {"successWithResolvedDateComponents:", 0, "o", "resolvedDateComponents", 0},
    {"successWithResolvedDateSearchType:", 0, "q", "resolvedDateSearchType", 0},
    {"successWithResolvedEnergy:", 0, "o", "resolvedEnergy", 0},
    {"successWithResolvedFile:", 0, "o", "resolvedFile", 0},
    {"successWithResolvedLength:", 0, "o", "resolvedLength", 0},
    {"successWithResolvedLocationSearchType:", 0, "q", "resolvedLocationSearchType", 0},
    {"successWithResolvedMass:", 0, "o", "resolvedMass", 0},
    {"successWithResolvedMediaAffinityType:", 0, "q", "resolvedMediaAffinityType", 0},
    {"successWithResolvedMediaDestination:", 0, "o", "resolvedMediaDestination", 0},
    {"successWithResolvedMediaItem:", 0, "o", "resolvedMediaItem", 0},
    {"successWithResolvedMessageAttribute:", 0, "q", "resolvedMessageAttribute", 0},
    {"successWithResolvedMessageAttributeOptions:", 0, "q", "resolvedMessageAttributeOptions", 0},
    {"successWithResolvedNote:", 0, "o", "resolvedNote", 0},
    {"successWithResolvedNoteContent:", 0, "o", "resolvedNoteContent", 0},
    {"successWithResolvedNoteContentType:", 0, "q", "resolvedNoteContentType", 0},
    {"successWithResolvedNotebookItemType:", 0, "q", "resolvedNotebookItemType", 0},
    {"successWithResolvedOutgoingMessageType:", 0, "q", "resolvedOutgoingMessageType", 0},
    {"successWithResolvedPaymentAccount:", 0, "o", "resolvedPaymentAccount", 0},
    {"successWithResolvedPaymentAmount:", 0, "o", "resolvedPaymentAmount", 0},
    {"successWithResolvedPaymentMethod:", 0, "o", "resolvedPaymentMethod", 0},
    {"successWithResolvedPaymentStatus:", 0, "q", "resolvedPaymentStatus", 0},
    {"successWithResolvedPlacemark:", 0, "o", "resolvedPlacemark", 0},
    {"successWithResolvedPlaybackQueueLocation:", 0, "q", "resolvedPlaybackQueueLocation", 0},
    {"successWithResolvedPlaybackRepeatMode:", 0, "q", "resolvedPlaybackRepeatMode", 0},
    {"successWithResolvedRadioType:", 0, "q", "resolvedRadioType", 0},
    {"successWithResolvedRelativeReference:", 0, "q", "resolvedRelativeReference", 0},
    {"successWithResolvedRelativeSetting:", 0, "q", "resolvedRelativeSetting", 0},
    {"successWithResolvedRestaurant:", 0, "o", "resolvedRestaurant", 0},
    {"successWithResolvedRestaurantGuest:", 0, "o", "resolvedRestaurantGuest", 0},
    {"successWithResolvedSpatialEventTrigger:", 0, "o", "resolvedSpatialEventTrigger", 0},
    {"successWithResolvedSpeed:", 0, "o", "resolvedSpeed", 0},
    {"successWithResolvedString:", 0, "o", "resolvedString", 0},
    {"successWithResolvedTask:", 0, "o", "resolvedTask", 0},
    {"successWithResolvedTaskList:", 0, "o", "resolvedTaskList", 0},
    {"successWithResolvedTaskPriority:", 0, "q", "resolvedTaskPriority", 0},
    {"successWithResolvedTaskStatus:", 0, "q", "resolvedTaskStatus", 0},
    {"successWithResolvedTemperature:", 0, "o", "resolvedTemperature", 0},
    {"successWithResolvedTemporalEventTrigger:", 0, "o", "resolvedTemporalEventTrigger", 0},
    {"successWithResolvedTemporalEventTriggerTypeOptions:", 0, "q", "resolvedTemporalEventTriggerTypeOptions", 0},
    {"successWithResolvedURL:", 0, "o", "resolvedURL", 0},
    {"successWithResolvedValue:", "INAccountTypeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INBillTypeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INBooleanResolutionResult", "B", "resolvedValue", 0},
    {"successWithResolvedValue:", "INCarAirCirculationModeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INCarAudioSourceResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INCarDefrosterResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INCarSeatResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INCarSignalOptionsResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INDoubleResolutionResult", "d", "resolvedValue", 0},
    {"successWithResolvedValue:", "INMessageAttributeOptionsResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INMessageAttributeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INPaymentStatusResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INRadioTypeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INRelativeReferenceResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INRelativeSettingResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INWorkoutGoalUnitTypeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedValue:", "INWorkoutLocationTypeResolutionResult", "q", "resolvedValue", 0},
    {"successWithResolvedVisualCodeType:", 0, "q", "resolvedVisualCodeType", 0},
    {"successWithResolvedVolume:", 0, "o", "resolvedVolume", 0},
    {"successWithResolvedWorkoutGoalUnitType:", 0, "q", "resolvedWorkoutGoalUnitType", 0},
    {"successWithResolvedWorkoutLocationType:", 0, "q", "resolvedWorkoutLocationType", 0},
    {"unsupportedForReason:", 0, "q", "reason", 0},
};

static const struct { const char *sel, *key; } INC_ALIAS[] = {
    {"isCanceled", "canceled"},
    {"isCancelled", "cancelled"},
    {"isCompleted", "completed"},
    {"isMissedPickup", "missedPickup"},
    {"isMultiValued", "multiValued"},
    {"isOutstanding", "outstanding"},
    {"isSearchable", "searchable"},
    {"isSearchableByDefault", "searchableByDefault"},
    {"isUnique", "unique"},
};
