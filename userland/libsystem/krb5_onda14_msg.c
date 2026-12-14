/*
 * mOS libSystem — Kerberos.framework, onda 14, parte 2: as mensagens de aplicação do krb5 sobre o auth_context:
 * AP-REQ/AP-REP (mk_req, mk_req_extended, rd_req, mk_rep, rd_rep), KRB-SAFE, KRB-PRIV, KRB-CRED (mk_ncred,
 * mk_1cred, rd_cred), KRB-ERROR, decode_ticket, server_decrypt_ticket_keytab e o protocolo do sendauth/recvauth
 * ("KRB5_SENDAUTH_V1.0" com mensagens de 4 bytes de comprimento em ordem de rede). O comportamento é o do MIT krb5
 * que o Kerberos.framework expõe: as flags DO_TIME/DO_SEQUENCE/RET_* do auth_context, o cache de repetição exigido
 * com DO_TIME (KRB5_RC_REQUIRED), a folga de relógio do [libdefaults] clockskew (5 min por padrão).
 */
#include "krb5_onda14.h"

#define AP_OPTS_USE_SESSION_KEY 0x40000000
#define AP_OPTS_MUTUAL_REQUIRED 0x20000000
#define AP_OPTS_USE_SUBKEY 0x00000001
#define AP_OPTS_WIRE_MASK 0xfffffff0u
#define TKT_FLG_INVALID 0x01000000
#define KRB5_NO_TKT_SUPPLIED_ (-1765328241)
#define KRB5KRB_AP_WRONG_PRINC (-1765328240)
#define KRB5KRB_AP_ERR_TKT_INVALID (-1765328239)
#define KRB5_MUTUAL_FAILED (-1765328226)
#define KRB5_KT_NOTFOUND_ (-1765328203)
#define KRB5_RC_REQUIRED_ (-1765328169)
#define ADDRTYPE_ADDRPORT 0x100
#define ADDRTYPE_IPPORT 0x101

krb5_error_code krb5_get_credentials(krb5_context, krb5_flags, krb5_ccache, krb5_creds *, krb5_creds **);
krb5_error_code krb5_get_server_rcache(krb5_context, const krb5_data *, krb5_rcache *);

/* ===================================================================================================== utilitários */
static krb5_deltat clockskew(krb5_context c) {
    char *v = 0;
    krb5_deltat d = 300;
    if (c && c->profile) profile_get_string(c->profile, "libdefaults", "clockskew", 0, 0, &v);
    if (v) { krb5_deltat x; if (!krb5_string_to_deltat(v, &x)) d = x; profile_release_string(v); }
    return d;
}
static int in_skew(krb5_context c, krb5_timestamp t) {
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    i64 d = (i64)now - (i64)t;
    if (d < 0) d = -d;
    return d <= clockskew(c);
}
/* número de sequência inicial aleatório, nos 30 bits baixos (o MIT evita o bit de sinal e o estouro) */
static krb5_int32 new_seq(void) { u32 v; arc4random_buf(&v, sizeof v); v &= 0x3fffffff; return (krb5_int32)(v ? v : 1); }

/* endereço completo (endereço + porta) do krb5_make_fulladdr: dois cabeçalhos de 8 bytes em ordem de rede */
static krb5_error_code fulladdr(const krb5_address *a, const krb5_address *p, krb5_address **out) {
    *out = 0;
    if (!a) return 0;
    krb5_address *r = calloc(1, sizeof *r);
    if (!r) return ENOMEM_;
    r->magic = KV5M_(34);
    if (!p) {
        r->addrtype = a->addrtype;
        r->length = a->length;
        r->contents = malloc(a->length ? a->length : 1);
        if (!r->contents) { free(r); return ENOMEM_; }
        memcpy(r->contents, a->contents, a->length);
        *out = r;
        return 0;
    }
    r->addrtype = ADDRTYPE_ADDRPORT;
    r->length = 16 + a->length + p->length;
    u8 *m = r->contents = malloc(r->length);
    if (!m) { free(r); return ENOMEM_; }
    m[0] = m[1] = 0; m[2] = (u8)(a->addrtype >> 8); m[3] = (u8)a->addrtype;
    m[4] = (u8)(a->length >> 24); m[5] = (u8)(a->length >> 16); m[6] = (u8)(a->length >> 8); m[7] = (u8)a->length;
    memcpy(m + 8, a->contents, a->length);
    m += 8 + a->length;
    m[0] = m[1] = 0; m[2] = (u8)(p->addrtype >> 8); m[3] = (u8)p->addrtype;
    m[4] = (u8)(p->length >> 24); m[5] = (u8)(p->length >> 16); m[6] = (u8)(p->length >> 8); m[7] = (u8)p->length;
    memcpy(m + 8, p->contents, p->length);
    *out = r;
    return 0;
}
static void free_addr1(krb5_address *a) { if (a) { free(a->contents); free(a); } }
static int addr_eq(const krb5_address *a, const krb5_address *b) {
    return a && b && a->addrtype == b->addrtype && a->length == b->length && !memcmp(a->contents, b->contents, a->length);
}

/* ---- cache de repetição: em memória no processo, por nome de rcache (o servidor de rcache do macOS não existe aqui) */
typedef struct k5o_rce { char *rc, *who; krb5_timestamp t; krb5_int32 usec; struct k5o_rce *next; } k5o_rce;
static k5o_rce *g_rc;
static volatile int g_rc_lock;
static krb5_error_code rc_store(krb5_context c, krb5_rcache rc, const char *who, krb5_timestamp t, krb5_int32 usec) {
    if (!rc) return KRB5_RC_REQUIRED_;
    const char *nm = rc->name ? rc->name : "";
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    krb5_deltat skew = clockskew(c);
    while (__atomic_exchange_n(&g_rc_lock, 1, __ATOMIC_ACQUIRE)) {}
    krb5_error_code ret = 0;
    for (k5o_rce **pp = &g_rc; *pp;) {
        k5o_rce *e = *pp;
        if ((i64)now - (i64)e->t > 2 * (i64)skew) { *pp = e->next; free(e->rc); free(e->who); free(e); continue; }  /* expirou */
        if (e->t == t && e->usec == usec && !strcmp(e->rc, nm) && !strcmp(e->who, who)) { ret = KRB5KRB_AP_ERR_REPEAT; break; }
        pp = &e->next;
    }
    if (!ret) {
        k5o_rce *e = calloc(1, sizeof *e);
        if (e) { e->rc = strdup(nm); e->who = strdup(who); e->t = t; e->usec = usec; e->next = g_rc; g_rc = e; }
        if (!e || !e->rc || !e->who) ret = ENOMEM_;
    }
    __atomic_store_n(&g_rc_lock, 0, __ATOMIC_RELEASE);
    return ret;
}
static char *addr_who(const char *tag, const krb5_address *a) {
    size_t n = strlen(tag) + 2 + (a ? a->length * 2 : 0) + 1;
    char *s = malloc(n);
    if (!s) return 0;
    size_t k = (size_t)snprintf(s, n, "%s:", tag);
    for (unsigned i = 0; a && i < a->length; i++) k += (size_t)snprintf(s + k, n - k, "%02x", a->contents[i]);
    return s;
}

/* ===================================================================================================== AP-REQ */
krb5_error_code k5o_mk_ap_req(krb5_context c, krb5_auth_context ac, krb5_flags ap_opts, const krb5_creds *cr,
                              const krb5_checksum *ck, krb5_keyusage usage, krb5_data *out) {
    krb5_error_code rc;
    k5r tr = {(const u8 *)cr->ticket.data, cr->ticket.length};
    krb5_ticket *tkt = 0;
    if (!cr->ticket.length) return KRB5_NO_TKT_SUPPLIED_;
    if ((rc = k5o_d_ticket(&tr, &tkt))) return rc;
    krb5_authenticator *a = calloc(1, sizeof *a);
    if (!a) { krb5_free_ticket(c, tkt); return ENOMEM_; }
    a->magic = KV5M_(14);
    rc = krb5_copy_principal(c, cr->client, &a->client);
    if (!rc && ck) rc = krb5_copy_checksum(c, ck, &a->checksum);
    if (!rc) rc = krb5_us_timeofday(c, &a->ctime, &a->cusec);
    if (!rc && ac->send_subkey) rc = krb5_copy_keyblock(c, ac->send_subkey, &a->subkey);
    if (!rc && (ac->flags & (AC_DO_SEQUENCE | AC_RET_SEQUENCE))) a->seq_number = (krb5_ui_4)ac->local_seq;
    krb5_data enc = {0};
    k5o_ap_req req = {ap_opts & AP_OPTS_WIRE_MASK, tkt, {0}};
    if (!rc) rc = k5o_enc_authenticator(a, &enc);
    if (!rc) rc = k5o_encrypt(c, &cr->keyblock, usage, &enc, &req.authenticator);
    if (enc.data) { memset(enc.data, 0, enc.length); free(enc.data); }
    if (!rc) rc = k5o_enc_ap_req(&req, out);
    free(req.authenticator.ciphertext.data);
    krb5_free_ticket(c, tkt);
    if (rc) { krb5_free_authenticator(c, a); return rc; }
    krb5_free_authenticator(c, ac->authent);
    ac->authent = a;
    return 0;
}
krb5_error_code krb5_mk_req_extended(krb5_context c, krb5_auth_context *acp, krb5_flags ap_opts, krb5_data *in_data,
                                     krb5_creds *in_creds, krb5_data *out) {
    if (!acp || !in_creds || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    if ((ap_opts & AP_OPTS_USE_SESSION_KEY) && !in_creds->second_ticket.length) return KRB5_NO_2ND_TKT;
    if (!in_creds->ticket.length) return KRB5_NO_TKT_SUPPLIED_;
    krb5_error_code rc;
    int made = 0;
    if (!*acp) { if ((rc = krb5_auth_con_init(c, acp))) return rc; made = 1; }
    krb5_auth_context ac = *acp;
    krb5_keyblock *k = 0;
    if ((rc = krb5_copy_keyblock(c, &in_creds->keyblock, &k))) goto fail;
    krb5_free_keyblock(c, ac->key);
    ac->key = k;
    if ((ac->flags & (AC_DO_SEQUENCE | AC_RET_SEQUENCE)) && !ac->local_seq) ac->local_seq = new_seq();
    if (ap_opts & (AP_OPTS_USE_SUBKEY | AP_OPTS_MUTUAL_REQUIRED) && (ap_opts & AP_OPTS_USE_SUBKEY)) {
        krb5_keyblock sk;
        if ((rc = krb5_c_make_random_key(c, in_creds->keyblock.enctype, &sk))) goto fail;
        krb5_free_keyblock(c, ac->send_subkey);
        krb5_free_keyblock(c, ac->recv_subkey);
        ac->send_subkey = ac->recv_subkey = 0;
        rc = krb5_copy_keyblock(c, &sk, &ac->send_subkey);
        if (!rc) rc = krb5_copy_keyblock(c, &sk, &ac->recv_subkey);
        krb5_free_keyblock_contents(c, &sk);
        if (rc) goto fail;
    }
    krb5_checksum ck = {0}, *ckp = 0;
    if (ac->cksum_func) {
        krb5_data *cd = 0;
        if ((rc = ac->cksum_func(c, ac, ac->cksum_data, &cd))) goto fail;
        if (cd) {
            rc = krb5_c_make_checksum(c, 0, &in_creds->keyblock, 10, cd, &ck);
            krb5_free_data(c, cd);
            if (rc) goto fail;
            ckp = &ck;
        }
    } else if (in_data) {
        if ((rc = krb5_c_make_checksum(c, 0, &in_creds->keyblock, 10, in_data, &ck))) goto fail;
        ckp = &ck;
    }
    rc = k5o_mk_ap_req(c, ac, ap_opts, in_creds, ckp, 11, out);
    if (ckp) krb5_free_checksum_contents(c, &ck);
    if (rc) goto fail;
    return 0;
fail:
    if (made) { krb5_auth_con_free(c, *acp); *acp = 0; }
    return rc;
}
krb5_error_code krb5_mk_req(krb5_context c, krb5_auth_context *acp, krb5_flags ap_opts, char *service, char *hostname,
                            krb5_data *in_data, krb5_ccache cc, krb5_data *out) {
    krb5_creds in, *cr = 0;
    memset(&in, 0, sizeof in);
    krb5_error_code rc = krb5_sname_to_principal(c, hostname, service, 3, &in.server);    /* KRB5_NT_SRV_HST */
    if (!rc) rc = krb5_cc_get_principal(c, cc, &in.client);
    if (!rc) rc = krb5_get_credentials(c, 0, cc, &in, &cr);
    if (!rc) rc = krb5_mk_req_extended(c, acp, ap_opts, in_data, cr, out);
    krb5_free_cred_contents(c, &in);
    if (cr) krb5_free_creds(c, cr);
    return rc;
}

/* a chave do ticket: a de sessão do auth_context (user-to-user) ou a do keytab para o servidor do ticket */
static krb5_error_code decrypt_ticket(krb5_context c, krb5_ticket *t, const krb5_keyblock *key) {
    krb5_data plain;
    krb5_error_code rc = k5o_decrypt(c, key, 2, &t->enc_part, &plain);
    if (rc) return rc;
    krb5_enc_tkt_part *e = 0;
    rc = k5o_dec_enc_tkt_part(&plain, &e);
    memset(plain.data, 0, plain.length);
    free(plain.data);
    if (rc) return rc;
    k5o_free_enc_tkt_part(t->enc_part2);
    t->enc_part2 = e;
    return 0;
}
krb5_error_code krb5_server_decrypt_ticket_keytab(krb5_context c, const krb5_keytab kt, krb5_ticket *t) {
    if (!kt || !t || !t->server) return EINVAL_;
    krb5_keytab_entry ent;
    memset(&ent, 0, sizeof ent);
    krb5_error_code rc = krb5_kt_get_entry(c, kt, t->server, t->enc_part.kvno, t->enc_part.enctype, &ent);
    if (rc) return rc;
    rc = decrypt_ticket(c, t, &ent.key);
    krb5_kt_free_entry(c, &ent);
    return rc;
}
krb5_error_code krb5_decode_ticket(const krb5_data *code, krb5_ticket **rep) {
    if (!code || !rep) return EINVAL_;
    *rep = 0;
    k5r r = {(const u8 *)code->data, code->length};
    return k5o_d_ticket(&r, rep);
}
krb5_error_code krb5_rd_req(krb5_context c, krb5_auth_context *acp, const krb5_data *in, krb5_const_principal server,
                            krb5_keytab kt, krb5_flags *ap_opts_out, krb5_ticket **ticket_out) {
    if (!acp || !in) return EINVAL_;
    if (ticket_out) *ticket_out = 0;
    if (k5o_msg_type(in) != 14) return KRB5KRB_AP_ERR_MSG_TYPE;
    k5o_ap_req req;
    krb5_error_code rc = k5o_dec_ap_req(in, &req);
    if (rc) return rc;
    int made = 0, own_kt = 0;
    krb5_authenticator *a = 0;
    krb5_data plain = {0};
    if (!*acp) { if ((rc = krb5_auth_con_init(c, acp))) goto out; made = 1; }
    krb5_auth_context ac = *acp;
    if (server && !krb5_principal_compare(c, server, req.ticket->server)) { rc = KRB5KRB_AP_WRONG_PRINC; goto out; }
    if (req.ap_options & AP_OPTS_USE_SESSION_KEY) {
        if (!ac->key) { rc = KRB5_NO_TKT_SUPPLIED_; goto out; }
        rc = decrypt_ticket(c, req.ticket, ac->key);
    } else {
        if (!kt) { if ((rc = krb5_kt_default(c, &kt))) goto out; own_kt = 1; }
        rc = krb5_server_decrypt_ticket_keytab(c, kt, req.ticket);
        if (rc == KRB5_KT_NOTFOUND_) rc = KRB5KRB_AP_ERR_NOKEY;
    }
    if (rc) goto out;
    krb5_enc_tkt_part *et = req.ticket->enc_part2;
    if ((rc = k5o_decrypt(c, et->session, 11, &req.authenticator, &plain))) goto out;
    if ((rc = k5o_dec_authenticator(&plain, &a))) goto out;
    if (!krb5_principal_compare(c, a->client, et->client)) { rc = KRB5KRB_AP_ERR_BADMATCH; goto out; }
    if (ac->remote_addr && et->caddrs && et->caddrs[0] && !krb5_address_search(c, ac->remote_addr, et->caddrs)) {
        rc = KRB5KRB_AP_ERR_BADADDR;
        goto out;
    }
    if (!in_skew(c, a->ctime)) { rc = KRB5KRB_AP_ERR_SKEW; goto out; }
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    krb5_deltat skew = clockskew(c);
    krb5_timestamp st = et->times.starttime ? et->times.starttime : et->times.authtime;
    if ((i64)st - (i64)now > skew || (et->flags & TKT_FLG_INVALID)) { rc = KRB5KRB_AP_ERR_TKT_NYV; goto out; }
    if ((i64)now - (i64)et->times.endtime > skew) { rc = KRB5KRB_AP_ERR_TKT_EXPIRED; goto out; }
    /* cache de repetição: o do auth_context, ou o padrão do serviço */
    if (!ac->rcache && req.ticket->server->length) {
        krb5_rcache rcc = 0;
        if (!krb5_get_server_rcache(c, &req.ticket->server->data[0], &rcc)) ac->rcache = rcc;
    }
    if (ac->rcache) {
        char *cl = 0, *sv = 0;
        krb5_unparse_name(c, a->client, &cl);
        krb5_unparse_name(c, req.ticket->server, &sv);
        size_t n = (cl ? strlen(cl) : 0) + (sv ? strlen(sv) : 0) + 4;
        char *who = malloc(n);
        if (who) snprintf(who, n, "%s|%s", cl ? cl : "", sv ? sv : "");
        rc = who ? rc_store(c, ac->rcache, who, a->ctime, a->cusec) : ENOMEM_;
        free(who); free(cl); free(sv);
        if (rc) goto out;
    }
    /* o auth_context passa a ter a chave da sessão, as subchaves e a sequência do cliente */
    krb5_keyblock *k = 0;
    if ((rc = krb5_copy_keyblock(c, et->session, &k))) goto out;
    krb5_free_keyblock(c, ac->key);
    ac->key = k;
    if (a->subkey) {
        krb5_keyblock *s1 = 0, *s2 = 0;
        if ((rc = krb5_copy_keyblock(c, a->subkey, &s1)) || (rc = krb5_copy_keyblock(c, a->subkey, &s2))) {
            krb5_free_keyblock(c, s1);
            goto out;
        }
        krb5_free_keyblock(c, ac->recv_subkey); ac->recv_subkey = s1;
        krb5_free_keyblock(c, ac->send_subkey); ac->send_subkey = s2;
    }
    ac->remote_seq = (krb5_int32)a->seq_number;
    krb5_free_authenticator(c, ac->authent);
    ac->authent = a;
    a = 0;
    if (ap_opts_out) *ap_opts_out = (krb5_flags)req.ap_options;
    if (ticket_out) { *ticket_out = req.ticket; req.ticket = 0; }
    rc = 0;
out:
    if (plain.data) { memset(plain.data, 0, plain.length); free(plain.data); }
    krb5_free_authenticator(c, a);
    krb5_free_ticket(c, req.ticket);
    free(req.authenticator.ciphertext.data);
    if (own_kt) krb5_kt_close(c, kt);
    if (rc && made) { krb5_auth_con_free(c, *acp); *acp = 0; }
    return rc;
}

/* ===================================================================================================== AP-REP */
krb5_error_code krb5_mk_rep(krb5_context c, krb5_auth_context ac, krb5_data *out) {
    if (!ac || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    if (!ac->key || !ac->authent) return KRB5_NO_TKT_SUPPLIED_;
    krb5_ap_rep_enc_part p;
    memset(&p, 0, sizeof p);
    p.magic = KV5M_(25);
    p.ctime = ac->authent->ctime;
    p.cusec = ac->authent->cusec;
    if ((ac->flags & (AC_DO_SEQUENCE | AC_RET_SEQUENCE))) {
        if (!ac->local_seq) ac->local_seq = new_seq();
        p.seq_number = (krb5_ui_4)ac->local_seq;
    }
    p.subkey = ac->send_subkey;
    krb5_data enc = {0};
    krb5_enc_data ed = {0};
    krb5_error_code rc = k5o_enc_ap_rep_part(&p, &enc);
    if (!rc) rc = k5o_encrypt(c, ac->key, 12, &enc, &ed);
    if (enc.data) { memset(enc.data, 0, enc.length); free(enc.data); }
    if (!rc) rc = k5o_enc_ap_rep(&ed, out);
    free(ed.ciphertext.data);
    return rc;
}
krb5_error_code krb5_rd_rep(krb5_context c, krb5_auth_context ac, const krb5_data *in, krb5_ap_rep_enc_part **repl) {
    if (!ac || !in || !repl) return EINVAL_;
    *repl = 0;
    if (k5o_msg_type(in) != 15) return KRB5KRB_AP_ERR_MSG_TYPE;
    if (!ac->key) return KRB5_NO_TKT_SUPPLIED_;
    krb5_enc_data ed = {0};
    krb5_data plain = {0};
    krb5_ap_rep_enc_part *p = 0;
    krb5_error_code rc = k5o_dec_ap_rep(in, &ed);
    if (!rc) rc = k5o_decrypt(c, ac->key, 12, &ed, &plain);
    if (!rc) rc = k5o_dec_ap_rep_part(&plain, &p);
    free(ed.ciphertext.data);
    if (plain.data) { memset(plain.data, 0, plain.length); free(plain.data); }
    if (rc) return rc;
    if (!ac->authent || p->ctime != ac->authent->ctime || p->cusec != ac->authent->cusec) {
        krb5_free_ap_rep_enc_part(c, p);
        return KRB5_MUTUAL_FAILED;
    }
    if (p->subkey) {
        krb5_keyblock *s1 = 0, *s2 = 0;
        if ((rc = krb5_copy_keyblock(c, p->subkey, &s1)) || (rc = krb5_copy_keyblock(c, p->subkey, &s2))) {
            krb5_free_keyblock(c, s1);
            krb5_free_ap_rep_enc_part(c, p);
            return rc;
        }
        krb5_free_keyblock(c, ac->recv_subkey); ac->recv_subkey = s1;
        krb5_free_keyblock(c, ac->send_subkey); ac->send_subkey = s2;
    }
    ac->remote_seq = (krb5_int32)p->seq_number;
    *repl = p;
    return 0;
}

/* ===================================================================================================== KRB-SAFE / KRB-PRIV */
static const krb5_keyblock *send_key(krb5_auth_context ac) { return ac->send_subkey ? ac->send_subkey : ac->key; }
static const krb5_keyblock *recv_key(krb5_auth_context ac) { return ac->recv_subkey ? ac->recv_subkey : ac->key; }

/* campos comuns do corpo: tempo, sequência e endereços, e o que volta no krb5_replay_data */
static krb5_error_code fill_body(krb5_context c, krb5_auth_context ac, const krb5_data *user, k5o_body *b, krb5_replay_data *rd) {
    memset(b, 0, sizeof *b);
    b->user_data = *user;
    if ((ac->flags & (AC_RET_TIME | AC_RET_SEQUENCE)) && !rd) return EINVAL_;
    if (ac->flags & (AC_DO_TIME | AC_RET_TIME)) {
        krb5_error_code rc = krb5_us_timeofday(c, &b->timestamp, &b->usec);
        if (rc) return rc;
        b->has_ts = b->has_usec = 1;
        if (rd) { rd->timestamp = b->timestamp; rd->usec = b->usec; }
    }
    if (ac->flags & (AC_DO_SEQUENCE | AC_RET_SEQUENCE)) {
        b->has_seq = 1;
        b->seq = (krb5_ui_4)ac->local_seq;
        if (rd) rd->seq = b->seq;
    }
    krb5_error_code rc = fulladdr(ac->local_addr, ac->local_port, &b->s_addr);
    if (!rc) rc = fulladdr(ac->remote_addr, ac->remote_port, &b->r_addr);
    if (rc) return rc;
    if (!b->s_addr) return ASN1_MISSING_FIELD;                     /* o s-address é obrigatório no KRB-SAFE/PRIV */
    return 0;
}
static krb5_error_code mk_replay(krb5_context c, krb5_auth_context ac, const char *tag, const k5o_body *b) {
    if (!(ac->flags & AC_DO_TIME)) return 0;
    char *who = addr_who(tag, b->s_addr);
    if (!who) return ENOMEM_;
    krb5_error_code rc = rc_store(c, ac->rcache, who, b->timestamp, b->usec);
    free(who);
    return rc;
}
/* conferência do lado que recebe: endereços, tempo e repetição, sequência */
static krb5_error_code check_body(krb5_context c, krb5_auth_context ac, const char *tag, const k5o_body *b, krb5_replay_data *rd) {
    if ((ac->flags & (AC_RET_TIME | AC_RET_SEQUENCE)) && !rd) return EINVAL_;
    krb5_address *ra = 0, *la = 0;
    krb5_error_code rc = fulladdr(ac->remote_addr, ac->remote_port, &ra);
    if (!rc) rc = fulladdr(ac->local_addr, ac->local_port, &la);
    if (!rc && ra && !addr_eq(ra, b->s_addr)) rc = KRB5KRB_AP_ERR_BADADDR;
    if (!rc && la && b->r_addr && !addr_eq(la, b->r_addr)) rc = KRB5KRB_AP_ERR_BADADDR;
    free_addr1(ra);
    free_addr1(la);
    if (rc) return rc;
    if (ac->flags & AC_DO_TIME) {
        if (!b->has_ts || !in_skew(c, b->timestamp)) return KRB5KRB_AP_ERR_SKEW;
        char *who = addr_who(tag, b->s_addr);
        if (!who) return ENOMEM_;
        rc = rc_store(c, ac->rcache, who, b->timestamp, b->usec);
        free(who);
        if (rc) return rc;
    }
    if (ac->flags & AC_DO_SEQUENCE) {
        if (!b->has_seq || b->seq != (krb5_ui_4)ac->remote_seq) return KRB5KRB_AP_ERR_BADORDER;
        ac->remote_seq++;
    }
    if (rd) {
        memset(rd, 0, sizeof *rd);
        if (ac->flags & (AC_RET_TIME | AC_DO_TIME)) { rd->timestamp = b->timestamp; rd->usec = b->usec; }
        if (ac->flags & (AC_RET_SEQUENCE | AC_DO_SEQUENCE)) rd->seq = b->seq;
    }
    return 0;
}
static void body_release(k5o_body *b) { free_addr1(b->s_addr); free_addr1(b->r_addr); }

krb5_error_code krb5_mk_safe(krb5_context c, krb5_auth_context ac, const krb5_data *user, krb5_data *out, krb5_replay_data *rd) {
    if (!ac || !user || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    const krb5_keyblock *k = send_key(ac);
    if (!k) return KRB5_NO_TKT_SUPPLIED_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    k5o_body b;
    krb5_error_code rc = fill_body(c, ac, user, &b, rd);
    krb5_data body = {0};
    krb5_checksum ck = {0};
    if (!rc) rc = k5o_enc_safe_body(&b, &body);
    if (!rc) rc = krb5_c_make_checksum(c, 0, k, 15, &body, &ck);
    if (!rc) rc = k5o_enc_safe(&b, &ck, out);
    if (!rc) rc = mk_replay(c, ac, "safe", &b);
    if (!rc && (ac->flags & AC_DO_SEQUENCE)) ac->local_seq++;
    if (rc && out->data) { free(out->data); memset(out, 0, sizeof *out); }
    free(body.data);
    krb5_free_checksum_contents(c, &ck);
    body_release(&b);
    return rc;
}
krb5_error_code krb5_rd_safe(krb5_context c, krb5_auth_context ac, const krb5_data *in, krb5_data *out, krb5_replay_data *rd) {
    if (!ac || !in || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    if (k5o_msg_type(in) != 20) return KRB5KRB_AP_ERR_MSG_TYPE;
    const krb5_keyblock *k = recv_key(ac);
    if (!k) return KRB5_NO_TKT_SUPPLIED_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    k5o_body b;
    krb5_checksum *ck = 0;
    krb5_error_code rc = k5o_dec_safe(in, &b, &ck);
    if (rc) return rc;
    krb5_data body = {0};
    krb5_boolean ok = 0;
    rc = k5o_enc_safe_body(&b, &body);
    if (!rc) rc = krb5_c_verify_checksum(c, k, 15, &body, ck, &ok);
    if (!rc && !ok) rc = KRB5KRB_AP_ERR_MODIFIED;
    if (rc == KRB5_PROG_SUMTYPE_NOSUPP || rc == KRB5_BAD_ENCTYPE) rc = KRB5KRB_AP_ERR_INAPP_CKSUM;
    if (!rc) rc = check_body(c, ac, "safe", &b, rd);
    if (!rc) { *out = b.user_data; b.user_data.data = 0; }
    free(body.data);
    krb5_free_checksum(c, ck);
    k5o_free_body(&b);
    return rc;
}
static krb5_error_code enc_with_iv(krb5_context c, krb5_auth_context ac, const krb5_keyblock *k, krb5_keyusage u,
                                   const krb5_data *in, krb5_enc_data *out, int dec, krb5_data *plain) {
    size_t bs = 0;
    krb5_data st = {0}, *stp = 0;
    if (ac->i_vector && !krb5_c_block_size(c, k->enctype, &bs) && bs) { st.length = (unsigned)bs; st.data = ac->i_vector; stp = &st; }
    if (dec) {
        plain->magic = KV5M_(2);
        plain->length = out->ciphertext.length;
        plain->data = malloc(plain->length + 1);
        if (!plain->data) return ENOMEM_;
        krb5_error_code rc = krb5_c_decrypt(c, k, u, stp, out, plain);
        if (rc) { free(plain->data); plain->data = 0; }
        return rc;
    }
    size_t n = 0;
    krb5_error_code rc = krb5_c_encrypt_length(c, k->enctype, in->length, &n);
    if (rc) return rc;
    memset(out, 0, sizeof *out);
    out->ciphertext.length = (unsigned)n;
    out->ciphertext.data = malloc(n);
    if (!out->ciphertext.data) return ENOMEM_;
    rc = krb5_c_encrypt(c, k, u, stp, in, out);
    if (rc) { free(out->ciphertext.data); out->ciphertext.data = 0; }
    return rc;
}
krb5_error_code krb5_mk_priv(krb5_context c, krb5_auth_context ac, const krb5_data *user, krb5_data *out, krb5_replay_data *rd) {
    if (!ac || !user || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    const krb5_keyblock *k = send_key(ac);
    if (!k) return KRB5_NO_TKT_SUPPLIED_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    k5o_body b;
    krb5_error_code rc = fill_body(c, ac, user, &b, rd);
    krb5_data part = {0};
    krb5_enc_data ed = {0};
    if (!rc) rc = k5o_enc_priv_part(&b, &part);
    if (!rc) rc = enc_with_iv(c, ac, k, 13, &part, &ed, 0, 0);
    if (!rc) rc = k5o_enc_priv(&ed, out);
    if (!rc) rc = mk_replay(c, ac, "priv", &b);
    if (!rc && (ac->flags & AC_DO_SEQUENCE)) ac->local_seq++;
    if (rc && out->data) { free(out->data); memset(out, 0, sizeof *out); }
    if (part.data) { memset(part.data, 0, part.length); free(part.data); }
    free(ed.ciphertext.data);
    body_release(&b);
    return rc;
}
krb5_error_code krb5_rd_priv(krb5_context c, krb5_auth_context ac, const krb5_data *in, krb5_data *out, krb5_replay_data *rd) {
    if (!ac || !in || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    if (k5o_msg_type(in) != 21) return KRB5KRB_AP_ERR_MSG_TYPE;
    const krb5_keyblock *k = recv_key(ac);
    if (!k) return KRB5_NO_TKT_SUPPLIED_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    krb5_enc_data ed = {0};
    krb5_data plain = {0};
    k5o_body b;
    memset(&b, 0, sizeof b);
    krb5_error_code rc = k5o_dec_priv(in, &ed);
    if (!rc) rc = enc_with_iv(c, ac, k, 13, 0, &ed, 1, &plain);
    if (!rc) rc = k5o_dec_priv_part(&plain, &b);
    if (!rc) rc = check_body(c, ac, "priv", &b, rd);
    if (!rc) { *out = b.user_data; b.user_data.data = 0; }
    free(ed.ciphertext.data);
    if (plain.data) { memset(plain.data, 0, plain.length); free(plain.data); }
    k5o_free_body(&b);
    return rc;
}

/* ===================================================================================================== KRB-CRED */
krb5_error_code krb5_mk_ncred(krb5_context c, krb5_auth_context ac, krb5_creds **creds, krb5_data **out, krb5_replay_data *rd) {
    if (!ac || !creds || !creds[0] || !out) return EINVAL_;
    *out = 0;
    if ((ac->flags & (AC_RET_TIME | AC_RET_SEQUENCE)) && !rd) return EINVAL_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    int n = 0;
    while (creds[n]) n++;
    krb5_ticket **tk = calloc((size_t)n + 1, sizeof *tk);
    k5o_credpart p;
    memset(&p, 0, sizeof p);
    p.info = calloc((size_t)n, sizeof *p.info);
    krb5_error_code rc = (!tk || !p.info) ? ENOMEM_ : 0;
    for (int i = 0; !rc && i < n; i++) {
        k5r tr = {(const u8 *)creds[i]->ticket.data, creds[i]->ticket.length};
        if (!creds[i]->ticket.length) { rc = KRB5_NO_TKT_SUPPLIED_; break; }
        rc = k5o_d_ticket(&tr, &tk[i]);
        k5o_credinfo *ci = &p.info[i];
        ci->key = creds[i]->keyblock;
        ci->client = creds[i]->client;
        ci->server = creds[i]->server;
        ci->flags = creds[i]->ticket_flags;
        ci->times = creds[i]->times;
        ci->caddrs = creds[i]->addresses;
    }
    p.ninfo = n;
    if (!rc && (ac->flags & (AC_DO_TIME | AC_RET_TIME))) {
        rc = krb5_us_timeofday(c, &p.timestamp, &p.usec);
        p.has_ts = 1;
        if (rd) { rd->timestamp = p.timestamp; rd->usec = p.usec; }
    }
    if (!rc && (ac->flags & (AC_DO_SEQUENCE | AC_RET_SEQUENCE))) {
        p.has_nonce = 1;
        p.nonce = ac->local_seq;
        if (rd) rd->seq = (krb5_ui_4)ac->local_seq;
    }
    if (!rc) rc = fulladdr(ac->local_addr, ac->local_port, &p.s_addr);
    if (!rc) rc = fulladdr(ac->remote_addr, ac->remote_port, &p.r_addr);
    krb5_data part = {0};
    krb5_enc_data ed = {0};
    krb5_data *o = calloc(1, sizeof *o);
    if (!o && !rc) rc = ENOMEM_;
    if (!rc) rc = k5o_enc_cred_part(&p, &part);
    const krb5_keyblock *k = send_key(ac);
    if (!rc) {
        if (k) rc = enc_with_iv(c, ac, k, 14, &part, &ed, 0, 0);
        else {                                                              /* sem chave: ENCTYPE_NULL, em claro */
            ed.magic = KV5M_(6);
            ed.enctype = 0;
            ed.ciphertext = part;
            part.data = 0;
        }
    }
    if (!rc) rc = k5o_enc_cred(tk, &ed, o);
    if (!rc && (ac->flags & AC_DO_TIME)) {
        char *who = addr_who("cred", p.s_addr);
        rc = who ? rc_store(c, ac->rcache, who, p.timestamp, p.usec) : ENOMEM_;
        free(who);
    }
    if (!rc && (ac->flags & AC_DO_SEQUENCE)) ac->local_seq++;
    if (part.data) { memset(part.data, 0, part.length); free(part.data); }
    free(ed.ciphertext.data);
    for (int i = 0; tk && i < n; i++) krb5_free_ticket(c, tk[i]);
    free(tk);
    free(p.info);                                                            /* os campos são dos creds de quem chamou */
    free_addr1(p.s_addr);
    free_addr1(p.r_addr);
    if (rc) { if (o) { free(o->data); free(o); } return rc; }
    *out = o;
    return 0;
}
krb5_error_code krb5_mk_1cred(krb5_context c, krb5_auth_context ac, krb5_creds *cr, krb5_data **out, krb5_replay_data *rd) {
    krb5_creds *v[2] = {cr, 0};
    if (!cr) return EINVAL_;
    return krb5_mk_ncred(c, ac, v, out, rd);
}
krb5_error_code krb5_rd_cred(krb5_context c, krb5_auth_context ac, krb5_data *in, krb5_creds ***out, krb5_replay_data *rd) {
    if (!ac || !in || !out) return EINVAL_;
    *out = 0;
    if (k5o_msg_type(in) != 22) return KRB5KRB_AP_ERR_MSG_TYPE;
    if ((ac->flags & (AC_RET_TIME | AC_RET_SEQUENCE)) && !rd) return EINVAL_;
    if ((ac->flags & AC_DO_TIME) && !ac->rcache) return KRB5_RC_REQUIRED_;
    krb5_ticket **tk = 0;
    krb5_enc_data ed = {0};
    krb5_data plain = {0};
    k5o_credpart p;
    memset(&p, 0, sizeof p);
    krb5_error_code rc = k5o_dec_cred(in, &tk, &ed);
    if (rc) return rc;
    if (ed.enctype == 0) { plain = ed.ciphertext; ed.ciphertext.data = 0; }
    else {
        /* a subchave de recepção primeiro e depois a chave da sessão, como o MIT */
        rc = KRB5_NO_TKT_SUPPLIED_;
        if (ac->recv_subkey) rc = enc_with_iv(c, ac, ac->recv_subkey, 14, 0, &ed, 1, &plain);
        if (rc && ac->key) rc = enc_with_iv(c, ac, ac->key, 14, 0, &ed, 1, &plain);
    }
    if (!rc) rc = k5o_dec_cred_part(&plain, &p);
    int n = 0;
    while (tk && tk[n]) n++;
    if (!rc && p.ninfo != n) rc = KRB5KRB_AP_ERR_MODIFIED;
    if (!rc) {
        krb5_address *ra = 0;
        rc = fulladdr(ac->remote_addr, ac->remote_port, &ra);
        if (!rc && ra && p.s_addr && !addr_eq(ra, p.s_addr)) rc = KRB5KRB_AP_ERR_BADADDR;
        free_addr1(ra);
    }
    if (!rc && (ac->flags & AC_DO_TIME)) {
        if (!p.has_ts || !in_skew(c, p.timestamp)) rc = KRB5KRB_AP_ERR_SKEW;
        else {
            char *who = addr_who("cred", p.s_addr);
            rc = who ? rc_store(c, ac->rcache, who, p.timestamp, p.usec) : ENOMEM_;
            free(who);
        }
    }
    if (!rc && (ac->flags & AC_DO_SEQUENCE)) {
        if (!p.has_nonce || p.nonce != ac->remote_seq) rc = KRB5KRB_AP_ERR_BADORDER;
        else ac->remote_seq++;
    }
    krb5_creds **v = rc ? 0 : calloc((size_t)n + 1, sizeof *v);
    if (!rc && !v) rc = ENOMEM_;
    for (int i = 0; !rc && i < n; i++) {
        krb5_creds *cr = calloc(1, sizeof *cr);
        if (!cr) { rc = ENOMEM_; break; }
        v[i] = cr;
        k5o_credinfo *ci = &p.info[i];
        cr->magic = KV5M_(16);
        cr->client = ci->client; ci->client = 0;
        cr->server = ci->server; ci->server = 0;
        cr->keyblock = ci->key; ci->key.contents = 0;
        cr->times = ci->times;
        cr->ticket_flags = ci->flags;
        cr->addresses = ci->caddrs; ci->caddrs = 0;
        k5w w = {0};
        k5o_e_ticket(&w, tk[i]);
        rc = k5w_done(&w, &cr->ticket);
    }
    if (!rc && rd) {
        memset(rd, 0, sizeof *rd);
        rd->timestamp = p.timestamp;
        rd->usec = p.usec;
        rd->seq = (krb5_ui_4)p.nonce;
    }
    if (rc && v) { for (int i = 0; i < n; i++) if (v[i]) krb5_free_creds(c, v[i]); free(v); v = 0; }
    for (int i = 0; i < n; i++) krb5_free_ticket(c, tk[i]);
    free(tk);
    free(ed.ciphertext.data);
    if (plain.data) { memset(plain.data, 0, plain.length); free(plain.data); }
    k5o_free_credpart(&p);
    if (!rc) *out = v;
    return rc;
}

/* ===================================================================================================== KRB-ERROR */
krb5_error_code krb5_mk_error(krb5_context c, const krb5_error *e, krb5_data *out) {
    (void)c;
    if (!e || !out) return EINVAL_;
    memset(out, 0, sizeof *out);
    return k5o_enc_error(e, out);
}
krb5_error_code krb5_rd_error(krb5_context c, const krb5_data *in, krb5_error **out) {
    (void)c;
    if (!in || !out) return EINVAL_;
    *out = 0;
    if (k5o_msg_type(in) != 30) return KRB5KRB_AP_ERR_MSG_TYPE;
    return k5o_dec_error(in, out);
}

/* ===================================================================================================== sendauth */
#define SENDAUTH_VERS "KRB5_SENDAUTH_V1.0"
static int io_all(int fd, void *b, size_t n, int wr) {
    u8 *p = b;
    while (n) {
        ssize_t k = wr ? write(fd, p, n) : read(fd, p, n);
        if (k <= 0) return k == 0 ? -1 : (int)k;
        p += k;
        n -= (size_t)k;
    }
    return 0;
}
static krb5_error_code write_msg(int fd, const void *d, u32 n) {
    u8 h[4] = {(u8)(n >> 24), (u8)(n >> 16), (u8)(n >> 8), (u8)n};
    if (io_all(fd, h, 4, 1) || (n && io_all(fd, (void *)d, n, 1))) return 32;   /* EPIPE: como o krb5_write_message */
    return 0;
}
static krb5_error_code read_msg(int fd, krb5_data *out) {
    u8 h[4];
    memset(out, 0, sizeof *out);
    if (io_all(fd, h, 4, 0)) return 54;                                          /* ECONNRESET */
    u32 n = ((u32)h[0] << 24) | ((u32)h[1] << 16) | ((u32)h[2] << 8) | h[3];
    if (n > (1u << 24)) return KRB5_SENDAUTH_BADRESPONSE_;
    out->data = malloc(n + 1);
    if (!out->data) return ENOMEM_;
    out->length = n;
    if (n && io_all(fd, out->data, n, 0)) { free(out->data); out->data = 0; return 54; }
    out->data[n] = 0;
    return 0;
}
krb5_error_code krb5_sendauth(krb5_context c, krb5_auth_context *acp, krb5_pointer fdp, char *appl_version, krb5_principal client,
                              krb5_principal server, krb5_flags ap_opts, krb5_data *in_data, krb5_creds *in_creds,
                              krb5_ccache cc, krb5_error **err_out, krb5_ap_rep_enc_part **rep_out, krb5_creds **out_creds) {
    if (!fdp || !appl_version) return EINVAL_;
    int fd = *(int *)fdp;
    if (err_out) *err_out = 0;
    if (rep_out) *rep_out = 0;
    if (out_creds) *out_creds = 0;
    krb5_error_code rc = write_msg(fd, SENDAUTH_VERS, sizeof SENDAUTH_VERS);
    if (!rc) rc = write_msg(fd, appl_version, (u32)strlen(appl_version) + 1);
    if (rc) return rc;
    u8 resp;
    if (io_all(fd, &resp, 1, 0)) return 54;
    if (resp == 1) return KRB5_SENDAUTH_BADAUTHVERS_;
    if (resp == 2) return KRB5_SENDAUTH_BADAPPLVERS_;
    if (resp) return KRB5_SENDAUTH_BADRESPONSE_;
    /* as credenciais: as dadas, ou as do cache para o servidor */
    krb5_creds *cr = in_creds, *got = 0, tmp;
    krb5_ccache own = 0;
    if (!cr || !cr->ticket.length) {
        memset(&tmp, 0, sizeof tmp);
        if (!cc) { if ((rc = krb5_cc_default(c, &own))) return rc; cc = own; }
        if (in_creds) rc = krb5_copy_principal(c, in_creds->server, &tmp.server);
        else rc = krb5_copy_principal(c, server, &tmp.server);
        if (!rc) rc = client ? krb5_copy_principal(c, client, &tmp.client) : krb5_cc_get_principal(c, cc, &tmp.client);
        if (!rc) rc = krb5_get_credentials(c, 0, cc, &tmp, &got);
        krb5_free_cred_contents(c, &tmp);
        if (own) krb5_cc_close(c, own);
        if (rc) return rc;
        cr = got;
    }
    krb5_data req = {0};
    int made = !*acp;
    rc = krb5_mk_req_extended(c, acp, ap_opts, in_data, cr, &req);
    if (!rc) rc = write_msg(fd, req.data, req.length);
    free(req.data);
    krb5_data reply = {0};
    if (!rc) rc = read_msg(fd, &reply);
    if (!rc && reply.length) {                                                  /* o servidor recusou: KRB-ERROR */
        krb5_error *e = 0;
        rc = krb5_rd_error(c, &reply, &e);
        if (!rc) {
            if (err_out) *err_out = e; else krb5_free_error(c, e);
            rc = KRB5_SENDAUTH_REJECTED_;
        }
    }
    free(reply.data);
    if (!rc && (ap_opts & AP_OPTS_MUTUAL_REQUIRED)) {
        krb5_data rep = {0};
        krb5_ap_rep_enc_part *p = 0;
        rc = read_msg(fd, &rep);
        if (!rc) rc = krb5_rd_rep(c, *acp, &rep, &p);
        free(rep.data);
        if (!rc) { if (rep_out) *rep_out = p; else krb5_free_ap_rep_enc_part(c, p); }
    }
    if (!rc && out_creds && got) { *out_creds = got; got = 0; }
    if (got) krb5_free_creds(c, got);
    if (rc && made && *acp) { krb5_auth_con_free(c, *acp); *acp = 0; }
    return rc;
}
/* lado do servidor: lê as versões, responde, recebe o AP-REQ e, com MUTUAL_REQUIRED, devolve o AP-REP */
static krb5_error_code recvauth_common(krb5_context c, krb5_auth_context *acp, krb5_pointer fdp, char *appl_version,
                                       krb5_principal server, krb5_int32 flags, krb5_keytab kt, krb5_ticket **ticket,
                                       krb5_data *version) {
    if (!fdp || !acp) return EINVAL_;
    int fd = *(int *)fdp;
    if (ticket) *ticket = 0;
    krb5_error_code rc = 0;
    u8 resp = 0;
    if (!(flags & 0x0001)) {                                                     /* KRB5_RECVAUTH_SKIP_VERSION */
        krb5_data v;
        if ((rc = read_msg(fd, &v))) return rc;
        if (v.length != sizeof SENDAUTH_VERS || memcmp(v.data, SENDAUTH_VERS, sizeof SENDAUTH_VERS)) { resp = 1; rc = KRB5_SENDAUTH_BADAUTHVERS_; }
        free(v.data);
        if (flags & 0x0002) rc = 0, resp = 0;                                   /* KRB5_RECVAUTH_BADAUTHVERS: aceita */
    }
    krb5_data av;
    krb5_error_code r2 = read_msg(fd, &av);
    if (r2) return r2;
    if (version) *version = av;
    else {
        if (!rc && (!appl_version || strcmp(av.data, appl_version))) { resp = 2; rc = KRB5_SENDAUTH_BADAPPLVERS_; }
        free(av.data);
    }
    if (io_all(fd, &resp, 1, 1)) return 32;
    if (rc) return rc;
    krb5_data req;
    if ((rc = read_msg(fd, &req))) return rc;
    krb5_flags apo = 0;
    krb5_ticket *t = 0;
    int made = !*acp;
    rc = krb5_rd_req(c, acp, &req, server, kt, &apo, &t);
    free(req.data);
    if (rc) {
        /* devolve um KRB-ERROR com o código do erro, como o krb5_recvauth */
        krb5_error e;
        memset(&e, 0, sizeof e);
        krb5_timestamp now = 0;
        krb5_us_timeofday(c, &now, &e.susec);
        e.stime = now;
        e.error = (krb5_ui_4)(rc - (-1765328384));
        if (e.error > 127) e.error = 60;                                       /* KRB_ERR_GENERIC */
        e.server = server;
        krb5_principal tmp = 0;
        if (!e.server) { krb5_parse_name(c, "unknown", &tmp); e.server = tmp; }
        const char *msg = error_message(rc);
        e.text.data = (char *)msg;
        e.text.length = (unsigned)strlen(msg);
        krb5_data out = {0};
        if (e.server && !k5o_enc_error(&e, &out)) { write_msg(fd, out.data, out.length); free(out.data); }
        krb5_free_principal(c, tmp);
        return rc;
    }
    if ((rc = write_msg(fd, 0, 0))) goto fail;
    if (apo & AP_OPTS_MUTUAL_REQUIRED) {
        krb5_data rep = {0};
        rc = krb5_mk_rep(c, *acp, &rep);
        if (!rc) rc = write_msg(fd, rep.data, rep.length);
        free(rep.data);
        if (rc) goto fail;
    }
    if (ticket) *ticket = t; else krb5_free_ticket(c, t);
    return 0;
fail:
    krb5_free_ticket(c, t);
    if (made && *acp) { krb5_auth_con_free(c, *acp); *acp = 0; }
    return rc;
}
krb5_error_code krb5_recvauth(krb5_context c, krb5_auth_context *acp, krb5_pointer fd, char *appl_version, krb5_principal server,
                              krb5_int32 flags, krb5_keytab kt, krb5_ticket **ticket) {
    return recvauth_common(c, acp, fd, appl_version, server, flags, kt, ticket, 0);
}
krb5_error_code krb5_recvauth_version(krb5_context c, krb5_auth_context *acp, krb5_pointer fd, krb5_principal server,
                                      krb5_int32 flags, krb5_keytab kt, krb5_ticket **ticket, krb5_data *version) {
    if (!version) return EINVAL_;
    memset(version, 0, sizeof *version);
    return recvauth_common(c, acp, fd, 0, server, flags, kt, ticket, version);
}
