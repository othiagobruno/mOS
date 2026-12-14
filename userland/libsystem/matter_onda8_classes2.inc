/* Matter (onda 8), segunda parte de matter_onda8_classes.c: dispositivos, controlador, fábrica, certificados, OTA,
 * servidor e o registro dos métodos. Incluído só por matter_onda8_classes.c. */

/* ================================================================ dispositivos (MTRBaseDevice, MTRDevice) */
static id erro_estado(void) {
    mt8_log(1, "Matter: operação recusada, o controlador do dispositivo não está rodando.");
    return mt8_erro(MT_E_ESTADO, "O controlador Matter deste dispositivo não está rodando (o mOS não tem a pilha Matter).");
}
/* operações assíncronas: a fila e o bloco que recebe o erro, contados entre os argumentos inteiros/ponteiros depois
 * de self e _cmd (os double, como timeout:, vão em outro registrador e não entram na conta) */
typedef struct { const char *sel; signed char fila, blk, ar, cls; } mt_op_t;  /* cls: 1 MTRBaseDevice, 2 MTRDevice, 4/8 caches */
static const mt_op_t OPS[] = {
    {"subscribeWithQueue:params:clusterStateCacheContainer:attributeReportHandler:eventReportHandler:errorHandler:subscriptionEstablished:resubscriptionScheduled:", 0, 5, 1, 1},
    {"readAttributesWithEndpointID:clusterID:attributeID:params:queue:completion:", 4, 5, 2, 1},
    {"readAttributePaths:eventPaths:params:queue:completion:", 3, 4, 2, 1},
    {"writeAttributeWithEndpointID:clusterID:attributeID:value:timedWriteTimeout:queue:completion:", 5, 6, 2, 1},
    {"invokeCommandWithEndpointID:clusterID:commandID:commandFields:timedInvokeTimeout:queue:completion:", 5, 6, 2, 1},
    {"subscribeToAttributesWithEndpointID:clusterID:attributeID:params:queue:reportHandler:subscriptionEstablished:", 4, 5, 2, 1},
    {"subscribeToAttributePaths:eventPaths:params:queue:reportHandler:subscriptionEstablished:resubscriptionScheduled:", 3, 4, 2, 1},
    {"deregisterReportHandlersWithQueue:completion:", 0, 1, 0, 1},
    {"openCommissioningWindowWithSetupPasscode:discriminator:duration:queue:completion:", 3, 4, 2, 3},
    {"openCommissioningWindowWithDiscriminator:duration:queue:completion:", 2, 3, 2, 3},
    {"readEventsWithEndpointID:clusterID:eventID:params:queue:completion:", 4, 5, 2, 1},
    {"subscribeToEventsWithEndpointID:clusterID:eventID:params:queue:reportHandler:subscriptionEstablished:", 4, 5, 2, 1},
    {"downloadLogOfType:timeout:queue:completion:", 1, 2, 2, 3},
    {"subscribeWithQueue:minInterval:maxInterval:params:cacheContainer:attributeReportHandler:eventReportHandler:errorHandler:subscriptionEstablished:resubscriptionScheduled:", 0, 7, 1, 1},
    {"readAttributeWithEndpointId:clusterId:attributeId:params:clientQueue:completion:", 4, 5, 2, 1},
    {"writeAttributeWithEndpointId:clusterId:attributeId:value:timedWriteTimeout:clientQueue:completion:", 5, 6, 2, 1},
    {"invokeCommandWithEndpointId:clusterId:commandId:commandFields:timedInvokeTimeout:clientQueue:completion:", 5, 6, 2, 1},
    {"subscribeAttributeWithEndpointId:clusterId:attributeId:minInterval:maxInterval:params:clientQueue:reportHandler:subscriptionEstablished:", 6, 7, 2, 1},
    {"deregisterReportHandlersWithClientQueue:completion:", 0, 1, 0, 1},
    /* MTRDevice */
    {"invokeCommandWithEndpointID:clusterID:commandID:commandFields:expectedValues:expectedValueInterval:queue:completion:", 6, 7, 2, 2},
    {"invokeCommandWithEndpointID:clusterID:commandID:commandFields:expectedValues:expectedValueInterval:timedInvokeTimeout:queue:completion:", 7, 8, 2, 2},
    {"invokeCommandWithEndpointID:clusterID:commandID:commandFields:expectedValues:expectedValueInterval:timedInvokeTimeout:clientQueue:completion:", 7, 8, 2, 2},
    {"invokeCommands:queue:completion:", 1, 2, 2, 2},
    /* caches de atributos sem assinatura */
    {"readAttributesWithEndpointID:clusterID:attributeID:queue:completion:", 3, 4, 2, 4},
    {"readAttributeWithEndpointId:clusterId:attributeId:clientQueue:completion:", 3, 4, 2, 8},
    {0, 0, 0, 0, 0}};
static void esperados_aplica(id dev, id lista, id intervalo);
static void dev_op(id s, SEL c, void *a0, void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) {
    void *a[9] = {a0, a1, a2, a3, a4, a5, a6, a7, a8};
    const char *sel = sel_getName(c);
    for (const mt_op_t *o = OPS; o->sel; o++) {
        if (strcmp(o->sel, sel)) continue;
        /* MTRDevice: os valores esperados valem até a resposta, mesmo sem o controlador (o framework faz igual) */
        if (!strncmp(sel, "invokeCommandWithEndpointID:", 28) && eh(s, "MTRDevice")) esperados_aplica(s, (id)a[4], (id)a[5]);
        id e = erro_estado();
        if (o->ar == 0) mt8_async((id)a[(int)o->fila], a[(int)o->blk], 0, nil, nil);
        else if (o->ar == 1) mt8_async((id)a[(int)o->fila], a[(int)o->blk], 1, e, nil);
        else mt8_async((id)a[(int)o->fila], a[(int)o->blk], 2, nil, e);
        return;
    }
}
static id dev_com_no(id k, SEL c, id node, id ctl) {
    (void)c;
    if (!node || !ctl) return nil;
    const char *tipo = cx_class_name((cx_class_t *)k);
    /* o controlador guarda um MTRDevice por node ID (deviceWithNodeID:controller: devolve sempre o mesmo) */
    int cache = !strcmp(tipo, "MTRDevice") || MSG(BOOL, k, "isSubclassOfClass:", mt8_cls("MTRDevice"));
    id tab = cache ? mt8_get(ctl, "_dispositivos") : nil;
    if (cache && !tab) { tab = MSG0(id, mt8_cls("NSMutableDictionary"), "dictionary"); mt8_put(ctl, "_dispositivos", tab); }
    id d = tab ? MSG(id, tab, "objectForKey:", node) : nil;
    if (d) return d;
    d = mt8_super_init(MSG0(id, k, "alloc"));
    if (!d) return nil;
    mt8_put_copy(d, "nodeID", node);
    mt8_put(d, "deviceController", ctl);
    mt8_put(d, "state", mt8_num_u(0));            /* MTRDeviceStateUnknown */
    if (tab) MSG(void, tab, "setObject:forKey:", d, node);
    return objc_autorelease(d);
}
static id dev_desc(id s, SEL c) {
    (void)c;
    return fmt("<%s: %p, node: %016llX-%016llX (%llu)>", cx_class_name(object_getClass(s)), (void *)s,
               (unsigned long long)mt8_u(MSG0(id, mt8_get(s, "deviceController"), "controllerNodeID")),
               (unsigned long long)mt8_u(mt8_get(s, "nodeID")), (unsigned long long)mt8_u(mt8_get(s, "nodeID")));
}
/* delegados do MTRDevice e do MTRDeviceController: referência fraca, como no framework */
static void deleg_add(id s, const char *chave_lista, id d, id fila) {
    if (!d) return;
    id l = mt8_get(s, chave_lista);
    if (!l) { l = marr(); mt8_put(s, chave_lista, l); }
    id itens[2];
    itens[0] = MSG(id, mt8_cls("NSValue"), "valueWithNonretainedObject:", d);
    itens[1] = fila ? fila : MSG0(id, mt8_cls("NSNull"), "null");
    id par = MSG(id, mt8_cls("NSArray"), "arrayWithObjects:count:", itens, (unsigned long)2);
    MSG(void, l, "addObject:", par);
}
static void deleg_rm(id s, const char *chave_lista, id d) {
    id l = mt8_get(s, chave_lista);
    for (u64 i = cnt(l); i-- > 0;) {
        id v = em(em(l, i), 0);
        if (MSG0(id, v, "nonretainedObjectValue") == d) MSG(void, l, "removeObjectAtIndex:", (unsigned long)i);
    }
}
static void devd_set(id s, SEL c, id d, id fila) { (void)c; mt8_put(s, "_delegados", marr()); deleg_add(s, "_delegados", d, fila); }
static void devd_add(id s, SEL c, id d, id fila) { (void)c; deleg_add(s, "_delegados", d, fila); }
static void devd_add4(id s, SEL c, id d, id fila, id pa, id pe) { (void)pa; (void)pe; devd_add(s, c, d, fila); }
static void devd_rm(id s, SEL c, id d) { (void)c; deleg_rm(s, "_delegados", d); }
/* valores esperados ("expected values"): enquanto não chega o relatório do dispositivo, o cache devolve o valor
 * esperado pelo intervalo pedido. Sem a pilha Matter nunca chega relatório, então valem até o fim do intervalo. */
static id chave_attr(id e, id cl, id a) { return fmt("%llu/%llu/%llu", (unsigned long long)mt8_u(e), (unsigned long long)mt8_u(cl), (unsigned long long)mt8_u(a)); }
typedef struct { id dev, chave, valor; } mt_exp_t;
static void exp_expira(void *ctx) {
    mt_exp_t *x = ctx;
    id tab = mt8_get(x->dev, "_esperados");
    if (tab && MSG(id, tab, "objectForKey:", x->chave) == x->valor) MSG(void, tab, "removeObjectForKey:", x->chave);
    objc_release(x->dev); objc_release(x->chave); objc_release(x->valor);
    free(x);
}
static void esperado_poe(id dev, id e, id cl, id a, id valor, id intervalo) {
    if (!valor) return;
    id tab = mt8_get(dev, "_esperados");
    if (!tab) { tab = MSG0(id, mt8_cls("NSMutableDictionary"), "dictionary"); mt8_put(dev, "_esperados", tab); }
    id k = chave_attr(e, cl, a);
    MSG(void, tab, "setObject:forKey:", valor, k);
    mt_exp_t *x = calloc(1, sizeof *x);
    if (!x) return;
    x->dev = objc_retain(dev); x->chave = objc_retain(k); x->valor = objc_retain(valor);
    u64 ms = intervalo ? mt8_u(intervalo) : 0;
    dispatch_after_f(dispatch_time(0, (long)(ms * 1000000ull)), dispatch_get_global_queue(0, 0), x, exp_expira);
}
static void esperados_aplica(id dev, id lista, id intervalo) {
    for (u64 i = 0; i < cnt(lista); i++) {
        id d = em(lista, i);
        id p = eh(d, "NSDictionary") ? MSG(id, d, "objectForKey:", (id)MTRAttributePathKey) : nil;
        id v = p ? MSG(id, d, "objectForKey:", (id)MTRDataKey) : nil;
        if (p && v) esperado_poe(dev, mt8_get(p, "endpoint"), mt8_get(p, "cluster"), mt8_get(p, "attribute"), v, intervalo);
    }
}
static id devr_ler(id s, SEL c, id e, id cl, id a, id params) {
    (void)c; (void)params;
    id tab = mt8_get(s, "_esperados");
    return tab ? MSG(id, tab, "objectForKey:", chave_attr(e, cl, a)) : nil;
}
static void devr_escrever(id s, SEL c, id e, id cl, id a, id valor, id intervalo, id timeout) {
    (void)c; (void)timeout;
    esperado_poe(s, e, cl, a, valor, intervalo);
    mt8_log(1, "Matter: escrita de atributo não enviada, o controlador do dispositivo não está rodando.");
}
static id devr_paths(id s, SEL c, id paths) {
    (void)c;
    id r = marr(), tab = mt8_get(s, "_esperados");
    id ks = tab ? MSG0(id, tab, "allKeys") : nil;
    for (u64 i = 0; i < cnt(ks); i++) {
        unsigned long long e = 0, cl = 0, a = 0;
        const char *t = cx_cstr(em(ks, i));
        while (t && *t >= '0' && *t <= '9') e = e * 10 + (unsigned long long)(*t++ - '0');
        if (t && *t == '/') t++;
        while (t && *t >= '0' && *t <= '9') cl = cl * 10 + (unsigned long long)(*t++ - '0');
        if (t && *t == '/') t++;
        while (t && *t >= '0' && *t <= '9') a = a * 10 + (unsigned long long)(*t++ - '0');
        for (u64 j = 0; j < cnt(paths); j++) {
            id p = em(paths, j), pe = mt8_get(p, "endpoint"), pc = mt8_get(p, "cluster"), pa = mt8_get(p, "attribute");
            if ((pe && mt8_u(pe) != e) || (pc && mt8_u(pc) != cl) || (pa && mt8_u(pa) != a)) continue;
            id ap = p_attr(mt8_cls("MTRAttributePath"), 0, mt8_num_u(e), mt8_num_u(cl), mt8_num_u(a));
            id vs[2], cs2[2];
            vs[0] = ap; vs[1] = MSG(id, tab, "objectForKey:", em(ks, i));
            cs2[0] = (id)MTRAttributePathKey; cs2[1] = (id)MTRDataKey;
            id d = MSG(id, mt8_cls("NSDictionary"), "dictionaryWithObjects:forKeys:count:", vs, cs2, (unsigned long)2);
            add(r, d);
            break;
        }
    }
    return r;
}
static id devr_descritores(id s, SEL c) { (void)s; (void)c; return MSG0(id, mt8_cls("NSDictionary"), "dictionary"); }
/* waitForAttributeValues: sem relatórios, só termina por tempo esgotado ou cancelamento */
typedef struct { id w; } mt_wait_t;
static void espera_fim(id w, long codigo) {
    if (!w || mt8_b(mt8_get(w, "_fim"))) return;
    mt8_put(w, "_fim", mt8_num_b(YES));
    void *blk = (void *)mt8_get(w, "_bloco");
    if (blk) mt8_async(mt8_get(w, "_fila"), blk, 1, mt8_erro(codigo, 0), nil);
    mt8_put(w, "_bloco", nil);
}
static void espera_tempo(void *ctx) { mt_wait_t *x = ctx; espera_fim(x->w, MT_E_TEMPO); objc_release(x->w); free(x); }
static id devr_esperar(id s, SEL c, id valores, double timeout, id fila, void *blk) {
    (void)s; (void)c; (void)valores;
    id w = mt8_super_init(MSG0(id, mt8_cls("MTRAttributeValueWaiter"), "alloc"));
    if (!w) return nil;
    id uuid = mt8_cls("NSUUID") ? MSG0(id, mt8_cls("NSUUID"), "UUID") : nil;
    mt8_put(w, "UUID", uuid);
    mt8_put(w, "_fila", fila);
    void *b = blk ? _Block_copy(blk) : 0;
    mt8_put(w, "_bloco", (id)b);
    if (b) _Block_release(b);
    mt_wait_t *x = calloc(1, sizeof *x);
    if (x) {
        x->w = objc_retain(w);
        dispatch_after_f(dispatch_time(0, (long)(timeout > 0 ? timeout * 1e9 : 0)), dispatch_get_global_queue(0, 0), x, espera_tempo);
    }
    return objc_autorelease(w);
}
static void espera_cancel(id s, SEL c) { (void)c; espera_fim(s, MT_E_CANCELADO); }

/* MTRClusterStateCacheContainer / MTRAttributeCacheContainer: cache vazio enquanto não há assinatura */

/* MTRAttributeReport / MTREventReport a partir de um valor de resposta */
static id rep_init(id s, SEL c, id v, id *err) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    int evento = eh(s, "MTREventReport");
    id path = eh(v, "NSDictionary") ? MSG(id, v, "objectForKey:", (id)(evento ? MTREventPathKey : MTRAttributePathKey)) : nil;
    if (!path) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); objc_release(s); return nil; }
    mt8_put(s, "path", path);
    id e = MSG(id, v, "objectForKey:", (id)MTRErrorKey);
    if (e) mt8_put(s, "error", e);
    else {
        id d = MSG(id, v, "objectForKey:", (id)MTRDataKey);
        /* o valor sai no tipo ObjC do valor de dados (NSNumber, NSString, NSData, NSArray); um Structure fica como o
         * dicionário de valor de dados, porque a classe do campo depende do esquema de cada cluster */
        mt8_put(s, "value", mt8_dv_para_objc(d, 0));
    }
    if (evento) {
        static const struct { const void **k; const char *p; } m[] = {
            {&MTREventNumberKey, "eventNumber"}, {&MTREventPriorityKey, "priority"}, {&MTREventTimeTypeKey, "eventTimeType"},
            {&MTREventSystemUpTimeKey, "systemUpTime"}, {&MTREventTimestampDateKey, "timestampDate"}};
        for (int i = 0; i < 5; i++) mt8_put(s, m[i].p, MSG(id, v, "objectForKey:", (id)*m[i].k));
        if (!mt8_get(s, "eventNumber")) mt8_put(s, "eventNumber", mt8_num_u(0));
        if (!mt8_get(s, "priority")) mt8_put(s, "priority", mt8_num_u(0));
        if (!mt8_get(s, "eventTimeType")) mt8_put(s, "eventTimeType", mt8_num_u(0));
        mt8_put(s, "timestamp", mt8_get(s, "systemUpTime") ? mt8_get(s, "systemUpTime") : mt8_get(s, "timestampDate"));
    }
    return s;
}
/* MTRAsyncCallbackWorkQueue: fila de trabalhos em série; o readyHandler de um item roda na fila do item com o
 * contexto e o número de novas tentativas; endWork libera o próximo, retryWork repete o mesmo */
static id wq_init(id s, SEL c, id ctx, id fila) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put(s, "_contexto", ctx); mt8_put(s, "_fila", fila); mt8_put(s, "_itens", marr());
    return s;
}
static void wq_roda(void *ctx) {
    id item = (id)ctx;
    id q = mt8_get(item, "_wq");
    void *h = (void *)mt8_get(item, "readyHandler");
    if (q && h && !mt8_b(mt8_get(q, "_invalida")))
        ((void (*)(void *, id, u64))MT_BLK_FN(h))(h, mt8_get(q, "_contexto"), mt8_u(mt8_get(item, "_tentativas")));
    objc_release(item);
}
static void wq_proximo(id q) {
    id l = mt8_get(q, "_itens");
    if (!cnt(l) || mt8_b(mt8_get(q, "_ocupada")) || mt8_b(mt8_get(q, "_invalida"))) return;
    id item = em(l, 0);
    mt8_put(q, "_ocupada", mt8_num_b(YES));
    id f = mt8_get(item, "_fila");
    dispatch_async_f(f ? (void *)f : dispatch_get_global_queue(0, 0), objc_retain(item), wq_roda);
}
static void wq_enfileira(id s, SEL c, id item) {
    (void)c;
    if (!item || mt8_get(item, "_wq")) return;
    mt8_put(item, "_wq", s);
    MSG(void, mt8_get(s, "_itens"), "addObject:", item);
    wq_proximo(s);
}
static void wq_invalida(id s, SEL c) {
    (void)c;
    mt8_put(s, "_invalida", mt8_num_b(YES));
    id l = mt8_get(s, "_itens");
    for (u64 i = 0; i < cnt(l); i++) {
        id item = em(l, i);
        void *h = (void *)mt8_get(item, "cancelHandler");
        if (h) mt8_async(mt8_get(item, "_fila"), h, 0, nil, nil);
        mt8_put(item, "_wq", nil);
    }
    MSG0(void, l, "removeAllObjects");
}
static id wi_init(id s, SEL c, id fila) { (void)c; s = nova(s); if (s) { mt8_put(s, "_fila", fila); mt8_put(s, "_tentativas", mt8_num_u(0)); } return s; }
static void wi_fim(id s, SEL c) {
    (void)c;
    id q = mt8_get(s, "_wq");
    if (!q) return;
    objc_retain(s);
    MSG(void, mt8_get(q, "_itens"), "removeObject:", s);
    mt8_put(s, "_wq", nil);
    mt8_put(q, "_ocupada", mt8_num_b(NO));
    wq_proximo(q);
    objc_release(s);
}
static void wi_retry(id s, SEL c) {
    (void)c;
    id q = mt8_get(s, "_wq");
    if (!q || mt8_b(mt8_get(q, "_invalida"))) return;
    mt8_put(s, "_tentativas", mt8_num_u(mt8_u(mt8_get(s, "_tentativas")) + 1));
    id f = mt8_get(s, "_fila");
    dispatch_async_f(f ? (void *)f : dispatch_get_global_queue(0, 0), objc_retain(s), wq_roda);
}

/* ================================================================ controlador e fábrica */
static id ctl_novo(id uid, BOOL rodando) {
    id c = mt8_super_init(MSG0(id, mt8_cls("MTRDeviceController"), "alloc"));
    if (!c) return nil;
    mt8_put(c, "uniqueIdentifier", uid ? uid : (mt8_cls("NSUUID") ? MSG0(id, mt8_cls("NSUUID"), "UUID") : nil));
    mt8_put(c, "running", mt8_num_b(rodando));
    mt8_put(c, "suspended", mt8_num_b(NO));
    mt8_put(c, "devices", arr_vazio());
    mt8_put(c, "nodesWithStoredData", arr_vazio());
    return objc_autorelease(c);
}
static id erro_pilha(void) {
    return mt8_erro(MT_E_ESTADO, "O mOS não tem a pilha Matter: não há como iniciar um controlador.");
}
static id ctl_init_params(id s, SEL c, id params, id *err) {
    (void)c; (void)params;
    if (s) objc_release(s);
    mt8_set_err(err, erro_pilha());
    return nil;
}
/* o controlador XPC fala com um processo que hospeda a pilha; sem ele, o controlador existe mas não roda */
static id ctl_shared(id k, SEL c, id uid, void *blk) {
    (void)k; (void)c; (void)blk;
    static id tab;
    if (!tab) tab = MSG0(id, MSG0(id, mt8_cls("NSMutableDictionary"), "alloc"), "init");
    id ch = uid ? uid : cx_str("");
    id ctl = MSG(id, tab, "objectForKey:", ch);
    if (!ctl) { ctl = ctl_novo(uid, NO); if (ctl) MSG(void, tab, "setObject:forKey:", ctl, ch); }
    return ctl;
}
static BOOL ctl_nao_e(id s, SEL c, void *a0, void *a1, void *a2, void *a3, void *a4) {
    /* todos os métodos BOOL ... error: — o erro é o último argumento */
    void *a[5] = {a0, a1, a2, a3, a4};
    (void)s;
    int n = 0;
    for (const char *p = sel_getName(c); *p; p++) n += *p == ':';
    if (n >= 1 && n <= 5 && strstr(sel_getName(c), "error:")) mt8_set_err((id *)a[n - 1], erro_estado());
    return NO;
}
static id ctl_nil_e(id s, SEL c, void *a0, void *a1) {
    (void)s;
    if (!strcmp(sel_getName(c), "deviceBeingCommissionedWithNodeID:error:") || !strcmp(sel_getName(c), "getDeviceBeingCommissioned:error:"))
        mt8_set_err((id *)a1, erro_estado());
    (void)a0;
    return nil;
}
static id ctl_pin_window(id s, SEL c, u64 dev, u64 dur, u64 disc, u64 pin, id *err) {
    (void)s; (void)c; (void)dev; (void)dur; (void)disc; (void)pin;
    mt8_set_err(err, erro_estado());
    return nil;
}
static BOOL ctl_base_device(id s, SEL c, u64 node, id fila, void *blk) {
    (void)s; (void)c; (void)node;
    mt8_async(fila, blk, 2, nil, erro_estado());
    return NO;
}
static void ctl_prewarm(id s, SEL c) { (void)s; (void)c; mt8_log(2, "Matter: preWarmCommissioningSession sem efeito, o controlador não está rodando."); }
static void ctld_set(id s, SEL c, id d, id fila) { (void)c; mt8_put(s, "_delegados", marr()); deleg_add(s, "_delegados", d, fila); }
static void ctld_add(id s, SEL c, id d, id fila) { (void)c; deleg_add(s, "_delegados", d, fila); }
static void ctld_rm(id s, SEL c, id d) { (void)c; deleg_rm(s, "_delegados", d); }
static void ctl_guarda2(id s, SEL c, id d, id fila) {
    (void)fila;
    mt8_put(s, !strcmp(sel_getName(c), "setPairingDelegate:queue:") ? "_pareamento" : "_emissor", d);
}
static BOOL ctl_browse(id s, SEL c, id d, id fila) { (void)s; (void)c; (void)d; (void)fila; return NO; }
static BOOL ctl_nao(id s, SEL c) { (void)s; (void)c; return NO; }
static id ctl_nil1(id s, SEL c, id a) { (void)s; (void)c; (void)a; return nil; }
static BOOL ctl_add_endpoint(id s, SEL c, id e) { (void)s; (void)c; (void)e; return NO; }
static void ctl_rm_endpoint_q(id s, SEL c, id e, id fila, void *blk) { (void)s; (void)c; (void)e; mt8_async(fila, blk, 0, nil, nil); }
static void ctl_rm_endpoint(id s, SEL c, id e) { (void)s; (void)c; (void)e; }
static void ctl_forget(id s, SEL c, id node) {
    (void)c;
    id tab = mt8_get(s, "_dispositivos");
    if (tab && node) MSG(void, tab, "removeObjectForKey:", node);
}
static void ctl_suspend(id s, SEL c) { mt8_put(s, "suspended", mt8_num_b(!strcmp(sel_getName(c), "suspend"))); }
static void ctl_shutdown(id s, SEL c) {
    (void)c;
    mt8_put(s, "running", mt8_num_b(NO));
    mt8_put(s, "_dispositivos", nil);
}
static id ctl_devices(id s, SEL c) {
    (void)c;
    id tab = mt8_get(s, "_dispositivos");
    return tab ? MSG0(id, tab, "allValues") : arr_vazio();
}
static id ctl_node_id(id s, SEL c) { (void)s; (void)c; return nil; }   /* só existe com o controlador rodando */
static id ctl_desc(id s, SEL c) {
    (void)c;
    return fmt("<MTRDeviceController: %p, uuid: %s, running: %s>", (void *)s, cs(MSG0(id, mt8_get(s, "uniqueIdentifier"), "UUIDString")),
               mt8_b(mt8_get(s, "running")) ? "YES" : "NO");
}
/* XPC: os valores de resposta já são listas de propriedades; os parâmetros viram dicionário e voltam */
static id xpc_vals(id k, SEL c, id v) { (void)k; (void)c; return eh(v, "NSArray") ? v : nil; }
static id xpc_enc_params(id k, SEL c, id p) {
    (void)k; (void)c;
    if (!p) return nil;
    return MSG(id, mt8_cls("NSDictionary"), "dictionaryWithDictionary:", mt8_bag(p));
}
static id xpc_dec(id k, SEL c, id d, const char *cls) {
    (void)k; (void)c;
    if (!eh(d, "NSDictionary")) return nil;
    id o = MSG0(id, MSG0(id, mt8_cls(cls), "alloc"), "init");
    if (!o) return nil;
    MSG(void, mt8_bag(o), "addEntriesFromDictionary:", d);
    return objc_autorelease(o);
}
static id xpc_dec_read(id k, SEL c, id d) { return xpc_dec(k, c, d, "MTRReadParams"); }
static id xpc_dec_sub(id k, SEL c, id d) { return xpc_dec(k, c, d, "MTRSubscribeParams"); }
static id xpc_iface(id k, SEL c) {
    (void)k;
    extern void *objc_getProtocol(const char *);
    void *p = objc_getProtocol(!strcmp(sel_getName(c), "xpcInterfaceForServerProtocol") ? "MTRXPCServerProtocol" : "MTRXPCClientProtocol");
    id x = mt8_cls("NSXPCInterface");
    return x ? MSG(id, x, "interfaceWithProtocol:", p) : nil;
}

static id fab_shared(id k, SEL c) {
    (void)c;
    static id unico[2];
    int i = !strcmp(cx_class_name((cx_class_t *)k), "MTRControllerFactory");
    if (!unico[i]) {
        unico[i] = mt8_super_init(MSG0(id, k, "alloc"));
        mt8_put(unico[i], i ? "isRunning" : "running", mt8_num_b(NO));
    }
    return unico[i];
}
/* a fábrica liga (guarda os parâmetros e o armazenamento); quem precisa da pilha é o controlador */
static BOOL fab_start(id s, SEL c, id params, id *err) {
    (void)c;
    if (!params) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); return NO; }
    mt8_put(s, "_params", params);
    mt8_put(s, "running", mt8_num_b(YES));
    mt8_put(s, "isRunning", mt8_num_b(YES));
    return YES;
}
static BOOL fab_startup(id s, SEL c, id params) { return fab_start(s, c, params, 0); }
static void fab_stop(id s, SEL c) { (void)c; mt8_put(s, "running", mt8_num_b(NO)); mt8_put(s, "isRunning", mt8_num_b(NO)); mt8_put(s, "_params", nil); }
static id fab_create(id s, SEL c, id params, id *err) {
    (void)c; (void)params;
    mt8_set_err(err, mt8_b(mt8_get(s, "running")) ? erro_pilha() : erro_estado());
    return nil;
}
static id fab_create_old(id s, SEL c, id params) { return fab_create(s, c, params, 0); }
static id fab_fabrics(id s, SEL c) { (void)c; return mt8_b(mt8_get(s, "running")) ? MSG0(id, mt8_cls("NSArray"), "array") : nil; }

/* parâmetros do controlador */
static void par_guarda2(id s, SEL c, id d, id fila) {
    int ota = !strcmp(sel_getName(c), "setOTAProviderDelegate:queue:");
    mt8_put(s, ota ? "_ota" : "_emissor", d);
    mt8_put(s, ota ? "_ota_fila" : "_emissor_fila", fila);
}
static id par_ext_init(id s, SEL c, id st, id stq, id uid, id ipk, id vid, id kp, id noc, id icac, id rcac) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put(s, "_storage", st); mt8_put(s, "_storage_fila", stq); mt8_put_copy(s, "uniqueIdentifier", uid);
    mt8_put_copy(s, "_ipk", ipk); mt8_put_copy(s, "_vendorID", vid); mt8_put(s, "_keypair", kp);
    mt8_put_copy(s, "_noc", noc); mt8_put_copy(s, "_icac", icac); mt8_put_copy(s, "rootCertificate", rcac);
    mt8_put(s, "startSuspended", mt8_num_b(NO));
    mt8_put(s, "shouldAdvertiseOperational", mt8_num_b(NO));
    return s;
}
static id par_xpc_init(id s, SEL c, void *blk, id uid) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    void *b = blk ? _Block_copy(blk) : 0;
    mt8_put(s, "_xpc", (id)b);
    if (b) _Block_release(b);
    mt8_put_copy(s, "uniqueIdentifier", uid);
    mt8_put(s, "startSuspended", mt8_num_b(NO));
    return s;
}
static id sup_init_old(id s, SEL c, id kp, id fabric, id ipk) {
    (void)c;
    s = nova(s);
    if (s) { mt8_put(s, "nocSigner", kp); mt8_put_copy(s, "fabricID", fabric); mt8_put_copy(s, "ipk", ipk); }
    return s;
}

/* MTRCommissioningOperation: começar exige um controlador rodando; o delegado recebe a falha na fila dele */
static id cop_init(id s, SEL c, id params, id payload, id delegado, id fila) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    if (!params || !payload || !delegado || !fila) { objc_release(s); return nil; }
    mt8_put(s, "_params", params); mt8_put(s, "_payload", payload);
    mt8_put(s, "_delegado", MSG(id, mt8_cls("NSValue"), "valueWithNonretainedObject:", delegado));
    mt8_put(s, "_fila", fila);
    return s;
}
typedef struct { id op, d, e, m; } mt_cop_t;
static void cop_falha(void *ctx) {
    mt_cop_t *x = ctx;
    if (MSG(BOOL, x->d, "respondsToSelector:", sel_registerName("commissioning:failedWithError:metrics:")))
        MSG(void, x->d, "commissioning:failedWithError:metrics:", x->op, x->e, x->m);
    objc_release(x->op); objc_release(x->e); objc_release(x->m);
    free(x);
}
static void cop_start(id s, SEL c, id ctl) {
    (void)c; (void)ctl;
    id d = MSG0(id, mt8_get(s, "_delegado"), "nonretainedObjectValue");
    if (!d) return;
    mt_cop_t *x = calloc(1, sizeof *x);
    if (!x) return;
    x->op = objc_retain(s); x->d = d; x->e = objc_retain(erro_estado());
    x->m = mt8_new("MTRMetrics");
    id f = mt8_get(s, "_fila");
    dispatch_async_f(f ? (void *)f : dispatch_get_global_queue(0, 0), x, cop_falha);
}
static BOOL cop_stop(id s, SEL c) { (void)s; (void)c; return NO; }   /* nada em andamento */

/* MTRMetrics */
static id met_init(id s, SEL c) {
    (void)c;
    s = nova(s);
    if (s) {
        mt8_put(s, "uniqueIdentifier", mt8_cls("NSUUID") ? MSG0(id, mt8_cls("NSUUID"), "UUID") : nil);
        mt8_put(s, "_dados", MSG0(id, mt8_cls("NSMutableDictionary"), "dictionary"));
    }
    return s;
}
static id met_keys(id s, SEL c) { (void)c; return MSG0(id, mt8_get(s, "_dados"), "allKeys"); }
static id met_for(id s, SEL c, id k) { (void)c; return k ? MSG(id, mt8_get(s, "_dados"), "objectForKey:", k) : nil; }

/* ================================================================ OTA: cabeçalho da imagem (Core, 11.21.2) */
static id ota_parse(id data, id *err) {
    u64 n;
    const u8 *p = bytes_de(data, &n);
    if (!p || n < 16) { mt8_set_err(err, mt8_erro(MT_E_TAMANHO, 0)); return nil; }
    if (le(p, 4) != 0x1BEEF11Eu) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); return nil; }
    u64 hs = le(p + 12, 4);
    if (hs > n - 16) { mt8_set_err(err, mt8_erro(MT_E_BUFFER, 0)); return nil; }
    tlv_r_t r = {p + 16, hs, 0};
    tlv_el_t e;
    if (!tlv_le(&r, &e) || e.tipo != 7) { mt8_set_err(err, mt8_erro(MT_E_TLV, 0)); return nil; }
    id h = mt8_super_init(MSG0(id, mt8_cls("MTROTAHeader"), "alloc"));
    if (!h) return nil;
    int vistos = 0;
    for (;;) {
        if (!tlv_le(&r, &e)) { objc_release(h); mt8_set_err(err, mt8_erro(MT_E_TLV, 0)); return nil; }
        if (e.tipo == 10) break;
        if (e.tipo >= 7 && e.tipo <= 9) { if (!tlv_pula(&r)) break; continue; }
        switch (e.tag) {
        case 0: mt8_put(h, "vendorID", mt8_num_u(e.u)); vistos |= 1; break;
        case 1: mt8_put(h, "productID", mt8_num_u(e.u)); vistos |= 2; break;
        case 2: mt8_put(h, "softwareVersion", mt8_num_u(e.u)); vistos |= 4; break;
        case 3: if (e.tipo == 4) mt8_put(h, "softwareVersionString", cx_str_n((const char *)e.dado, e.len)); vistos |= 8; break;
        case 4: mt8_put(h, "payloadSize", mt8_num_u(e.u)); vistos |= 16; break;
        case 5: mt8_put(h, "minApplicableVersion", mt8_num_u(e.u)); break;
        case 6: mt8_put(h, "maxApplicableVersion", mt8_num_u(e.u)); break;
        case 7: if (e.tipo == 4) mt8_put(h, "releaseNotesURL", cx_str_n((const char *)e.dado, e.len)); break;
        case 8: mt8_put(h, "imageDigestType", mt8_num_u(e.u)); vistos |= 32; break;
        case 9: if (e.tipo == 5) mt8_put(h, "imageDigest", mt8_data(e.dado, e.len)); vistos |= 64; break;
        }
    }
    if (vistos != 127) { objc_release(h); mt8_set_err(err, mt8_erro(MT_E_TLV, 0)); return nil; }
    return objc_autorelease(h);
}
static id ota_from(id k, SEL c, id data, id *err) { (void)k; (void)c; return ota_parse(data, err); }
static id ota_init(id s, SEL c, id data) {
    (void)c;
    id h = ota_parse(data, 0);
    if (!h) { if (s) objc_release(s); return nil; }
    s = nova(s);
    if (s) MSG(void, mt8_bag(s), "addEntriesFromDictionary:", mt8_bag(h));
    return s;
}

/* ================================================================ certificados */
/* certificado no formato TLV do Matter (Core, 6.5): 1 serial, 3 emissor, 4 notBefore, 5 notAfter, 6 sujeito, 9 chave */
static id dn_parse(tlv_r_t *r) {
    id dn = mt8_super_init(MSG0(id, mt8_cls("MTRDistinguishedNameInfo"), "alloc"));
    id cats = MSG0(id, mt8_cls("NSMutableSet"), "set");
    tlv_el_t e;
    while (tlv_le(r, &e) && e.tipo != 10) {
        if (e.tipo >= 7 && e.tipo <= 9) { tlv_pula(r); continue; }
        u64 t = e.tag & 0x7f;
        if (e.tipo != 1) continue;
        if (t == 17) mt8_put(dn, "nodeID", mt8_num_u(e.u));
        else if (t == 19) mt8_put(dn, "intermediateCACertificateID", mt8_num_u(e.u));
        else if (t == 20) mt8_put(dn, "rootCACertificateID", mt8_num_u(e.u));
        else if (t == 21) mt8_put(dn, "fabricID", mt8_num_u(e.u));
        else if (t == 22) MSG(void, cats, "addObject:", mt8_num_u(e.u));
    }
    mt8_put(dn, "caseAuthenticatedTags", MSG0(id, cats, "copy"));
    return dn ? objc_autorelease(dn) : nil;
}
static id data_matter(u64 v) {
    /* época do Matter: 2000-01-01T00:00:00Z; 0 em notAfter = sem data de expiração */
    if (!v) return MSG0(id, mt8_cls("NSDate"), "distantFuture");
    return MSG(id, mt8_cls("NSDate"), "dateWithTimeIntervalSince1970:", (double)(v + 946684800ull));
}
static id ci_init(id s, SEL c, id tlv) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    u64 n;
    const u8 *p = bytes_de(tlv, &n);
    tlv_r_t r = {p, n, 0};
    tlv_el_t e;
    int ok = p && tlv_le(&r, &e) && e.tipo == 7, vistos = 0;
    while (ok) {
        if (!tlv_le(&r, &e)) { ok = 0; break; }
        if (e.tipo == 10) break;
        if (e.tag == 3 && e.tipo == 9) { mt8_put(s, "issuer", dn_parse(&r)); vistos |= 1; continue; }
        if (e.tag == 6 && e.tipo == 9) { mt8_put(s, "subject", dn_parse(&r)); vistos |= 2; continue; }
        if (e.tipo >= 7 && e.tipo <= 9) { if (!tlv_pula(&r)) ok = 0; continue; }
        if (e.tag == 4 && e.tipo == 1) { mt8_put(s, "notBefore", data_matter(e.u)); vistos |= 4; }
        else if (e.tag == 5 && e.tipo == 1) { mt8_put(s, "notAfter", data_matter(e.u)); vistos |= 8; }
        else if (e.tag == 9 && e.tipo == 5) { mt8_put(s, "publicKeyData", mt8_data(e.dado, e.len)); vistos |= 16; }
    }
    if (!ok || vistos != 31) { objc_release(s); return nil; }
    return s;
}
/* DER: só o que é preciso para achar sujeito e chave pública de um X.509 ou de um CSR (PKCS#10) */
typedef struct { const u8 *p; u64 n; } der_t;
static int der_le(der_t *d, u8 *tag, der_t *conteudo, der_t *inteiro) {
    if (d->n < 2) return 0;
    const u8 *ini = d->p;
    *tag = d->p[0];
    u64 len = d->p[1], h = 2;
    if (len & 0x80) {
        int nb = (int)(len & 0x7f);
        if (nb < 1 || nb > 4 || d->n < 2 + (u64)nb) return 0;
        len = 0;
        for (int i = 0; i < nb; i++) len = len << 8 | d->p[2 + i];
        h += (u64)nb;
    }
    if (len > d->n - h) return 0;
    conteudo->p = d->p + h; conteudo->n = len;
    if (inteiro) { inteiro->p = ini; inteiro->n = h + len; }
    d->p += h + len; d->n -= h + len;
    return 1;
}
/* devolve 1 com o sujeito (DER inteiro) e a chave (conteúdo do BIT STRING sem o byte de bits livres) */
static int x509_campos(id cert, der_t *sujeito, der_t *chave) {
    u64 n;
    const u8 *p = bytes_de(cert, &n);
    der_t d = {p, n}, c, tbs, x;
    u8 t;
    if (!p || !der_le(&d, &t, &c, 0) || t != 0x30 || !der_le(&c, &t, &tbs, 0) || t != 0x30) return 0;
    if (tbs.n && tbs.p[0] == 0xa0 && !der_le(&tbs, &t, &x, 0)) return 0;          /* versão */
    for (int i = 0; i < 3; i++) if (!der_le(&tbs, &t, &x, 0)) return 0;           /* serial, algoritmo, emissor */
    if (!der_le(&tbs, &t, &x, 0)) return 0;                                       /* validade */
    if (!der_le(&tbs, &t, &x, sujeito) || t != 0x30) return 0;
    der_t spki, alg, bits;
    if (!der_le(&tbs, &t, &spki, 0) || t != 0x30 || !der_le(&spki, &t, &alg, 0) || !der_le(&spki, &t, &bits, 0) || t != 0x03 || bits.n < 1) return 0;
    chave->p = bits.p + 1; chave->n = bits.n - 1;
    return 1;
}
static BOOL der_igual(der_t a, der_t b) { return a.n == b.n && !memcmp(a.p, b.p, a.n); }
static BOOL cert_igual(id k, SEL c, id a, id b) {
    (void)k; (void)c;
    der_t sa, ka, sb, kb;
    if (!x509_campos(a, &sa, &ka) || !x509_campos(b, &sb, &kb)) return NO;
    return der_igual(sa, sb) && der_igual(ka, kb);   /* mesma chave e mesmo sujeito, como no framework */
}
static id cert_pub_csr(id k, SEL c, id csr, id *err) {
    (void)k; (void)c;
    u64 n;
    const u8 *p = bytes_de(csr, &n);
    der_t d = {p, n}, cr, info, x, spki, alg, bits;
    u8 t;
    if (p && der_le(&d, &t, &cr, 0) && t == 0x30 && der_le(&cr, &t, &info, 0) && t == 0x30 && der_le(&info, &t, &x, 0) && t == 0x02
        && der_le(&info, &t, &x, 0) && t == 0x30 && der_le(&info, &t, &spki, 0) && t == 0x30 && der_le(&spki, &t, &alg, 0)
        && der_le(&spki, &t, &bits, 0) && t == 0x03 && bits.n == 66 && bits.p[1] == 0x04)
        return mt8_data(bits.p + 1, 65);
    mt8_set_err(err, mt8_erro(MT_E_ARG, 0));
    return nil;
}
static BOOL cert_keypair(id k, SEL c, id kp, id cert) {
    (void)k; (void)c;
    der_t s, ch;
    if (!kp || !x509_campos(cert, &s, &ch)) return NO;
    id pub = nil;
    if (MSG(BOOL, kp, "respondsToSelector:", sel_registerName("copyPublicKey"))) { pub = MSG0(id, kp, "copyPublicKey"); if (pub) objc_autorelease(pub); }
    else if (MSG(BOOL, kp, "respondsToSelector:", sel_registerName("publicKey"))) pub = MSG0(id, kp, "publicKey");
    id ext = pub ? SecKeyCopyExternalRepresentation(pub, 0) : nil;
    if (!ext) return NO;
    objc_autorelease(ext);
    u64 n;
    const u8 *p = bytes_de(ext, &n);
    return n == ch.n && !memcmp(p, ch.p, n);
}

/* MTROperationalCSRInfo a partir dos elementos NOCSR (TLV: 1 csr, 2 nonce) */
static int nocsr(id tlv, id *csr, id *nonce) {
    u64 n;
    const u8 *p = bytes_de(tlv, &n);
    tlv_r_t r = {p, n, 0};
    tlv_el_t e;
    *csr = *nonce = nil;
    if (!p || !tlv_le(&r, &e) || e.tipo != 7) return 0;
    while (tlv_le(&r, &e) && e.tipo != 10) {
        if (e.tipo >= 7 && e.tipo <= 9) { if (!tlv_pula(&r)) return 0; continue; }
        if (e.tag == 1 && e.tipo == 5) *csr = mt8_data(e.dado, e.len);
        else if (e.tag == 2 && e.tipo == 5) *nonce = mt8_data(e.dado, e.len);
    }
    return *csr && *nonce;
}
static id csr_init3(id s, SEL c, id nonce, id tlv, id sig) {
    (void)c;
    id csr, n2;
    s = nova(s);
    if (!s) return nil;
    if (!nocsr(tlv, &csr, &n2) || (nonce && !igual(nonce, n2))) { objc_release(s); return nil; }
    mt8_put(s, "csr", csr); mt8_put(s, "csrNonce", n2); mt8_put_copy(s, "csrElementsTLV", tlv); mt8_put_copy(s, "attestationSignature", sig);
    return s;
}
static id csr_init2(id s, SEL c, id tlv, id sig) { return csr_init3(s, c, nil, tlv, sig); }
static id csr_init_resp(id s, SEL c, id resp) {
    if (!resp) { if (s) objc_release(s); return nil; }
    return csr_init3(s, c, nil, MSG0(id, resp, "nocsrElements"), MSG0(id, resp, "attestationSignature"));
}
static id dai_init(id s, SEL c, id ch, id nonce, id tlv, id sig, id dac, id pai, id cd, id fw) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put_copy(s, "challenge", ch); mt8_put_copy(s, "nonce", nonce); mt8_put_copy(s, "elementsTLV", tlv);
    mt8_put_copy(s, "elementsSignature", sig); mt8_put_copy(s, "deviceAttestationCertificate", dac);
    mt8_put_copy(s, "productAttestationIntermediateCertificate", pai); mt8_put_copy(s, "certificationDeclaration", cd);
    mt8_put_copy(s, "firmwareInfo", fw);
    return s;
}

/* ================================================================ servidor (endpoints, clusters, atributos locais) */
static BOOL valor_dados_ok(id v) { return eh(v, "NSDictionary") && MSG(id, v, "objectForKey:", (id)MTRTypeKey); }
static id sa_init(id s, SEL c, id aid, id valor, u8 priv) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    if (!aid || mt8_u(aid) > 0xffffffffu || !valor_dados_ok(valor) || priv < 1 || priv > 5) { objc_release(s); return nil; }
    mt8_put_copy(s, "attributeID", aid); mt8_put_copy(s, "value", valor);
    mt8_put(s, "requiredReadPrivilege", mt8_num_u(priv)); mt8_put(s, "writable", mt8_num_b(NO));
    return s;
}
static BOOL sa_set(id s, SEL c, id v) { (void)c; if (!valor_dados_ok(v)) return NO; mt8_put_copy(s, "value", v); return YES; }
static id sa_featuremap(id k, SEL c, id v) {
    (void)c;
    id dv = mt8_dv("UnsignedInteger", v ? v : mt8_num_u(0));
    id a = sa_init(MSG0(id, k, "alloc"), 0, mt8_num_u(0xFFFC), dv, 1);
    return a;   /* "new": +1 */
}
static void hex_sep(char *b, size_t cap, u64 v) { snprintf(b, cap, "0x%04llX_%04llX", (unsigned long long)(v >> 16 & 0xffff), (unsigned long long)(v & 0xffff)); }
static id sa_desc(id s, SEL c) {
    (void)c;
    char cl[24], at[24];
    id e = mt8_get(s, "_endpoint"), k = mt8_get(s, "_cluster");
    hex_sep(cl, sizeof cl, k ? mt8_u(k) : 0xFFFFFFFFu);
    hex_sep(at, sizeof at, mt8_u(mt8_get(s, "attributeID")));
    return fmt("<MTRServerAttribute endpoint %llu, cluster %s, id %s, value '%s'>", (unsigned long long)(e ? mt8_u(e) : 65535),
               cl, at, cs(MSG0(id, mt8_get(s, "value"), "description")));
}
static id sc_init(id s, SEL c, id cid, id rev) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    if (!cid || !rev || mt8_u(cid) > 0xffffffffu || mt8_u(rev) < 1 || mt8_u(rev) > 0xffff) { objc_release(s); return nil; }
    mt8_put_copy(s, "clusterID", cid); mt8_put_copy(s, "clusterRevision", rev);
    mt8_put(s, "accessGrants", MSG0(id, mt8_cls("NSSet"), "set")); mt8_put(s, "attributes", arr_vazio());
    return s;
}
static id sc_descriptor(id k, SEL c) { (void)c; return sc_init(MSG0(id, k, "alloc"), 0, mt8_num_u(0x1D), mt8_num_u(3)); }
static void grant_op(id s, const char *chave, id g, int pondo) {
    if (!g) return;
    id m = MSG0(id, mt8_get(s, chave) ? mt8_get(s, chave) : MSG0(id, mt8_cls("NSSet"), "set"), "mutableCopy");
    MSG(void, m, pondo ? "addObject:" : "removeObject:", g);
    mt8_put(s, chave, MSG0(id, m, "copy"));
    objc_release(m);
}
static void sc_grant_add(id s, SEL c, id g) { (void)c; grant_op(s, "accessGrants", g, 1); }
static void sc_grant_rm(id s, SEL c, id g) { (void)c; grant_op(s, "accessGrants", g, 0); }
static BOOL sc_attr_add(id s, SEL c, id a) {
    (void)c;
    if (!a) return NO;
    u64 aid = mt8_u(mt8_get(a, "attributeID"));
    /* os atributos globais que o servidor monta sozinho não podem ser dados pelo app (FeatureMap pode) */
    if (aid == 0xFFFD || aid == 0xFFFB || aid == 0xFFF9 || aid == 0xFFF8 || mt8_get(a, "_cluster")) return NO;
    id l = mt8_get(s, "attributes");
    for (u64 i = 0; i < cnt(l); i++) if (mt8_u(mt8_get(em(l, i), "attributeID")) == aid) return NO;
    id m = MSG0(id, l, "mutableCopy");
    add(m, a);
    mt8_put(s, "attributes", MSG0(id, m, "copy"));
    objc_release(m);
    mt8_put(a, "_cluster", mt8_get(s, "clusterID"));
    return YES;
}
static id sc_desc(id s, SEL c) {
    (void)c;
    char cl[24];
    id e = mt8_get(s, "_endpoint");
    hex_sep(cl, sizeof cl, mt8_u(mt8_get(s, "clusterID")));
    return fmt("<MTRServerCluster endpoint %llu, id %s>", (unsigned long long)(e ? mt8_u(e) : 65535), cl);
}
static id se_init(id s, SEL c, id eid, id tipos) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    if (!eid || mt8_u(eid) == 0 || mt8_u(eid) >= 0xffff || !cnt(tipos)) { objc_release(s); return nil; }
    mt8_put_copy(s, "endpointID", eid); mt8_put_copy(s, "deviceTypes", tipos);
    mt8_put(s, "accessGrants", MSG0(id, mt8_cls("NSSet"), "set")); mt8_put(s, "serverClusters", arr_vazio());
    return s;
}
static void se_grant_add(id s, SEL c, id g) { (void)c; grant_op(s, "accessGrants", g, 1); }
static void se_grant_rm(id s, SEL c, id g) { (void)c; grant_op(s, "accessGrants", g, 0); }
static BOOL se_cluster_add(id s, SEL c, id cl) {
    (void)c;
    if (!cl || mt8_get(cl, "_endpoint")) return NO;
    id l = mt8_get(s, "serverClusters");
    for (u64 i = 0; i < cnt(l); i++) if (igual(mt8_get(em(l, i), "clusterID"), mt8_get(cl, "clusterID"))) return NO;
    id m = MSG0(id, l, "mutableCopy");
    add(m, cl);
    mt8_put(s, "serverClusters", MSG0(id, m, "copy"));
    objc_release(m);
    mt8_put(cl, "_endpoint", mt8_get(s, "endpointID"));
    id at = mt8_get(cl, "attributes");
    for (u64 i = 0; i < cnt(at); i++) mt8_put(em(at, i), "_endpoint", mt8_get(s, "endpointID"));
    return YES;
}
static id se_desc(id s, SEL c) { (void)c; return fmt("<MTRServerEndpoint id %llu>", (unsigned long long)mt8_u(mt8_get(s, "endpointID"))); }

/* ================================================================ registro */
void cx_matter_onda8_classes_init(void) {
    /* MTRSetupPayload e leitores */
    A("MTRSetupPayload", "init", sp_init);
    A("MTRSetupPayload", "initWithSetupPasscode:discriminator:", sp_init_pd);
    A("MTRSetupPayload", "initWithPayload:", sp_init_payload);
    AC("MTRSetupPayload", "setupPayloadWithOnboardingPayload:error:", sp_from_onboarding);
    AC("MTRSetupPayload", "isValidSetupPasscode:", sp_valid);
    AC("MTRSetupPayload", "generateRandomSetupPasscode", sp_rand);
    AC("MTRSetupPayload", "generateRandomPIN", sp_rand_pin);
    A("MTRSetupPayload", "qrCodeString", sp_qr);
    A("MTRSetupPayload", "qrCodeString:", sp_qr_err);
    A("MTRSetupPayload", "manualEntryCode", sp_manual);
    A("MTRSetupPayload", "description", sp_desc);
    A("MTRSetupPayload", "vendorElementWithTag:", sp_vend_tag);
    A("MTRSetupPayload", "removeVendorElementWithTag:", sp_vend_rm);
    A("MTRSetupPayload", "addOrReplaceVendorElement:", sp_vend_add);
    A("MTRSetupPayload", "getAllOptionalVendorData:", sp_all_vendor);
    A("MTRSetupPayload", "isEqual:", sp_igual);
    A("MTRSetupPayload", "hash", sp_hash);
    A("MTRQRCodeSetupPayloadParser", "initWithBase38Representation:", parser_init);
    A("MTRQRCodeSetupPayloadParser", "populatePayload:", parser_qr);
    A("MTRManualSetupPayloadParser", "initWithDecimalStringRepresentation:", parser_init);
    A("MTRManualSetupPayloadParser", "populatePayload:", parser_manual);
    AC("MTROnboardingPayloadParser", "setupPayloadForOnboardingPayload:error:", onboarding_parse);
    A("MTROptionalQRCodeInfo", "init", qi_init);
    A("MTROptionalQRCodeInfo", "initWithTag:stringValue:", qi_init_s);
    A("MTROptionalQRCodeInfo", "initWithTag:int32Value:", qi_init_i);
    A("MTROptionalQRCodeInfo", "setType:", qi_set_type);
    A("MTROptionalQRCodeInfo", "setTag:", qi_set_tag);
    A("MTROptionalQRCodeInfo", "setIntegerValue:", qi_set_int);
    A("MTROptionalQRCodeInfo", "setStringValue:", qi_set_str);
    A("MTROptionalQRCodeInfo", "description", qi_desc);
    A("MTROptionalQRCodeInfo", "isEqual:", qi_igual);
    A("MTROptionalQRCodeInfo", "hash", qi_hash);
    /* Thread */
    A("MTRThreadOperationalDataset", "initWithNetworkName:extendedPANID:masterKey:PSKc:channelNumber:panID:", td_init6);
    A("MTRThreadOperationalDataset", "initWithNetworkName:extendedPANID:masterKey:PSKc:channel:panID:", td_init6_u16);
    A("MTRThreadOperationalDataset", "initWithData:", td_init_data);
    A("MTRThreadOperationalDataset", "data", td_data);
    A("MTRThreadOperationalDataset", "channel", td_channel);
    A("MTRThreadOperationalDataset", "setChannel:", td_set_channel);
    A("MTRThreadOperationalDataset", "description", obj_desc_ptr);
    /* caminhos */
    AC("MTRClusterPath", "clusterPathWithEndpointID:clusterID:", p_cluster);
    AC("MTRAttributePath", "attributePathWithEndpointID:clusterID:attributeID:", p_attr);
    AC("MTRAttributePath", "attributePathWithEndpointId:clusterId:attributeId:", p_attr);
    AC("MTREventPath", "eventPathWithEndpointID:clusterID:eventID:", p_event);
    AC("MTREventPath", "eventPathWithEndpointId:clusterId:eventId:", p_event);
    AC("MTRCommandPath", "commandPathWithEndpointID:clusterID:commandID:", p_cmd);
    AC("MTRCommandPath", "commandPathWithEndpointId:clusterId:commandId:", p_cmd);
    AC("MTRAttributeRequestPath", "requestPathWithEndpointID:clusterID:attributeID:", p_attr);
    AC("MTREventRequestPath", "requestPathWithEndpointID:clusterID:eventID:", p_event);
    static const char *const caminhos[] = {"MTRClusterPath", "MTRAttributeRequestPath", "MTREventRequestPath", 0};
    for (int i = 0; caminhos[i]; i++) {
        A(caminhos[i], "isEqual:", p_igual); A(caminhos[i], "hash", p_hash);
        A(caminhos[i], "copyWithZone:", p_copy); A(caminhos[i], "description", p_desc);
    }
    /* parâmetros */
    A("MTRReadParams", "init", rp_init);
    A("MTRReadParams", "setFilterByFabric:", rp_set_ff);
    A("MTRSubscribeParams", "initWithMinInterval:maxInterval:", sub_init_mm);
    A("MTRSubscribeParams", "keepPreviousSubscriptions", sub_keep);
    A("MTRSubscribeParams", "setKeepPreviousSubscriptions:", sub_set_keep);
    A("MTRSubscribeParams", "setAutoResubscribe:", sub_set_auto);
    static const char *const ptr_desc[] = {"MTRReadParams", "MTRWriteParams", 0};
    for (int i = 0; ptr_desc[i]; i++) A(ptr_desc[i], "description", obj_desc_ptr);
    A("MTRDeviceStorageBehaviorConfiguration", "init", sb_init);
    AC("MTRDeviceStorageBehaviorConfiguration", "configurationWithDefaultStorageBehavior", sb_padrao);
    AC("MTRDeviceStorageBehaviorConfiguration", "configurationWithStorageBehaviorOptimizationDisabled", sb_desligado);
    AC("MTRDeviceStorageBehaviorConfiguration",
       "configurationWithReportToPersistenceDelayTime:reportToPersistenceDelayTimeMax:recentReportTimesMaxCount:timeBetweenReportsTooShortThreshold:timeBetweenReportsTooShortMinThreshold:reportToPersistenceDelayMaxMultiplier:deviceReportingExcessivelyIntervalThreshold:",
       sb_com);
    A("MTRDeviceStorageBehaviorConfiguration", "description", sb_desc);
    /* acesso e tipos */
    AC("MTRAccessGrant", "accessGrantForNodeID:privilege:", ag_node);
    AC("MTRAccessGrant", "accessGrantForCASEAuthenticatedTag:privilege:", ag_cat);
    AC("MTRAccessGrant", "accessGrantForGroupID:privilege:", ag_group);
    AC("MTRAccessGrant", "accessGrantForAllNodesWithPrivilege:", ag_all);
    A("MTRAccessGrant", "description", ag_desc); A("MTRAccessGrant", "isEqual:", ag_igual); A("MTRAccessGrant", "hash", ag_hash);
    A("MTRAccessGrant", "copyWithZone:", p_copy);
    AC("MTRDeviceType", "deviceTypeForID:", dt_for);
    A("MTRDeviceType", "description", dt_desc); A("MTRDeviceType", "isEqual:", dt_igual); A("MTRDeviceType", "hash", dt_hash);
    A("MTRDeviceType", "copyWithZone:", p_copy);
    A("MTRDeviceTypeRevision", "initWithDeviceTypeID:revision:", dtr_init);
    A("MTRDeviceTypeRevision", "initWithDeviceTypeStruct:", dtr_init_struct);
    A("MTRDeviceTypeRevision", "description", dtr_desc); A("MTRDeviceTypeRevision", "isEqual:", dtr_igual);
    A("MTRDeviceTypeRevision", "hash", dtr_hash); A("MTRDeviceTypeRevision", "copyWithZone:", p_copy);
    A("MTRProductIdentity", "description", pi_desc); A("MTRProductIdentity", "isEqual:", pi_igual); A("MTRProductIdentity", "hash", pi_hash);
    /* dispositivos */
    static const char *const devs[] = {"MTRBaseDevice", "MTRDevice", "MTRClusterStateCacheContainer", "MTRAttributeCacheContainer", 0};
    for (int i = 0; devs[i]; i++)
        for (const mt_op_t *o = OPS; o->sel; o++) if (o->cls >> i & 1) A(devs[i], o->sel, dev_op);
    AC("MTRBaseDevice", "deviceWithNodeID:controller:", dev_com_no);
    AC("MTRDevice", "deviceWithNodeID:controller:", dev_com_no);
    AC("MTRDevice", "deviceWithNodeID:deviceController:", dev_com_no);
    A("MTRBaseDevice", "description", dev_desc);
    A("MTRDevice", "description", dev_desc);
    A("MTRDevice", "setDelegate:queue:", devd_set);
    A("MTRDevice", "addDelegate:queue:", devd_add);
    A("MTRDevice", "addDelegate:queue:interestedPathsForAttributes:interestedPathsForEvents:", devd_add4);
    A("MTRDevice", "removeDelegate:", devd_rm);
    A("MTRDevice", "readAttributeWithEndpointID:clusterID:attributeID:params:", devr_ler);
    A("MTRDevice", "writeAttributeWithEndpointID:clusterID:attributeID:value:expectedValueInterval:timedWriteTimeout:", devr_escrever);
    A("MTRDevice", "readAttributePaths:", devr_paths);
    A("MTRDevice", "descriptorClusters", devr_descritores);
    A("MTRDevice", "waitForAttributeValues:timeout:queue:completion:", devr_esperar);
    A("MTRAttributeValueWaiter", "cancel", espera_cancel);
    A("MTRAttributeReport", "initWithResponseValue:error:", rep_init);
    A("MTREventReport", "initWithResponseValue:error:", rep_init);
    A("MTRAsyncCallbackWorkQueue", "initWithContext:queue:", wq_init);
    A("MTRAsyncCallbackWorkQueue", "enqueueWorkItem:", wq_enfileira);
    A("MTRAsyncCallbackWorkQueue", "invalidate", wq_invalida);
    A("MTRAsyncCallbackQueueWorkItem", "initWithQueue:", wi_init);
    A("MTRAsyncCallbackQueueWorkItem", "endWork", wi_fim);
    A("MTRAsyncCallbackQueueWorkItem", "retryWork", wi_retry);
    /* controlador */
    const char *C = "MTRDeviceController";
    A(C, "initWithParameters:error:", ctl_init_params);
    AC(C, "sharedControllerWithID:xpcConnectBlock:", ctl_shared);
    AC(C, "sharedControllerWithId:xpcConnectBlock:", ctl_shared);
    static const char *const nao_e[] = {"setupCommissioningSessionWithPayload:newNodeID:error:",
        "setupCommissioningSessionWithDiscoveredDevice:payload:newNodeID:error:", "commissionNodeWithID:commissioningParams:error:",
        "continueCommissioningDevice:ignoreAttestationFailure:error:", "cancelCommissioningForNodeID:error:",
        "pairDevice:discriminator:setupPINCode:error:", "pairDevice:address:port:setupPINCode:error:", "pairDevice:onboardingPayload:error:",
        "commissionDevice:commissioningParams:error:", "stopDevicePairing:error:", "openPairingWindow:duration:error:", 0};
    for (int i = 0; nao_e[i]; i++) A(C, nao_e[i], ctl_nao_e);
    A(C, "deviceBeingCommissionedWithNodeID:error:", ctl_nil_e);
    A(C, "getDeviceBeingCommissioned:error:", ctl_nil_e);
    A(C, "openPairingWindowWithPIN:duration:discriminator:setupPIN:error:", ctl_pin_window);
    A(C, "getBaseDevice:queue:completionHandler:", ctl_base_device);
    A(C, "preWarmCommissioningSession", ctl_prewarm);
    A(C, "setDeviceControllerDelegate:queue:", ctld_set);
    A(C, "addDeviceControllerDelegate:queue:", ctld_add);
    A(C, "removeDeviceControllerDelegate:", ctld_rm);
    A(C, "setPairingDelegate:queue:", ctl_guarda2);
    A(C, "setNocChainIssuer:queue:", ctl_guarda2);
    A(C, "startBrowseForCommissionables:queue:", ctl_browse);
    A(C, "stopBrowseForCommissionables", ctl_nao);
    A(C, "attestationChallengeForDeviceID:", ctl_nil1);
    A(C, "fetchAttestationChallengeForDeviceId:", ctl_nil1);
    A(C, "addServerEndpoint:", ctl_add_endpoint);
    A(C, "removeServerEndpoint:queue:completion:", ctl_rm_endpoint_q);
    A(C, "removeServerEndpoint:", ctl_rm_endpoint);
    A(C, "forgetDeviceWithNodeID:", ctl_forget);
    A(C, "suspend", ctl_suspend);
    A(C, "resume", ctl_suspend);
    A(C, "shutdown", ctl_shutdown);
    A(C, "devices", ctl_devices);
    A(C, "controllerNodeID", ctl_node_id);
    A(C, "controllerNodeId", ctl_node_id);
    A(C, "description", ctl_desc);
    AC(C, "encodeXPCResponseValues:", xpc_vals);
    AC(C, "decodeXPCResponseValues:", xpc_vals);
    AC(C, "encodeXPCReadParams:", xpc_enc_params);
    AC(C, "encodeXPCSubscribeParams:", xpc_enc_params);
    AC(C, "decodeXPCReadParams:", xpc_dec_read);
    AC(C, "decodeXPCSubscribeParams:", xpc_dec_sub);
    AC(C, "xpcInterfaceForServerProtocol", xpc_iface);
    AC(C, "xpcInterfaceForClientProtocol", xpc_iface);
    /* fábrica */
    AC("MTRDeviceControllerFactory", "sharedInstance", fab_shared);
    A("MTRDeviceControllerFactory", "startControllerFactory:error:", fab_start);
    A("MTRDeviceControllerFactory", "stopControllerFactory", fab_stop);
    A("MTRDeviceControllerFactory", "createControllerOnExistingFabric:error:", fab_create);
    A("MTRDeviceControllerFactory", "createControllerOnNewFabric:error:", fab_create);
    A("MTRDeviceControllerFactory", "preWarmCommissioningSession", ctl_prewarm);
    A("MTRDeviceControllerFactory", "knownFabrics", fab_fabrics);
    AC("MTRControllerFactory", "sharedInstance", fab_shared);
    A("MTRControllerFactory", "startup:", fab_startup);
    A("MTRControllerFactory", "shutdown", fab_stop);
    A("MTRControllerFactory", "startControllerOnExistingFabric:", fab_create_old);
    A("MTRControllerFactory", "startControllerOnNewFabric:", fab_create_old);
    A("MTRDeviceControllerParameters", "setOperationalCertificateIssuer:queue:", par_guarda2);
    A("MTRDeviceControllerParameters", "setOTAProviderDelegate:queue:", par_guarda2);
    A("MTRDeviceControllerExternalCertificateParameters",
      "initWithStorageDelegate:storageDelegateQueue:uniqueIdentifier:ipk:vendorID:operationalKeypair:operationalCertificate:intermediateCertificate:rootCertificate:",
      par_ext_init);
    A("MTRXPCDeviceControllerParameters", "initWithXPCConnectionBlock:uniqueIdentifier:", par_xpc_init);
    A("MTRXPCDeviceControllerParameters", "initWithXPConnectionBlock:uniqueIdentifier:", par_xpc_init);
    A("MTRDeviceControllerStartupParams", "initWithSigningKeypair:fabricId:ipk:", sup_init_old);
    A("MTRCommissioningOperation", "initWithParameters:setupPayload:delegate:queue:", cop_init);
    A("MTRCommissioningOperation", "startWithController:", cop_start);
    A("MTRCommissioningOperation", "stop", cop_stop);
    A("MTRMetrics", "init", met_init);
    A("MTRMetrics", "allKeys", met_keys);
    A("MTRMetrics", "metricDataForKey:", met_for);
    /* OTA e certificados */
    AC("MTROTAHeaderParser", "headerFromData:error:", ota_from);
    A("MTROTAHeader", "initWithData:", ota_init);
    A("MTRCertificateInfo", "initWithTLVBytes:", ci_init);
    AC("MTRCertificates", "isCertificate:equalTo:", cert_igual);
    AC("MTRCertificates", "publicKeyFromCSR:error:", cert_pub_csr);
    AC("MTRCertificates", "keypair:matchesCertificate:", cert_keypair);
    A("MTROperationalCSRInfo", "initWithCSRNonce:csrElementsTLV:attestationSignature:", csr_init3);
    A("MTROperationalCSRInfo", "initWithCSRElementsTLV:attestationSignature:", csr_init2);
    A("MTROperationalCSRInfo", "initWithCSRResponseParams:", csr_init_resp);
    A("MTRDeviceAttestationInfo",
      "initWithDeviceAttestationChallenge:nonce:elementsTLV:elementsSignature:deviceAttestationCertificate:productAttestationIntermediateCertificate:certificationDeclaration:firmwareInfo:",
      dai_init);
    /* servidor */
    A("MTRServerAttribute", "initReadonlyAttributeWithID:initialValue:requiredPrivilege:", sa_init);
    A("MTRServerAttribute", "setValue:", sa_set);
    A("MTRServerAttribute", "description", sa_desc);
    AC("MTRServerAttribute", "newFeatureMapAttributeWithInitialValue:", sa_featuremap);
    A("MTRServerCluster", "initWithClusterID:revision:", sc_init);
    AC("MTRServerCluster", "newDescriptorCluster", sc_descriptor);
    A("MTRServerCluster", "addAccessGrant:", sc_grant_add);
    A("MTRServerCluster", "removeAccessGrant:", sc_grant_rm);
    A("MTRServerCluster", "addAttribute:", sc_attr_add);
    A("MTRServerCluster", "description", sc_desc);
    A("MTRServerEndpoint", "initWithEndpointID:deviceTypes:", se_init);
    A("MTRServerEndpoint", "addAccessGrant:", se_grant_add);
    A("MTRServerEndpoint", "removeAccessGrant:", se_grant_rm);
    A("MTRServerEndpoint", "addServerCluster:", se_cluster_add);
    A("MTRServerEndpoint", "description", se_desc);
}
