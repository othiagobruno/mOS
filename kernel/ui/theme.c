/* mOS — tokens de cor do design system Cupertino (aparência clara e escura) */
#include "ui.h"
#include "ajustes.h"

theme_t T;
int g_accent_index = 0;

/* cores de destaque do kit macOS 27 (Figma "macOS 27 (Community)", página Colors, "Opaque Tint Colors", modo claro);
 * as variantes do escuro ficam em g_accent_dark */
const u32 g_accent_colors[8] = {
    RGB(0, 136, 255),   /* azul    #0088FF */
    RGB(203, 48, 224),  /* roxo    #CB30E0 */
    RGB(255, 45, 85),   /* rosa    #FF2D55 */
    RGB(255, 56, 60),   /* vermelho #FF383C */
    RGB(255, 141, 40),  /* laranja #FF8D28 */
    RGB(255, 204, 0),   /* amarelo #FFCC00 */
    RGB(52, 199, 89),   /* verde   #34C759 */
    RGB(142, 142, 147), /* grafite #8E8E93 */
};
const u32 g_accent_dark[8] = {
    RGB(0, 145, 255), RGB(219, 52, 242), RGB(255, 55, 95), RGB(255, 66, 69),
    RGB(255, 146, 48), RGB(255, 214, 0), RGB(48, 209, 88), RGB(152, 152, 159),
};
const char *g_accent_names[8] = {"Azul", "Roxo", "Rosa", "Vermelho", "Laranja", "Amarelo", "Verde", "Grafite"};

void theme_set(bool dark, int accent) {
    g_accent_index = CLAMP(accent, 0, 7);
    u32 a = dark ? g_accent_dark[g_accent_index] : g_accent_colors[g_accent_index];
    T.dark = dark;
    T.accent = a;
    T.accent_hi = color_lighten(a, 30);
    T.focus_ring = WITH_ALPHA(a, 130);
    T.text_inv = RGB(255, 255, 255);
    if (!dark) {
        T.selection = WITH_ALPHA(color_mix(a, RGB(255, 255, 255), 150), 255);
        T.text = RGB(30, 30, 32);
        T.text2 = RGB(128, 128, 132);
        T.text3 = RGB(178, 178, 182);
        T.window_bg = RGB(236, 236, 236);
        T.content_bg = RGB(255, 255, 255);
        T.alt_row = RGB(244, 245, 245);
        T.separator = RGB(222, 222, 222);
        T.border = RGB(196, 196, 196);
        T.title_top = RGB(234, 232, 234);
        T.title_bot = RGB(212, 210, 212);
        T.title_text = RGB(77, 77, 77);
        T.title_inactive = RGB(246, 246, 246);
        T.control_top = RGB(255, 255, 255);
        T.control_bot = RGB(246, 246, 246);
        T.control_border = RGB(196, 196, 196);
        T.control_text = RGB(38, 38, 38);
        T.field_bg = RGB(255, 255, 255);
        T.field_border = RGB(190, 190, 190);
        T.sidebar_bg = RGBA(226, 226, 230, 235);
        T.sidebar_text = RGB(38, 38, 38);
        T.sidebar_head = RGB(135, 135, 135);   /* kit (Sidebar > Label - Inactive): #878787 */
        T.menu_bg = RGBA(240, 240, 240, 238);
        T.menu_text = RGB(20, 20, 20);
        T.menu_sep = RGB(214, 214, 214);
        T.menubar_tint = RGBA(244, 244, 246, 196);
        T.dock_tint = RGBA(255, 255, 255, 96);
        T.dock_border = RGBA(255, 255, 255, 140);
        T.scroll_thumb = RGBA(0, 0, 0, 128);      /* kit (Colors > Scrollbar): preto 50% */
        T.tooltip_bg = RGBA(252, 252, 252, 245);
    } else {
        T.selection = color_mix(a, RGB(30, 30, 30), 120);
        T.text = RGB(223, 223, 223);
        T.text2 = RGB(152, 152, 157);
        T.text3 = RGB(98, 98, 102);
        T.window_bg = RGB(50, 50, 50);
        T.content_bg = RGB(30, 30, 30);
        T.alt_row = RGB(38, 38, 38);
        T.separator = RGB(62, 62, 62);
        T.border = RGB(26, 26, 26);
        T.title_top = RGB(60, 59, 60);
        T.title_bot = RGB(46, 45, 46);
        T.title_text = RGB(200, 200, 200);
        T.title_inactive = RGB(44, 44, 44);
        T.control_top = RGB(104, 104, 104);
        T.control_bot = RGB(92, 92, 92);
        T.control_border = RGB(60, 60, 60);
        T.control_text = RGB(232, 232, 232);
        T.field_bg = RGB(40, 40, 40);
        T.field_border = RGB(82, 82, 82);
        T.sidebar_bg = RGBA(42, 42, 44, 230);
        T.sidebar_text = RGB(222, 222, 222);
        T.sidebar_head = RGB(102, 102, 102);   /* kit: #666666 */
        T.menu_bg = RGBA(42, 42, 44, 240);
        T.menu_text = RGB(232, 232, 232);
        T.menu_sep = RGB(76, 76, 78);
        T.menubar_tint = RGBA(28, 28, 30, 184);
        T.dock_tint = RGBA(30, 30, 32, 120);
        T.dock_border = RGBA(255, 255, 255, 46);
        T.scroll_thumb = RGBA(255, 255, 255, 140); /* kit: branco 55% */
        T.tooltip_bg = RGBA(58, 58, 60, 245);
    }
    /* vidro líquido */
    if (!dark) {
        T.glass_text = RGB(18, 18, 20);
        T.glass_text2 = RGBA(40, 40, 46, 170);
        T.glass_hairline = RGBA(0, 0, 0, 34);
        T.glass_fill = RGBA(255, 255, 255, 120);
        T.glass_fill_hi = RGBA(255, 255, 255, 175);
        T.glass_sel = WITH_ALPHA(a, 225);
        T.knob = RGB(255, 255, 255);
        /* janelas brancas, controles planos cinza-claro (padrão das referências) */
        /* rótulos do kit macOS 27 (Colors > Text): primário preto 85%, secundário preto 50%, sobre branco */
        T.text = RGB(38, 38, 38);
        T.text2 = RGB(128, 128, 128);
        T.text3 = RGB(191, 191, 191);    /* terciário: preto 25% */
        T.window_bg = RGB(255, 255, 255);
        T.content_bg = RGB(255, 255, 255);
        T.title_top = T.title_bot = T.title_inactive = RGB(255, 255, 255);
        T.title_text = RGB(28, 28, 30);
        T.alt_row = RGB(242, 242, 242);   /* kit: linhas alternadas #F2F2F2 */
        T.separator = RGB(235, 235, 235); /* kit: separador #EBEBEB */
        T.control_top = T.control_bot = RGB(228, 228, 232);
        T.control_text = RGB(38, 38, 38);
        T.field_bg = RGB(255, 255, 255);
        T.field_border = RGB(216, 216, 220);
        T.sidebar_bg = RGB(230, 230, 232);
        T.sidebar_text = RGB(28, 28, 30);
        T.sidebar_head = RGB(135, 135, 135);
        T.tool_bg = RGB(255, 255, 255);
        T.tool_border = RGBA(0, 0, 0, 22);
        T.sidebar_sel = RGBA(0, 0, 0, 13);   /* kit (Sidebars): seleção #F2F2F2 sobre branco */
    } else {
        T.glass_text = RGB(245, 245, 247);
        T.glass_text2 = RGBA(235, 235, 245, 150);
        T.glass_hairline = RGBA(0, 0, 0, 90);
        T.glass_fill = RGBA(255, 255, 255, 34);
        T.glass_fill_hi = RGBA(255, 255, 255, 60);
        T.glass_sel = WITH_ALPHA(a, 215);
        T.knob = RGB(236, 236, 238);
        /* rótulos do kit macOS 27: primário branco 85%, secundário branco 55%, sobre o fundo da janela (30) */
        T.text = RGB(221, 221, 222);
        T.text2 = RGB(154, 154, 155);
        T.text3 = RGB(86, 86, 88);       /* terciário: branco 25% */
        T.window_bg = RGB(30, 30, 30);   /* kit (Colors > Window Background): #1E1E1E */
        T.title_top = T.title_bot = RGB(30, 30, 30);
        T.title_inactive = RGB(30, 30, 30);
        T.title_text = RGB(236, 236, 240);
        T.content_bg = RGB(30, 30, 30);
        T.alt_row = RGBA(255, 255, 255, 12);
        T.separator = RGBA(255, 255, 255, 22);
        T.control_top = T.control_bot = RGBA(255, 255, 255, 34);
        T.sidebar_bg = RGB(22, 22, 24);
        T.tool_bg = RGBA(255, 255, 255, 22);
        T.tool_border = RGBA(255, 255, 255, 26);
        T.sidebar_sel = RGBA(255, 255, 255, 18);
    }
    /* aberração cromática (chroma): forte no vidro claro (Dock, controles), fraca nos espessos,
     * nenhuma na barra lateral (quase opaca; a franja só sujaria o texto) */
    /* vidro líquido (macOS 26/27): menos fosco que antes, lente convexa na borda (refract/bezel), brilho especular
     * fino e vidro adaptativo (último campo) puxando o fundo para o lado da tinta, para o texto continuar legível */
    /* tintas pelos materiais do kit do macOS 27 (Materials): regular = Medium (#F6F6F6 60% / preto 29%), espesso =
     * Thick (#F6F6F6 72% / preto 40%), barra lateral = Ultrathick (#ECECEC 88% / preto 50%) */
    /*                    blur sat   tint                                   refr bezel rim sheen op chroma adapt */
    G[GLASS_REGULAR] = (glass_t){14, 330, dark ? RGBA(0, 0, 0, 74) : RGBA(246, 246, 246, 153), 10, 16, 190, 18, 0, 0.8f, 0.5f};
    G[GLASS_CLEAR]   = (glass_t){6, 340, dark ? RGBA(255, 255, 255, 26) : RGBA(255, 255, 255, 70), 12, 18, 200, 20, 0, 1.0f, 0.5f};
    G[GLASS_THICK]   = (glass_t){20, 300, dark ? RGBA(0, 0, 0, 102) : RGBA(246, 246, 246, 184), 8, 14, 180, 22, 0, 0.5f, 0.4f};
    G[GLASS_SIDEBAR] = (glass_t){20, 300, dark ? RGBA(0, 0, 0, 128) : RGBA(236, 236, 236, 224), 3, 10, 70, 6, 0, 0};
    G[GLASS_CONTROL] = (glass_t){6, 350, dark ? RGBA(60, 60, 66, 80) : RGBA(255, 255, 255, 100), 10, 14, 220, 26, 0, 1.0f, 0.5f};
    /* widgets da mesa (como no macOS): vidro fosco plano nos dois temas, sem lente, sem borda acesa, sem brilho
     * e sem aberração; só um véu cinza bem desfocado (mais escuro no tema escuro). Texto branco nos dois. */
    G[GLASS_WIDGET]  = (glass_t){22, 200, dark ? RGBA(40, 40, 46, 130) : RGBA(112, 114, 124, 120), 0, 0, 30, 0, 0, 0, 0.35f};
    /* kit (Materials): Thin = #F6F6F6 48% / preto 20%, Ultrathin = #F6F6F6 36% / preto 10%; mesma lente do regular */
    G[GLASS_THIN]      = (glass_t){12, 330, dark ? RGBA(0, 0, 0, 51) : RGBA(246, 246, 246, 122), 10, 16, 190, 18, 0, 0.8f, 0.5f};
    G[GLASS_ULTRATHIN] = (glass_t){10, 330, dark ? RGBA(0, 0, 0, 26) : RGBA(246, 246, 246, 92), 10, 16, 190, 18, 0, 0.9f, 0.5f};
    /* opacidade global do vidro (controle do sistema): 50 = padrão; 0 = mais transparente; 100 = quase opaco
     * (equivale a "reduzir transparência"). Escala o alfa da tinta de todos os estilos de vidro. */
    for (int k = 0; k < GLASS_KINDS; k++) {
        int al = C_A(G[k].tint);
        if (g_glass_level >= 50) al += (250 - al) * (g_glass_level - 50) / 50;
        else al = al * (20 + g_glass_level * 80 / 50) / 100;
        G[k].tint = WITH_ALPHA(G[k].tint, CLAMP(al, 0, 255));
        if (g_glass_level >= 100) { G[k].refract = 0; G[k].chroma = 0; G[k].adapt = 0; }   /* opaco: sem lente */
    }
    /* Acessibilidade > Aumentar contraste: texto secundário e terciário mais perto do principal,
     * separadores e bordas de campo bem marcados */
    if (g_aj.aumentar_contraste) {
        T.text2 = color_mix(T.text2, T.text, 140);
        T.text3 = color_mix(T.text3, T.text, 120);
        T.separator = dark ? RGB(120, 120, 124) : RGB(150, 150, 154);
        T.field_border = dark ? RGB(150, 150, 154) : RGB(110, 110, 114);
    }
}

glass_t G[GLASS_KINDS];
int g_glass_level = 50;

void glass_panel(surface_t *s, float x, float y, float w, float h, float r, int kind) {
    gfx_shadow(s, (int)x, (int)y, (int)w, (int)h, r, 28, T.dark ? 120 : 60, 10);
    gfx_glass(s, x, y, w, h, r, &G[kind]);
    gfx_round_rect_stroke(s, x - 0.5f, y - 0.5f, w + 1, h + 1, r + 0.5f, 1, T.glass_hairline);
}

/* "botão de vidro" desenhado sobre um fundo já desenhado (sem desfoque): preenchimento + brilho */
void glass_capsule_fill(surface_t *s, float x, float y, float w, float h, float r, u32 fill, int rim) {
    gfx_round_rect(s, x, y, w, h, r, fill);
    gfx_specular_rim(s, x, y, w, h, r, rim);
}
