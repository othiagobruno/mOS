/*
 * mOS libSystem — Ruby.framework (onda 13): expressões regulares. Motor de retrocesso próprio, compatível com a
 * sintaxe do Onigmo usada pelo Ruby: classes (com intervalos, negação, POSIX [:alpha:], \p{...} e interseção &&),
 * âncoras (^ $ \A \z \Z \b \B \G), grupos com e sem captura, nomeados (?<n>) e (?'n'), opções (?imx-imx) e
 * (?imx-imx:...), lookahead/lookbehind positivos e negativos, grupo atômico (?>), quantificadores gulosos,
 * preguiçosos e possessivos, intervalos {n,m}, referências \1 e \k<n>, \K, \R, \X, escapes \x \u \u{} \c e
 * octais, e o modo estendido (/x). Os índices são em bytes; o texto UTF-8 é lido por code point.
 * Por cima do motor: a API onig_* (regex_t, OnigRegion, sintaxes), as classes Regexp e MatchData, as funções
 * rb_reg_* e as variáveis $~ $& $` $' $+ $1..$9.
 * Fora: chamada de subexpressão \g<n>, condicional (?(n)...), histórico de capturas e a tabela Unicode
 * completa (as classes \w, [[:alpha:]] e \p{L} usam intervalos aproximados dos alfabetos mais comuns).
 */
#include "ruby_onda13.h"
long rb_str_offset(VALUE s, long pos);
long rb_str_sublen(VALUE s, long pos);
void rb_define_virtual_variable(const char *name, VALUE (*getter)(), void (*setter)());

/* ------------------------------------------------------------------ tipos públicos do Onigmo */
typedef unsigned int OnigOptionType;
typedef long OnigPosition;
struct re_registers { int allocated; int num_regs; OnigPosition *beg; OnigPosition *end; void *history_root; };
typedef struct re_registers OnigRegion;
typedef struct { OnigCodePoint esc, anychar, anytime, zero_or_one_time, one_or_more_time, anychar_anytime; } OnigMetaCharTableType;
typedef struct { unsigned int op, op2, behavior; OnigOptionType options; OnigMetaCharTableType meta_char_table; } OnigSyntaxType;
typedef struct { OnigEncoding enc; OnigUChar *par; OnigUChar *par_end; } OnigErrorInfo;

#define ONIG_OPTION_NONE 0U
#define ONIG_OPTION_IGNORECASE 1U
#define ONIG_OPTION_EXTEND 2U
#define ONIG_OPTION_MULTILINE 4U
#define ONIG_OPTION_SINGLELINE 8U
#define ONIG_OPTION_FIND_LONGEST 16U
#define ONIG_OPTION_FIND_NOT_EMPTY 32U
#define ONIG_OPTION_NEGATE_SINGLE_LINE 64U
#define ONIG_OPTION_DONT_CAPTURE_GROUP 128U
#define ONIG_OPTION_CAPTURE_GROUP 256U
#define ONIG_OPTION_NOTBOL 512U
#define ONIG_OPTION_NOTEOL 1024U
#define ONIG_OPTION_NOTBOS 2048U
#define ONIG_OPTION_NOTEOS 4096U

#define ONIG_NORMAL 0
#define ONIG_MISMATCH (-1)
#define ONIGERR_MEMORY (-5)
#define ONIGERR_MATCH_STACK_LIMIT_OVER (-15)
#define ONIGERR_PARSE_DEPTH_LIMIT_OVER (-16)
#define ONIGERR_INVALID_ARGUMENT (-30)
#define ONIGERR_END_PATTERN_AT_LEFT_BRACE (-100)
#define ONIGERR_END_PATTERN_AT_LEFT_BRACKET (-101)
#define ONIGERR_EMPTY_CHAR_CLASS (-102)
#define ONIGERR_PREMATURE_END_OF_CHAR_CLASS (-103)
#define ONIGERR_END_PATTERN_AT_ESCAPE (-104)
#define ONIGERR_END_PATTERN_AT_CONTROL (-106)
#define ONIGERR_TARGET_OF_REPEAT_OPERATOR_NOT_SPECIFIED (-113)
#define ONIGERR_UNMATCHED_CLOSE_PARENTHESIS (-115)
#define ONIGERR_END_PATTERN_WITH_UNMATCHED_PARENTHESIS (-116)
#define ONIGERR_END_PATTERN_IN_GROUP (-117)
#define ONIGERR_UNDEFINED_GROUP_OPTION (-118)
#define ONIGERR_INVALID_POSIX_BRACKET_TYPE (-121)
#define ONIGERR_INVALID_REPEAT_RANGE_PATTERN (-123)
#define ONIGERR_TOO_BIG_NUMBER (-200)
#define ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE (-201)
#define ONIGERR_UPPER_SMALLER_THAN_LOWER_IN_REPEAT_RANGE (-202)
#define ONIGERR_EMPTY_RANGE_IN_CHAR_CLASS (-203)
#define ONIGERR_TOO_BIG_WIDE_CHAR_VALUE (-401)
#define ONIGERR_INVALID_BACKREF (-208)
#define ONIGERR_EMPTY_GROUP_NAME (-214)
#define ONIGERR_INVALID_GROUP_NAME (-215)
#define ONIGERR_UNDEFINED_NAME_REFERENCE (-217)
#define ONIGERR_INVALID_CHAR_PROPERTY_NAME (-223)
#define ONIGERR_NOT_SUPPORTED_EXPRESSION (-231)
#define ONIGERR_INVALID_CODE_POINT_VALUE (-400)

/* bits de sintaxe (valores do oniguruma.h) */
#define ONIG_SYN_OP_DOT_ANYCHAR (1U << 1)
#define ONIG_SYN_OP_ASTERISK_ZERO_INF (1U << 2)
#define ONIG_SYN_OP_PLUS_ONE_INF (1U << 4)
#define ONIG_SYN_OP_ESC_PLUS_ONE_INF (1U << 5)
#define ONIG_SYN_OP_QMARK_ZERO_ONE (1U << 6)
#define ONIG_SYN_OP_ESC_QMARK_ZERO_ONE (1U << 7)
#define ONIG_SYN_OP_BRACE_INTERVAL (1U << 8)
#define ONIG_SYN_OP_ESC_BRACE_INTERVAL (1U << 9)
#define ONIG_SYN_OP_VBAR_ALT (1U << 10)
#define ONIG_SYN_OP_ESC_VBAR_ALT (1U << 11)
#define ONIG_SYN_OP_LPAREN_SUBEXP (1U << 12)
#define ONIG_SYN_OP_ESC_LPAREN_SUBEXP (1U << 13)
#define ONIG_SYN_OP_ESC_AZ_BUF_ANCHOR (1U << 14)
#define ONIG_SYN_OP_ESC_CAPITAL_G_BEGIN_ANCHOR (1U << 15)
#define ONIG_SYN_OP_DECIMAL_BACKREF (1U << 16)
#define ONIG_SYN_OP_BRACKET_CC (1U << 17)
#define ONIG_SYN_OP_ESC_W_WORD (1U << 18)
#define ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END (1U << 19)
#define ONIG_SYN_OP_ESC_B_WORD_BOUND (1U << 20)
#define ONIG_SYN_OP_ESC_S_WHITE_SPACE (1U << 21)
#define ONIG_SYN_OP_ESC_D_DIGIT (1U << 22)
#define ONIG_SYN_OP_LINE_ANCHOR (1U << 23)
#define ONIG_SYN_OP_POSIX_BRACKET (1U << 24)
#define ONIG_SYN_OP_QMARK_NON_GREEDY (1U << 25)
#define ONIG_SYN_OP_ESC_CONTROL_CHARS (1U << 26)
#define ONIG_SYN_OP_ESC_C_CONTROL (1U << 27)
#define ONIG_SYN_OP_ESC_OCTAL3 (1U << 28)
#define ONIG_SYN_OP_ESC_X_HEX2 (1U << 29)
#define ONIG_SYN_OP_ESC_X_BRACE_HEX8 (1U << 30)
#define ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE (1U << 0)
#define ONIG_SYN_OP2_QMARK_GROUP_EFFECT (1U << 1)
#define ONIG_SYN_OP2_OPTION_PERL (1U << 2)
#define ONIG_SYN_OP2_OPTION_RUBY (1U << 3)
#define ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT (1U << 4)
#define ONIG_SYN_OP2_PLUS_POSSESSIVE_INTERVAL (1U << 5)
#define ONIG_SYN_OP2_CCLASS_SET_OP (1U << 6)
#define ONIG_SYN_OP2_QMARK_LT_NAMED_GROUP (1U << 7)
#define ONIG_SYN_OP2_ESC_K_NAMED_BACKREF (1U << 8)
#define ONIG_SYN_OP2_ESC_G_SUBEXP_CALL (1U << 9)
#define ONIG_SYN_OP2_ESC_CAPITAL_C_BAR_CONTROL (1U << 11)
#define ONIG_SYN_OP2_ESC_CAPITAL_M_BAR_META (1U << 12)
#define ONIG_SYN_OP2_ESC_V_VTAB (1U << 13)
#define ONIG_SYN_OP2_ESC_U_HEX4 (1U << 14)
#define ONIG_SYN_OP2_ESC_GNU_BUF_ANCHOR (1U << 15)
#define ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY (1U << 16)
#define ONIG_SYN_OP2_ESC_H_XDIGIT (1U << 19)
#define ONIG_SYN_OP2_QMARK_LPAREN_CONDITION (1U << 22)
#define ONIG_SYN_OP2_ESC_CAPITAL_R_LINEBREAK (1U << 23)
#define ONIG_SYN_OP2_ESC_CAPITAL_X_EXTENDED_GRAPHEME_CLUSTER (1U << 24)
#define ONIG_SYN_OP2_ESC_CAPITAL_K_KEEP (1U << 27)
#define ONIG_SYN_OP2_QMARK_TILDE_ABSENT (1U << 29)
#define ONIG_SYN_CONTEXT_INDEP_REPEAT_OPS (1U << 0)
#define ONIG_SYN_CONTEXT_INVALID_REPEAT_OPS (1U << 1)
#define ONIG_SYN_ALLOW_UNMATCHED_CLOSE_SUBEXP (1U << 2)
#define ONIG_SYN_ALLOW_INVALID_INTERVAL (1U << 3)
#define ONIG_SYN_ALLOW_INTERVAL_LOW_ABBREV (1U << 4)
#define ONIG_SYN_STRICT_CHECK_BACKREF (1U << 5)
#define ONIG_SYN_DIFFERENT_LEN_ALT_LOOK_BEHIND (1U << 6)
#define ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP (1U << 7)
#define ONIG_SYN_ALLOW_MULTIPLEX_DEFINITION_NAME (1U << 8)
#define ONIG_SYN_FIXED_INTERVAL_IS_GREEDY_ONLY (1U << 9)
#define ONIG_SYN_WARN_CC_OP_NOT_VALID (1U << 24)
#define ONIG_SYN_WARN_CC_DUP (1U << 26)
#define ONIG_INEFFECTIVE_META_CHAR 0
#define ONIG_META_CHAR_ESCAPE 0
#define ONIG_META_CHAR_ANYCHAR 1
#define ONIG_META_CHAR_ANYTIME 2
#define ONIG_META_CHAR_ZERO_OR_ONE_TIME 3
#define ONIG_META_CHAR_ONE_OR_MORE_TIME 4
#define ONIG_META_CHAR_ANYCHAR_ANYTIME 5

#define SYN_GNU_REGEX_OP (ONIG_SYN_OP_DOT_ANYCHAR | ONIG_SYN_OP_BRACKET_CC | ONIG_SYN_OP_POSIX_BRACKET | \
    ONIG_SYN_OP_DECIMAL_BACKREF | ONIG_SYN_OP_BRACE_INTERVAL | ONIG_SYN_OP_LPAREN_SUBEXP | ONIG_SYN_OP_VBAR_ALT | \
    ONIG_SYN_OP_ASTERISK_ZERO_INF | ONIG_SYN_OP_PLUS_ONE_INF | ONIG_SYN_OP_QMARK_ZERO_ONE | \
    ONIG_SYN_OP_ESC_AZ_BUF_ANCHOR | ONIG_SYN_OP_ESC_CAPITAL_G_BEGIN_ANCHOR | ONIG_SYN_OP_ESC_W_WORD | \
    ONIG_SYN_OP_ESC_B_WORD_BOUND | ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END | ONIG_SYN_OP_ESC_S_WHITE_SPACE | \
    ONIG_SYN_OP_ESC_D_DIGIT | ONIG_SYN_OP_LINE_ANCHOR)
#define SYN_POSIX_COMMON_OP (ONIG_SYN_OP_DOT_ANYCHAR | ONIG_SYN_OP_POSIX_BRACKET | ONIG_SYN_OP_DECIMAL_BACKREF | \
    ONIG_SYN_OP_BRACKET_CC | ONIG_SYN_OP_ASTERISK_ZERO_INF | ONIG_SYN_OP_LINE_ANCHOR | ONIG_SYN_OP_ESC_CONTROL_CHARS)
#define SYN_RUBY_OP (SYN_GNU_REGEX_OP | ONIG_SYN_OP_QMARK_NON_GREEDY | ONIG_SYN_OP_ESC_OCTAL3 | ONIG_SYN_OP_ESC_X_HEX2 | \
    ONIG_SYN_OP_ESC_X_BRACE_HEX8 | ONIG_SYN_OP_ESC_CONTROL_CHARS | ONIG_SYN_OP_ESC_C_CONTROL)
#define SYN_RUBY_OP2 (ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_RUBY | ONIG_SYN_OP2_QMARK_LT_NAMED_GROUP | \
    ONIG_SYN_OP2_ESC_K_NAMED_BACKREF | ONIG_SYN_OP2_ESC_G_SUBEXP_CALL | ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY | \
    ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT | ONIG_SYN_OP2_CCLASS_SET_OP | ONIG_SYN_OP2_ESC_CAPITAL_C_BAR_CONTROL | \
    ONIG_SYN_OP2_ESC_CAPITAL_M_BAR_META | ONIG_SYN_OP2_ESC_V_VTAB | ONIG_SYN_OP2_ESC_H_XDIGIT | \
    ONIG_SYN_OP2_ESC_CAPITAL_R_LINEBREAK | ONIG_SYN_OP2_ESC_CAPITAL_X_EXTENDED_GRAPHEME_CLUSTER | \
    ONIG_SYN_OP2_ESC_CAPITAL_K_KEEP | ONIG_SYN_OP2_QMARK_TILDE_ABSENT | ONIG_SYN_OP2_ESC_U_HEX4)
#define SYN_GNU_BEHAVIOR (ONIG_SYN_CONTEXT_INDEP_REPEAT_OPS | ONIG_SYN_CONTEXT_INVALID_REPEAT_OPS | \
    ONIG_SYN_ALLOW_INVALID_INTERVAL | ONIG_SYN_ALLOW_INTERVAL_LOW_ABBREV)
#define META_NONE {0, 0, 0, 0, 0, 0}

#define ONIG_SYN_OP2_INEFFECTIVE_ESCAPE (1U << 20)
#define ONIG_SYN_ALLOW_EMPTY_RANGE_IN_CC (1U << 22)
#define ONIG_SYN_ALLOW_DOUBLE_RANGE_OP_IN_CC (1U << 23)
const OnigSyntaxType OnigSyntaxASIS = {0, ONIG_SYN_OP2_INEFFECTIVE_ESCAPE, 0, ONIG_OPTION_NONE, META_NONE};
const OnigSyntaxType OnigSyntaxPosixBasic = {
    SYN_POSIX_COMMON_OP | ONIG_SYN_OP_ESC_LPAREN_SUBEXP | ONIG_SYN_OP_ESC_BRACE_INTERVAL, 0, 0,
    ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxPosixExtended = {
    SYN_POSIX_COMMON_OP | ONIG_SYN_OP_LPAREN_SUBEXP | ONIG_SYN_OP_BRACE_INTERVAL | ONIG_SYN_OP_PLUS_ONE_INF |
    ONIG_SYN_OP_QMARK_ZERO_ONE | ONIG_SYN_OP_VBAR_ALT, 0,
    ONIG_SYN_CONTEXT_INDEP_REPEAT_OPS | ONIG_SYN_CONTEXT_INVALID_REPEAT_OPS | ONIG_SYN_ALLOW_UNMATCHED_CLOSE_SUBEXP |
    ONIG_SYN_ALLOW_INVALID_INTERVAL, ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxEmacs = {
    ONIG_SYN_OP_DOT_ANYCHAR | ONIG_SYN_OP_BRACKET_CC | ONIG_SYN_OP_ESC_BRACE_INTERVAL | ONIG_SYN_OP_ESC_LPAREN_SUBEXP |
    ONIG_SYN_OP_ESC_VBAR_ALT | ONIG_SYN_OP_ASTERISK_ZERO_INF | ONIG_SYN_OP_PLUS_ONE_INF | ONIG_SYN_OP_QMARK_ZERO_ONE |
    ONIG_SYN_OP_DECIMAL_BACKREF | ONIG_SYN_OP_LINE_ANCHOR | ONIG_SYN_OP_ESC_CONTROL_CHARS,
    ONIG_SYN_OP2_ESC_GNU_BUF_ANCHOR, ONIG_SYN_ALLOW_EMPTY_RANGE_IN_CC, ONIG_OPTION_NONE, META_NONE};
const OnigSyntaxType OnigSyntaxGrep = {
    ONIG_SYN_OP_DOT_ANYCHAR | ONIG_SYN_OP_BRACKET_CC | ONIG_SYN_OP_POSIX_BRACKET | ONIG_SYN_OP_ESC_BRACE_INTERVAL |
    ONIG_SYN_OP_ESC_LPAREN_SUBEXP | ONIG_SYN_OP_ESC_VBAR_ALT | ONIG_SYN_OP_ASTERISK_ZERO_INF |
    ONIG_SYN_OP_ESC_PLUS_ONE_INF | ONIG_SYN_OP_ESC_QMARK_ZERO_ONE | ONIG_SYN_OP_LINE_ANCHOR | ONIG_SYN_OP_ESC_W_WORD |
    ONIG_SYN_OP_ESC_B_WORD_BOUND | ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END | ONIG_SYN_OP_DECIMAL_BACKREF, 0,
    ONIG_SYN_ALLOW_EMPTY_RANGE_IN_CC | ONIG_SYN_ALLOW_INVALID_INTERVAL, ONIG_OPTION_NONE, META_NONE};
const OnigSyntaxType OnigSyntaxGnuRegex = {SYN_GNU_REGEX_OP, 0, SYN_GNU_BEHAVIOR, ONIG_OPTION_NONE, META_NONE};
const OnigSyntaxType OnigSyntaxJava = {
    (SYN_GNU_REGEX_OP | ONIG_SYN_OP_QMARK_NON_GREEDY | ONIG_SYN_OP_ESC_CONTROL_CHARS | ONIG_SYN_OP_ESC_C_CONTROL |
     ONIG_SYN_OP_ESC_OCTAL3 | ONIG_SYN_OP_ESC_X_HEX2) & ~ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END,
    ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE | ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_PERL |
    ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT | ONIG_SYN_OP2_PLUS_POSSESSIVE_INTERVAL | ONIG_SYN_OP2_CCLASS_SET_OP |
    ONIG_SYN_OP2_ESC_V_VTAB | ONIG_SYN_OP2_ESC_U_HEX4 | ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY,
    SYN_GNU_BEHAVIOR | ONIG_SYN_DIFFERENT_LEN_ALT_LOOK_BEHIND, ONIG_OPTION_SINGLELINE, META_NONE};
#define SYN_PERL_OP ((SYN_GNU_REGEX_OP | ONIG_SYN_OP_QMARK_NON_GREEDY | ONIG_SYN_OP_ESC_OCTAL3 | ONIG_SYN_OP_ESC_X_HEX2 | \
    ONIG_SYN_OP_ESC_X_BRACE_HEX8 | ONIG_SYN_OP_ESC_CONTROL_CHARS | ONIG_SYN_OP_ESC_C_CONTROL) & \
    ~ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END)
const OnigSyntaxType OnigSyntaxPerl = {
    SYN_PERL_OP, ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE | ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_PERL |
    ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY | ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT | ONIG_SYN_OP2_ESC_CAPITAL_K_KEEP |
    ONIG_SYN_OP2_ESC_CAPITAL_R_LINEBREAK, SYN_GNU_BEHAVIOR, ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxPerl58 = {
    SYN_PERL_OP, ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE | ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_PERL |
    ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY | ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT, SYN_GNU_BEHAVIOR,
    ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxPerl58_NG = {
    SYN_PERL_OP, ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE | ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_PERL |
    ONIG_SYN_OP2_ESC_P_BRACE_CHAR_PROPERTY | ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT | ONIG_SYN_OP2_QMARK_LT_NAMED_GROUP |
    ONIG_SYN_OP2_ESC_K_NAMED_BACKREF | ONIG_SYN_OP2_ESC_G_SUBEXP_CALL, SYN_GNU_BEHAVIOR |
    ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP | ONIG_SYN_ALLOW_MULTIPLEX_DEFINITION_NAME, ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxPython = {
    SYN_PERL_OP, ONIG_SYN_OP2_QMARK_GROUP_EFFECT | ONIG_SYN_OP2_OPTION_PERL | ONIG_SYN_OP2_ESC_U_HEX4 |
    ONIG_SYN_OP2_QMARK_LT_NAMED_GROUP | ONIG_SYN_OP2_ESC_CAPITAL_R_LINEBREAK, SYN_GNU_BEHAVIOR |
    ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP, ONIG_OPTION_SINGLELINE, META_NONE};
const OnigSyntaxType OnigSyntaxRuby = {
    SYN_RUBY_OP, SYN_RUBY_OP2,
    SYN_GNU_BEHAVIOR | ONIG_SYN_ALLOW_INTERVAL_LOW_ABBREV | ONIG_SYN_DIFFERENT_LEN_ALT_LOOK_BEHIND |
    ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP | ONIG_SYN_ALLOW_MULTIPLEX_DEFINITION_NAME | ONIG_SYN_FIXED_INTERVAL_IS_GREEDY_ONLY |
    ONIG_SYN_WARN_CC_OP_NOT_VALID | ONIG_SYN_WARN_CC_DUP,
    ONIG_OPTION_NONE, META_NONE};
const OnigSyntaxType *OnigDefaultSyntax = &OnigSyntaxRuby;
OnigCaseFoldType OnigDefaultCaseFoldFlag = 0x40000000U;   /* ONIGENC_CASE_FOLD_MIN */
static unsigned int match_stack_limit, parse_depth_limit = 4096;
static void (*warn_func)(const char *), (*verb_warn_func)(const char *);

/* ------------------------------------------------------------------ propriedades de caracteres */
static int ascii_alpha(unsigned c) { return (c | 0x20) - 'a' < 26; }
static int ascii_digit(unsigned c) { return c - '0' < 10; }
static int uni_alpha(unsigned c) {
    if (c < 0x80) return ascii_alpha(c);
    if (c == 0xAA || c == 0xB5 || c == 0xBA) return 1;
    if (c >= 0xC0 && c <= 0x24F) return c != 0xD7 && c != 0xF7;
    if (c >= 0x250 && c <= 0x2C1) return 1;
    if (c >= 0x370 && c <= 0x3FF) return c != 0x375 && c != 0x37E && c != 0x384 && c != 0x385 && c != 0x387;
    if (c >= 0x400 && c <= 0x52F) return !(c >= 0x482 && c <= 0x489);
    if (c >= 0x531 && c <= 0x587) return !(c >= 0x557 && c <= 0x560);
    if (c >= 0x5D0 && c <= 0x5EA) return 1;
    if (c >= 0x620 && c <= 0x64A) return 1;
    if (c >= 0x671 && c <= 0x6D3) return 1;
    if (c >= 0x904 && c <= 0x939) return 1;
    if (c >= 0xE01 && c <= 0xE30) return 1;
    if (c >= 0x10A0 && c <= 0x10FF) return 1;
    if (c >= 0x1100 && c <= 0x11FF) return 1;
    if (c >= 0x1E00 && c <= 0x1FFF) return 1;
    if (c >= 0x3041 && c <= 0x30FF) return c != 0x30A0 && c != 0x30FB && !(c >= 0x3097 && c <= 0x309C);
    if (c >= 0x3400 && c <= 0x4DBF) return 1;
    if (c >= 0x4E00 && c <= 0x9FFF) return 1;
    if (c >= 0xAC00 && c <= 0xD7A3) return 1;
    if (c >= 0xF900 && c <= 0xFAFF) return 1;
    if ((c >= 0xFF21 && c <= 0xFF3A) || (c >= 0xFF41 && c <= 0xFF5A)) return 1;
    if (c >= 0x20000 && c <= 0x2FFFF) return 1;
    return 0;
}
static unsigned fold1(unsigned c) {
    if (c < 0x80) return c - 'A' < 26 ? c + 32 : c;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c == 0x178) return 0xFF;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return c | 1;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c + 1 : c;
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) return c + 32;
    if (c >= 0x410 && c <= 0x42F) return c + 32;
    if (c >= 0x400 && c <= 0x40F) return c + 80;
    if (c >= 0x1E00 && c <= 0x1EFF) return c | 1;
    if (c >= 0xFF21 && c <= 0xFF3A) return c + 32;
    return c;
}
static int uni_lower(unsigned c) { return uni_alpha(c) && fold1(c) == c && (c < 0x80 ? c - 'a' < 26 : 1) && c != 0xAA && c != 0xBA; }
static int uni_upper(unsigned c) { return uni_alpha(c) && fold1(c) != c; }
static int uni_digit(unsigned c) { return ascii_digit(c) || (c >= 0x660 && c <= 0x669) || (c >= 0x966 && c <= 0x96F) || (c >= 0xFF10 && c <= 0xFF19); }
static int uni_space(unsigned c) { return c == ' ' || (c >= 9 && c <= 13) || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000; }
static int uni_punct(unsigned c) {
    if (c < 0x80) return (c >= 0x21 && c <= 0x2F) || (c >= 0x3A && c <= 0x40) || (c >= 0x5B && c <= 0x60) || (c >= 0x7B && c <= 0x7E);
    return (c >= 0xA1 && c <= 0xBF && !uni_alpha(c) && c != 0xA0) || (c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x205E) || (c >= 0x3001 && c <= 0x3003);
}
static int uni_word(unsigned c) { return c == '_' || uni_alpha(c) || uni_digit(c); }
static int uni_cntrl(unsigned c) { return c < 0x20 || (c >= 0x7F && c < 0xA0); }
enum { CT_ALPHA = 1, CT_DIGIT = 2, CT_ALNUM = 4, CT_SPACE = 8, CT_WORD = 16, CT_XDIGIT = 32, CT_UPPER = 64, CT_LOWER = 128,
       CT_PUNCT = 256, CT_CNTRL = 512, CT_PRINT = 1024, CT_GRAPH = 2048, CT_BLANK = 4096, CT_ASCII = 8192, CT_ANY = 16384,
       CT_ADIGIT = 32768, CT_ASPACE = 65536, CT_HAN = 1 << 17, CT_HIRA = 1 << 18, CT_KATA = 1 << 19, CT_LATIN = 1 << 20,
       CT_GREEK = 1 << 21, CT_CYRIL = 1 << 22, CT_NEWLINE = 1 << 23, CT_EMOJI = 1 << 24 };
static int ctype_match(unsigned c, unsigned ct) {
    if ((ct & CT_ALPHA) && uni_alpha(c)) return 1;
    if ((ct & CT_DIGIT) && uni_digit(c)) return 1;
    if ((ct & CT_ADIGIT) && ascii_digit(c)) return 1;
    if ((ct & CT_ALNUM) && (uni_alpha(c) || uni_digit(c))) return 1;
    if ((ct & CT_SPACE) && uni_space(c)) return 1;
    if ((ct & CT_ASPACE) && (c == ' ' || (c >= 9 && c <= 13))) return 1;
    if ((ct & CT_WORD) && uni_word(c)) return 1;
    if ((ct & CT_XDIGIT) && (ascii_digit(c) || (c | 0x20) - 'a' < 6)) return 1;
    if ((ct & CT_UPPER) && uni_upper(c)) return 1;
    if ((ct & CT_LOWER) && uni_lower(c)) return 1;
    if ((ct & CT_PUNCT) && uni_punct(c)) return 1;
    if ((ct & CT_CNTRL) && uni_cntrl(c)) return 1;
    if ((ct & CT_PRINT) && !uni_cntrl(c)) return 1;
    if ((ct & CT_GRAPH) && !uni_cntrl(c) && !uni_space(c)) return 1;
    if ((ct & CT_BLANK) && (c == ' ' || c == '\t' || c == 0x3000 || c == 0xA0)) return 1;
    if ((ct & CT_ASCII) && c < 0x80) return 1;
    if (ct & CT_ANY) return 1;
    if ((ct & CT_HAN) && ((c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x20000 && c <= 0x2FFFF) || c == 0x3005)) return 1;
    if ((ct & CT_HIRA) && c >= 0x3041 && c <= 0x309F) return 1;
    if ((ct & CT_KATA) && ((c >= 0x30A0 && c <= 0x30FF) || (c >= 0xFF66 && c <= 0xFF9F))) return 1;
    if ((ct & CT_LATIN) && (ascii_alpha(c) || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) || (c >= 0x1E00 && c <= 0x1EFF))) return 1;
    if ((ct & CT_GREEK) && ((c >= 0x370 && c <= 0x3FF) || (c >= 0x1F00 && c <= 0x1FFF))) return 1;
    if ((ct & CT_CYRIL) && c >= 0x400 && c <= 0x52F) return 1;
    if ((ct & CT_NEWLINE) && c == '\n') return 1;
    if ((ct & CT_EMOJI) && ((c >= 0x1F300 && c <= 0x1FAFF) || (c >= 0x2600 && c <= 0x27BF))) return 1;
    return 0;
}

/* ------------------------------------------------------------------ programa compilado */
enum { OP_MATCH = 1, OP_CHAR, OP_CHARI, OP_ANY, OP_ANYNL, OP_CLASS, OP_SPLIT, OP_JMP, OP_SAVE, OP_BOL, OP_EOL, OP_BOS,
       OP_EOS, OP_EOSNL, OP_WB, OP_NWB, OP_GPOS, OP_BREF, OP_BREFI, OP_BREFN, OP_LOOK, OP_SUCCEED, OP_NSTART, OP_NEND,
       OP_KEEP, OP_FAIL, OP_WBEG, OP_WEND };
enum { LK_AHEAD = 0, LK_NAHEAD, LK_BEHIND, LK_NBEHIND, LK_ATOMIC };
typedef struct { int neg; int nr; unsigned *r; unsigned ct, nct; int and_cls; int icase; int *subs; int nsubs; } rclass;
typedef struct { char *name; int len; int *grp; int ngrp; } rname;
struct re_pattern_buffer {
    int *code;
    int ncode, capcode;
    rclass *cls;
    int ncls;
    int ngroups;              /* capturas, sem contar o grupo 0 */
    int nnull;                /* slots dos testes de laço vazio */
    rname *names;
    int nnames;
    OnigOptionType options;
    OnigEncoding enc;
    const OnigSyntaxType *syntax;
    OnigCaseFoldType case_fold_flag;
    int first_byte;           /* -1: qualquer */
    int anchor_bos;
};
typedef struct re_pattern_buffer regex_t;
typedef regex_t *OnigRegex;

/* ------------------------------------------------------------------ compilador */
typedef struct {
    regex_t *re;
    const unsigned char *p, *e, *start;
    int utf8;
    OnigOptionType opt;
    int err;
    const unsigned char *errpar;
    int errparlen;
    int only_named;
    int depth;
    const OnigSyntaxType *syn;
} rcomp;

static int emit(rcomp *c, int v) {
    regex_t *re = c->re;
    if (re->ncode >= re->capcode) {
        int n = re->capcode ? re->capcode * 2 : 64;
        if (n > (1 << 24)) { c->err = ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE; return -1; }
        int *nc = realloc(re->code, sizeof(int) * (size_t)n);
        if (!nc) { c->err = ONIGERR_MEMORY; return -1; }
        re->code = nc;
        re->capcode = n;
    }
    re->code[re->ncode++] = v;
    return re->ncode - 1;
}
static void insert_gap(rcomp *c, int at, int n) {
    for (int i = 0; i < n; i++) emit(c, 0);
    if (c->err) return;
    memmove(c->re->code + at + n, c->re->code + at, sizeof(int) * (size_t)(c->re->ncode - n - at));
}
static void copy_block(rcomp *c, int s, int e) {
    int n = e - s;
    for (int i = 0; i < n && !c->err; i++) emit(c, c->re->code[s + i]);
}
static unsigned next_cp(rcomp *c) {
    if (c->p >= c->e) return 0;
    if (c->utf8 && *c->p >= 0x80) {
        int l;
        unsigned cp = rb13_utf8_decode(c->p, c->e, &l);
        if (l > 0) { c->p += l; return cp; }
    }
    return *c->p++;
}
static int peek(rcomp *c) { return c->p < c->e ? *c->p : -1; }
static int new_class(rcomp *c) {
    regex_t *re = c->re;
    rclass *n = realloc(re->cls, sizeof(rclass) * (size_t)(re->ncls + 1));
    if (!n) { c->err = ONIGERR_MEMORY; return -1; }
    re->cls = n;
    memset(&n[re->ncls], 0, sizeof(rclass));
    n[re->ncls].and_cls = -1;
    n[re->ncls].icase = (c->opt & ONIG_OPTION_IGNORECASE) != 0;
    return re->ncls++;
}
static void cls_add(rcomp *c, int k, unsigned lo, unsigned hi) {
    rclass *x = &c->re->cls[k];
    unsigned *n = realloc(x->r, sizeof(unsigned) * (size_t)(x->nr * 2 + 2));
    if (!n) { c->err = ONIGERR_MEMORY; return; }
    x->r = n;
    x->r[x->nr * 2] = lo;
    x->r[x->nr * 2 + 1] = hi;
    x->nr++;
}
static int cls_match(const regex_t *re, int k, unsigned ch) {
    const rclass *x = &re->cls[k];
    int in = 0;
    for (int pass = 0; pass < (x->icase ? 3 : 1) && !in; pass++) {
        unsigned c = ch;
        if (pass == 1) c = fold1(ch);
        if (pass == 2) {
            /* maiúscula correspondente: procura a letra cuja dobra é ch */
            if (ch - 'a' < 26) c = ch - 32;
            else if (ch >= 0xE0 && ch <= 0xFE && ch != 0xF7) c = ch - 32;
            else if (ch >= 0x3B1 && ch <= 0x3C9) c = ch - 32;
            else if (ch >= 0x430 && ch <= 0x44F) c = ch - 32;
            else if (ch >= 0x450 && ch <= 0x45F) c = ch - 80;
            else continue;
        }
        for (int i = 0; i < x->nr; i++) if (c >= x->r[2 * i] && c <= x->r[2 * i + 1]) { in = 1; break; }
        if (!in && x->ct && ctype_match(c, x->ct)) in = 1;
        if (!in && x->nct) {
            for (unsigned b = 1; b && b <= x->nct; b <<= 1)
                if ((x->nct & b) && !ctype_match(c, b)) { in = 1; break; }
        }
    }
    for (int i = 0; !in && i < x->nsubs; i++) in = cls_match(re, x->subs[i], ch);
    if (in && x->and_cls >= 0) in = cls_match(re, x->and_cls, ch);
    return x->neg ? !in : in;
}
static void cls_add_sub(rcomp *c, int k, int sub) {
    rclass *x = &c->re->cls[k];
    int *n = realloc(x->subs, sizeof(int) * (size_t)(x->nsubs + 1));
    if (!n) { c->err = ONIGERR_MEMORY; return; }
    x->subs = n;
    x->subs[x->nsubs++] = sub;
}
static unsigned prop_ctype(const char *n, int len) {
    static const struct { const char *n; unsigned ct; } t[] = {
        {"alpha", CT_ALPHA}, {"digit", CT_DIGIT}, {"alnum", CT_ALNUM}, {"space", CT_SPACE}, {"word", CT_WORD},
        {"xdigit", CT_XDIGIT}, {"upper", CT_UPPER}, {"lower", CT_LOWER}, {"punct", CT_PUNCT}, {"cntrl", CT_CNTRL},
        {"print", CT_PRINT}, {"graph", CT_GRAPH}, {"blank", CT_BLANK}, {"ascii", CT_ASCII}, {"any", CT_ANY},
        {"l", CT_ALPHA}, {"letter", CT_ALPHA}, {"lu", CT_UPPER}, {"ll", CT_LOWER}, {"n", CT_DIGIT}, {"nd", CT_DIGIT},
        {"p", CT_PUNCT}, {"z", CT_SPACE}, {"han", CT_HAN}, {"hiragana", CT_HIRA}, {"katakana", CT_KATA},
        {"latin", CT_LATIN}, {"greek", CT_GREEK}, {"cyrillic", CT_CYRIL}, {"newline", CT_NEWLINE}, {"emoji", CT_EMOJI},
        {"cc", CT_CNTRL}, {"s", CT_SPACE}, {0, 0}};
    char b[32];
    int j = 0;
    for (int i = 0; i < len && j < 31; i++) if (n[i] != '_' && n[i] != ' ' && n[i] != '-') b[j++] = (char)(n[i] | (ascii_alpha((unsigned char)n[i]) ? 0x20 : 0));
    b[j] = 0;
    for (int i = 0; t[i].n; i++) if (!strcmp(t[i].n, b)) return t[i].ct;
    return 0;
}
static unsigned parse_hex(rcomp *c, int maxd, int *nd) {
    unsigned v = 0;
    int d = 0;
    while (d < maxd && c->p < c->e) {
        int ch = *c->p;
        int x = ascii_digit((unsigned)ch) ? ch - '0' : ((unsigned)((ch | 0x20) - 'a') < 6 ? (ch | 0x20) - 'a' + 10 : -1);
        if (x < 0) break;
        v = v * 16 + (unsigned)x;
        c->p++;
        d++;
    }
    *nd = d;
    return v;
}
/* escape simples (fora e dentro de classe). Devolve 1 e *cp se for um caractere; 0 se for outra coisa. */
static int escape_char(rcomp *c, unsigned ch, unsigned *cp) {
    int nd;
    switch (ch) {
    case 't': *cp = '\t'; return 1;
    case 'n': *cp = '\n'; return 1;
    case 'r': *cp = '\r'; return 1;
    case 'f': *cp = '\f'; return 1;
    case 'v': *cp = '\v'; return 1;
    case 'a': *cp = 7; return 1;
    case 'e': *cp = 27; return 1;
    case 'x':
        if (peek(c) == '{') {
            c->p++;
            *cp = parse_hex(c, 8, &nd);
            if (peek(c) != '}' || nd == 0) { c->err = ONIGERR_INVALID_CODE_POINT_VALUE; return 1; }
            c->p++;
            return 1;
        }
        *cp = parse_hex(c, 2, &nd);
        return 1;
    case 'u':
        if (peek(c) == '{') {
            c->p++;
            *cp = parse_hex(c, 8, &nd);
            while (peek(c) == ' ') c->p++;
            if (peek(c) != '}' || nd == 0) { c->err = ONIGERR_INVALID_CODE_POINT_VALUE; return 1; }
            c->p++;
        } else {
            *cp = parse_hex(c, 4, &nd);
            if (nd != 4) { c->err = ONIGERR_INVALID_CODE_POINT_VALUE; return 1; }
        }
        if (*cp > 0x10FFFF) c->err = ONIGERR_TOO_BIG_WIDE_CHAR_VALUE;
        return 1;
    case 'c':
        if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_AT_CONTROL; return 1; }
        *cp = *c->p++ & 0x1f;
        return 1;
    case 'C': case 'M':
        if (peek(c) == '-') {
            c->p++;
            if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_AT_CONTROL; return 1; }
            unsigned v = *c->p++;
            if (v == '\\' && c->p < c->e) { unsigned w; escape_char(c, next_cp(c), &w); v = w; }
            *cp = ch == 'C' ? (v & 0x1f) : ((v & 0xff) | 0x80);
            return 1;
        }
        *cp = ch;
        return 1;
    case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': {
        unsigned v = ch - '0';
        for (int i = 0; i < 2 && c->p < c->e && *c->p >= '0' && *c->p <= '7'; i++) v = v * 8 + (unsigned)(*c->p++ - '0');
        *cp = v;
        return 1;
    }
    default:
        *cp = ch;
        return 1;
    }
}
static int esc_ctype(unsigned ch, unsigned *ct, int *neg) {
    *neg = 0;
    switch (ch) {
    case 'd': *ct = CT_ADIGIT; return 1;
    case 'D': *ct = CT_ADIGIT; *neg = 1; return 1;
    case 'w': *ct = CT_WORD; return 1;
    case 'W': *ct = CT_WORD; *neg = 1; return 1;
    case 's': *ct = CT_ASPACE; return 1;
    case 'S': *ct = CT_ASPACE; *neg = 1; return 1;
    case 'h': *ct = CT_XDIGIT; return 1;
    case 'H': *ct = CT_XDIGIT; *neg = 1; return 1;
    }
    return 0;
}
static int parse_prop(rcomp *c, unsigned *ct, int *neg) {
    /* depois de \p ou \P */
    if (peek(c) != '{') { c->err = ONIGERR_INVALID_CHAR_PROPERTY_NAME; return 0; }
    c->p++;
    if (peek(c) == '^') { *neg = !*neg; c->p++; }
    const unsigned char *s = c->p;
    while (c->p < c->e && *c->p != '}') c->p++;
    if (c->p >= c->e) { c->err = ONIGERR_INVALID_CHAR_PROPERTY_NAME; return 0; }
    *ct = prop_ctype((const char *)s, (int)(c->p - s));
    c->p++;
    if (!*ct) { c->err = ONIGERR_INVALID_CHAR_PROPERTY_NAME; c->errpar = s; c->errparlen = (int)(c->p - 1 - s); return 0; }
    return 1;
}
static void cls_add_ct(rcomp *c, int k, unsigned ct, int neg) {
    if (neg) c->re->cls[k].nct |= ct;
    else c->re->cls[k].ct |= ct;
}
static int parse_class(rcomp *c);
static void parse_class_body(rcomp *c, int k) {
    if (peek(c) == '^') { c->re->cls[k].neg = 1; c->p++; }
    int first = 1;
    for (;;) {
        if (c->err) return;
        if (c->p >= c->e) { c->err = ONIGERR_PREMATURE_END_OF_CHAR_CLASS; return; }
        unsigned ch = *c->p;
        if (ch == ']' && !first) { c->p++; return; }
        first = 0;
        if (ch == '[' && c->p + 1 < c->e && c->p[1] == ':') {
            const unsigned char *s = c->p + 2, *q = s;
            int neg = 0;
            if (q < c->e && *q == '^') { neg = 1; q++; s++; }
            while (q < c->e && ascii_alpha(*q)) q++;
            if (q + 1 < c->e && q[0] == ':' && q[1] == ']') {
                unsigned ct = prop_ctype((const char *)s, (int)(q - s));
                if (!ct) { c->err = ONIGERR_INVALID_POSIX_BRACKET_TYPE; return; }
                cls_add_ct(c, k, ct, neg);
                c->p = q + 2;
                continue;
            }
        }
        if (ch == '[') {
            c->p++;
            int sub = parse_class(c);
            if (sub < 0) return;
            /* classe aninhada: entra na união */
            cls_add_sub(c, k, sub);
            continue;
        }
        if (ch == '&' && c->p + 1 < c->e && c->p[1] == '&') {
            c->p += 2;
            int rhs = new_class(c);
            if (rhs < 0) return;
            parse_class_body(c, rhs);   /* consome até o ] de fecho */
            /* [a&&b]: a interseção vale para tudo o que veio antes; a negação de k fica por fora */
            int l = new_class(c);
            if (l < 0) return;
            c->re->cls[l] = c->re->cls[k];
            c->re->cls[l].neg = 0;
            c->re->cls[l].and_cls = rhs;
            int neg = c->re->cls[k].neg, ic = c->re->cls[k].icase;
            memset(&c->re->cls[k], 0, sizeof(rclass));
            c->re->cls[k].neg = neg;
            c->re->cls[k].icase = ic;
            c->re->cls[k].and_cls = -1;
            cls_add_sub(c, k, l);
            return;
        }
        unsigned lo;
        c->p++;
        if (ch >= 0x80 && c->utf8) { c->p--; lo = next_cp(c); }
        else if (ch == '\\') {
            if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_AT_ESCAPE; return; }
            unsigned e2 = next_cp(c), ct;
            int neg;
            if (esc_ctype(e2, &ct, &neg)) { cls_add_ct(c, k, ct, neg); continue; }
            if (e2 == 'p' || e2 == 'P') {
                neg = e2 == 'P';
                if (!parse_prop(c, &ct, &neg)) return;
                cls_add_ct(c, k, ct, neg);
                continue;
            }
            if (e2 == 'R') { cls_add(c, k, '\n', '\r'); continue; }
            if (e2 == 'b') lo = 8;
            else escape_char(c, e2, &lo);
        } else lo = ch;
        unsigned hi = lo;
        if (peek(c) == '-' && c->p + 1 < c->e && c->p[1] != ']') {
            c->p++;
            unsigned h2 = *c->p;
            if (h2 == '[') { cls_add(c, k, lo, lo); cls_add(c, k, '-', '-'); continue; }
            if (h2 == '\\') {
                c->p++;
                if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_AT_ESCAPE; return; }
                unsigned e3 = next_cp(c), ct;
                int neg;
                if (esc_ctype(e3, &ct, &neg)) { cls_add(c, k, lo, lo); cls_add(c, k, '-', '-'); cls_add_ct(c, k, ct, neg); continue; }
                escape_char(c, e3, &hi);
            } else hi = next_cp(c);
            if (hi < lo) { c->err = ONIGERR_EMPTY_RANGE_IN_CHAR_CLASS; return; }
        }
        cls_add(c, k, lo, hi);
    }
}
static int parse_class(rcomp *c) {
    int k = new_class(c);
    if (k < 0) return -1;
    parse_class_body(c, k);
    return c->err ? -1 : k;
}

static int parse_alt(rcomp *c);
static void skip_ext(rcomp *c) {
    if (!(c->opt & ONIG_OPTION_EXTEND)) return;
    for (;;) {
        while (c->p < c->e && (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r' || *c->p == '\f' || *c->p == '\v')) c->p++;
        if (c->p < c->e && *c->p == '#') { while (c->p < c->e && *c->p != '\n') c->p++; continue; }
        break;
    }
}
static int find_name(regex_t *re, const unsigned char *n, int len) {
    for (int i = 0; i < re->nnames; i++)
        if (re->names[i].len == len && !memcmp(re->names[i].name, n, (size_t)len)) return i;
    return -1;
}
static void add_name(rcomp *c, const unsigned char *n, int len, int grp) {
    regex_t *re = c->re;
    int i = find_name(re, n, len);
    if (i < 0) {
        rname *nn = realloc(re->names, sizeof(rname) * (size_t)(re->nnames + 1));
        if (!nn) { c->err = ONIGERR_MEMORY; return; }
        re->names = nn;
        i = re->nnames++;
        re->names[i].name = malloc((size_t)len + 1);
        memcpy(re->names[i].name, n, (size_t)len);
        re->names[i].name[len] = 0;
        re->names[i].len = len;
        re->names[i].grp = NULL;
        re->names[i].ngrp = 0;
    }
    int *g = realloc(re->names[i].grp, sizeof(int) * (size_t)(re->names[i].ngrp + 1));
    if (!g) { c->err = ONIGERR_MEMORY; return; }
    re->names[i].grp = g;
    g[re->names[i].ngrp++] = grp;
}
/* tamanho do caractere (em code points) que um bloco casa, se fixo; -1 se variável */
static int fixed_len(regex_t *re, int s, int e) {
    int n = 0;
    for (int pc = s; pc < e;) {
        switch (re->code[pc]) {
        case OP_CHAR: case OP_CHARI: n++; pc += 2; break;
        case OP_ANY: case OP_ANYNL: n++; pc += 1; break;
        case OP_CLASS: n++; pc += 2; break;
        case OP_SAVE: case OP_KEEP: pc += (re->code[pc] == OP_SAVE ? 2 : 1); break;
        case OP_BOL: case OP_EOL: case OP_BOS: case OP_EOS: case OP_EOSNL: case OP_WB: case OP_NWB: case OP_GPOS:
        case OP_WBEG: case OP_WEND: pc += 1; break;
        case OP_LOOK: pc += 3 + re->code[pc + 2]; break;
        default: return -1;
        }
    }
    return n;
}

static int parse_atom_and_quant(rcomp *c);
static int parse_seq(rcomp *c) {
    for (;;) {
        skip_ext(c);
        if (c->err) return -1;
        if (c->p >= c->e) return 0;
        int ch = *c->p;
        int basic = (c->syn->op & ONIG_SYN_OP_ESC_VBAR_ALT) != 0;
        if (!basic && (ch == '|' || ch == ')')) return 0;
        if (basic && ch == '\\' && c->p + 1 < c->e && (c->p[1] == '|' || c->p[1] == ')')) return 0;
        if (parse_atom_and_quant(c) < 0) return -1;
    }
}
static int parse_alt(rcomp *c) {
    if (++c->depth > (int)parse_depth_limit) { c->err = ONIGERR_PARSE_DEPTH_LIMIT_OVER; return -1; }
    int start = c->re->ncode;
    if (parse_seq(c) < 0) return -1;
    int basic = (c->syn->op & ONIG_SYN_OP_ESC_VBAR_ALT) != 0;
    int jumps[1024], nj = 0;
    while (c->p < c->e && ((!basic && *c->p == '|') || (basic && *c->p == '\\' && c->p + 1 < c->e && c->p[1] == '|'))) {
        c->p += basic ? 2 : 1;
        /* SPLIT antes do bloco atual: [SPLIT +3 +(len+5)] bloco [JMP fim] */
        int len = c->re->ncode - start;
        insert_gap(c, start, 3);
        if (c->err) return -1;
        c->re->code[start] = OP_SPLIT;
        c->re->code[start + 1] = 3;
        c->re->code[start + 2] = 3 + len + 2;
        for (int i = 0; i < nj; i++) jumps[i] += 3;
        int j = emit(c, OP_JMP);
        emit(c, 0);
        if (nj < 1024) jumps[nj++] = j;
        start = c->re->ncode;
        if (parse_seq(c) < 0) return -1;
    }
    int end = c->re->ncode;
    for (int i = 0; i < nj; i++) c->re->code[jumps[i] + 1] = end - jumps[i];
    c->depth--;
    return 0;
}
static int parse_options(rcomp *c, OnigOptionType *o) {
    int on = 1;
    for (;;) {
        int ch = peek(c);
        if (ch == 'i') { if (on) *o |= ONIG_OPTION_IGNORECASE; else *o &= ~ONIG_OPTION_IGNORECASE; }
        else if (ch == 'm') { if (on) *o |= ONIG_OPTION_MULTILINE; else *o &= ~ONIG_OPTION_MULTILINE; }
        else if (ch == 'x') { if (on) *o |= ONIG_OPTION_EXTEND; else *o &= ~ONIG_OPTION_EXTEND; }
        else if (ch == 's' && (c->syn->op2 & ONIG_SYN_OP2_OPTION_PERL)) { if (on) *o |= ONIG_OPTION_MULTILINE; else *o &= ~ONIG_OPTION_MULTILINE; }
        else if (ch == 'a' || ch == 'u' || ch == 'd' || ch == 'l') { /* faixa ASCII/Unicode: o motor usa a regra do Ruby */ }
        else if (ch == '-') on = 0;
        else return 0;
        c->p++;
    }
}
static void emit_char(rcomp *c, unsigned cp) {
    if ((c->opt & ONIG_OPTION_IGNORECASE) && fold1(cp) != cp) { emit(c, OP_CHARI); emit(c, (int)fold1(cp)); }
    else if ((c->opt & ONIG_OPTION_IGNORECASE) && uni_alpha(cp)) { emit(c, OP_CHARI); emit(c, (int)fold1(cp)); }
    else { emit(c, OP_CHAR); emit(c, (int)cp); }
}
static void emit_look(rcomp *c, int kind, int s) {
    /* o bloco [s, fim) vira subprograma: [LOOK kind len] bloco [SUCCEED] */
    emit(c, OP_SUCCEED);
    int len = c->re->ncode - s;
    insert_gap(c, s, 3);
    if (c->err) return;
    c->re->code[s] = OP_LOOK;
    c->re->code[s + 1] = kind;
    c->re->code[s + 2] = len;
}
static int parse_group(rcomp *c) {
    /* c->p logo depois do '(' */
    int s = c->re->ncode;
    OnigOptionType saved = c->opt;
    int basic = (c->syn->op & ONIG_SYN_OP_ESC_LPAREN_SUBEXP) != 0;
    int closing_ok;
#define CLOSE() do { \
        if (basic) closing_ok = c->p + 1 < c->e && c->p[0] == '\\' && c->p[1] == ')'; \
        else closing_ok = c->p < c->e && *c->p == ')'; \
        if (!closing_ok) { c->err = ONIGERR_END_PATTERN_WITH_UNMATCHED_PARENTHESIS; return -1; } \
        c->p += basic ? 2 : 1; } while (0)
    if (!basic && peek(c) == '?' && (c->syn->op2 & ONIG_SYN_OP2_QMARK_GROUP_EFFECT)) {
        c->p++;
        int k = peek(c);
        if (k == '#') {
            while (c->p < c->e && *c->p != ')') c->p++;
            if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_IN_GROUP; return -1; }
            c->p++;
            return 1;   /* comentário: não é átomo */
        }
        if (k == ':') { c->p++; if (parse_alt(c) < 0) return -1; CLOSE(); c->opt = saved; return 0; }
        if (k == '=' || k == '!') {
            c->p++;
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            emit_look(c, k == '=' ? LK_AHEAD : LK_NAHEAD, s);
            c->opt = saved;
            return 0;
        }
        if (k == '>') {
            c->p++;
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            emit_look(c, LK_ATOMIC, s);
            c->opt = saved;
            return 0;
        }
        if (k == '~' && (c->syn->op2 & ONIG_SYN_OP2_QMARK_TILDE_ABSENT)) {
            /* operador de ausência (?~x): aproximado por (?:(?!x).)* */
            c->p++;
            int ls = c->re->ncode;
            emit(c, OP_SPLIT); emit(c, 3); emit(c, 0);
            int body = c->re->ncode;
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            emit_look(c, LK_NAHEAD, body);
            emit(c, OP_ANYNL);
            emit(c, OP_JMP); emit(c, ls - (c->re->ncode - 1));
            c->re->code[ls + 2] = c->re->ncode - ls;
            c->opt = saved;
            return 0;
        }
        if (k == '<' && c->p + 1 < c->e && (c->p[1] == '=' || c->p[1] == '!')) {
            int neg = c->p[1] == '!';
            c->p += 2;
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            emit_look(c, neg ? LK_NBEHIND : LK_BEHIND, s);
            c->opt = saved;
            return 0;
        }
        if ((k == '<' || k == '\'' || k == 'P') && (c->syn->op2 & ONIG_SYN_OP2_QMARK_LT_NAMED_GROUP)) {
            if (k == 'P') { c->p++; if (peek(c) != '<') { c->err = ONIGERR_UNDEFINED_GROUP_OPTION; return -1; } }
            int term = peek(c) == '<' ? '>' : '\'';
            c->p++;
            const unsigned char *n = c->p;
            while (c->p < c->e && *c->p != term) {
                if (!(uni_word(*c->p) || *c->p >= 0x80)) { c->err = ONIGERR_INVALID_GROUP_NAME; return -1; }
                c->p++;
            }
            if (c->p >= c->e) { c->err = ONIGERR_INVALID_GROUP_NAME; return -1; }
            int nlen = (int)(c->p - n);
            if (nlen == 0) { c->err = ONIGERR_EMPTY_GROUP_NAME; return -1; }
            if (ascii_digit(*n)) { c->err = ONIGERR_INVALID_GROUP_NAME; return -1; }
            c->p++;
            int g = ++c->re->ngroups;
            add_name(c, n, nlen, g);
            emit(c, OP_SAVE); emit(c, 2 * g);
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            emit(c, OP_SAVE); emit(c, 2 * g + 1);
            c->opt = saved;
            return 0;
        }
        if (k == '(') { c->err = ONIGERR_NOT_SUPPORTED_EXPRESSION; return -1; }   /* condicional */
        /* opções */
        OnigOptionType o = c->opt;
        parse_options(c, &o);
        if (peek(c) == ':') {
            c->p++;
            c->opt = o;
            if (parse_alt(c) < 0) return -1;
            CLOSE();
            c->opt = saved;
            return 0;
        }
        if (peek(c) == ')') {
            /* (?i) vale até o fim do grupo atual: o resto da sequência é compilado com a opção nova */
            c->p++;
            c->opt = o;
            int rs = c->re->ncode;
            if (parse_alt(c) < 0) return -1;
            (void)rs;
            c->opt = saved;
            return 2;   /* o resto do grupo já foi consumido */
        }
        c->err = ONIGERR_UNDEFINED_GROUP_OPTION;
        return -1;
    }
    if (c->only_named) {
        if (parse_alt(c) < 0) return -1;
        CLOSE();
        c->opt = saved;
        return 0;
    }
    int g = ++c->re->ngroups;
    emit(c, OP_SAVE); emit(c, 2 * g);
    if (parse_alt(c) < 0) return -1;
    CLOSE();
    emit(c, OP_SAVE); emit(c, 2 * g + 1);
    c->opt = saved;
    return 0;
#undef CLOSE
}
static int parse_atom(rcomp *c) {
    /* devolve 0 se emitiu um átomo quantificável, 1 se não emitiu nada (comentário), 2 se emitiu âncora */
    unsigned ch = *c->p;
    int basic_paren = (c->syn->op & ONIG_SYN_OP_ESC_LPAREN_SUBEXP) != 0;
    if (ch >= 0x80 && c->utf8) { emit_char(c, next_cp(c)); return 0; }
    c->p++;
    switch (ch) {
    case '.':
        emit(c, (c->opt & ONIG_OPTION_MULTILINE) ? OP_ANYNL : OP_ANY);
        return 0;
    case '^': emit(c, OP_BOL); return 2;
    case '$': emit(c, OP_EOL); return 2;
    case '[': {
        if (!(c->syn->op & ONIG_SYN_OP_BRACKET_CC)) { emit_char(c, ch); return 0; }
        int k = parse_class(c);
        if (k < 0) return -1;
        emit(c, OP_CLASS); emit(c, k);
        return 0;
    }
    case '(':
        if (basic_paren) { emit_char(c, ch); return 0; }
        return parse_group(c);
    case ')':
        if (basic_paren) { emit_char(c, ch); return 0; }
        c->err = ONIGERR_UNMATCHED_CLOSE_PARENTHESIS;
        return -1;
    case '*': case '+': case '?':
        if ((ch == '+' && !(c->syn->op & ONIG_SYN_OP_PLUS_ONE_INF)) || (ch == '?' && !(c->syn->op & ONIG_SYN_OP_QMARK_ZERO_ONE))) {
            emit_char(c, ch);
            return 0;
        }
        c->err = ONIGERR_TARGET_OF_REPEAT_OPERATOR_NOT_SPECIFIED;
        return -1;
    case '{':
        if (c->syn->op & ONIG_SYN_OP_BRACE_INTERVAL) {
            const unsigned char *q = c->p;
            while (q < c->e && (ascii_digit(*q) || *q == ',')) q++;
            if (q < c->e && *q == '}' && q > c->p) { c->err = ONIGERR_TARGET_OF_REPEAT_OPERATOR_NOT_SPECIFIED; return -1; }
        }
        emit_char(c, ch);
        return 0;
    case '\\': {
        if (c->p >= c->e) { c->err = ONIGERR_END_PATTERN_AT_ESCAPE; return -1; }
        unsigned e = next_cp(c), ct;
        int neg;
        if (basic_paren && e == '(') return parse_group(c);
        if (esc_ctype(e, &ct, &neg)) {
            int k = new_class(c);
            if (k < 0) return -1;
            c->re->cls[k].icase = 0;
            cls_add_ct(c, k, ct, 0);
            c->re->cls[k].neg = neg;
            emit(c, OP_CLASS); emit(c, k);
            return 0;
        }
        switch (e) {
        case 'A': emit(c, OP_BOS); return 2;
        case 'z': emit(c, OP_EOS); return 2;
        case 'Z': emit(c, OP_EOSNL); return 2;
        case 'b': emit(c, OP_WB); return 2;
        case 'B': emit(c, OP_NWB); return 2;
        case 'G': emit(c, OP_GPOS); return 2;
        case '<': if (c->syn->op & ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END) { emit(c, OP_WBEG); return 2; } break;
        case '>': if (c->syn->op & ONIG_SYN_OP_ESC_LTGT_WORD_BEGIN_END) { emit(c, OP_WEND); return 2; } break;
        case '`': if (c->syn->op2 & ONIG_SYN_OP2_ESC_GNU_BUF_ANCHOR) { emit(c, OP_BOS); return 2; } break;
        case '\'': if (c->syn->op2 & ONIG_SYN_OP2_ESC_GNU_BUF_ANCHOR) { emit(c, OP_EOS); return 2; } break;
        case 'K': emit(c, OP_KEEP); return 2;
        case 'Q':
            if (c->syn->op2 & ONIG_SYN_OP2_ESC_CAPITAL_Q_QUOTE) {
                while (c->p < c->e) {
                    if (c->p + 1 < c->e && c->p[0] == '\\' && c->p[1] == 'E') { c->p += 2; break; }
                    emit_char(c, next_cp(c));
                }
                return 1;
            }
            break;
        case 'R': {
            /* (?>\r\n|[\n\v\f\r\x85  ]) */
            int s = c->re->ncode;
            int k = new_class(c);
            if (k < 0) return -1;
            cls_add(c, k, '\n', '\r'); cls_add(c, k, 0x85, 0x85); cls_add(c, k, 0x2028, 0x2029);
            emit(c, OP_SPLIT); emit(c, 3); emit(c, 3 + 4 + 2);
            emit(c, OP_CHAR); emit(c, '\r'); emit(c, OP_CHAR); emit(c, '\n');
            emit(c, OP_JMP); emit(c, 4);
            emit(c, OP_CLASS); emit(c, k);
            emit_look(c, LK_ATOMIC, s);
            return 0;
        }
        case 'X': emit(c, OP_ANYNL); return 0;
        case 'p': case 'P': {
            neg = e == 'P';
            if (!parse_prop(c, &ct, &neg)) return -1;
            int k = new_class(c);
            if (k < 0) return -1;
            cls_add_ct(c, k, ct, 0);
            c->re->cls[k].neg = neg;
            emit(c, OP_CLASS); emit(c, k);
            return 0;
        }
        case 'k':
            if ((c->syn->op2 & ONIG_SYN_OP2_ESC_K_NAMED_BACKREF) && (peek(c) == '<' || peek(c) == '\'')) {
                int term = peek(c) == '<' ? '>' : '\'';
                c->p++;
                const unsigned char *n = c->p;
                while (c->p < c->e && *c->p != term) c->p++;
                if (c->p >= c->e) { c->err = ONIGERR_INVALID_BACKREF; return -1; }
                int len = (int)(c->p - n);
                c->p++;
                int sign = 0;
                if (len > 0 && (n[0] == '-' || n[0] == '+')) sign = n[0] == '-' ? -1 : 1;
                if (len > 0 && (ascii_digit(n[0]) || sign)) {
                    long v = 0;
                    for (int i = sign ? 1 : 0; i < len; i++) {
                        if (!ascii_digit(n[i])) { c->err = ONIGERR_INVALID_BACKREF; return -1; }
                        v = v * 10 + (n[i] - '0');
                    }
                    if (sign < 0) v = c->re->ngroups + 1 - v;
                    if (v <= 0 || v > c->re->ngroups) { c->err = ONIGERR_INVALID_BACKREF; return -1; }
                    emit(c, (c->opt & ONIG_OPTION_IGNORECASE) ? OP_BREFI : OP_BREF); emit(c, (int)v);
                    return 0;
                }
                int ni = find_name(c->re, n, len);
                if (ni < 0) { c->err = ONIGERR_UNDEFINED_NAME_REFERENCE; c->errpar = n; c->errparlen = len; return -1; }
                emit(c, OP_BREFN); emit(c, ni); emit(c, (c->opt & ONIG_OPTION_IGNORECASE) ? 1 : 0);
                return 0;
            }
            break;
        case 'g':
            if ((c->syn->op2 & ONIG_SYN_OP2_ESC_G_SUBEXP_CALL) && (peek(c) == '<' || peek(c) == '\'')) {
                c->err = ONIGERR_NOT_SUPPORTED_EXPRESSION;
                return -1;
            }
            break;
        }
        if (e >= '1' && e <= '9' && (c->syn->op & ONIG_SYN_OP_DECIMAL_BACKREF)) {
            const unsigned char *save = c->p;
            long v = (long)(e - '0');
            while (c->p < c->e && ascii_digit(*c->p) && v < 1000) v = v * 10 + (*c->p++ - '0');
            if (v <= c->re->ngroups || v < 10) {
                if (c->only_named) { c->err = ONIGERR_INVALID_BACKREF; return -1; }
                if (v > c->re->ngroups) { c->err = ONIGERR_INVALID_BACKREF; return -1; }
                emit(c, (c->opt & ONIG_OPTION_IGNORECASE) ? OP_BREFI : OP_BREF); emit(c, (int)v);
                return 0;
            }
            c->p = save;   /* número grande: octal */
        }
        unsigned cp;
        escape_char(c, e, &cp);
        if (c->err) return -1;
        emit_char(c, cp);
        return 0;
    }
    default:
        emit_char(c, ch);
        return 0;
    }
    emit_char(c, ch);
    return 0;
}
static void wrap_star(rcomp *c, int s, int greedy) {
    /* L: SPLIT body, out ; body: NSTART k ; x ; NEND k skip ; JMP L ; out: */
    int k = c->re->nnull++;
    int len = c->re->ncode - s;
    insert_gap(c, s, 5);
    if (c->err) return;
    int *code = c->re->code;
    code[s] = OP_SPLIT;
    code[s + 3] = OP_NSTART; code[s + 4] = k;
    emit(c, OP_NEND); emit(c, k); emit(c, 2);
    int j = emit(c, OP_JMP); emit(c, s - j);
    code = c->re->code;
    int out = c->re->ncode;
    if (greedy) { code[s + 1] = 3; code[s + 2] = out - s; }
    else { code[s + 1] = out - s; code[s + 2] = 3; }
    (void)len;
}
static void wrap_opt(rcomp *c, int s, int greedy) {
    insert_gap(c, s, 3);
    if (c->err) return;
    int out = c->re->ncode;
    c->re->code[s] = OP_SPLIT;
    if (greedy) { c->re->code[s + 1] = 3; c->re->code[s + 2] = out - s; }
    else { c->re->code[s + 1] = out - s; c->re->code[s + 2] = 3; }
}
static int parse_atom_and_quant(rcomp *c) {
    int s = c->re->ncode;
    int r = parse_atom(c);
    if (r < 0) return -1;
    if (r == 1) return 0;
    for (;;) {
        skip_ext(c);
        if (c->p >= c->e) return 0;
        int ch = *c->p;
        int basic_brace = (c->syn->op & ONIG_SYN_OP_ESC_BRACE_INTERVAL) != 0;
        long lo = -1, hi = -1;
        int interval = 0;
        if (ch == '*' && (c->syn->op & ONIG_SYN_OP_ASTERISK_ZERO_INF)) { lo = 0; hi = -1; c->p++; }
        else if (ch == '+' && (c->syn->op & ONIG_SYN_OP_PLUS_ONE_INF)) { lo = 1; hi = -1; c->p++; }
        else if (ch == '?' && (c->syn->op & ONIG_SYN_OP_QMARK_ZERO_ONE)) { lo = 0; hi = 1; c->p++; }
        else if (ch == '\\' && c->p + 1 < c->e && c->p[1] == '+' && (c->syn->op & ONIG_SYN_OP_ESC_PLUS_ONE_INF)) { lo = 1; hi = -1; c->p += 2; }
        else if (ch == '\\' && c->p + 1 < c->e && c->p[1] == '?' && (c->syn->op & ONIG_SYN_OP_ESC_QMARK_ZERO_ONE)) { lo = 0; hi = 1; c->p += 2; }
        else if ((!basic_brace && ch == '{' && (c->syn->op & ONIG_SYN_OP_BRACE_INTERVAL)) ||
                 (basic_brace && ch == '\\' && c->p + 1 < c->e && c->p[1] == '{')) {
            const unsigned char *q = c->p + (basic_brace ? 2 : 1);
            long a = -1, b = -1;
            int comma = 0;
            if (q < c->e && ascii_digit(*q)) { a = 0; while (q < c->e && ascii_digit(*q)) { a = a * 10 + (*q++ - '0'); if (a > 100000) { c->err = ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE; return -1; } } }
            if (q < c->e && *q == ',') { comma = 1; q++; if (q < c->e && ascii_digit(*q)) { b = 0; while (q < c->e && ascii_digit(*q)) { b = b * 10 + (*q++ - '0'); if (b > 100000) { c->err = ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE; return -1; } } } }
            int closed = basic_brace ? (q + 1 < c->e && q[0] == '\\' && q[1] == '}') : (q < c->e && *q == '}');
            if (!closed || (a < 0 && b < 0) || (a < 0 && !(c->syn->behavior & ONIG_SYN_ALLOW_INTERVAL_LOW_ABBREV))) {
                if (c->syn->behavior & ONIG_SYN_ALLOW_INVALID_INTERVAL) return 0;   /* '{' literal: fica para o próximo átomo */
                c->err = ONIGERR_INVALID_REPEAT_RANGE_PATTERN;
                return -1;
            }
            c->p = q + (basic_brace ? 2 : 1);
            lo = a < 0 ? 0 : a;
            hi = comma ? b : lo;
            if (hi >= 0 && hi < lo) { c->err = ONIGERR_UPPER_SMALLER_THAN_LOWER_IN_REPEAT_RANGE; return -1; }
            interval = 1;
        } else return 0;
        if (r == 2 && !(c->syn->behavior & ONIG_SYN_CONTEXT_INDEP_REPEAT_OPS)) { c->err = ONIGERR_TARGET_OF_REPEAT_OPERATOR_NOT_SPECIFIED; return -1; }
        int greedy = 1, possessive = 0;
        if (c->p < c->e && *c->p == '?' && (c->syn->op & ONIG_SYN_OP_QMARK_NON_GREEDY) &&
            !(interval && lo == hi && (c->syn->behavior & ONIG_SYN_FIXED_INTERVAL_IS_GREEDY_ONLY))) { greedy = 0; c->p++; }
        else if (c->p < c->e && *c->p == '+' && ((!interval && (c->syn->op2 & ONIG_SYN_OP2_PLUS_POSSESSIVE_REPEAT)) ||
                                                 (interval && (c->syn->op2 & ONIG_SYN_OP2_PLUS_POSSESSIVE_INTERVAL)))) { possessive = 1; c->p++; }
        int e = c->re->ncode;
        int blen = e - s;
        /* monta: lo cópias obrigatórias + (hi-lo) opcionais aninhadas ou um laço */
        if (lo == 1 && hi == -1) {
            /* x+ = x x* */
            copy_block(c, s, e);
            wrap_star(c, e, greedy);
        } else if (lo == 0 && hi == -1) {
            wrap_star(c, s, greedy);
        } else if (lo == 0 && hi == 1) {
            wrap_opt(c, s, greedy);
        } else {
            if ((long)blen * (hi < 0 ? lo + 1 : hi) > (1L << 22)) { c->err = ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE; return -1; }
            int *blk = malloc(sizeof(int) * (size_t)(blen ? blen : 1));
            if (!blk) { c->err = ONIGERR_MEMORY; return -1; }
            memcpy(blk, c->re->code + s, sizeof(int) * (size_t)blen);
            c->re->ncode = s;
            for (long i = 0; i < lo; i++) for (int j = 0; j < blen; j++) emit(c, blk[j]);
            if (hi < 0) {
                int ls = c->re->ncode;
                for (int j = 0; j < blen; j++) emit(c, blk[j]);
                wrap_star(c, ls, greedy);
            } else {
                /* (x(x(x)?)?)? */
                int starts[hi - lo > 0 ? hi - lo : 1];
                long nopt = hi - lo;
                for (long i = 0; i < nopt; i++) {
                    starts[i] = c->re->ncode;
                    emit(c, OP_SPLIT); emit(c, 3); emit(c, 0);
                    for (int j = 0; j < blen; j++) emit(c, blk[j]);
                }
                int out = c->re->ncode;
                for (long i = 0; i < nopt && !c->err; i++) {
                    int sp = starts[i];
                    if (greedy) { c->re->code[sp + 1] = 3; c->re->code[sp + 2] = out - sp; }
                    else { c->re->code[sp + 1] = out - sp; c->re->code[sp + 2] = 3; }
                }
            }
            free(blk);
        }
        if (possessive) emit_look(c, LK_ATOMIC, s);
        if (c->err) return -1;
        r = 0;
    }
}
static int has_named_group(const unsigned char *p, const unsigned char *e) {
    int incls = 0;
    for (; p < e; p++) {
        if (*p == '\\') { p++; continue; }
        if (incls) { if (*p == ']') incls--; else if (*p == '[') incls++; continue; }
        if (*p == '[') { incls = 1; continue; }
        if (*p == '(' && p + 2 < e && p[1] == '?') {
            if (p[2] == '\'' ) return 1;
            if (p[2] == '<' && p + 3 < e && p[3] != '=' && p[3] != '!') return 1;
            if (p[2] == 'P' && p + 3 < e && p[3] == '<') return 1;
        }
    }
    return 0;
}
static void reg_free_body(regex_t *re) {
    if (!re) return;
    free(re->code);
    for (int i = 0; i < re->ncls; i++) { free(re->cls[i].r); free(re->cls[i].subs); }
    free(re->cls);
    for (int i = 0; i < re->nnames; i++) { free(re->names[i].name); free(re->names[i].grp); }
    free(re->names);
    memset(re, 0, sizeof *re);
}
static int reg_compile(regex_t *re, const unsigned char *p, const unsigned char *e, OnigOptionType opt, OnigEncoding enc,
                       const OnigSyntaxType *syn, OnigErrorInfo *ei) {
    memset(re, 0, sizeof *re);
    re->options = opt | syn->options;
    re->enc = enc ? enc : &OnigEncodingUTF_8;
    re->syntax = syn;
    re->case_fold_flag = OnigDefaultCaseFoldFlag;
    re->first_byte = -1;
    rcomp c;
    memset(&c, 0, sizeof c);
    c.re = re;
    c.p = c.start = p;
    c.e = e;
    c.utf8 = re->enc == &OnigEncodingUTF_8 || (re->enc->flags & ONIGENC_FLAG_UNICODE) || (re->enc->min_enc_len == 1 && re->enc->max_enc_len > 1);
    c.opt = re->options;
    c.syn = syn;
    if (syn == &OnigSyntaxASIS) {
        emit(&c, OP_SAVE); emit(&c, 0);
        while (c.p < c.e) emit_char(&c, next_cp(&c));
        emit(&c, OP_SAVE); emit(&c, 1);
        emit(&c, OP_MATCH);
        return c.err;
    }
    c.only_named = (syn->behavior & ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP) && !(opt & ONIG_OPTION_CAPTURE_GROUP) && has_named_group(p, e);
    if (opt & ONIG_OPTION_DONT_CAPTURE_GROUP) c.only_named = 1;
    emit(&c, OP_SAVE); emit(&c, 0);
    if (parse_alt(&c) == 0 && !c.err && c.p < c.e) {
        if (*c.p == ')' && !(syn->behavior & ONIG_SYN_ALLOW_UNMATCHED_CLOSE_SUBEXP)) c.err = ONIGERR_UNMATCHED_CLOSE_PARENTHESIS;
        else if (*c.p == ')') {
            /* ')' solto permitido: literal e segue */
            while (c.p < c.e && !c.err) { c.p++; emit_char(&c, ')'); if (parse_alt(&c) < 0) break; }
        } else c.err = ONIGERR_UNMATCHED_CLOSE_PARENTHESIS;
    }
    if (!c.err) {
        emit(&c, OP_SAVE); emit(&c, 1);
        emit(&c, OP_MATCH);
    }
    if (c.err) {
        if (ei) { ei->enc = re->enc; ei->par = (OnigUChar *)c.errpar; ei->par_end = (OnigUChar *)(c.errpar ? c.errpar + c.errparlen : NULL); }
        reg_free_body(re);
        return c.err;
    }
    /* dicas de busca */
    if (re->code[2] == OP_BOS) re->anchor_bos = 1;
    if (re->code[2] == OP_CHAR && re->code[3] < 0x80) re->first_byte = re->code[3];
    return 0;
}

/* ------------------------------------------------------------------ máquina de casamento */
typedef struct { int kind; int pc; long pos; } bt_ent;   /* kind 0: ramo; kind >= 1: restaura o slot kind-1 com pos */
typedef struct {
    const regex_t *re;
    const unsigned char *s, *e;
    long len, gpos;
    long *slots;
    int nslots;
    bt_ent *st;
    size_t sp, cap;
    int utf8;
    OnigOptionType opt;
    int err;
} rmatch;
static int push(rmatch *m, int kind, int pc, long pos) {
    if (m->sp >= m->cap) {
        size_t n = m->cap ? m->cap * 2 : 256;
        if (match_stack_limit && n > match_stack_limit) n = match_stack_limit;
        if (n <= m->sp) { m->err = ONIGERR_MATCH_STACK_LIMIT_OVER; return 0; }
        bt_ent *x = realloc(m->st, sizeof(bt_ent) * n);
        if (!x) { m->err = ONIGERR_MEMORY; return 0; }
        m->st = x;
        m->cap = n;
    }
    m->st[m->sp].kind = kind;
    m->st[m->sp].pc = pc;
    m->st[m->sp].pos = pos;
    m->sp++;
    return 1;
}
static inline unsigned get_cp(rmatch *m, long pos, int *l) {
    const unsigned char *p = m->s + pos;
    if (m->utf8 && *p >= 0x80) {
        unsigned cp = rb13_utf8_decode(p, m->e, l);
        if (*l > 0) return cp;
    }
    *l = 1;
    return *p;
}
static long prev_pos(rmatch *m, long pos) {
    if (pos <= 0) return -1;
    pos--;
    if (m->utf8) {
        long lim = pos - 3 < 0 ? 0 : pos - 3;
        while (pos > lim && (m->s[pos] & 0xC0) == 0x80) pos--;
    }
    return pos;
}
static int is_word_at(rmatch *m, long pos) {
    if (pos < 0 || pos >= m->len) return 0;
    int l;
    return uni_word(get_cp(m, pos, &l));
}
static int word_before(rmatch *m, long pos) { long p = prev_pos(m, pos); return p >= 0 && is_word_at(m, p); }
/* corta a pilha até base: descarta ramos; restaura capturas se undo, senão as mantém para um retrocesso posterior */
static void cut(rmatch *m, size_t base, int undo) {
    if (undo) {
        while (m->sp > base) {
            bt_ent *x = &m->st[--m->sp];
            if (x->kind) m->slots[x->kind - 1] = x->pos;
        }
        return;
    }
    size_t w = base;
    for (size_t r = base; r < m->sp; r++) if (m->st[r].kind) m->st[w++] = m->st[r];
    m->sp = w;
}
static int set_slot(rmatch *m, int k, long v) {
    if (!push(m, k + 1, 0, m->slots[k])) return 0;
    m->slots[k] = v;
    return 1;
}
static long vm_run(rmatch *m, int pc, long pos, long must_end) {
    const int *code = m->re->code;
    size_t base = m->sp;
    for (;;) {
        int l;
        unsigned cp;
        switch (code[pc]) {
        case OP_MATCH:
        case OP_SUCCEED:
            if (must_end >= 0 && pos != must_end) goto fail;
            return pos;
        case OP_CHAR:
            if (pos >= m->len) goto fail;
            cp = get_cp(m, pos, &l);
            if (cp != (unsigned)code[pc + 1]) goto fail;
            pos += l; pc += 2;
            continue;
        case OP_CHARI:
            if (pos >= m->len) goto fail;
            cp = get_cp(m, pos, &l);
            if (fold1(cp) != (unsigned)code[pc + 1]) goto fail;
            pos += l; pc += 2;
            continue;
        case OP_ANY:
            if (pos >= m->len || m->s[pos] == '\n') goto fail;
            get_cp(m, pos, &l);
            pos += l; pc += 1;
            continue;
        case OP_ANYNL:
            if (pos >= m->len) goto fail;
            get_cp(m, pos, &l);
            pos += l; pc += 1;
            continue;
        case OP_CLASS:
            if (pos >= m->len) goto fail;
            cp = get_cp(m, pos, &l);
            if (!cls_match(m->re, code[pc + 1], cp)) goto fail;
            pos += l; pc += 2;
            continue;
        case OP_SPLIT:
            if (!push(m, 0, pc + code[pc + 2], pos)) return -2;
            pc += code[pc + 1];
            continue;
        case OP_JMP:
            pc += code[pc + 1];
            continue;
        case OP_SAVE:
            if (!set_slot(m, code[pc + 1], pos)) return -2;
            pc += 2;
            continue;
        case OP_NSTART:
            if (!set_slot(m, 2 * (m->re->ngroups + 1) + code[pc + 1], pos)) return -2;
            pc += 2;
            continue;
        case OP_NEND:
            if (m->slots[2 * (m->re->ngroups + 1) + code[pc + 1]] == pos) pc += 3 + code[pc + 2];   /* volta vazia: sai do laço */
            else pc += 3;
            continue;
        case OP_KEEP:
            if (!set_slot(m, 0, pos)) return -2;
            pc += 1;
            continue;
        case OP_BOL:
            if (pos == 0 ? (m->opt & ONIG_OPTION_NOTBOL) : m->s[pos - 1] != '\n') goto fail;
            pc++;
            continue;
        case OP_EOL:
            if (pos == m->len ? (m->opt & ONIG_OPTION_NOTEOL) != 0 : m->s[pos] != '\n') goto fail;
            pc++;
            continue;
        case OP_BOS:
            if (pos != 0 || (m->opt & ONIG_OPTION_NOTBOS)) goto fail;
            pc++;
            continue;
        case OP_EOS:
            if (pos != m->len || (m->opt & ONIG_OPTION_NOTEOS)) goto fail;
            pc++;
            continue;
        case OP_EOSNL:
            if (!(pos == m->len || (pos == m->len - 1 && m->s[pos] == '\n'))) goto fail;
            pc++;
            continue;
        case OP_WB:
            if (word_before(m, pos) == is_word_at(m, pos)) goto fail;
            pc++;
            continue;
        case OP_NWB:
            if (word_before(m, pos) != is_word_at(m, pos)) goto fail;
            pc++;
            continue;
        case OP_WBEG:
            if (word_before(m, pos) || !is_word_at(m, pos)) goto fail;
            pc++;
            continue;
        case OP_WEND:
            if (!word_before(m, pos) || is_word_at(m, pos)) goto fail;
            pc++;
            continue;
        case OP_GPOS:
            if (pos != m->gpos) goto fail;
            pc++;
            continue;
        case OP_BREF: case OP_BREFI: case OP_BREFN: {
            int g, icase;
            long b = -1, e = -1;
            if (code[pc] == OP_BREFN) {
                const rname *n = &m->re->names[code[pc + 1]];
                icase = code[pc + 2];
                for (int i = n->ngrp - 1; i >= 0; i--) {
                    g = n->grp[i];
                    if (m->slots[2 * g] >= 0 && m->slots[2 * g + 1] >= 0) { b = m->slots[2 * g]; e = m->slots[2 * g + 1]; break; }
                }
            } else {
                g = code[pc + 1];
                icase = code[pc] == OP_BREFI;
                b = m->slots[2 * g];
                e = m->slots[2 * g + 1];
            }
            if (b < 0 || e < 0) goto fail;
            long n = e - b;
            if (!icase) {
                if (pos + n > m->len || memcmp(m->s + b, m->s + pos, (size_t)n)) goto fail;
                pos += n;
            } else {
                long i = b, j = pos;
                while (i < e) {
                    if (j >= m->len) goto fail;
                    int l1, l2;
                    unsigned a = get_cp(m, i, &l1), bb = get_cp(m, j, &l2);
                    if (fold1(a) != fold1(bb)) goto fail;
                    i += l1; j += l2;
                }
                pos = j;
            }
            pc += code[pc] == OP_BREFN ? 3 : 2;
            continue;
        }
        case OP_LOOK: {
            int kind = code[pc + 1], len = code[pc + 2];
            int sub = pc + 3;
            size_t b0 = m->sp;
            long r;
            if (kind == LK_BEHIND || kind == LK_NBEHIND) {
                int fl = fixed_len((regex_t *)m->re, sub, sub + len - 1);
                r = -1;
                if (fl >= 0) {
                    long st = pos;
                    for (int i = 0; i < fl && st >= 0; i++) st = prev_pos(m, st);
                    if (st >= 0) r = vm_run(m, sub, st, pos);
                } else {
                    for (long st = pos; st >= 0; st = prev_pos(m, st)) {
                        r = vm_run(m, sub, st, pos);
                        if (r != -1) break;
                        if (st == 0) break;
                    }
                }
            } else r = vm_run(m, sub, pos, -1);
            if (r == -2) return -2;
            int ok = r >= 0;
            if (kind == LK_NAHEAD || kind == LK_NBEHIND) {
                if (ok) { cut(m, b0, 1); goto fail; }
            } else {
                if (!ok) goto fail;
                cut(m, b0, 0);
                if (kind == LK_ATOMIC) pos = r;
            }
            pc = sub + len;
            continue;
        }
        case OP_FAIL:
        default:
            goto fail;
        }
    fail:
        for (;;) {
            if (m->sp <= base) return -1;
            bt_ent *x = &m->st[--m->sp];
            if (x->kind) { m->slots[x->kind - 1] = x->pos; continue; }
            pc = x->pc;
            pos = x->pos;
            break;
        }
    }
}
static int enc_is_utf8(OnigEncoding enc) { return enc == &OnigEncodingUTF_8 || (enc && enc->ruby_encoding_index == ENCI_UTF8) || (enc && enc->ruby_encoding_index == ENCI_UTF8MAC); }
/* tenta em at; devolve o fim ou -1; preenche slots */
static long try_at(rmatch *m, long at) {
    for (int i = 0; i < m->nslots; i++) m->slots[i] = -1;
    m->sp = 0;
    long r = vm_run(m, 0, at, -1);
    if (r == -2) return -2;
    return r;
}
static int rmatch_init(rmatch *m, const regex_t *re, const unsigned char *s, const unsigned char *e, OnigOptionType opt) {
    memset(m, 0, sizeof *m);
    m->re = re;
    m->s = s;
    m->e = e;
    m->len = (long)(e - s);
    m->nslots = 2 * (re->ngroups + 1) + re->nnull;
    m->slots = malloc(sizeof(long) * (size_t)(m->nslots ? m->nslots : 1));
    m->utf8 = enc_is_utf8(re->enc);
    m->opt = opt | (re->options & (ONIG_OPTION_NOTBOL | ONIG_OPTION_NOTEOL));
    return m->slots != NULL;
}
static void rmatch_done(rmatch *m) { free(m->slots); free(m->st); }
static void fill_region(rmatch *m, OnigRegion *rg);
/* busca de start a range (range < start: para trás). Devolve a posição ou ONIG_MISMATCH. */
static long reg_search(const regex_t *re, const unsigned char *s, const unsigned char *e, long start, long range,
                       OnigRegion *rg, OnigOptionType opt) {
    rmatch m;
    if (!rmatch_init(&m, re, s, e, opt)) return ONIGERR_MEMORY;
    long len = m.len, found = ONIG_MISMATCH;
    m.gpos = start;
    if (range >= start) {
        if (range > len) range = len;
        for (long at = start; at <= range;) {
            if (re->anchor_bos && at > 0) break;
            if (re->first_byte >= 0) {
                const unsigned char *q = memchr(s + at, re->first_byte, (size_t)(len - at));
                if (!q) break;
                at = (long)(q - s);
                if (at > range) break;
            }
            long r = try_at(&m, at);
            if (r == -2) { found = m.err ? m.err : ONIGERR_MEMORY; break; }
            if (r >= 0) {
                if ((opt & ONIG_OPTION_FIND_NOT_EMPTY) && r == at) goto next;
                found = at;
                break;
            }
        next:
            if (at >= len) break;
            if (m.utf8) { int l; get_cp(&m, at, &l); at += l; } else at++;
        }
    } else {
        for (long at = start; at >= range && at >= 0;) {
            if (re->anchor_bos && at > 0) { at = 0; if (at < range) break; }
            long r = try_at(&m, at);
            if (r == -2) { found = m.err ? m.err : ONIGERR_MEMORY; break; }
            if (r >= 0) { found = at; break; }
            if (at == 0) break;
            at = prev_pos(&m, at);
        }
    }
    if (found >= 0 && rg) fill_region(&m, rg);
    rmatch_done(&m);
    return found;
}

/* ------------------------------------------------------------------ OnigRegion */
OnigRegion *onig_region_new(void) {
    OnigRegion *r = calloc(1, sizeof *r);
    return r;
}
void onig_region_init(OnigRegion *r) { memset(r, 0, sizeof *r); }
int onig_region_resize(OnigRegion *r, int n) {
    if (n <= 0) n = 1;
    if (r->allocated < n) {
        OnigPosition *b = realloc(r->beg, sizeof(OnigPosition) * (size_t)n);
        if (!b) return ONIGERR_MEMORY;
        r->beg = b;
        OnigPosition *e = realloc(r->end, sizeof(OnigPosition) * (size_t)n);
        if (!e) return ONIGERR_MEMORY;
        r->end = e;
        r->allocated = n;
    }
    r->num_regs = n;
    return 0;
}
void onig_region_clear(OnigRegion *r) {
    for (int i = 0; i < r->num_regs; i++) r->beg[i] = r->end[i] = ONIG_MISMATCH;
}
void onig_region_free(OnigRegion *r, int free_self) {
    if (!r) return;
    free(r->beg);
    free(r->end);
    r->beg = r->end = NULL;
    r->allocated = r->num_regs = 0;
    if (free_self) free(r);
}
void onig_region_copy(OnigRegion *to, const OnigRegion *from) {
    if (to == from) return;
    onig_region_resize(to, from->num_regs);
    for (int i = 0; i < from->num_regs; i++) { to->beg[i] = from->beg[i]; to->end[i] = from->end[i]; }
    to->num_regs = from->num_regs;
}
int onig_region_set(OnigRegion *r, int at, int beg, int end) {
    if (at < 0) return ONIGERR_INVALID_ARGUMENT;
    if (at >= r->allocated) {
        int n = r->num_regs;
        if (onig_region_resize(r, at + 1)) return ONIGERR_MEMORY;
        for (int i = n; i < at; i++) r->beg[i] = r->end[i] = ONIG_MISMATCH;
    }
    if (at >= r->num_regs) r->num_regs = at + 1;
    r->beg[at] = beg;
    r->end[at] = end;
    return 0;
}
static void fill_region(rmatch *m, OnigRegion *rg) {
    int n = m->re->ngroups + 1;
    onig_region_resize(rg, n);
    for (int i = 0; i < n; i++) {
        long b = m->slots[2 * i], e = m->slots[2 * i + 1];
        if (b < 0 || e < 0) b = e = ONIG_MISMATCH;
        rg->beg[i] = b;
        rg->end[i] = e;
    }
}
void rb13_region_free(struct re_registers *r) { onig_region_free(r, 1); }

/* ------------------------------------------------------------------ API onig_* */
int onig_initialize(OnigEncoding encs[], int n) { (void)encs; (void)n; return ONIG_NORMAL; }
int onig_init(void) { return ONIG_NORMAL; }
int onig_end(void) { return ONIG_NORMAL; }
int onig_new_without_alloc(regex_t *reg, const OnigUChar *pattern, const OnigUChar *pattern_end, OnigOptionType option,
                           OnigEncoding enc, const OnigSyntaxType *syntax, OnigErrorInfo *einfo) {
    if (!reg || !pattern || pattern_end < pattern) return ONIGERR_INVALID_ARGUMENT;
    return reg_compile(reg, pattern, pattern_end, option, enc, syntax ? syntax : OnigDefaultSyntax, einfo);
}
int onig_reg_init(regex_t *reg, OnigOptionType option, OnigCaseFoldType case_fold_flag, OnigEncoding enc, const OnigSyntaxType *syntax) {
    if (!reg) return ONIGERR_INVALID_ARGUMENT;
    memset(reg, 0, sizeof *reg);
    reg->options = option | (syntax ? syntax->options : 0);
    reg->case_fold_flag = case_fold_flag;
    reg->enc = enc;
    reg->syntax = syntax ? syntax : OnigDefaultSyntax;
    reg->first_byte = -1;
    return ONIG_NORMAL;
}
int onig_new(regex_t **reg, const OnigUChar *pattern, const OnigUChar *pattern_end, OnigOptionType option, OnigEncoding enc,
             const OnigSyntaxType *syntax, OnigErrorInfo *einfo) {
    if (!reg) return ONIGERR_INVALID_ARGUMENT;
    *reg = calloc(1, sizeof(regex_t));
    if (!*reg) return ONIGERR_MEMORY;
    int r = onig_new_without_alloc(*reg, pattern, pattern_end, option, enc, syntax, einfo);
    if (r) { free(*reg); *reg = NULL; }
    return r;
}
void onig_free_body(regex_t *reg) { reg_free_body(reg); }
void onig_free(regex_t *reg) { if (reg) { reg_free_body(reg); free(reg); } }
void rb13_reg_free(struct re_pattern_buffer *re) { onig_free(re); }
OnigPosition onig_search_gpos(regex_t *reg, const OnigUChar *str, const OnigUChar *end, const OnigUChar *global_pos,
                              const OnigUChar *start, const OnigUChar *range, OnigRegion *region, OnigOptionType option) {
    if (!reg || !reg->code || !str || start < str || start > end) return ONIG_MISMATCH;
    rmatch m;
    (void)m;
    long r = reg_search(reg, str, end, (long)(start - str), (long)(range - str), region, option);
    (void)global_pos;
    return r;
}
OnigPosition onig_search(regex_t *reg, const OnigUChar *str, const OnigUChar *end, const OnigUChar *start,
                         const OnigUChar *range, OnigRegion *region, OnigOptionType option) {
    return onig_search_gpos(reg, str, end, start, start, range, region, option);
}
OnigPosition onig_match(regex_t *reg, const OnigUChar *str, const OnigUChar *end, const OnigUChar *at, OnigRegion *region,
                        OnigOptionType option) {
    if (!reg || !reg->code || at < str || at > end) return ONIG_MISMATCH;
    rmatch m;
    if (!rmatch_init(&m, reg, str, end, option)) return ONIGERR_MEMORY;
    m.gpos = (long)(at - str);
    long r = try_at(&m, (long)(at - str));
    long out;
    if (r == -2) out = m.err ? m.err : ONIGERR_MEMORY;
    else if (r < 0) out = ONIG_MISMATCH;
    else {
        if (region) fill_region(&m, region);
        out = r - (long)(at - str);
    }
    rmatch_done(&m);
    return out;
}
OnigPosition onig_scan(regex_t *reg, const OnigUChar *str, const OnigUChar *end, OnigRegion *region, OnigOptionType option,
                       int (*scan_callback)(OnigPosition, OnigPosition, OnigRegion *, void *), void *callback_arg) {
    OnigPosition n = 0;
    const OnigUChar *start = str;
    OnigRegion local;
    int own = !region;
    if (own) { onig_region_init(&local); region = &local; }
    for (;;) {
        OnigPosition r = onig_search(reg, str, end, start, end, region, option);
        if (r < 0) { if (own) onig_region_free(&local, 0); return r == ONIG_MISMATCH ? n : r; }
        int rr = scan_callback(n, r, region, callback_arg);
        n++;
        if (rr) { if (own) onig_region_free(&local, 0); return rr; }
        if (region->end[0] == start - str) {
            if (start >= end) break;
            start += enc_is_utf8(reg->enc) ? rb13_mbclen((const char *)start, (const char *)end, rb_utf8_encoding()) : 1;
        } else start = str + region->end[0];
        if (start > end) break;
    }
    if (own) onig_region_free(&local, 0);
    return n;
}
int onig_number_of_captures(const regex_t *reg) { return reg ? reg->ngroups : 0; }
int onig_number_of_names(const regex_t *reg) { return reg ? reg->nnames : 0; }
int onig_number_of_capture_histories(const regex_t *reg) { (void)reg; return 0; }   /* sem histórico de capturas */
int onig_noname_group_capture_is_active(const regex_t *reg) {
    if (!reg) return 0;
    if (reg->options & ONIG_OPTION_DONT_CAPTURE_GROUP) return 0;
    if (reg->nnames > 0 && (reg->syntax->behavior & ONIG_SYN_CAPTURE_ONLY_NAMED_GROUP) && !(reg->options & ONIG_OPTION_CAPTURE_GROUP)) return 0;
    return 1;
}
int onig_name_to_group_numbers(const regex_t *reg, const OnigUChar *name, const OnigUChar *name_end, int **nums) {
    int i = find_name((regex_t *)reg, name, (int)(name_end - name));
    if (i < 0) return ONIGERR_UNDEFINED_NAME_REFERENCE;
    *nums = reg->names[i].grp;
    return reg->names[i].ngrp;
}
int onig_name_to_backref_number(const regex_t *reg, const OnigUChar *name, const OnigUChar *name_end, const OnigRegion *region) {
    int *nums;
    int n = onig_name_to_group_numbers(reg, name, name_end, &nums);
    if (n < 0) return n;
    if (n == 0) return ONIGERR_INVALID_ARGUMENT;
    if (n == 1 || !region) return nums[n - 1];
    for (int i = n - 1; i >= 0; i--)
        if (nums[i] < region->num_regs && region->beg[nums[i]] != ONIG_MISMATCH) return nums[i];
    return nums[n - 1];
}
int onig_foreach_name(regex_t *reg, int (*func)(const OnigUChar *, const OnigUChar *, int, int *, regex_t *, void *), void *arg) {
    for (int i = 0; i < reg->nnames; i++) {
        int r = func((const OnigUChar *)reg->names[i].name, (const OnigUChar *)reg->names[i].name + reg->names[i].len,
                     reg->names[i].ngrp, reg->names[i].grp, reg, arg);
        if (r) return r;
    }
    return 0;
}
OnigEncoding onig_get_encoding(const regex_t *reg) { return reg->enc; }
OnigOptionType onig_get_options(const regex_t *reg) { return reg->options; }
OnigCaseFoldType onig_get_case_fold_flag(const regex_t *reg) { return reg->case_fold_flag; }
const OnigSyntaxType *onig_get_syntax(const regex_t *reg) { return reg->syntax; }
OnigCaseFoldType onig_get_default_case_fold_flag(void) { return OnigDefaultCaseFoldFlag; }
int onig_set_default_case_fold_flag(OnigCaseFoldType f) { OnigDefaultCaseFoldFlag = f; return 0; }
int onig_set_default_syntax(const OnigSyntaxType *syntax) {
    OnigDefaultSyntax = syntax ? syntax : &OnigSyntaxRuby;
    return 0;
}
void onig_copy_syntax(OnigSyntaxType *to, const OnigSyntaxType *from) { *to = *from; }
unsigned int onig_get_syntax_op(const OnigSyntaxType *s) { return s->op; }
unsigned int onig_get_syntax_op2(const OnigSyntaxType *s) { return s->op2; }
unsigned int onig_get_syntax_behavior(const OnigSyntaxType *s) { return s->behavior; }
OnigOptionType onig_get_syntax_options(const OnigSyntaxType *s) { return s->options; }
void onig_set_syntax_op(OnigSyntaxType *s, unsigned int op) { s->op = op; }
void onig_set_syntax_op2(OnigSyntaxType *s, unsigned int op2) { s->op2 = op2; }
void onig_set_syntax_behavior(OnigSyntaxType *s, unsigned int b) { s->behavior = b; }
void onig_set_syntax_options(OnigSyntaxType *s, OnigOptionType o) { s->options = o; }
int onig_set_meta_char(OnigSyntaxType *s, unsigned int what, OnigCodePoint code) {
    switch (what) {
    case ONIG_META_CHAR_ESCAPE: s->meta_char_table.esc = code; break;
    case ONIG_META_CHAR_ANYCHAR: s->meta_char_table.anychar = code; break;
    case ONIG_META_CHAR_ANYTIME: s->meta_char_table.anytime = code; break;
    case ONIG_META_CHAR_ZERO_OR_ONE_TIME: s->meta_char_table.zero_or_one_time = code; break;
    case ONIG_META_CHAR_ONE_OR_MORE_TIME: s->meta_char_table.one_or_more_time = code; break;
    case ONIG_META_CHAR_ANYCHAR_ANYTIME: s->meta_char_table.anychar_anytime = code; break;
    default: return ONIGERR_INVALID_ARGUMENT;
    }
    return 0;
}
void onig_copy_encoding(OnigEncodingType *to, OnigEncoding from) { *to = *from; }
unsigned int onig_get_match_stack_limit_size(void) { return match_stack_limit; }
int onig_set_match_stack_limit_size(unsigned int size) { match_stack_limit = size; return 0; }
unsigned int onig_get_parse_depth_limit(void) { return parse_depth_limit; }
int onig_set_parse_depth_limit(unsigned int depth) { parse_depth_limit = depth ? depth : 4096; return 0; }
void onig_null_warn(const char *s) { (void)s; }
void onig_set_warn_func(void (*f)(const char *)) { warn_func = f; }
void onig_set_verb_warn_func(void (*f)(const char *)) { verb_warn_func = f; }
static const char *err_msg(long code) {
    switch (code) {
    case ONIG_MISMATCH: return "mismatch";
    case ONIGERR_MEMORY: return "fail to memory allocation";
    case ONIGERR_MATCH_STACK_LIMIT_OVER: return "match-stack limit over";
    case ONIGERR_PARSE_DEPTH_LIMIT_OVER: return "parse depth limit over";
    case ONIGERR_INVALID_ARGUMENT: return "invalid argument";
    case ONIGERR_END_PATTERN_AT_LEFT_BRACE: return "end pattern at left brace";
    case ONIGERR_END_PATTERN_AT_LEFT_BRACKET: return "end pattern at left bracket";
    case ONIGERR_EMPTY_CHAR_CLASS: return "empty char-class";
    case ONIGERR_PREMATURE_END_OF_CHAR_CLASS: return "premature end of char-class";
    case ONIGERR_END_PATTERN_AT_ESCAPE: return "end pattern at escape";
    case ONIGERR_END_PATTERN_AT_CONTROL: return "end pattern at control";
    case ONIGERR_TARGET_OF_REPEAT_OPERATOR_NOT_SPECIFIED: return "target of repeat operator is not specified";
    case ONIGERR_UNMATCHED_CLOSE_PARENTHESIS: return "unmatched close parenthesis";
    case ONIGERR_END_PATTERN_WITH_UNMATCHED_PARENTHESIS: return "end pattern with unmatched parenthesis";
    case ONIGERR_END_PATTERN_IN_GROUP: return "end pattern in group";
    case ONIGERR_UNDEFINED_GROUP_OPTION: return "undefined group option";
    case ONIGERR_INVALID_POSIX_BRACKET_TYPE: return "invalid POSIX bracket type";
    case ONIGERR_INVALID_REPEAT_RANGE_PATTERN: return "invalid repeat range {lower,upper}";
    case ONIGERR_TOO_BIG_NUMBER: return "too big number";
    case ONIGERR_TOO_BIG_NUMBER_FOR_REPEAT_RANGE: return "too big number for repeat range";
    case ONIGERR_UPPER_SMALLER_THAN_LOWER_IN_REPEAT_RANGE: return "upper is smaller than lower in repeat range";
    case ONIGERR_EMPTY_RANGE_IN_CHAR_CLASS: return "empty range in char class";
    case ONIGERR_TOO_BIG_WIDE_CHAR_VALUE: return "too big wide-char value";
    case ONIGERR_INVALID_BACKREF: return "invalid backref number/name";
    case ONIGERR_EMPTY_GROUP_NAME: return "group name is empty";
    case ONIGERR_INVALID_GROUP_NAME: return "invalid group name <%n>";
    case ONIGERR_UNDEFINED_NAME_REFERENCE: return "undefined name <%n> reference";
    case ONIGERR_INVALID_CHAR_PROPERTY_NAME: return "invalid character property name {%n}";
    case ONIGERR_NOT_SUPPORTED_EXPRESSION: return "not supported expression";
    case ONIGERR_INVALID_CODE_POINT_VALUE: return "invalid code point value";
    }
    return "undefined error code";
}
int onig_error_code_to_str(OnigUChar *buf, OnigPosition code, ...) {
    const char *m = err_msg(code);
    OnigErrorInfo *ei = NULL;
    if (strstr(m, "%n")) {
        va_list ap;
        va_start(ap, code);
        ei = va_arg(ap, OnigErrorInfo *);
        va_end(ap);
    }
    char out[90];
    int j = 0;
    for (const char *p = m; *p && j < 89; p++) {
        if (p[0] == '%' && p[1] == 'n') {
            if (ei && ei->par) for (const OnigUChar *q = ei->par; q < ei->par_end && j < 89; q++) out[j++] = (char)*q;
            p++;
            continue;
        }
        out[j++] = *p;
    }
    out[j] = 0;
    memcpy(buf, out, (size_t)j + 1);
    return j;
}

/* ------------------------------------------------------------------ Regexp */
VALUE rb_cRegexp, rb_cMatch;
#define ARG_REG_OPTION_MASK 7
#define ARG_ENCODING_FIXED 16
#define ARG_ENCODING_NONE 32
#define REG_LITERAL FL_USER(5)
#define REG_ENCODING_NONE FL_USER(6)
#define REG_FIXED_ENC FL_USER(4)
#define MATCH_BUSY FL_USER(2)
static regex_t *reg_of(VALUE re) {
    if (SPECIAL_CONST_P(re) || BUILTIN_TYPE(re) != T_REGEXP) rb13_typeerr(re, "Regexp");
    if (!RREGEXP(re)->ptr) rb_raise(rb_eTypeError, "uninitialized Regexp");
    return RREGEXP(re)->ptr;
}
static VALUE reg_alloc(VALUE klass) {
    VALUE o = rb13_newobj(klass, T_REGEXP);
    RREGEXP(o)->ptr = NULL;
    RREGEXP(o)->src = Qnil;
    RREGEXP(o)->usecnt = 0;
    return o;
}
VALUE rb_reg_alloc(void) { return reg_alloc(rb_cRegexp); }
static void raise_reg_error(int code, OnigErrorInfo *ei, const char *s, long n, int opts) {
    OnigUChar buf[100];
    onig_error_code_to_str(buf, code, ei);
    VALUE msg = rb_str_new_cstr((const char *)buf);
    rb_str_cat_cstr(msg, ": /");
    rb_str_cat(msg, s, n);
    rb_str_cat_cstr(msg, "/");
    if (opts & ONIG_OPTION_MULTILINE) rb_str_cat_cstr(msg, "m");
    if (opts & ONIG_OPTION_IGNORECASE) rb_str_cat_cstr(msg, "i");
    if (opts & ONIG_OPTION_EXTEND) rb_str_cat_cstr(msg, "x");
    rb_exc_raise(rb_exc_new_str(rb_eRegexpError, msg));
}
static VALUE reg_init(VALUE re, const char *s, long n, int encidx, int options) {
    if (RREGEXP(re)->ptr && (RBASIC(re)->flags & REG_LITERAL)) rb_raise(rb_eSecurityError, "can't modify literal regexp");
    rb13_check_frozen(re);
    regex_t *r = calloc(1, sizeof *r);
    if (!r) rb_raise(rb_eNoMemError, "failed to allocate memory");
    OnigErrorInfo ei;
    memset(&ei, 0, sizeof ei);
    rb_encoding *enc = rb_enc_from_index(encidx < 0 ? ENCI_USASCII : encidx);
    int code = reg_compile(r, (const OnigUChar *)s, (const OnigUChar *)s + n, (OnigOptionType)(options & ARG_REG_OPTION_MASK),
                           encidx == ENCI_ASCII8BIT || encidx == ENCI_USASCII ? &OnigEncodingASCII : enc, &OnigSyntaxRuby, &ei);
    if (code) { free(r); raise_reg_error(code, &ei, s, n, options); }
    if (RREGEXP(re)->ptr) onig_free(RREGEXP(re)->ptr);
    RREGEXP(re)->ptr = r;
    VALUE src = rb13_str_new_enc_idx(s, n, encidx < 0 ? ENCI_USASCII : encidx);
    RBASIC(src)->flags |= FL_FREEZE;
    RREGEXP(re)->src = src;
    rb13_enc_set_idx(re, encidx < 0 ? ENCI_USASCII : encidx);
    if (options & ARG_ENCODING_NONE) RBASIC(re)->flags |= REG_ENCODING_NONE;
    if (options & ARG_ENCODING_FIXED) RBASIC(re)->flags |= REG_FIXED_ENC;
    return re;
}
static int str_encidx_for_reg(VALUE s, int options) {
    if (options & ARG_ENCODING_NONE) return ENCI_ASCII8BIT;
    int idx = rb13_enc_idx_of(s);
    if (idx == ENCI_USASCII || rb13_str_asciionly(s)) return idx == ENCI_ASCII8BIT && !rb13_str_asciionly(s) ? ENCI_ASCII8BIT : (idx == ENCI_UTF8 ? ENCI_USASCII : idx);
    return idx;
}
VALUE rb_reg_init_str(VALUE re, VALUE s, int options) {
    rb_string_value(&s);
    int idx = rb13_enc_idx_of(s);
    if (rb13_str_asciionly(s) && !(options & ARG_ENCODING_FIXED)) idx = ENCI_USASCII;
    if (options & ARG_ENCODING_NONE) idx = ENCI_ASCII8BIT;
    return reg_init(re, RSTRING_PTR(s), RSTRING_LEN(s), idx, options);
}
VALUE rb_reg_new_str(VALUE s, int options) { return rb_reg_init_str(rb_reg_alloc(), s, options); }
VALUE rb_enc_reg_new(const char *s, long len, rb_encoding *enc, int options) {
    int idx = enc ? rb_enc_to_index(enc) : ENCI_USASCII;
    return reg_init(rb_reg_alloc(), s, len, idx, options);
}
VALUE rb_reg_new(const char *s, long len, int options) {
    int ascii = 1;
    for (long i = 0; i < len; i++) if ((unsigned char)s[i] >= 0x80) { ascii = 0; break; }
    return reg_init(rb_reg_alloc(), s, len, ascii ? ENCI_USASCII : ENCI_ASCII8BIT, options);
}
static VALUE reg_cache;
VALUE rb_reg_regcomp(VALUE str) {
    if (!NIL_P(reg_cache) && RTEST(rb_str_equal(RREGEXP(reg_cache)->src, str)) &&
        rb13_enc_idx_of(reg_cache) == str_encidx_for_reg(str, 0))
        return reg_cache;
    reg_cache = rb_reg_new_str(str, 0);
    return reg_cache;
}
int rb_reg_options(VALUE re) {
    regex_t *r = reg_of(re);
    int o = (int)(r->options & ARG_REG_OPTION_MASK);
    if (RBASIC(re)->flags & REG_FIXED_ENC) o |= ARG_ENCODING_FIXED;
    if (RBASIC(re)->flags & REG_ENCODING_NONE) o |= ARG_ENCODING_NONE;
    return o;
}
int rb_char_to_option_kcode(int c, int *option, int *kcode) {
    *option = 0;
    switch (c) {
    case 'n': *kcode = ENCI_ASCII8BIT; return (*option = ARG_ENCODING_NONE);
    case 'e': *kcode = ENCI_EUCJP; break;
    case 's': *kcode = ENCI_WIN31J; break;
    case 'u': *kcode = ENCI_UTF8; break;
    default:
        *kcode = -1;
        switch (c) {
        case 'i': return (*option = ONIG_OPTION_IGNORECASE);
        case 'x': return (*option = ONIG_OPTION_EXTEND);
        case 'm': return (*option = ONIG_OPTION_MULTILINE);
        }
        return (*option = 0);
    }
    *option = ARG_ENCODING_FIXED;
    return 1;
}
regex_t *rb_reg_prepare_re(VALUE re, VALUE str) {
    (void)str;
    return reg_of(re);
}
long rb_reg_adjust_startpos(VALUE re, VALUE str, long pos, int reverse) {
    (void)re;
    long len = RSTRING_LEN(str);
    if (pos < 0 || pos > len) return pos;
    rb_encoding *enc = rb_enc_get(str);
    if (enc->max_enc_len == 1) return pos;
    const char *s = RSTRING_PTR(str);
    if (!reverse) { while (pos < len && ((unsigned char)s[pos] & 0xC0) == 0x80) pos++; }
    else { while (pos > 0 && ((unsigned char)s[pos] & 0xC0) == 0x80) pos--; }
    return pos;
}

/* ------------------------------------------------------------------ $~ */
static rb13_frame_t *backref_frame(void) {
    rb13_frame_t *f = rb13_th ? rb13_th->cfp : NULL;
    while (f && (f->flags & (FR_CFUNC | FR_BLOCK))) {
        if ((f->flags & FR_BLOCK) && f->cur_blk && f->cur_blk->home) {
            rb13_frame_t *h = f->cur_blk->home;
            for (rb13_frame_t *g = f->prev; g; g = g->prev) if (g == h) return h;
        }
        f = f->prev;
    }
    return f;
}
static VALUE top_backref = Qnil, top_lastline = Qnil;
VALUE rb_backref_get(void) {
    rb13_frame_t *f = backref_frame();
    return f ? f->backref : top_backref;
}
void rb_backref_set(VALUE v) {
    rb13_frame_t *f = backref_frame();
    if (f) f->backref = v;
    else top_backref = v;
}
VALUE rb_lastline_get(void) {
    rb13_frame_t *f = backref_frame();
    return f ? f->lastline : top_lastline;
}
void rb_lastline_set(VALUE v) {
    rb13_frame_t *f = backref_frame();
    if (f) f->lastline = v;
    else top_lastline = v;
}

/* ------------------------------------------------------------------ MatchData */
static VALUE match_alloc(VALUE klass) {
    VALUE m = rb13_newobj(klass, T_MATCH);
    RMATCH(m)->str = Qnil;
    RMATCH(m)->regs = onig_region_new();
    RMATCH(m)->regexp = Qnil;
    return m;
}
static struct re_registers *regs_of(VALUE m) {
    if (SPECIAL_CONST_P(m) || BUILTIN_TYPE(m) != T_MATCH) rb13_typeerr(m, "MatchData");
    if (!RMATCH(m)->regs || NIL_P(RMATCH(m)->regexp)) rb_raise(rb_eTypeError, "uninitialized Match");
    return RMATCH(m)->regs;
}
long rb13_match_nregs(VALUE m) { return regs_of(m)->num_regs; }
long rb13_match_beg(VALUE m, int n) { struct re_registers *r = regs_of(m); return n < 0 || n >= r->num_regs ? -1 : r->beg[n]; }
long rb13_match_end(VALUE m, int n) { struct re_registers *r = regs_of(m); return n < 0 || n >= r->num_regs ? -1 : r->end[n]; }
int rb_reg_region_copy(struct re_registers *to, const struct re_registers *from) {
    onig_region_copy(to, from);
    return to->allocated >= from->num_regs ? 0 : ONIGERR_MEMORY;
}
VALUE rb_match_busy(VALUE m) { if (!SPECIAL_CONST_P(m)) RBASIC(m)->flags |= MATCH_BUSY; return m; }
/* casa re em str a partir do byte pos; devolve MatchData ou nil */
static VALUE reg_search0(VALUE re, VALUE str, long pos, int reverse, int set_backref) {
    regex_t *r = reg_of(re);
    long len = RSTRING_LEN(str);
    if (pos > len || pos < 0) { if (set_backref) rb_backref_set(Qnil); return Qnil; }
    int ri = rb13_enc_idx_of(re), si = rb13_enc_idx_of(str);
    if (ri != si && ri != ENCI_USASCII && !rb13_str_asciionly(str) && (RBASIC(re)->flags & REG_FIXED_ENC))
        rb_raise(rb_eEncCompatError, "incompatible encoding regexp match (%s regexp with %s string)",
                 rb_enc_from_index(ri)->name, rb_enc_from_index(si)->name);
    /* o regexp ASCII aplicado a string UTF-8 lê por code point: troca a codificação do programa na hora */
    OnigEncoding keep = r->enc;
    if (si == ENCI_UTF8 || si == ENCI_UTF8MAC) r->enc = &OnigEncodingUTF_8;
    else if (si == ENCI_ASCII8BIT || si == ENCI_USASCII) r->enc = &OnigEncodingASCII;
    OnigRegion rg;
    onig_region_init(&rg);
    long res = reg_search(r, (const OnigUChar *)RSTRING_PTR(str), (const OnigUChar *)RSTRING_PTR(str) + len, pos,
                          reverse ? 0 : len, &rg, 0);
    r->enc = keep;
    if (res < -1) {
        onig_region_free(&rg, 0);
        OnigUChar buf[100];
        onig_error_code_to_str(buf, res);
        rb_raise(rb_eRegexpError, "%s", buf);
    }
    if (res < 0) {
        onig_region_free(&rg, 0);
        if (set_backref) rb_backref_set(Qnil);
        return Qnil;
    }
    VALUE m = match_alloc(rb_cMatch);
    onig_region_copy(RMATCH(m)->regs, &rg);
    onig_region_free(&rg, 0);
    RMATCH(m)->str = OBJ_FROZEN(str) ? str : rb_str_new_frozen(str);
    RMATCH(m)->regexp = re;
    if (set_backref) rb_backref_set(m);
    return m;
}
long rb_reg_search(VALUE re, VALUE str, long pos, int reverse) {
    VALUE m = reg_search0(re, str, pos, reverse, 1);
    return NIL_P(m) ? -1 : RMATCH(m)->regs->beg[0];
}
VALUE rb13_reg_match_at(VALUE re, VALUE str, long pos, int set_backref) { return reg_search0(re, str, pos, 0, set_backref); }
VALUE rb_reg_nth_defined(int nth, VALUE m) {
    if (NIL_P(m)) return Qnil;
    struct re_registers *r = regs_of(m);
    if (nth >= r->num_regs) return Qnil;
    if (nth < 0) { nth += r->num_regs; if (nth <= 0) return Qnil; }
    return RB_BOOL(r->beg[nth] != -1);
}
VALUE rb_reg_nth_match(int nth, VALUE m) {
    if (NIL_P(m)) return Qnil;
    struct re_registers *r = regs_of(m);
    if (nth >= r->num_regs) return Qnil;
    if (nth < 0) { nth += r->num_regs; if (nth <= 0) return Qnil; }
    long b = r->beg[nth];
    if (b == -1) return Qnil;
    return rb_str_subseq(RMATCH(m)->str, b, r->end[nth] - b);
}
VALUE rb_reg_last_match(VALUE m) { return rb_reg_nth_match(0, m); }
VALUE rb_reg_match_pre(VALUE m) {
    if (NIL_P(m)) return Qnil;
    struct re_registers *r = regs_of(m);
    if (r->beg[0] == -1) return Qnil;
    return rb_str_subseq(RMATCH(m)->str, 0, r->beg[0]);
}
VALUE rb_reg_match_post(VALUE m) {
    if (NIL_P(m)) return Qnil;
    struct re_registers *r = regs_of(m);
    if (r->beg[0] == -1) return Qnil;
    VALUE s = RMATCH(m)->str;
    return rb_str_subseq(s, r->end[0], RSTRING_LEN(s) - r->end[0]);
}
VALUE rb_reg_match_last(VALUE m) {
    if (NIL_P(m)) return Qnil;
    struct re_registers *r = regs_of(m);
    if (r->beg[0] == -1) return Qnil;
    int i;
    for (i = r->num_regs - 1; i > 0 && r->beg[i] == -1; i--) ;
    if (i == 0) return Qnil;
    return rb_reg_nth_match(i, m);
}
static int name_to_backref(VALUE m, VALUE name) {
    regex_t *r = reg_of(RMATCH(m)->regexp);
    VALUE s = SYMBOL_P(name) ? rb_sym2str(name) : name;
    int n = onig_name_to_backref_number(r, (const OnigUChar *)RSTRING_PTR(s), (const OnigUChar *)RSTRING_PTR(s) + RSTRING_LEN(s), RMATCH(m)->regs);
    if (n < 1) rb_raise(rb_eIndexError, "undefined group name reference: %s", RSTRING_PTR(rb13_str_cstr(rb_str_dup(s))));
    return n;
}
int rb_reg_backref_number(VALUE m, VALUE backref) {
    if (FIXNUM_P(backref)) return (int)FIX2LONG(backref);
    if (SYMBOL_P(backref) || STRING_P(backref)) return name_to_backref(m, backref);
    return NUM2INT(backref);
}
static VALUE char_pos(VALUE str, long bpos) { return LONG2NUM(rb_str_sublen(str, bpos)); }

/* substituição com \1, \k<n>, \0, \&, \`, \', \\ */
VALUE rb_reg_regsub(VALUE repl, VALUE src, struct re_registers *regs, VALUE regexp) {
    const char *p = RSTRING_PTR(repl), *e = p + RSTRING_LEN(repl), *ss = p;
    VALUE out = Qnil;
    while (p < e) {
        const char *q = memchr(p, '\\', (size_t)(e - p));
        if (!q) break;
        if (q + 1 >= e) break;
        if (NIL_P(out)) out = rb_str_buf_new(RSTRING_LEN(repl) + 16);
        rb_str_cat(out, ss, q - ss);
        char c = q[1];
        p = q + 2;
        ss = p;
        int no = -1;
        switch (c) {
        case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9': no = c - '0'; break;
        case 'k':
            if (p < e && *p == '<') {
                const char *n = p + 1, *t = memchr(n, '>', (size_t)(e - n));
                if (t && !NIL_P(regexp)) {
                    int num = onig_name_to_backref_number(reg_of(regexp), (const OnigUChar *)n, (const OnigUChar *)t, regs);
                    if (num < 1) rb_raise(rb_eIndexError, "undefined group name reference: %.*s", (int)(t - n), n);
                    no = num;
                    p = ss = t + 1;
                    break;
                }
            }
            rb_str_cat(out, q, 2);
            continue;
        case '0': case '&': no = 0; break;
        case '`':
            rb_str_cat(out, RSTRING_PTR(src), regs->beg[0]);
            continue;
        case '\'':
            rb_str_cat(out, RSTRING_PTR(src) + regs->end[0], RSTRING_LEN(src) - regs->end[0]);
            continue;
        case '+':
            for (no = regs->num_regs - 1; no > 0 && regs->beg[no] == -1; no--) ;
            if (no == 0) continue;
            break;
        case '\\':
            rb_str_cat(out, "\\", 1);
            continue;
        default:
            rb_str_cat(out, q, 2);
            continue;
        }
        if (no >= 0 && no < regs->num_regs && regs->beg[no] != -1)
            rb_str_cat(out, RSTRING_PTR(src) + regs->beg[no], regs->end[no] - regs->beg[no]);
    }
    if (NIL_P(out)) return repl;
    rb_str_cat(out, ss, e - ss);
    rb13_enc_set_idx(out, rb13_enc_idx_of(repl));
    return out;
}
VALUE rb13_reg_regsub(VALUE repl, VALUE src, VALUE match) {
    return rb_reg_regsub(repl, src, regs_of(match), RMATCH(match)->regexp);
}

/* ------------------------------------------------------------------ fonte e inspeção */
VALUE rb_reg_quote(VALUE str) {
    rb_string_value(&str);
    const char *s = RSTRING_PTR(str);
    long n = RSTRING_LEN(str);
    VALUE out = rb_str_buf_new(n + 8);
    for (long i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '[': case ']': case '{': case '}': case '(': case ')': case '|': case '-': case '*': case '.': case '\\':
        case '?': case '+': case '^': case '$': case '#':
            rb_str_cat(out, "\\", 1);
            rb_str_cat(out, (const char *)&s[i], 1);
            break;
        case ' ': rb_str_cat(out, "\\ ", 2); break;
        case '\t': rb_str_cat(out, "\\t", 2); break;
        case '\n': rb_str_cat(out, "\\n", 2); break;
        case '\r': rb_str_cat(out, "\\r", 2); break;
        case '\f': rb_str_cat(out, "\\f", 2); break;
        case '\v': rb_str_cat(out, "\\v", 2); break;
        default: rb_str_cat(out, (const char *)&s[i], 1);
        }
    }
    int idx = rb13_enc_idx_of(str);
    rb13_enc_set_idx(out, rb13_str_asciionly(str) && idx != ENCI_ASCII8BIT ? ENCI_USASCII : idx);
    return out;
}
static void append_source(VALUE out, VALUE src, int inspect_slash) {
    const char *s = RSTRING_PTR(src);
    long n = RSTRING_LEN(src);
    for (long i = 0; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) { rb_str_cat(out, s + i, 2); i++; continue; }
        if (s[i] == '/' && inspect_slash) { rb_str_cat(out, "\\/", 2); continue; }
        if (s[i] == '\n') { rb_str_cat(out, inspect_slash ? "\\n" : "\n", inspect_slash ? 2 : 1); continue; }
        rb_str_cat(out, s + i, 1);
    }
}
static VALUE reg_source(VALUE re) { reg_of(re); return rb_str_dup(RREGEXP(re)->src); }
static VALUE reg_inspect(VALUE re) {
    if (!RREGEXP(re)->ptr) return rb_any_to_s(re);
    VALUE out = rb_str_new_cstr("/");
    append_source(out, RREGEXP(re)->src, 1);
    rb_str_cat_cstr(out, "/");
    int o = rb_reg_options(re);
    if (o & ONIG_OPTION_MULTILINE) rb_str_cat_cstr(out, "m");
    if (o & ONIG_OPTION_IGNORECASE) rb_str_cat_cstr(out, "i");
    if (o & ONIG_OPTION_EXTEND) rb_str_cat_cstr(out, "x");
    if (o & ARG_ENCODING_NONE) rb_str_cat_cstr(out, "n");
    rb13_enc_set_idx(out, rb13_enc_idx_of(RREGEXP(re)->src));
    return out;
}
static VALUE reg_to_s(VALUE re) {
    int o = rb_reg_options(re) & ARG_REG_OPTION_MASK;
    VALUE out = rb_str_new_cstr("(?");
    VALUE src = RREGEXP(re)->src;
    if (o & ONIG_OPTION_MULTILINE) rb_str_cat_cstr(out, "m");
    if (o & ONIG_OPTION_IGNORECASE) rb_str_cat_cstr(out, "i");
    if (o & ONIG_OPTION_EXTEND) rb_str_cat_cstr(out, "x");
    if ((o & 7) != 7) {
        rb_str_cat_cstr(out, "-");
        if (!(o & ONIG_OPTION_MULTILINE)) rb_str_cat_cstr(out, "m");
        if (!(o & ONIG_OPTION_IGNORECASE)) rb_str_cat_cstr(out, "i");
        if (!(o & ONIG_OPTION_EXTEND)) rb_str_cat_cstr(out, "x");
    }
    rb_str_cat_cstr(out, ":");
    append_source(out, src, 0);
    rb_str_cat_cstr(out, ")");
    rb13_enc_set_idx(out, rb13_enc_idx_of(src));
    return out;
}

/* ------------------------------------------------------------------ métodos de Regexp */
static VALUE reg_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 3);
    int flags = 0;
    VALUE src = argv[0];
    if (!SPECIAL_CONST_P(src) && BUILTIN_TYPE(src) == T_REGEXP) {
        if (argc > 1) rb_warn("flags ignored");
        flags = rb_reg_options(src);
        return reg_init(self, RSTRING_PTR(RREGEXP(src)->src), RSTRING_LEN(RREGEXP(src)->src), rb13_enc_idx_of(src), flags);
    }
    if (argc >= 2) {
        if (FIXNUM_P(argv[1])) flags = (int)FIX2LONG(argv[1]);
        else if (STRING_P(argv[1])) {
            const char *p = RSTRING_PTR(argv[1]);
            for (long i = 0; i < RSTRING_LEN(argv[1]); i++) {
                if (p[i] == 'i') flags |= ONIG_OPTION_IGNORECASE;
                else if (p[i] == 'x') flags |= ONIG_OPTION_EXTEND;
                else if (p[i] == 'm') flags |= ONIG_OPTION_MULTILINE;
                else rb_raise(rb_eArgError, "unknown regexp option: %s", p);
            }
        } else if (RTEST(argv[1])) flags = ONIG_OPTION_IGNORECASE;
    }
    if (argc == 3 && !NIL_P(argv[2])) {
        VALUE k = rb13_str_cstr(rb_str_to_str(argv[2]));
        if (RSTRING_LEN(k) && (RSTRING_PTR(k)[0] == 'n' || RSTRING_PTR(k)[0] == 'N')) flags |= ARG_ENCODING_NONE;
    }
    rb_string_value(&src);
    return rb_reg_init_str(self, src, flags);
}
static VALUE reg_init_copy(VALUE self, VALUE orig) {
    if (self == orig) return self;
    reg_of(orig);
    return reg_init(self, RSTRING_PTR(RREGEXP(orig)->src), RSTRING_LEN(RREGEXP(orig)->src), rb13_enc_idx_of(orig), rb_reg_options(orig));
}
static VALUE reg_s_quote(VALUE klass, VALUE s) {
    (void)klass;
    if (SYMBOL_P(s)) s = rb_sym2str(s);
    return rb_reg_quote(s);
}
static VALUE reg_s_try_convert(VALUE klass, VALUE v) {
    (void)klass;
    if (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_REGEXP) return v;
    return rb_check_funcall(v, rb_intern("to_regexp"), 0, NULL) == Qundef ? Qnil : rb_funcall(v, rb_intern("to_regexp"), 0);
}
static VALUE reg_s_union(int argc, const VALUE *argv, VALUE klass) {
    VALUE list = argc == 1 && (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_ARRAY) ? argv[0] : rb_ary_new_from_values(argc, argv);
    long n = RARRAY_LEN(list);
    if (n == 0) return rb_reg_new_str(rb_str_new_cstr("(?!)"), 0);
    if (n == 1) {
        VALUE v = RARRAY_PTR(list)[0];
        if (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_REGEXP) return v;
        return rb_reg_new_str(rb_reg_quote(rb_str_to_str(SYMBOL_P(v) ? rb_sym2str(v) : v)), 0);
    }
    VALUE src = rb_str_buf_new(32);
    for (long i = 0; i < n; i++) {
        VALUE v = RARRAY_PTR(list)[i];
        if (i) rb_str_cat(src, "|", 1);
        if (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_REGEXP) rb_str_append(src, reg_to_s(v));
        else rb_str_append(src, rb_reg_quote(rb_str_to_str(SYMBOL_P(v) ? rb_sym2str(v) : v)));
    }
    (void)klass;
    return rb_reg_new_str(src, 0);
}
static VALUE reg_s_last_match(int argc, const VALUE *argv, VALUE klass) {
    (void)klass;
    rb13_check_arity(argc, 0, 1);
    VALUE m = rb_backref_get();
    if (argc == 0 || NIL_P(m)) return m;
    return rb_reg_nth_match(rb_reg_backref_number(m, argv[0]), m);
}
static VALUE reg_options_m(VALUE re) { return INT2FIX(rb_reg_options(re)); }
static VALUE reg_casefold_p(VALUE re) { return RB_BOOL(reg_of(re)->options & ONIG_OPTION_IGNORECASE); }
static VALUE reg_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (SPECIAL_CONST_P(b) || BUILTIN_TYPE(b) != T_REGEXP) return Qfalse;
    if (!RREGEXP(a)->ptr || !RREGEXP(b)->ptr) return Qfalse;
    if (rb_reg_options(a) != rb_reg_options(b)) return Qfalse;
    if (rb13_enc_idx_of(a) != rb13_enc_idx_of(b)) return Qfalse;
    return rb_str_equal(RREGEXP(a)->src, RREGEXP(b)->src);
}
static VALUE reg_hash(VALUE re) {
    reg_of(re);
    st_index_t h = rb_str_hash(RREGEXP(re)->src) ^ (st_index_t)rb_reg_options(re);
    return LONG2FIX((long)(h >> 1));
}
static VALUE reg_operand(VALUE s, int check) {
    if (SYMBOL_P(s)) return rb_sym2str(s);
    if (STRING_P(s)) return s;
    return check ? rb_str_to_str(s) : rb_check_string_type(s);
}
VALUE rb_reg_match(VALUE re, VALUE str) {
    if (NIL_P(str)) { rb_backref_set(Qnil); return Qnil; }
    str = reg_operand(str, 1);
    long pos = rb_reg_search(re, str, 0, 0);
    if (pos < 0) return Qnil;
    return char_pos(str, pos);
}
static VALUE reg_eqq(VALUE re, VALUE str) {
    str = reg_operand(str, 0);
    if (NIL_P(str)) { rb_backref_set(Qnil); return Qfalse; }
    return RB_BOOL(rb_reg_search(re, str, 0, 0) >= 0);
}
VALUE rb_reg_match2(VALUE re) {
    VALUE line = rb_lastline_get();
    if (!STRING_P(line)) { rb_backref_set(Qnil); return Qnil; }
    long pos = rb_reg_search(re, line, 0, 0);
    return pos < 0 ? Qnil : char_pos(line, pos);
}
static VALUE reg_match_m(int argc, const VALUE *argv, VALUE re) {
    rb13_check_arity(argc, 1, 2);
    VALUE str = argv[0];
    if (NIL_P(str)) { rb_backref_set(Qnil); return Qnil; }
    str = reg_operand(str, 1);
    long pos = 0;
    if (argc == 2) {
        pos = NUM2LONG(argv[1]);
        if (pos < 0) { pos += rb_str_strlen(str); if (pos < 0) { rb_backref_set(Qnil); return Qnil; } }
        pos = rb_str_offset(str, pos);
    }
    VALUE m = reg_search0(re, str, pos, 0, 1);
    if (!NIL_P(m) && rb_block_given_p()) return rb_yield(m);
    return m;
}
static VALUE reg_match_p(int argc, const VALUE *argv, VALUE re) {
    rb13_check_arity(argc, 1, 2);
    if (NIL_P(argv[0])) return Qfalse;
    VALUE str = reg_operand(argv[0], 1);
    long pos = 0;
    if (argc == 2) {
        pos = NUM2LONG(argv[1]);
        if (pos < 0) { pos += rb_str_strlen(str); if (pos < 0) return Qfalse; }
        pos = rb_str_offset(str, pos);
    }
    return RB_BOOL(!NIL_P(reg_search0(re, str, pos, 0, 0)));
}
static VALUE reg_tilde(VALUE re) { return rb_reg_match2(re); }
static int names_i(const OnigUChar *n, const OnigUChar *e, int ng, int *g, regex_t *r, void *arg) {
    (void)ng; (void)g; (void)r;
    rb_ary_push(*(VALUE *)arg, rb_str_new((const char *)n, (long)(e - n)));
    return 0;
}
static VALUE reg_names(VALUE re) {
    VALUE a = rb_ary_new();
    onig_foreach_name(reg_of(re), names_i, &a);
    return a;
}
static int named_caps_i(const OnigUChar *n, const OnigUChar *e, int ng, int *g, regex_t *r, void *arg) {
    (void)r;
    VALUE a = rb_ary_new();
    for (int i = 0; i < ng; i++) rb_ary_push(a, INT2FIX(g[i]));
    rb_hash_aset(*(VALUE *)arg, rb_str_new((const char *)n, (long)(e - n)), a);
    return 0;
}
static VALUE reg_named_captures(VALUE re) {
    VALUE h = rb_hash_new();
    onig_foreach_name(reg_of(re), named_caps_i, &h);
    return h;
}
static VALUE reg_encoding(VALUE re) { return rb_enc_from_encoding(rb_enc_from_index(rb13_enc_idx_of(re))); }
static VALUE reg_fixed_encoding_p(VALUE re) { return RB_BOOL(RBASIC(re)->flags & REG_FIXED_ENC); }

/* ------------------------------------------------------------------ métodos de MatchData */
static VALUE match_regexp(VALUE m) { regs_of(m); return RMATCH(m)->regexp; }
static VALUE match_string(VALUE m) { regs_of(m); return RMATCH(m)->str; }
static VALUE match_size(VALUE m) { return INT2FIX(regs_of(m)->num_regs); }
static int match_idx(VALUE m, VALUE n) {
    int i = (SYMBOL_P(n) || STRING_P(n)) ? name_to_backref(m, n) : NUM2INT(n);
    struct re_registers *r = regs_of(m);
    if (i < 0 || i >= r->num_regs) rb_raise(rb_eIndexError, "index %d out of matches", i);
    return i;
}
static VALUE match_begin(VALUE m, VALUE n) {
    int i = match_idx(m, n);
    long b = regs_of(m)->beg[i];
    return b < 0 ? Qnil : char_pos(RMATCH(m)->str, b);
}
static VALUE match_end(VALUE m, VALUE n) {
    int i = match_idx(m, n);
    long e = regs_of(m)->end[i];
    return e < 0 ? Qnil : char_pos(RMATCH(m)->str, e);
}
static VALUE match_offset(VALUE m, VALUE n) {
    int i = match_idx(m, n);
    struct re_registers *r = regs_of(m);
    if (r->beg[i] < 0) return rb_assoc_new(Qnil, Qnil);
    return rb_assoc_new(char_pos(RMATCH(m)->str, r->beg[i]), char_pos(RMATCH(m)->str, r->end[i]));
}
static VALUE match_to_a(VALUE m) {
    struct re_registers *r = regs_of(m);
    VALUE a = rb_ary_new_capa(r->num_regs);
    for (int i = 0; i < r->num_regs; i++) rb_ary_push(a, rb_reg_nth_match(i, m));
    return a;
}
static VALUE match_captures(VALUE m) {
    VALUE a = match_to_a(m);
    rb_ary_shift(a);
    return a;
}
static VALUE match_aref(int argc, const VALUE *argv, VALUE m) {
    rb13_check_arity(argc, 1, 2);
    if (argc == 2) return rb_ary_aref(argc, argv, match_to_a(m));
    VALUE i = argv[0];
    if (FIXNUM_P(i)) return rb_reg_nth_match((int)FIX2LONG(i), m);
    if (SYMBOL_P(i) || STRING_P(i)) return rb_reg_nth_match(name_to_backref(m, i), m);
    return rb_ary_aref(argc, argv, match_to_a(m));
}
static VALUE match_values_at(int argc, const VALUE *argv, VALUE m) {
    VALUE a = rb_ary_new();
    for (int i = 0; i < argc; i++) {
        if (FIXNUM_P(argv[i]) || SYMBOL_P(argv[i]) || STRING_P(argv[i])) rb_ary_push(a, match_aref(1, &argv[i], m));
        else rb_ary_concat(a, rb_ary_aref(1, &argv[i], match_to_a(m)));
    }
    return a;
}
static VALUE match_to_s(VALUE m) { VALUE s = rb_reg_last_match(m); return NIL_P(s) ? rb_str_new(0, 0) : s; }
static int match_names_i(const OnigUChar *n, const OnigUChar *e, int ng, int *g, regex_t *r, void *arg) {
    VALUE *x = arg;
    VALUE m = x[0];
    VALUE v = Qnil;
    (void)r;
    for (int i = ng - 1; i >= 0; i--) if (RMATCH(m)->regs->beg[g[i]] != -1) { v = rb_reg_nth_match(g[i], m); break; }
    rb_hash_aset(x[1], rb_str_new((const char *)n, (long)(e - n)), v);
    return 0;
}
static VALUE match_named_captures(VALUE m) {
    VALUE x[2] = {m, rb_hash_new()};
    onig_foreach_name(reg_of(RMATCH(m)->regexp), match_names_i, x);
    return x[1];
}
static VALUE match_names(VALUE m) { return reg_names(RMATCH(m)->regexp); }
static VALUE match_pre(VALUE m) { return rb_reg_match_pre(m); }
static VALUE match_post(VALUE m) { return rb_reg_match_post(m); }
static VALUE match_inspect(VALUE m) {
    struct re_registers *r = regs_of(m);
    VALUE out = rb_str_new_cstr("#<MatchData ");
    VALUE names = rb_ary_new_capa(r->num_regs);
    for (int i = 0; i < r->num_regs; i++) rb_ary_push(names, Qnil);
    regex_t *re = reg_of(RMATCH(m)->regexp);
    for (int i = 0; i < re->nnames; i++)
        for (int j = 0; j < re->names[i].ngrp; j++)
            if (re->names[i].grp[j] < r->num_regs) rb_ary_store(names, re->names[i].grp[j], rb_str_new(re->names[i].name, re->names[i].len));
    for (int i = 0; i < r->num_regs; i++) {
        if (i) {
            rb_str_cat(out, " ", 1);
            VALUE n = RARRAY_PTR(names)[i];
            if (NIL_P(n)) rb_str_catf(out, "%d", i);
            else rb_str_append(out, n);
            rb_str_cat(out, ":", 1);
        }
        VALUE v = rb_reg_nth_match(i, m);
        rb_str_append(out, NIL_P(v) ? rb_str_new_cstr("nil") : rb_str_inspect(v));
    }
    rb_str_cat(out, ">", 1);
    return out;
}
static VALUE match_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (SPECIAL_CONST_P(b) || BUILTIN_TYPE(b) != T_MATCH) return Qfalse;
    if (!RTEST(rb_str_equal(RMATCH(a)->str, RMATCH(b)->str))) return Qfalse;
    if (!RTEST(reg_equal(RMATCH(a)->regexp, RMATCH(b)->regexp))) return Qfalse;
    struct re_registers *x = regs_of(a), *y = regs_of(b);
    if (x->num_regs != y->num_regs) return Qfalse;
    for (int i = 0; i < x->num_regs; i++) if (x->beg[i] != y->beg[i] || x->end[i] != y->end[i]) return Qfalse;
    return Qtrue;
}
static VALUE match_hash(VALUE m) {
    struct re_registers *r = regs_of(m);
    st_index_t h = rb_str_hash(RMATCH(m)->str);
    for (int i = 0; i < r->num_regs; i++) h = h * 31 + (st_index_t)r->beg[i] * 7 + (st_index_t)r->end[i];
    return LONG2FIX((long)(h >> 1));
}
static VALUE match_init_copy(VALUE self, VALUE orig) {
    if (self == orig) return self;
    regs_of(orig);
    RMATCH(self)->str = RMATCH(orig)->str;
    RMATCH(self)->regexp = RMATCH(orig)->regexp;
    if (!RMATCH(self)->regs) RMATCH(self)->regs = onig_region_new();
    onig_region_copy(RMATCH(self)->regs, RMATCH(orig)->regs);
    return self;
}

/* ------------------------------------------------------------------ variáveis especiais */
static VALUE gv_backref(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_backref_get(); }
static void gv_backref_set(VALUE v, ID id, void *d, void *g) {
    (void)id; (void)d; (void)g;
    if (!NIL_P(v) && (SPECIAL_CONST_P(v) || BUILTIN_TYPE(v) != T_MATCH)) rb13_typeerr(v, "MatchData");
    rb_backref_set(v);
}
static VALUE gv_last(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_reg_last_match(rb_backref_get()); }
static VALUE gv_pre(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_reg_match_pre(rb_backref_get()); }
static VALUE gv_post(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_reg_match_post(rb_backref_get()); }
static VALUE gv_plus(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_reg_match_last(rb_backref_get()); }
static VALUE gv_nth(ID id, void *d, void *g) {
    (void)d; (void)g;
    const char *n = rb_id2name(id);
    return rb_reg_nth_match((int)strtol(n + 1, NULL, 10), rb_backref_get());
}
static VALUE gv_lastline(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb_lastline_get(); }
static void gv_lastline_set(VALUE v, ID id, void *d, void *g) { (void)id; (void)d; (void)g; rb_lastline_set(v); }
static void gv_ro(VALUE v, ID id, void *d, void *g) { (void)v; (void)d; (void)g; rb_name_error(id, "%s is a read-only variable", rb_id2name(id)); }

void rb13_init_regexp(void) {
    reg_cache = Qnil;
    rb_gc_register_address(&reg_cache);
    rb_gc_register_address(&top_backref);
    rb_gc_register_address(&top_lastline);
    rb_cRegexp = rb_define_class("Regexp", rb_cObject);
    rb_define_alloc_func(rb_cRegexp, reg_alloc);
    rb_define_singleton_method(rb_cRegexp, "compile", (VALUE(*)())rb_class_new_instance, -1);
    rb_define_singleton_method(rb_cRegexp, "quote", (VALUE(*)())reg_s_quote, 1);
    rb_define_singleton_method(rb_cRegexp, "escape", (VALUE(*)())reg_s_quote, 1);
    rb_define_singleton_method(rb_cRegexp, "union", (VALUE(*)())reg_s_union, -1);
    rb_define_singleton_method(rb_cRegexp, "last_match", (VALUE(*)())reg_s_last_match, -1);
    rb_define_singleton_method(rb_cRegexp, "try_convert", (VALUE(*)())reg_s_try_convert, 1);
    rb_define_method(rb_cRegexp, "initialize", (VALUE(*)())reg_initialize, -1);
    rb_define_method(rb_cRegexp, "initialize_copy", (VALUE(*)())reg_init_copy, 1);
    rb_define_method(rb_cRegexp, "hash", (VALUE(*)())reg_hash, 0);
    rb_define_method(rb_cRegexp, "eql?", (VALUE(*)())reg_equal, 1);
    rb_define_method(rb_cRegexp, "==", (VALUE(*)())reg_equal, 1);
    rb_define_method(rb_cRegexp, "=~", (VALUE(*)())rb_reg_match, 1);
    rb_define_method(rb_cRegexp, "===", (VALUE(*)())reg_eqq, 1);
    rb_define_method(rb_cRegexp, "~", (VALUE(*)())reg_tilde, 0);
    rb_define_method(rb_cRegexp, "match", (VALUE(*)())reg_match_m, -1);
    rb_define_method(rb_cRegexp, "match?", (VALUE(*)())reg_match_p, -1);
    rb_define_method(rb_cRegexp, "to_s", (VALUE(*)())reg_to_s, 0);
    rb_define_method(rb_cRegexp, "inspect", (VALUE(*)())reg_inspect, 0);
    rb_define_method(rb_cRegexp, "source", (VALUE(*)())reg_source, 0);
    rb_define_method(rb_cRegexp, "casefold?", (VALUE(*)())reg_casefold_p, 0);
    rb_define_method(rb_cRegexp, "options", (VALUE(*)())reg_options_m, 0);
    rb_define_method(rb_cRegexp, "encoding", (VALUE(*)())reg_encoding, 0);
    rb_define_method(rb_cRegexp, "fixed_encoding?", (VALUE(*)())reg_fixed_encoding_p, 0);
    rb_define_method(rb_cRegexp, "names", (VALUE(*)())reg_names, 0);
    rb_define_method(rb_cRegexp, "named_captures", (VALUE(*)())reg_named_captures, 0);
    rb_define_const(rb_cRegexp, "IGNORECASE", INT2FIX(ONIG_OPTION_IGNORECASE));
    rb_define_const(rb_cRegexp, "EXTENDED", INT2FIX(ONIG_OPTION_EXTEND));
    rb_define_const(rb_cRegexp, "MULTILINE", INT2FIX(ONIG_OPTION_MULTILINE));
    rb_define_const(rb_cRegexp, "FIXEDENCODING", INT2FIX(ARG_ENCODING_FIXED));
    rb_define_const(rb_cRegexp, "NOENCODING", INT2FIX(ARG_ENCODING_NONE));

    rb_cMatch = rb_define_class("MatchData", rb_cObject);
    rb_define_alloc_func(rb_cMatch, match_alloc);
    rb_undef_method(rb_singleton_class(rb_cMatch), "new");
    rb_undef_method(rb_singleton_class(rb_cMatch), "allocate");
    rb_define_method(rb_cMatch, "initialize_copy", (VALUE(*)())match_init_copy, 1);
    rb_define_method(rb_cMatch, "regexp", (VALUE(*)())match_regexp, 0);
    rb_define_method(rb_cMatch, "names", (VALUE(*)())match_names, 0);
    rb_define_method(rb_cMatch, "size", (VALUE(*)())match_size, 0);
    rb_define_method(rb_cMatch, "length", (VALUE(*)())match_size, 0);
    rb_define_method(rb_cMatch, "offset", (VALUE(*)())match_offset, 1);
    rb_define_method(rb_cMatch, "begin", (VALUE(*)())match_begin, 1);
    rb_define_method(rb_cMatch, "end", (VALUE(*)())match_end, 1);
    rb_define_method(rb_cMatch, "to_a", (VALUE(*)())match_to_a, 0);
    rb_define_method(rb_cMatch, "[]", (VALUE(*)())match_aref, -1);
    rb_define_method(rb_cMatch, "captures", (VALUE(*)())match_captures, 0);
    rb_define_method(rb_cMatch, "named_captures", (VALUE(*)())match_named_captures, 0);
    rb_define_method(rb_cMatch, "values_at", (VALUE(*)())match_values_at, -1);
    rb_define_method(rb_cMatch, "pre_match", (VALUE(*)())match_pre, 0);
    rb_define_method(rb_cMatch, "post_match", (VALUE(*)())match_post, 0);
    rb_define_method(rb_cMatch, "to_s", (VALUE(*)())match_to_s, 0);
    rb_define_method(rb_cMatch, "inspect", (VALUE(*)())match_inspect, 0);
    rb_define_method(rb_cMatch, "string", (VALUE(*)())match_string, 0);
    rb_define_method(rb_cMatch, "hash", (VALUE(*)())match_hash, 0);
    rb_define_method(rb_cMatch, "eql?", (VALUE(*)())match_equal, 1);
    rb_define_method(rb_cMatch, "==", (VALUE(*)())match_equal, 1);

    rb_define_virtual_variable("$~", (VALUE(*)())gv_backref, (void (*)())gv_backref_set);
    rb_define_virtual_variable("$&", (VALUE(*)())gv_last, (void (*)())gv_ro);
    rb_define_virtual_variable("$`", (VALUE(*)())gv_pre, (void (*)())gv_ro);
    rb_define_virtual_variable("$'", (VALUE(*)())gv_post, (void (*)())gv_ro);
    rb_define_virtual_variable("$+", (VALUE(*)())gv_plus, (void (*)())gv_ro);
    rb_define_virtual_variable("$_", (VALUE(*)())gv_lastline, (void (*)())gv_lastline_set);
    static const char *nth[] = {"$1", "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9"};
    for (int i = 0; i < 9; i++) rb_define_virtual_variable(nth[i], (VALUE(*)())gv_nth, (void (*)())gv_ro);
    (void)warn_func; (void)verb_warn_func;
}
