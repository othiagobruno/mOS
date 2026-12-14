/* HealthKit — tabela comum gerada dos headers do SDK: trampolins por assinatura de tipos, seletores de init/fábrica com
 * os tipos, as chaves e a assinatura do bloco, e as chamadas de bloco por assinatura. Não edite à mão (o gerador fica
 * descrito no cabeçalho de healthkit_classes.c). */
static id TH_i_o(id s, SEL c, id a0) {
    hk_arg_t v[1];
    v[0].o = a0;
    return hk_init(s, c, v, 1);
}
static id TH_i_ok(id s, SEL c, id a0, void * a1) {
    hk_arg_t v[2];
    v[0].o = a0;
    v[1].o = (id)a1;
    return hk_init(s, c, v, 2);
}
static id TH_i_oo(id s, SEL c, id a0, id a1) {
    hk_arg_t v[2];
    v[0].o = a0;
    v[1].o = a1;
    return hk_init(s, c, v, 2);
}
static id TH_i_ook(id s, SEL c, id a0, id a1, void * a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = (id)a2;
    return hk_init(s, c, v, 3);
}
static id TH_i_ooo(id s, SEL c, id a0, id a1, id a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    return hk_init(s, c, v, 3);
}
static id TH_i_oooV(id s, SEL c, id a0, id a1, id a2, hk_osv_t a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].v = a3;
    return hk_init(s, c, v, 4);
}
static id TH_i_oook(id s, SEL c, id a0, id a1, id a2, void * a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = (id)a3;
    return hk_init(s, c, v, 4);
}
static id TH_i_oooo(id s, SEL c, id a0, id a1, id a2, id a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    return hk_init(s, c, v, 4);
}
static id TH_i_oooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return hk_init(s, c, v, 6);
}
static id TH_i_oooooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5, id a6, id a7) {
    hk_arg_t v[8];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return hk_init(s, c, v, 8);
}
static id TH_i_oooqk(id s, SEL c, id a0, id a1, id a2, long a3, void * a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].o = (id)a4;
    return hk_init(s, c, v, 5);
}
static id TH_i_ooq(id s, SEL c, id a0, id a1, long a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    return hk_init(s, c, v, 3);
}
static id TH_i_ooqk(id s, SEL c, id a0, id a1, long a2, void * a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = (id)a3;
    return hk_init(s, c, v, 4);
}
static id TH_i_ooqoBk(id s, SEL c, id a0, id a1, long a2, id a3, BOOL a4, void * a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].b = a4;
    v[5].o = (id)a5;
    return hk_init(s, c, v, 6);
}
static id TH_i_ooqok(id s, SEL c, id a0, id a1, long a2, id a3, void * a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = (id)a4;
    return hk_init(s, c, v, 5);
}
static id TH_i_ooqoo(id s, SEL c, id a0, id a1, long a2, id a3, id a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].o = a3;
    v[4].o = a4;
    return hk_init(s, c, v, 5);
}
static id TH_i_ooqqk(id s, SEL c, id a0, id a1, long a2, long a3, void * a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].q = a2;
    v[3].q = a3;
    v[4].o = (id)a4;
    return hk_init(s, c, v, 5);
}
static id TH_i_oqBqop(id s, SEL c, id a0, long a1, BOOL a2, long a3, id a4, void * a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].q = a1;
    v[2].b = a2;
    v[3].q = a3;
    v[4].o = a4;
    v[5].p = a5;
    return hk_init(s, c, v, 6);
}
static id TH_i_oqk(id s, SEL c, id a0, long a1, void * a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = (id)a2;
    return hk_init(s, c, v, 3);
}
static id TH_i_oqok(id s, SEL c, id a0, long a1, id a2, void * a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = (id)a3;
    return hk_init(s, c, v, 4);
}
static id TH_i_oqoqq(id s, SEL c, id a0, long a1, id a2, long a3, long a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].q = a3;
    v[4].q = a4;
    return hk_init(s, c, v, 5);
}
static id TH_n_oo(id s, SEL c, id a0, id a1) {
    hk_arg_t v[2];
    v[0].o = a0;
    v[1].o = a1;
    return hk_new(s, c, v, 2);
}
static id TH_n_ooo(id s, SEL c, id a0, id a1, id a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    return hk_new(s, c, v, 3);
}
static id TH_n_oooo(id s, SEL c, id a0, id a1, id a2, id a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    return hk_new(s, c, v, 4);
}
static id TH_n_ooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    return hk_new(s, c, v, 5);
}
static id TH_n_oooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return hk_new(s, c, v, 6);
}
static id TH_n_ooooooo(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5, id a6) {
    hk_arg_t v[7];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    return hk_new(s, c, v, 7);
}
static id TH_n_ooop(id s, SEL c, id a0, id a1, id a2, void * a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].p = a3;
    return hk_new(s, c, v, 4);
}
static id TH_n_oop(id s, SEL c, id a0, id a1, void * a2) {
    hk_arg_t v[3];
    v[0].o = a0;
    v[1].o = a1;
    v[2].p = a2;
    return hk_new(s, c, v, 3);
}
static id TH_n_oqdoo(id s, SEL c, id a0, long a1, double a2, id a3, id a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].q = a1;
    v[2].d = a2;
    v[3].o = a3;
    v[4].o = a4;
    return hk_new(s, c, v, 5);
}
static id TH_n_oqdooo(id s, SEL c, id a0, long a1, double a2, id a3, id a4, id a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].q = a1;
    v[2].d = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return hk_new(s, c, v, 6);
}
static id TH_n_oqoo(id s, SEL c, id a0, long a1, id a2, id a3) {
    hk_arg_t v[4];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    return hk_new(s, c, v, 4);
}
static id TH_n_oqooo(id s, SEL c, id a0, long a1, id a2, id a3, id a4) {
    hk_arg_t v[5];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    return hk_new(s, c, v, 5);
}
static id TH_n_oqoooo(id s, SEL c, id a0, long a1, id a2, id a3, id a4, id a5) {
    hk_arg_t v[6];
    v[0].o = a0;
    v[1].q = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    return hk_new(s, c, v, 6);
}
static id TH_n_q(id s, SEL c, long a0) {
    hk_arg_t v[1];
    v[0].q = a0;
    return hk_new(s, c, v, 1);
}
static id TH_n_qo(id s, SEL c, long a0, id a1) {
    hk_arg_t v[2];
    v[0].q = a0;
    v[1].o = a1;
    return hk_new(s, c, v, 2);
}
static id TH_n_qoo(id s, SEL c, long a0, id a1, id a2) {
    hk_arg_t v[3];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    return hk_new(s, c, v, 3);
}
static id TH_n_qoodooo(id s, SEL c, long a0, id a1, id a2, double a3, id a4, id a5, id a6) {
    hk_arg_t v[7];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].d = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    return hk_new(s, c, v, 7);
}
static id TH_n_qoodoooo(id s, SEL c, long a0, id a1, id a2, double a3, id a4, id a5, id a6, id a7) {
    hk_arg_t v[8];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].d = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return hk_new(s, c, v, 8);
}
static id TH_n_qoooo(id s, SEL c, long a0, id a1, id a2, id a3, id a4) {
    hk_arg_t v[5];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    return hk_new(s, c, v, 5);
}
static id TH_n_qoooooo(id s, SEL c, long a0, id a1, id a2, id a3, id a4, id a5, id a6) {
    hk_arg_t v[7];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    return hk_new(s, c, v, 7);
}
static id TH_n_qooooooo(id s, SEL c, long a0, id a1, id a2, id a3, id a4, id a5, id a6, id a7) {
    hk_arg_t v[8];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    return hk_new(s, c, v, 8);
}
static id TH_n_qoooooooo(id s, SEL c, long a0, id a1, id a2, id a3, id a4, id a5, id a6, id a7, id a8) {
    hk_arg_t v[9];
    v[0].q = a0;
    v[1].o = a1;
    v[2].o = a2;
    v[3].o = a3;
    v[4].o = a4;
    v[5].o = a5;
    v[6].o = a6;
    v[7].o = a7;
    v[8].o = a8;
    return hk_new(s, c, v, 9);
}
static id TH_n_v(id s, SEL c) {
    return hk_new(s, c, 0, 0);
}
static void HB_Q(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id))((hk_blk_t *)b)->invoke)(b, q); }
static void HB_QdBYE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, double, BOOL, BOOL, id))((hk_blk_t *)b)->invoke)(b, q, 0.0, NO, YES, e); }
static void HB_QkE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, void *, id))((hk_blk_t *)b)->invoke)(b, q, 0, e); }
static void HB_QoE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, id))((hk_blk_t *)b)->invoke)(b, q, 0, e); }
static void HB_QoYE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, BOOL, id))((hk_blk_t *)b)->invoke)(b, q, 0, YES, e); }
static void HB_QokE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, void *, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, e); }
static void HB_QooE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, id, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, e); }
static void HB_QooYE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, id, BOOL, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, YES, e); }
static void HB_QoooE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, id, id, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, 0, e); }
static void HB_QoooYE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, id, id, BOOL, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, 0, YES, e); }
static void HB_QoqE(void *b, id q, id e) { (void)q; (void)e; ((void (*)(void *, id, id, long, id))((hk_blk_t *)b)->invoke)(b, q, 0, 0, e); }
static const struct { const char *sig; void (*call)(void *, id, id); } HK_BSIG[] = {
    {"Q", HB_Q},
    {"QdBYE", HB_QdBYE},
    {"QkE", HB_QkE},
    {"QoE", HB_QoE},
    {"QoYE", HB_QoYE},
    {"QokE", HB_QokE},
    {"QooE", HB_QooE},
    {"QooYE", HB_QooYE},
    {"QoooE", HB_QoooE},
    {"QoooYE", HB_QoooYE},
    {"QoqE", HB_QoqE},
};
static const hk_desc_t HK_DESC[] = {
    {"anchorFromValue:", 0, "q", "value", "", 0},
    {"assessmentWithDate:answers:", 0, "oo", "startDate+endDate,answers", "", 0},
    {"assessmentWithDate:answers:metadata:", 0, "ooo", "startDate+endDate,answers,metadata", "", 0},
    {"audiogramSampleWithSensitivityPoints:startDate:endDate:device:metadata:", 0, "ooooo", "sensitivityPoints,startDate,endDate,device,metadata", "", 0},
    {"audiogramSampleWithSensitivityPoints:startDate:endDate:metadata:", 0, "oooo", "sensitivityPoints,startDate,endDate,metadata", "", 0},
    {"categorySampleWithType:value:startDate:endDate:", 0, "oqoo", "categoryType+sampleType,value,startDate,endDate", "", 0},
    {"categorySampleWithType:value:startDate:endDate:device:metadata:", 0, "oqoooo", "categoryType+sampleType,value,startDate,endDate,device,metadata", "", 0},
    {"categorySampleWithType:value:startDate:endDate:metadata:", 0, "oqooo", "categoryType+sampleType,value,startDate,endDate,metadata", "", 0},
    {"clampingRangeWithLowerBound:upperBound:error:", 0, "oop", "lowerBound,upperBound,!err", "", 0},
    {"correlationWithType:startDate:endDate:objects:", 0, "oooo", "correlationType+sampleType,startDate,endDate,objects", "", 0},
    {"correlationWithType:startDate:endDate:objects:device:metadata:", 0, "oooooo", "correlationType+sampleType,startDate,endDate,objects,device,metadata", "", 0},
    {"correlationWithType:startDate:endDate:objects:metadata:", 0, "ooooo", "correlationType+sampleType,startDate,endDate,objects,metadata", "", 0},
    {"defaultSource", 0, "", "", "", 0},
    {"initWithAmount:angle:eye:", 0, "ooq", "amount,angle,eye", "", 0},
    {"initWithDocumentType:predicate:limit:sortDescriptors:includeDocumentData:resultsHandler:", 0, "ooqoBk", "_documentType+sampleType+objectType,predicate,limit,sortDescriptors,includeDocumentData,resultsHandler", "QoYE", 0},
    {"initWithElectrocardiogram:dataHandler:", 0, "ok", "_ecg,dataHandler", "QoYE", 0},
    {"initWithHealthStore:", 0, "o", "_healthStore", "", 0},
    {"initWithHealthStore:configuration:device:", 0, "ooo", "_healthStore,workoutConfiguration,device", "", 0},
    {"initWithHealthStore:device:", 0, "oo", "_healthStore,_device", "", 0},
    {"initWithHealthStore:device:startDate:", 0, "ooo", "_healthStore,_device,_startDate", "", 0},
    {"initWithHealthStore:quantityType:startDate:device:", 0, "oooo", "_healthStore,quantityType,startDate,device", "", 0},
    {"initWithHealthStore:workoutConfiguration:", 0, "oo", "_healthStore,_workoutConfiguration", "", 0},
    {"initWithHeartbeatSeries:dataHandler:", 0, "ok", "_series,dataHandler", "QdBYE", 0},
    {"initWithName:manufacturer:model:hardwareVersion:firmwareVersion:softwareVersion:localIdentifier:UDIDeviceIdentifier:", 0, "oooooooo", "name,manufacturer,model,hardwareVersion,firmwareVersion,softwareVersion,localIdentifier,UDIDeviceIdentifier", "", 0},
    {"initWithPredicate:anchor:options:resultsHandler:", 0, "ooqk", "predicate,_anchor,options,resultsHandler", "QooE", 0},
    {"initWithPredicate:limit:resultsHandler:", 0, "oqk", "predicate,limit,resultsHandler", "QoYE", 0},
    {"initWithPredicate:resultsHandler:", 0, "ok", "predicate,handler", "QoE", 0},
    {"initWithQuantityType:predicate:quantityHandler:", 0, "ook", "_quantityType+sampleType+objectType,predicate,quantityHandler", "QoooYE", 0},
    {"initWithQuantityType:quantitySamplePredicate:options:anchorDate:intervalComponents:", 0, "ooqoo", "_quantityType+sampleType+objectType,predicate,options,anchorDate,intervalComponents", "", 0},
    {"initWithQuantityType:quantitySamplePredicate:options:completionHandler:", 0, "ooqk", "_quantityType+sampleType+objectType,predicate,options,handler", "QoE", 0},
    {"initWithQueryDescriptors:anchor:limit:resultsHandler:", 0, "ooqk", "_queryDescriptors,_anchor,limit,handler", "QoooE", 0},
    {"initWithQueryDescriptors:limit:resultsHandler:", 0, "oqk", "_queryDescriptors,limit,resultsHandler", "QoE", 0},
    {"initWithQueryDescriptors:limit:sortDescriptors:resultsHandler:", 0, "oqok", "_queryDescriptors,limit,sortDescriptors,resultsHandler", "QoE", 0},
    {"initWithQueryDescriptors:updateHandler:", 0, "ok", "_queryDescriptors,updateHandler", "QokE", 0},
    {"initWithRecordTypes:predicate:resultsHandler:", 0, "ook", "recordTypes,predicate,resultsHandler", "QoE", 0},
    {"initWithRecordTypes:sourceTypes:predicate:resultsHandler:", 0, "oook", "recordTypes,sourceTypes,predicate,resultsHandler", "QoE", 0},
    {"initWithRoute:dataHandler:", 0, "ok", "_route,dataHandler", "QoYE", 0},
    {"initWithRoute:dateInterval:dataHandler:", 0, "ook", "_route,_dateInterval,dataHandler", "QoYE", 0},
    {"initWithSample:quantityHandler:", 0, "ok", "_sample,quantityHandler", "QooYE", 0},
    {"initWithSampleType:predicate:", 0, "oo", "sampleType,predicate", "", 0},
    {"initWithSampleType:predicate:limit:sortDescriptors:resultsHandler:", 0, "ooqok", "sampleType+objectType,predicate,limit,sortDescriptors,resultsHandler", "QoE", 0},
    {"initWithSampleType:predicate:updateHandler:", 0, "ook", "sampleType+objectType,predicate,updateHandler", "QkE", 0},
    {"initWithSampleType:samplePredicate:completionHandler:", 0, "ook", "sampleType+objectType,predicate,completionHandler", "QoE", 0},
    {"initWithSensitivity:type:masked:side:clampingRange:error:", 0, "oqBqop", "sensitivity,type,masked,side,clampingRange,!err", "", 0},
    {"initWithSource:version:", 0, "oo", "source,version", "", 0},
    {"initWithSource:version:productType:operatingSystemVersion:", 0, "oooV", "source,version,productType,operatingSystemVersion", "", 0},
    {"initWithSphere:cylinder:axis:addPower:baseCurve:diameter:", 0, "oooooo", "sphere,cylinder,axis,addPower,baseCurve,diameter", "", 0},
    {"initWithSphere:cylinder:axis:addPower:vertexDistance:prism:farPupillaryDistance:nearPupillaryDistance:", 0, "oooooooo", "sphere,cylinder,axis,addPower,vertexDistance,prism,farPupillaryDistance,nearPupillaryDistance", "", 0},
    {"initWithSystem:version:code:", 0, "ooo", "system,version,code", "", 0},
    {"initWithType:predicate:anchor:limit:completionHandler:", 0, "ooqqk", "objectType+sampleType,predicate,_anchor,limit,handler", "QoqE", 0},
    {"initWithType:predicate:anchor:limit:resultsHandler:", 0, "oooqk", "objectType+sampleType,predicate,_anchor,limit,handler", "QoooE", 0},
    {"initWithType:predicate:samplePredicates:completion:", 0, "oook", "correlationType+sampleType+objectType,predicate,samplePredicates,completion", "QoE", 0},
    {"initWithVerticalAmount:verticalBase:horizontalAmount:horizontalBase:eye:", 0, "oqoqq", "verticalAmount,verticalBase,horizontalAmount,horizontalBase,eye", "", 0},
    {"initWithWorkoutConfiguration:startDate:endDate:metadata:", 0, "oooo", "workoutConfiguration,startDate,endDate,metadata", "", 0},
    {"localDevice", 0, "", "", "", 0},
    {"prescriptionWithRightEyeSpecification:leftEyeSpecification:brand:dateIssued:expirationDate:device:metadata:", 0, "ooooooo", "rightEye,leftEye,brand,dateIssued,expirationDate,device,metadata", "", 0},
    {"prescriptionWithRightEyeSpecification:leftEyeSpecification:dateIssued:expirationDate:device:metadata:", 0, "oooooo", "rightEye,leftEye,dateIssued,expirationDate,device,metadata", "", 0},
    {"prescriptionWithType:dateIssued:expirationDate:device:metadata:", 0, "qoooo", "prescriptionType,dateIssued,expirationDate,device,metadata", "", 0},
    {"sensitivityPointWithFrequency:leftEarSensitivity:rightEarSensitivity:error:", 0, "ooop", "frequency,leftEarSensitivity,rightEarSensitivity,!err", "", 0},
    {"sensitivityPointWithFrequency:tests:error:", 0, "oop", "frequency,tests,!err", "", 0},
    {"setInitialResultsHandler:", 0, "k", "initialResultsHandler", "QoE", 1},
    {"setStatisticsUpdateHandler:", 0, "k", "statisticsUpdateHandler", "QooE", 1},
    {"setUpdateHandler:", "HKActivitySummaryQuery", "k", "updateHandler", "QoE", 1},
    {"setUpdateHandler:", "HKAnchoredObjectQuery", "k", "updateHandler", "QoooE", 1},
    {"setWorkoutSessionMirroringStartHandler:", 0, "k", "workoutSessionMirroringStartHandler", "Q", 1},
    {"stateOfMindWithDate:kind:valence:labels:associations:", 0, "oqdoo", "startDate+endDate,kind,valence,labels,associations", "", 0},
    {"stateOfMindWithDate:kind:valence:labels:associations:metadata:", 0, "oqdooo", "startDate+endDate,kind,valence,labels,associations,metadata", "", 0},
    {"workoutEventWithType:date:", 0, "qo", "type,date", "", 0},
    {"workoutEventWithType:date:metadata:", 0, "qoo", "type,date,metadata", "", 0},
    {"workoutEventWithType:dateInterval:metadata:", 0, "qoo", "type,dateInterval,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:", 0, "qoo", "workoutActivityType,startDate,endDate", "", 0},
    {"workoutWithActivityType:startDate:endDate:duration:totalEnergyBurned:totalDistance:device:metadata:", 0, "qoodoooo", "workoutActivityType,startDate,endDate,duration,totalEnergyBurned,totalDistance,device,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:duration:totalEnergyBurned:totalDistance:metadata:", 0, "qoodooo", "workoutActivityType,startDate,endDate,duration,totalEnergyBurned,totalDistance,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:workoutEvents:totalEnergyBurned:totalDistance:device:metadata:", 0, "qooooooo", "workoutActivityType,startDate,endDate,workoutEvents,totalEnergyBurned,totalDistance,device,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:workoutEvents:totalEnergyBurned:totalDistance:metadata:", 0, "qoooooo", "workoutActivityType,startDate,endDate,workoutEvents,totalEnergyBurned,totalDistance,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:workoutEvents:totalEnergyBurned:totalDistance:totalFlightsClimbed:device:metadata:", 0, "qoooooooo", "workoutActivityType,startDate,endDate,workoutEvents,totalEnergyBurned,totalDistance,totalFlightsClimbed,device,metadata", "", 0},
    {"workoutWithActivityType:startDate:endDate:workoutEvents:totalEnergyBurned:totalDistance:totalSwimmingStrokeCount:device:metadata:", 0, "qoooooooo", "workoutActivityType,startDate,endDate,workoutEvents,totalEnergyBurned,totalDistance,totalSwimmingStrokeCount,device,metadata", "", 0},
};
static const struct { const char *sel, *key; } HK_ALIAS[] = {
    {"isPaused", "paused"},
};
