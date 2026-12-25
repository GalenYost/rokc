#include "src/arena.h"
#include "src/core/lexer.h"
#include "src/utils.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define EXPECT(cond, fmt, ...) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL [%s:%d]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
            tests_failed++; \
            return; \
        } \
    } while (0)

#define RUN_TEST(fn) \
    do { \
        int before = tests_failed; \
        tests_run++; \
        fn(); \
        if (tests_failed == before) { \
            printf("  PASS %s\n", #fn); \
        } \
    } while (0)

static Lexer make_lexer(Arena *a, const char *src, size_t len) {
    StringStream ss = { .data = (char *)src, .len = len };
    return lexer_new(ss, a);
}

static Lexer make_lexer_cstr(Arena *a, const char *src) {
    return make_lexer(a, src, strlen(src));
}

static bool view_equals(StringStream v, const char *expected, size_t expected_len) {
    if (v.len != expected_len) return false;
    if (expected_len == 0) return true;
    return v.data && memcmp(v.data, expected, expected_len) == 0;
}

static void test_keywords_and_identifiers(void) {
    const struct {
        const char *src;
        TokenType expected;
    } cases[] = {
        {"as", TOKEN_AS},
        {"bool", TOKEN_BOOL},
        {"break", TOKEN_BREAK},
        {"case", TOKEN_CASE},
        {"char", TOKEN_CHAR},
        {"comptime", TOKEN_COMPTIME},
        {"const", TOKEN_CONST},
        {"continue", TOKEN_CONTINUE},
        {"default", TOKEN_DEFAULT},
        {"defer", TOKEN_DEFER},
        {"do", TOKEN_DO},
        {"else", TOKEN_ELSE},
        {"enum", TOKEN_ENUM},
        {"float", TOKEN_FLOAT},
        {"for", TOKEN_FOR},
        {"if", TOKEN_IF},
        {"import", TOKEN_IMPORT},
        {"int", TOKEN_SIGNED_INT},
        {"null", TOKEN_NULL},
        {"return", TOKEN_RETURN},
        {"static", TOKEN_STATIC},
        {"struct", TOKEN_STRUCT},
        {"switch", TOKEN_SWITCH},
        {"true", TOKEN_TRUE},
        {"false", TOKEN_FALSE},
        {"type", TOKEN_TYPE},
        {"union", TOKEN_UNION},
        {"void", TOKEN_VOID},
        {"while", TOKEN_WHILE},
        {"sizeof", TOKEN_SIZEOF},
        {"alignof", TOKEN_ALIGNOF},
        {"i8", TOKEN_SIGNED_INT},
        {"i16", TOKEN_SIGNED_INT},
        {"i32", TOKEN_SIGNED_INT},
        {"i64", TOKEN_SIGNED_INT},
        {"u8", TOKEN_UNSIGNED_INT},
        {"u16", TOKEN_UNSIGNED_INT},
        {"u32", TOKEN_UNSIGNED_INT},
        {"u64", TOKEN_UNSIGNED_INT},
        {"f32", TOKEN_FLOAT},
        {"f64", TOKEN_FLOAT},
        {"usize", TOKEN_UNSIGNED_INT},
        {"isize", TOKEN_SIGNED_INT},
        {"ifx", TOKEN_IDENT},
        {"int32", TOKEN_IDENT},
        {"u8_val", TOKEN_IDENT},
        {"_private", TOKEN_IDENT},
    };

    Arena a = arena_new(4096);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Lexer lex = make_lexer_cstr(&a, cases[i].src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == cases[i].expected,
               "for '%s': expected type %d, got %d", cases[i].src, cases[i].expected, t.type);
        EXPECT(view_equals(t.view, cases[i].src, strlen(cases[i].src)),
               "for '%s': view mismatch", cases[i].src);
        EXPECT(t.line == 1 && t.col == 1 && t.end_line == 1 &&
               t.end_col == 1 + strlen(cases[i].src),
               "for '%s': bad span %zu:%zu-%zu:%zu",
               cases[i].src, t.line, t.col, t.end_line, t.end_col);

        Token eof = lexer_next(&lex);
        EXPECT(eof.type == TOKEN_EOF, "for '%s': expected EOF", cases[i].src);
    }
    arena_free(&a);
}

static void test_operators_and_punctuation(void) {
    const char *src =
        "+ - * / % ++ -- += -= *= /= %= "
        "== != < <= > >= << >> <<= >>= "
        "& | ^ ~ && || &= |= ^= ! ? : = ** "
        "( ) [ ] { } . , ; @ # $";

    const TokenType expected[] = {
        TOKEN_PLUS, TOKEN_MINUS, TOKEN_STAR, TOKEN_SLASH, TOKEN_PERCENT,
        TOKEN_PLUS_PLUS, TOKEN_MINUS_MINUS,
        TOKEN_PLUS_EQ, TOKEN_MINUS_EQ, TOKEN_MULTI_EQ, TOKEN_DIV_EQ, TOKEN_PERCENT_EQ,
        TOKEN_EQ_EQ, TOKEN_NOT_EQ, TOKEN_LT, TOKEN_LT_EQ, TOKEN_GT, TOKEN_GT_EQ,
        TOKEN_SHIFT_LEFT, TOKEN_SHIFT_RIGHT, TOKEN_SHIFT_LEFT_EQ, TOKEN_SHIFT_RIGHT_EQ,
        TOKEN_BIT_AND, TOKEN_BIT_OR, TOKEN_XOR, TOKEN_BIT_NOT,
        TOKEN_LOGICAL_AND, TOKEN_LOGICAL_OR,
        TOKEN_BIT_AND_EQ, TOKEN_BIT_OR_EQ, TOKEN_XOR_EQ,
        TOKEN_BANG, TOKEN_QUESTION, TOKEN_COLON, TOKEN_EQ, TOKEN_POW,
        TOKEN_PAREN_LEFT, TOKEN_PAREN_RIGHT,
        TOKEN_BRACE_LEFT, TOKEN_BRACE_RIGHT,
        TOKEN_CURLY_LEFT, TOKEN_CURLY_RIGHT,
        TOKEN_DOT, TOKEN_COMMA, TOKEN_SEMI, TOKEN_AT, TOKEN_HASH, TOKEN_DOLLAR,
        TOKEN_EOF,
    };

    Arena a = arena_new(4096);
    Lexer lex = make_lexer_cstr(&a, src);
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token t = lexer_next(&lex);
        EXPECT(t.type == expected[i],
               "op[%zu]: expected %d, got %d", i, expected[i], t.type);
        EXPECT(t.error == LEX_ERR_NONE, "op[%zu]: unexpected error %d", i, t.error);
    }
    arena_free(&a);
}

static void test_numeric_literals_valid(void) {
    const struct {
        const char *src;
        TokenType type;
        const char *decoded;
    } cases[] = {
        {"0", TOKEN_LIT_INT, "0"},
        {"007", TOKEN_LIT_INT, "007"},
        {"1_000_000", TOKEN_LIT_INT, "1000000"},
        {"0xff", TOKEN_LIT_INT, "0xff"},
        {"0xDE_AD_BE_EF", TOKEN_LIT_INT, "0xDEADBEEF"},
        {"0b1010_0101", TOKEN_LIT_INT, "0b10100101"},
        {"0o755", TOKEN_LIT_INT, "0o755"},
        {"0o1_2_3", TOKEN_LIT_INT, "0o123"},
        {"1.5", TOKEN_LIT_FLOAT, "1.5"},
        {"1_000.25_5", TOKEN_LIT_FLOAT, "1000.255"},
        {"1e10", TOKEN_LIT_FLOAT, "1e10"},
        {"1E+2", TOKEN_LIT_FLOAT, "1E+2"},
        {"1.0e-3", TOKEN_LIT_FLOAT, "1.0e-3"},
    };

    Arena a = arena_new(4096);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Lexer lex = make_lexer_cstr(&a, cases[i].src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == cases[i].type,
               "num '%s': expected %d, got %d", cases[i].src, cases[i].type, t.type);
        EXPECT(view_equals(t.view, cases[i].decoded, strlen(cases[i].decoded)),
               "num '%s': expected view '%s', got '%.*s'",
               cases[i].src, cases[i].decoded, (int)t.view.len, t.view.data);
        EXPECT(t.col == 1 && t.end_col == 1 + strlen(cases[i].src),
               "num '%s': span should reflect raw length %zu, got %zu..%zu",
               cases[i].src, strlen(cases[i].src), t.col, t.end_col);
        EXPECT(lexer_next(&lex).type == TOKEN_EOF, "num '%s': expected EOF", cases[i].src);
    }
    arena_free(&a);
}

static void test_numeric_literals_invalid(void) {
    const char *cases[] = {
        "0x", "0b", "0o",
        "0x_ff", "0xff_", "1__0", "1_",
        "0b102", "0o78", "0Xff",
        "1e", "1e+", "1.5e-", "1.5e_3",
        "123u32", "1.5f",
    };

    Arena a = arena_new(4096);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Lexer lex = make_lexer_cstr(&a, cases[i]);
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN, "invalid num '%s': expected TOKEN_UNKNOWN", cases[i]);
        EXPECT(t.error == LEX_ERR_INVALID_NUMBER,
               "invalid num '%s': expected LEX_ERR_INVALID_NUMBER, got %d", cases[i], t.error);
        EXPECT(t.col == 1 && t.end_col == 1 + strlen(cases[i]),
               "invalid num '%s': bad span %zu..%zu", cases[i], t.col, t.end_col);
        EXPECT(lexer_next(&lex).type == TOKEN_EOF, "invalid num '%s': expected EOF", cases[i]);
    }
    arena_free(&a);
}

static void test_string_literals_valid(void) {
    Arena a = arena_new(4096);

    // All valid escape sequences including embedded \0
    {
        const char *src = "\"a\\nb\\tc\\r\\\\\\\"\\'\\0z\"";
        const char expected[] = { 'a', '\n', 'b', '\t', 'c', '\r', '\\', '"', '\'', '\0', 'z' };
        Lexer lex = make_lexer_cstr(&a, src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_LIT_STR, "expected TOKEN_LIT_STR, got %d", t.type);
        EXPECT(view_equals(t.view, expected, sizeof(expected)), "decoded string mismatch");
        EXPECT(t.line == 1 && t.col == 1 && t.end_line == 1 &&
               t.end_col == 1 + strlen(src),
               "string span mismatch: %zu:%zu-%zu:%zu", t.line, t.col, t.end_line, t.end_col);
    }

    // String interpolation marker ${ produces TOKEN_LIT_STR_INTERP
    {
        const char *src = "\"hello ${name}\"";
        Lexer lex = make_lexer_cstr(&a, src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_LIT_STR_INTERP, "expected TOKEN_LIT_STR_INTERP, got %d", t.type);
        EXPECT(view_equals(t.view, "hello ${name}", 13), "interp view mismatch");
    }

    // Empty string
    {
        Lexer lex = make_lexer_cstr(&a, "\"\"");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_LIT_STR, "expected TOKEN_LIT_STR");
        EXPECT(t.view.len == 0, "expected empty decoded string");
        EXPECT(t.col == 1 && t.end_col == 3, "expected 1..3 span");
    }

    arena_free(&a);
}

static void test_string_literals_invalid(void) {
    Arena a = arena_new(4096);

    // Unterminated at EOF
    {
        Lexer lex = make_lexer_cstr(&a, "\"hello");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_UNTERMINATED_STRING,
               "expected LEX_ERR_UNTERMINATED_STRING, got type=%d err=%d", t.type, t.error);
        EXPECT(t.line == 1 && t.col == 1 && t.end_line == 1 && t.end_col == 7,
               "bad span %zu:%zu-%zu:%zu", t.line, t.col, t.end_line, t.end_col);
        EXPECT(lexer_next(&lex).type == TOKEN_EOF, "expected EOF");
    }

    // Unterminated by newline + recovery on next line
    {
        Lexer lex = make_lexer_cstr(&a, "\"hello\nnext");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_UNTERMINATED_STRING,
               "expected LEX_ERR_UNTERMINATED_STRING");
        EXPECT(t.line == 1 && t.col == 1 && t.end_line == 1 && t.end_col == 7,
               "newline must not be consumed into string span");

        Token next = lexer_next(&lex);
        EXPECT(next.type == TOKEN_IDENT && view_equals(next.view, "next", 4),
               "expected recovery to 'next'");
        EXPECT(next.line == 2 && next.col == 1 && next.end_line == 2 && next.end_col == 5,
               "bad recovery span %zu:%zu-%zu:%zu",
               next.line, next.col, next.end_line, next.end_col);
    }

    // Unterminated by CRLF + recovery
    {
        Lexer lex = make_lexer_cstr(&a, "\"hi\r\nok");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_UNTERMINATED_STRING,
               "expected LEX_ERR_UNTERMINATED_STRING on CRLF");
        EXPECT(t.line == 1 && t.col == 1 && t.end_line == 1 && t.end_col == 4,
               "CR must not be consumed into string span");
        Token next = lexer_next(&lex);
        EXPECT(next.type == TOKEN_IDENT && next.line == 2 && next.col == 1,
               "expected recovery at 2:1, got %zu:%zu", next.line, next.col);
    }

    // Invalid escape sequence
    {
        Lexer lex = make_lexer_cstr(&a, "\"bad\\q\" ok");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_INVALID_ESCAPE,
               "expected LEX_ERR_INVALID_ESCAPE, got %d", t.error);
        Token next = lexer_next(&lex);
        EXPECT(next.type == TOKEN_IDENT && view_equals(next.view, "ok", 2),
               "expected recovery after invalid escape");
    }

    // Trailing backslash before EOF
    {
        Lexer lex = make_lexer_cstr(&a, "\"abc\\");
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_UNTERMINATED_STRING,
               "expected LEX_ERR_UNTERMINATED_STRING for trailing backslash");
    }

    // Embedded raw NUL byte inside string literal
    {
        const char raw[] = { '"', 'a', '\0', 'b', '"' };
        Lexer lex = make_lexer(&a, raw, sizeof(raw));
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_INVALID_CHAR,
               "expected LEX_ERR_INVALID_CHAR for embedded NUL, got type=%d err=%d",
               t.type, t.error);
    }

    arena_free(&a);
}

static void test_char_literals(void) {
    Arena a = arena_new(4096);

    // Valid char literals
    const struct {
        const char *src;
        char decoded;
    } valid_cases[] = {
        {"'A'", 'A'},
        {"'\\n'", '\n'},
        {"'\\t'", '\t'},
        {"'\\r'", '\r'},
        {"'\\\\'", '\\'},
        {"'\\\"'", '"'},
        {"'\\''", '\''},
        {"'\\0'", '\0'},
    };

    for (size_t i = 0; i < sizeof(valid_cases) / sizeof(valid_cases[0]); i++) {
        Lexer lex = make_lexer_cstr(&a, valid_cases[i].src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_LIT_CHAR, "char '%s': expected TOKEN_LIT_CHAR", valid_cases[i].src);
        EXPECT(t.view.len == 1 && t.view.data[0] == valid_cases[i].decoded,
               "char '%s': decoded byte mismatch", valid_cases[i].src);
        EXPECT(t.col == 1 && t.end_col == 1 + strlen(valid_cases[i].src),
               "char '%s': span mismatch %zu..%zu", valid_cases[i].src, t.col, t.end_col);
    }

    // Invalid char literals
    const struct {
        const char *src;
        LexErrorKind err;
    } invalid_cases[] = {
        {"''", LEX_ERR_EMPTY_CHAR},
        {"'ab'", LEX_ERR_MULTIBYTE_CHAR},
        {"'\xC3\xA9'", LEX_ERR_MULTIBYTE_CHAR}, // UTF-8 'é' (2 bytes)
        {"'\\q'", LEX_ERR_INVALID_ESCAPE},
        {"'a", LEX_ERR_UNTERMINATED_CHAR},
        {"'", LEX_ERR_UNTERMINATED_CHAR},
        {"'\\'", LEX_ERR_UNTERMINATED_CHAR},
        {"'a\n", LEX_ERR_UNTERMINATED_CHAR},
    };

    for (size_t i = 0; i < sizeof(invalid_cases) / sizeof(invalid_cases[0]); i++) {
        Lexer lex = make_lexer_cstr(&a, invalid_cases[i].src);
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == invalid_cases[i].err,
               "invalid char '%s': expected err %d, got type=%d err=%d",
               invalid_cases[i].src, invalid_cases[i].err, t.type, t.error);
    }

    arena_free(&a);
}

static void test_comments(void) {
    Arena a = arena_new(4096);

    // Line comments, single-line & multi-line block comments, // inside block comment, non-nesting
    {
        const char *src =
            "// line comment\n"
            "int /* inline */ a;\n"
            "/* multi\n"
            "   // not a line comment\n"
            "   line */ b;\n"
            "/* outer /* inner */ c;\n"
            "/**/ d // trailing comment without newline";

        Lexer lex = make_lexer_cstr(&a, src);

        Token t1 = lexer_next(&lex);
        EXPECT(t1.type == TOKEN_SIGNED_INT && t1.line == 2 && t1.col == 1,
               "expected 'int' at 2:1, got %zu:%zu", t1.line, t1.col);

        Token t2 = lexer_next(&lex);
        EXPECT(t2.type == TOKEN_IDENT && view_equals(t2.view, "a", 1) &&
               t2.line == 2 && t2.col == 18,
               "expected 'a' at 2:18, got %zu:%zu", t2.line, t2.col);
        EXPECT(lexer_next(&lex).type == TOKEN_SEMI, "expected ';'");

        Token t3 = lexer_next(&lex);
        EXPECT(t3.type == TOKEN_IDENT && view_equals(t3.view, "b", 1) &&
               t3.line == 5 && t3.col == 12,
               "expected 'b' at 5:12, got %zu:%zu", t3.line, t3.col);
        EXPECT(lexer_next(&lex).type == TOKEN_SEMI, "expected ';'");

        // Non-nesting: first */ ends the comment, so 'c' is lexed
        Token t4 = lexer_next(&lex);
        EXPECT(t4.type == TOKEN_IDENT && view_equals(t4.view, "c", 1) &&
               t4.line == 6 && t4.col == 22,
               "expected 'c' at 6:22, got %zu:%zu", t4.line, t4.col);
        EXPECT(lexer_next(&lex).type == TOKEN_SEMI, "expected ';'");

        Token t5 = lexer_next(&lex);
        EXPECT(t5.type == TOKEN_IDENT && view_equals(t5.view, "d", 1) &&
               t5.line == 7 && t5.col == 6,
               "expected 'd' at 7:6, got %zu:%zu", t5.line, t5.col);

        Token eof = lexer_next(&lex);
        EXPECT(eof.type == TOKEN_EOF && eof.line == 7, "expected EOF on line 7");
    }

    // Unterminated block comment at EOF
    {
        const char *src = "int x;\n/* unterminated\ncomment";
        Lexer lex = make_lexer_cstr(&a, src);
        EXPECT(lexer_next(&lex).type == TOKEN_SIGNED_INT, "expected int");
        EXPECT(lexer_next(&lex).type == TOKEN_IDENT, "expected x");
        EXPECT(lexer_next(&lex).type == TOKEN_SEMI, "expected ;");

        Token err = lexer_next(&lex);
        EXPECT(err.type == TOKEN_UNKNOWN && err.error == LEX_ERR_UNTERMINATED_COMMENT,
               "expected LEX_ERR_UNTERMINATED_COMMENT, got type=%d err=%d",
               err.type, err.error);
        EXPECT(err.line == 2 && err.col == 1 && err.end_line == 3 && err.end_col == 8,
               "unterminated comment span mismatch: %zu:%zu-%zu:%zu",
               err.line, err.col, err.end_line, err.end_col);

        EXPECT(lexer_next(&lex).type == TOKEN_EOF, "expected EOF after unterminated comment");
    }

    // Tricky `/*/` is NOT a closed block comment
    {
        Lexer lex = make_lexer_cstr(&a, "/*/");
        Token err = lexer_next(&lex);
        EXPECT(err.type == TOKEN_UNKNOWN && err.error == LEX_ERR_UNTERMINATED_COMMENT,
               "/*/: expected LEX_ERR_UNTERMINATED_COMMENT");
        EXPECT(err.line == 1 && err.col == 1 && err.end_line == 1 && err.end_col == 4,
               "/*/: bad span %zu:%zu-%zu:%zu", err.line, err.col, err.end_line, err.end_col);
    }

    arena_free(&a);
}

static void test_invalid_characters_and_recovery(void) {
    Arena a = arena_new(4096);

    // Invalid ASCII symbols (` and \), control byte, embedded NUL, and UTF-8 char
    const char raw[] = {
        '`', ' ', '\\', ' ', '\x01', ' ', '\0', ' ',
        (char)0xE2, (char)0x82, (char)0xAC, // UTF-8 '€' (3 bytes -> 1 token)
        ' ', 'o', 'k'
    };

    Lexer lex = make_lexer(&a, raw, sizeof(raw));

    for (int i = 0; i < 5; i++) {
        Token t = lexer_next(&lex);
        EXPECT(t.type == TOKEN_UNKNOWN && t.error == LEX_ERR_INVALID_CHAR,
               "invalid[%d]: expected LEX_ERR_INVALID_CHAR, got type=%d err=%d",
               i, t.type, t.error);
    }

    Token ok = lexer_next(&lex);
    EXPECT(ok.type == TOKEN_IDENT && view_equals(ok.view, "ok", 2),
           "expected recovery to 'ok'");
    EXPECT(lexer_next(&lex).type == TOKEN_EOF, "expected EOF");

    arena_free(&a);
}

static void test_source_locations_and_eof(void) {
    Arena a = arena_new(4096);

    const char *src = "int\tx = 1_000;\r\n\"a\\nb\"\n";
    Lexer lex = make_lexer_cstr(&a, src);

    Token t_int = lexer_next(&lex);
    EXPECT(t_int.line == 1 && t_int.col == 1 && t_int.end_line == 1 && t_int.end_col == 4,
           "int span: %zu:%zu-%zu:%zu", t_int.line, t_int.col, t_int.end_line, t_int.end_col);

    Token t_x = lexer_next(&lex);
    EXPECT(t_x.line == 1 && t_x.col == 5 && t_x.end_line == 1 && t_x.end_col == 6,
           "x span: %zu:%zu-%zu:%zu", t_x.line, t_x.col, t_x.end_line, t_x.end_col);

    Token t_eq = lexer_next(&lex);
    EXPECT(t_eq.line == 1 && t_eq.col == 7 && t_eq.end_line == 1 && t_eq.end_col == 8,
           "= span: %zu:%zu-%zu:%zu", t_eq.line, t_eq.col, t_eq.end_line, t_eq.end_col);

    Token t_num = lexer_next(&lex);
    EXPECT(t_num.line == 1 && t_num.col == 9 && t_num.end_line == 1 && t_num.end_col == 14,
           "1_000 span: %zu:%zu-%zu:%zu", t_num.line, t_num.col, t_num.end_line, t_num.end_col);

    Token t_semi = lexer_next(&lex);
    EXPECT(t_semi.line == 1 && t_semi.col == 14 && t_semi.end_line == 1 && t_semi.end_col == 15,
           "; span: %zu:%zu-%zu:%zu", t_semi.line, t_semi.col, t_semi.end_line, t_semi.end_col);

    Token t_str = lexer_next(&lex);
    EXPECT(t_str.line == 2 && t_str.col == 1 && t_str.end_line == 2 && t_str.end_col == 7,
           "\"a\\nb\" span: %zu:%zu-%zu:%zu", t_str.line, t_str.col, t_str.end_line, t_str.end_col);

    Token eof1 = lexer_next(&lex);
    EXPECT(eof1.type == TOKEN_EOF && eof1.line == 3 && eof1.col == 1 &&
           eof1.end_line == 3 && eof1.end_col == 1,
           "EOF span: %zu:%zu-%zu:%zu", eof1.line, eof1.col, eof1.end_line, eof1.end_col);

    // Repeated EOF stays at same location
    Token eof2 = lexer_next(&lex);
    EXPECT(eof2.type == TOKEN_EOF && eof2.line == 3 && eof2.col == 1,
           "second EOF span: %zu:%zu", eof2.line, eof2.col);

    arena_free(&a);
}

int main(void) {
    printf("Running test_lexer...\n");
    RUN_TEST(test_keywords_and_identifiers);
    RUN_TEST(test_operators_and_punctuation);
    RUN_TEST(test_numeric_literals_valid);
    RUN_TEST(test_numeric_literals_invalid);
    RUN_TEST(test_string_literals_valid);
    RUN_TEST(test_string_literals_invalid);
    RUN_TEST(test_char_literals);
    RUN_TEST(test_comments);
    RUN_TEST(test_invalid_characters_and_recovery);
    RUN_TEST(test_source_locations_and_eof);

    printf("test_lexer: %d/%d passed\n", tests_run - tests_failed, tests_run);
    return tests_failed == 0 ? 0 : 1;
}
