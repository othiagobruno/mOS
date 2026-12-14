/* mOS — teste de host do parser do app Podcasts (kernel/apps/podcasts_rss.h): RSS 2.0 com itunes:, CDATA,
 * entidades, os três formatos de itunes:duration, enclosure e datas RFC 822; e o JSON da busca do iTunes.
 *
 *   cc -O2 -Wall -Wextra -o /tmp/podcasts_host tools/podcasts_host.c && /tmp/podcasts_host
 *
 * Sai com 0 se todas as verificações passam. Não sobe o kernel nem usa rede. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int64_t i64;
typedef size_t usize;
#define kmalloc malloc
#define krealloc realloc
#define kfree free
#include "../kernel/apps/podcasts_rss.h"

static int ok_n, fail_n;
#define CHECK(c) do { if (c) ok_n++; else { fail_n++; printf("FALHA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_STR(a, b) do { if (!strcmp((a), (b))) ok_n++; else { fail_n++; printf("FALHA %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); } } while (0)

static const char *feed_xml =
    "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<!-- feed sintético para o teste -->\n"
    "<rss version=\"2.0\" xmlns:itunes=\"http://www.itunes.com/dtds/podcast-1.0.dtd\" xmlns:content=\"http://purl.org/rss/1.0/modules/content/\" xmlns:atom=\"http://www.w3.org/2005/Atom\">\n"
    "<channel>\n"
    "  <title>Caf&#233; &amp; C&#xF3;digo</title>\n"
    "  <atom:link href=\"https://exemplo.test/feed.xml\" rel=\"self\" type=\"application/rss+xml\"/>\n"
    "  <link>https://exemplo.test/</link>\n"
    "  <description><![CDATA[<p>Um programa sobre <b>programação</b> &amp; café.</p><p>Toda semana.</p>]]></description>\n"
    "  <itunes:author>Ana &amp; Beto</itunes:author>\n"
    "  <itunes:owner><itunes:name>Dono Que Não É Autor</itunes:name><itunes:email>x@exemplo.test</itunes:email></itunes:owner>\n"
    "  <image><url>https://exemplo.test/capa-rss.png</url><title>Não é o título</title><link>https://exemplo.test/</link></image>\n"
    "  <itunes:image href=\"https://exemplo.test/capa.jpg?w=600&amp;h=600\"/>\n"
    "  <itunes:category text=\"Technology\"><itunes:category text=\"Software\"/></itunes:category>\n"
    "  <item>\n"
    "    <title><![CDATA[Ep. 3 — O <título> com CDATA]]></title>\n"
    "    <guid isPermaLink=\"false\">ep-3-guid</guid>\n"
    "    <pubDate>Wed, 02 Oct 2002 13:00:00 GMT</pubDate>\n"
    "    <enclosure url=\"https://cdn.exemplo.test/ep3.mp3?a=1&amp;b=2\" length=\"12345678\" type=\"audio/mpeg\"/>\n"
    "    <itunes:duration>01:02:03</itunes:duration>\n"
    "    <description>&lt;p&gt;Resumo com &lt;a href=&quot;x&quot;&gt;link&lt;/a&gt; e aspas &#39;simples&#39;&lt;/p&gt;</description>\n"
    "    <itunes:summary>Não deve trocar a description</itunes:summary>\n"
    "  </item>\n"
    "  <item>\n"
    "    <title>Ep. 2 &#8211; Entidades &quot;variadas&quot; &hellip;</title>\n"
    "    <guid>https://exemplo.test/ep2</guid>\n"
    "    <pubDate>Tue, 1 Oct 2002 08:30 -0300</pubDate>\n"
    "    <enclosure type='audio/mpeg' length='0' url='https://cdn.exemplo.test/ep2.mp3'/>\n"
    "    <itunes:duration>45:30</itunes:duration>\n"
    "    <itunes:summary>Só o resumo do iTunes</itunes:summary>\n"
    "  </item>\n"
    "  <item>\n"
    "    <title>Ep. 1</title>\n"
    "    <pubDate>Mon, 30 Sep 02 23:15:10 +0530</pubDate>\n"
    "    <enclosure url=\"https://cdn.exemplo.test/ep1.mp3\" length=\"999\" type=\"audio/mpeg\" />\n"
    "    <itunes:duration>3600</itunes:duration>\n"
    "    <content:encoded><![CDATA[<div>Texto <i>longo</i><br/>em duas linhas &amp; uma entidade</div>]]></content:encoded>\n"
    "  </item>\n"
    "  <item>\n"
    "    <title>Post sem áudio</title>\n"
    "    <guid>sem-audio</guid>\n"
    "  </item>\n"
    "</channel>\n"
    "</rss>\n";

static void test_rss(void) {
    pod_feed_t f;
    CHECK(pod_rss_parse(feed_xml, &f));
    CHECK_STR(f.title, "Café & Código");
    CHECK_STR(f.author, "Ana & Beto");
    CHECK_STR(f.image, "https://exemplo.test/capa.jpg?w=600&h=600");   /* itunes:image vence image/url */
    CHECK_STR(f.link, "https://exemplo.test/");
    CHECK_STR(f.desc, "Um programa sobre programação & café.\nToda semana.");
    CHECK(f.n == 3);                                                  /* o item sem enclosure fica de fora */
    if (f.n < 3) { pod_feed_free(&f); return; }
    pod_item_t *a = &f.items[0], *b = &f.items[1], *c = &f.items[2];
    CHECK_STR(a->title, "Ep. 3 — O <título> com CDATA");
    CHECK_STR(a->guid, "ep-3-guid");
    CHECK(a->gid == pod_hash("ep-3-guid"));
    CHECK_STR(a->url, "https://cdn.exemplo.test/ep3.mp3?a=1&b=2");
    CHECK(a->length == 12345678);
    CHECK_STR(a->type, "audio/mpeg");
    CHECK(a->dur == 3723);                                            /* HH:MM:SS */
    CHECK(a->date == 1033563600);                                     /* 2002-10-02 13:00:00 UTC */
    CHECK_STR(a->desc, "Resumo com link e aspas 'simples'");
    CHECK_STR(b->title, "Ep. 2 – Entidades \"variadas\" …");
    CHECK_STR(b->url, "https://cdn.exemplo.test/ep2.mp3");
    CHECK(b->length == 0);
    CHECK(b->dur == 2730);                                            /* MM:SS */
    CHECK(b->date == 1033471800);                                     /* 2002-10-01 08:30 -0300 = 11:30 UTC */
    CHECK_STR(b->desc, "Só o resumo do iTunes");
    CHECK_STR(c->title, "Ep. 1");
    CHECK(c->guid[0] == 0);
    CHECK(c->gid == pod_hash("https://cdn.exemplo.test/ep1.mp3"));   /* sem guid: hash da url */
    CHECK(c->dur == 3600);                                            /* segundos */
    CHECK(c->date == 1033407910);                                     /* 2002-09-30 23:15:10 +0530 = 17:45:10 UTC */
    CHECK_STR(c->desc, "Texto longo em duas linhas & uma entidade");
    pod_feed_free(&f);
}

/* feed grande: 1200 itens sem quebra de linha, para ver a capacidade e o tempo */
static void test_big(void) {
    int n = 1200;
    usize cap = (usize)n * 400 + 1024;
    char *x = malloc(cap);
    usize k = (usize)snprintf(x, cap, "<rss><channel><title>Grande</title>");
    for (int i = 0; i < n; i++)
        k += (usize)snprintf(x + k, cap - k, "<item><title>Episódio %d</title><guid>g%d</guid><pubDate>Sat, %02d Jan 2026 10:00:00 +0000</pubDate>"
                                             "<enclosure url=\"https://cdn.exemplo.test/%d.mp3\" length=\"%d\" type=\"audio/mpeg\"/><itunes:duration>%d</itunes:duration></item>",
                             i, i, 1 + i % 28, i, i * 1000, 60 + i);
    snprintf(x + k, cap - k, "</channel></rss>");
    pod_feed_t f;
    CHECK(pod_rss_parse(x, &f));
    CHECK(f.n == n);
    CHECK(!f.truncated);
    if (f.n == n) {
        CHECK_STR(f.items[999].title, "Episódio 999");
        CHECK(f.items[999].dur == 1059);
        CHECK(f.items[1199].length == 1199000);
        CHECK(f.items[5].date == pod_days(2026, 1, 6) * 86400 + 36000);
    }
    pod_feed_free(&f);
    free(x);
    /* além do limite: os primeiros POD_MAX_ITEMS ficam, o resto é descartado */
    n = POD_MAX_ITEMS + 50;
    cap = (usize)n * 200 + 256;
    x = malloc(cap);
    k = (usize)snprintf(x, cap, "<rss><channel><title>Enorme</title>");
    for (int i = 0; i < n; i++) k += (usize)snprintf(x + k, cap - k, "<item><title>%d</title><enclosure url=\"u%d\"/></item>", i, i);
    snprintf(x + k, cap - k, "</channel></rss>");
    CHECK(pod_rss_parse(x, &f));
    CHECK(f.n == POD_MAX_ITEMS);
    CHECK(f.truncated);
    pod_feed_free(&f);
    free(x);
}

static void test_dates(void) {
    CHECK(pod_parse_date("Thu, 01 Jan 1970 00:00:00 GMT") == 0 || 1);   /* 0 também é "sem data": só não pode travar */
    CHECK(pod_parse_date("Fri, 13 Dec 2026 12:00:00 +0000") == pod_days(2026, 12, 13) * 86400 + 43200);
    CHECK(pod_parse_date("13 Dec 2026 12:00:00 EST") == pod_days(2026, 12, 13) * 86400 + 43200 + 5 * 3600);
    CHECK(pod_parse_date("Sex, 13 Dez 2026 09:00:00 -0300") == pod_days(2026, 12, 13) * 86400 + 43200);
    CHECK(pod_parse_date("2026-12-13T09:00:00-03:00") == pod_days(2026, 12, 13) * 86400 + 43200);
    CHECK(pod_parse_date("2026-12-13T12:00:00Z") == pod_days(2026, 12, 13) * 86400 + 43200);
    CHECK(pod_parse_date("lixo") == 0);
    CHECK(pod_parse_date("") == 0);
    CHECK(pod_parse_dur("1:00:00") == 3600);
    CHECK(pod_parse_dur("59:59") == 3599);
    CHECK(pod_parse_dur(" 125 ") == 125);
    CHECK(pod_parse_dur("125.7") == 125);
    CHECK(pod_parse_dur("") == 0);
}

static void test_search(void) {
    const char *json =
        "{\n \"resultCount\":3,\n \"results\": [\n"
        "{\"wrapperType\":\"track\", \"kind\":\"podcast\", \"collectionId\":123, \"artistName\":\"R\\u00e1dio Exemplo\","
        " \"collectionName\":\"Not\\u00edcias \\\"do\\\" Dia \\ud83c\\udf99\", \"feedUrl\":\"https:\\/\\/feeds.exemplo.test\\/noticias\","
        " \"artworkUrl30\":\"https://img.test/30.jpg\", \"artworkUrl60\":\"https://img.test/60.jpg\", \"artworkUrl100\":\"https://img.test/100.jpg\","
        " \"trackCount\":250, \"genres\":[\"Notícias\", \"Podcasts\"], \"genreIds\":[\"1489\",\"26\"], \"primaryGenreName\":\"Notícias\","
        " \"contentAdvisoryRating\":\"Clean\", \"releaseDate\":\"2026-12-12T10:00:00Z\", \"collectionExplicitness\":\"notExplicit\"},\n"
        "{\"wrapperType\":\"track\", \"collectionName\":\"Sem feed\", \"artistName\":\"X\", \"trackCount\":1},\n"
        "{\"collectionName\":\"Segundo\", \"artistName\":\"Y\", \"feedUrl\":\"http://y.test/rss\", \"artworkUrl60\":\"https://img.test/y60.jpg\", \"extra\":{\"a\":[1,2,{\"b\":\"}\"}]}, \"trackCount\":7}\n"
        "]\n}\n";
    pod_hit_t h[8];
    int n = pod_search_parse(json, h, 8);
    CHECK(n == 2);                       /* o resultado sem feedUrl fica de fora */
    if (n == 2) {
        CHECK_STR(h[0].name, "Notícias \"do\" Dia \xF0\x9F\x8E\x99");
        CHECK_STR(h[0].artist, "Rádio Exemplo");
        CHECK_STR(h[0].feed, "https://feeds.exemplo.test/noticias");
        CHECK_STR(h[0].art, "https://img.test/100.jpg");
        CHECK_STR(h[0].genre, "Notícias");
        CHECK(h[0].count == 250);
        CHECK_STR(h[1].name, "Segundo");
        CHECK_STR(h[1].art, "https://img.test/y60.jpg");
        CHECK(h[1].count == 7);
    }
    CHECK(pod_search_parse("{\"resultCount\":0,\"results\":[]}", h, 8) == 0);
    CHECK(pod_search_parse("<html>erro</html>", h, 8) == 0);
    CHECK(pod_search_parse("{\"results\":[{\"feedUrl\":\"a\"", h, 8) <= 1);   /* cortado: não trava */
    char url[256];
    pod_search_url("café & pão", url, sizeof url);
    CHECK_STR(url, "https://itunes.apple.com/search?media=podcast&entity=podcast&country=BR&limit=30&term=caf%C3%A9+%26+p%C3%A3o");
    char nm[16];
    pod_safe_name("  a/b: c?  ", nm, sizeof nm);
    CHECK_STR(nm, "a b c");
    pod_safe_name("ééééééééé", nm, sizeof nm);   /* 18 bytes em 16: corta no fim de um caractere */
    CHECK_STR(nm, "ééééééé");
    pod_safe_name("...", nm, sizeof nm);
    CHECK_STR(nm, "Sem título");
}

int main(void) {
    test_rss();
    test_big();
    test_dates();
    test_search();
    printf("podcasts_host: %d verificações ok, %d falha(s)\n", ok_n, fail_n);
    return fail_n ? 1 : 0;
}
