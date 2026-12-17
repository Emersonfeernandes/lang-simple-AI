#include "si_lexer.h"
#include <string.h>

static bool is_at_end(const SiLexer* lexer) {
    return *lexer->current == '\0';
}

static char advance(SiLexer* lexer) {
    lexer->current++;
    return lexer->current[-1];
}

static char peek(const SiLexer* lexer) {
    return *lexer->current;
}

static char peek_next(const SiLexer* lexer) {
    if (is_at_end(lexer)) return '\0';
    return lexer->current[1];
}

static bool match(SiLexer* lexer, char expected) {
    if (is_at_end(lexer)) return false;
    if (*lexer->current != expected) return false;
    lexer->current++;
    return true;
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool is_alpha(char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           c == '_';
}

static SiToken make_token(const SiLexer* lexer, SiTokenType type) {
    SiToken token;
    token.type = type;
    token.start = lexer->start;
    token.length = (uint32_t)(lexer->current - lexer->start);
    token.line = lexer->line;
    token.preceded_by_newline = lexer->saw_newline;
    return token;
}

static SiToken error_token(const SiLexer* lexer, const char* message) {
    SiToken token;
    token.type = TOKEN_ERROR;
    token.start = message;
    token.length = (uint32_t)strlen(message);
    token.line = lexer->line;
    token.preceded_by_newline = lexer->saw_newline;
    return token;
}

static void skip_whitespace_and_comments(SiLexer* lexer) {
    for (;;) {
        char c = peek(lexer);
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
                advance(lexer);
                break;
            case '\n':
                lexer->line++;
                lexer->saw_newline = true;
                advance(lexer);
                break;
            case '#':
                /* Python-style comment until end of line */
                while (peek(lexer) != '\n' && !is_at_end(lexer)) {
                    advance(lexer);
                }
                break;
            default:
                return;
        }
    }
}

static SiTokenType check_keyword(const SiLexer* lexer, uint32_t offset,
                                 uint32_t length, const char* rest,
                                 SiTokenType type) {
    if ((uint32_t)(lexer->current - lexer->start) == offset + length &&
        memcmp(lexer->start + offset, rest, length) == 0) {
        return type;
    }
    return TOKEN_IDENTIFIER;
}

static SiTokenType identifier_type(const SiLexer* lexer) {
    switch (lexer->start[0]) {
        case 'a':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'b': return check_keyword(lexer, 2, 6, "stract", TOKEN_KW_ABSTRACT);
                    case 'n': return check_keyword(lexer, 2, 1, "d",      TOKEN_KW_AND);
                }
            }
            break;
        case 'b':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'o': return check_keyword(lexer, 2, 2, "ol",  TOKEN_KW_BOOL);
                    case 'r': return check_keyword(lexer, 2, 3, "eak", TOKEN_KW_BREAK);
                }
            }
            break;
        case 'c':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'l':
                        if (lexer->current - lexer->start > 2) {
                            switch (lexer->start[2]) {
                                case 'a': return check_keyword(lexer, 3, 2, "ss", TOKEN_KW_CLASS);
                                case 'i': return check_keyword(lexer, 3, 1, "p",  TOKEN_KW_CLIP);
                            }
                        }
                        break;
                    case 'o':
                        if (lexer->current - lexer->start > 2) {
                            switch (lexer->start[2]) {
                                case 'l': return check_keyword(lexer, 3, 2, "or",    TOKEN_KW_COLOR);
                                case 'n': return check_keyword(lexer, 3, 5, "tinue", TOKEN_KW_CONTINUE);
                            }
                        }
                        break;
                }
            }
            break;
        case 'e':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'l': return check_keyword(lexer, 2, 2, "se",   TOKEN_KW_ELSE);
                    case 'n': return check_keyword(lexer, 2, 4, "tity", TOKEN_KW_ENTITY);
                }
            }
            break;
        case 'f':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'a': return check_keyword(lexer, 2, 3, "lse", TOKEN_KW_FALSE);
                    case 'l': return check_keyword(lexer, 2, 3, "oat", TOKEN_KW_FLOAT);
                    case 'n': return check_keyword(lexer, 2, 0, "",    TOKEN_KW_FN);
                    case 'o': return check_keyword(lexer, 2, 1, "r",   TOKEN_KW_FOR);
                    case 'r': return check_keyword(lexer, 2, 2, "om",  TOKEN_KW_FROM);
                }
            }
            break;
        case 'i':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'f': return check_keyword(lexer, 2, 0, "",  TOKEN_KW_IF);
                    case 'n': return check_keyword(lexer, 2, 1, "t", TOKEN_KW_INT);
                }
            }
            break;
        case 'n': return check_keyword(lexer, 1, 2, "ot",    TOKEN_KW_NOT);
        case 'o':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'r': return check_keyword(lexer, 2, 0, "",      TOKEN_KW_OR);
                    case 'v': return check_keyword(lexer, 2, 6, "erride", TOKEN_KW_OVERRIDE);
                }
            }
            break;
        case 'q': return check_keyword(lexer, 1, 3, "uat",   TOKEN_KW_QUAT);
        case 'r': return check_keyword(lexer, 1, 5, "eturn", TOKEN_KW_RETURN);
        case 's':
            if (lexer->current - lexer->start > 1) {
                switch (lexer->start[1]) {
                    case 'c': return check_keyword(lexer, 2, 3, "ene", TOKEN_KW_SCENE);
                    case 't':
                        if (lexer->current - lexer->start == 3 &&
                            lexer->start[2] == 'r') {
                            return TOKEN_KW_STR;
                        }
                        return check_keyword(lexer, 2, 4, "ruct", TOKEN_KW_STRUCT);
                }
            }
            break;
        case 't': return check_keyword(lexer, 1, 3, "rue",   TOKEN_KW_TRUE);
        case 'u': return check_keyword(lexer, 1, 2, "se",    TOKEN_KW_USE);
        case 'v':
            if (lexer->current - lexer->start == 4 &&
                memcmp(lexer->start + 1, "ec", 2) == 0) {
                if (lexer->start[3] == '2') return TOKEN_KW_VEC2;
                if (lexer->start[3] == '3') return TOKEN_KW_VEC3;
            }
            break;
        case 'w': return check_keyword(lexer, 1, 4, "hile",  TOKEN_KW_WHILE);
    }
    return TOKEN_IDENTIFIER;
}

static SiToken scan_identifier(SiLexer* lexer) {
    while (is_alpha(peek(lexer)) || is_digit(peek(lexer))) {
        advance(lexer);
    }
    return make_token(lexer, identifier_type(lexer));
}

static SiToken scan_number(SiLexer* lexer) {
    bool is_float = false;

    while (is_digit(peek(lexer))) {
        advance(lexer);
    }

    if (peek(lexer) == '.' && is_digit(peek_next(lexer))) {
        is_float = true;
        advance(lexer); /* consume '.' */
        while (is_digit(peek(lexer))) {
            advance(lexer);
        }
    }

    return make_token(lexer, is_float ? TOKEN_FLOAT_LIT : TOKEN_INT_LIT);
}

static SiToken scan_string(SiLexer* lexer) {
    while (peek(lexer) != '"' && !is_at_end(lexer)) {
        if (peek(lexer) == '\n') {
            return error_token(lexer, "String literal nao terminada na linha.");
        }
        if (peek(lexer) == '\\' && peek_next(lexer) != '\0') {
            advance(lexer); /* skip escape backslash */
        }
        advance(lexer);
    }

    if (is_at_end(lexer)) {
        return error_token(lexer, "String literal nao terminada antes do fim do arquivo.");
    }

    advance(lexer); /* closing quote '"' */
    return make_token(lexer, TOKEN_STRING_LIT);
}

void si_lexer_init(SiLexer* lexer, const char* source) {
    lexer->start = source;
    lexer->current = source;
    lexer->line = 1;
    lexer->saw_newline = false;
}

SiToken si_lexer_next_token(SiLexer* lexer) {
    lexer->saw_newline = false;
    skip_whitespace_and_comments(lexer);
    lexer->start = lexer->current;

    if (is_at_end(lexer)) {
        return make_token(lexer, TOKEN_EOF);
    }

    char c = advance(lexer);

    if (is_alpha(c)) return scan_identifier(lexer);
    if (is_digit(c)) return scan_number(lexer);

    switch (c) {
        case '{': return make_token(lexer, TOKEN_LBRACE);
        case '}': return make_token(lexer, TOKEN_RBRACE);
        case '(': return make_token(lexer, TOKEN_LPAREN);
        case ')': return make_token(lexer, TOKEN_RPAREN);
        case '[': return make_token(lexer, TOKEN_LBRACKET);
        case ']': return make_token(lexer, TOKEN_RBRACKET);
        case ',': return make_token(lexer, TOKEN_COMMA);
        case '.': return make_token(lexer, TOKEN_DOT);
        case ':': return make_token(lexer, TOKEN_COLON);
        case ';': return make_token(lexer, TOKEN_SEMICOLON);
        case '+':
            if (match(lexer, '+')) return make_token(lexer, TOKEN_PLUS_PLUS);
            return make_token(lexer, match(lexer, '=') ? TOKEN_PLUS_EQUAL  : TOKEN_PLUS);
        case '-':
            if (match(lexer, '-')) return make_token(lexer, TOKEN_MINUS_MINUS);
            return make_token(lexer, match(lexer, '=') ? TOKEN_MINUS_EQUAL : TOKEN_MINUS);
        case '*': return make_token(lexer, match(lexer, '=') ? TOKEN_STAR_EQUAL  : TOKEN_STAR);
        case '/': return make_token(lexer, match(lexer, '=') ? TOKEN_SLASH_EQUAL : TOKEN_SLASH);
        case '!':
            return make_token(lexer, match(lexer, '=') ? TOKEN_BANG_EQUAL : TOKEN_BANG);
        case '=':
            return make_token(lexer, match(lexer, '=') ? TOKEN_EQUAL_EQUAL : TOKEN_EQUAL);
        case '<':
            return make_token(lexer, match(lexer, '=') ? TOKEN_LESS_EQUAL : TOKEN_LESS);
        case '>':
            return make_token(lexer, match(lexer, '=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER);
        case '&':
            if (match(lexer, '&')) return make_token(lexer, TOKEN_AND_AND);
            return error_token(lexer, "Caractere inesperado '&'. Voce quis dizer '&&'?");
        case '|':
            if (match(lexer, '|')) return make_token(lexer, TOKEN_OR_OR);
            return error_token(lexer, "Caractere inesperado '|'. Voce quis dizer '||'?");
        case '"':
            return scan_string(lexer);
    }

    return error_token(lexer, "Caractere inesperado no codigo fonte.");
}
