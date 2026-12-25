#pragma once

#include "../ast.h"
#include "../utils.h"

typedef struct {
    const char *start;
    const char *current;
    const char *end;
    size_t line;
    size_t col;
    Arena *arena;
} Lexer;

Lexer lexer_new(StringStream ss, Arena *a);
Token lexer_next(Lexer *lex);
const char *lex_error_message(LexErrorKind err);
