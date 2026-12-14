#ifndef SI_LEXER_H
#define SI_LEXER_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef enum {
    /* Delimitadores */
    TOKEN_LBRACE = 0,       /* { */
    TOKEN_RBRACE,           /* } */
    TOKEN_LPAREN,           /* ( */
    TOKEN_RPAREN,           /* ) */
    TOKEN_LBRACKET,         /* [ */
    TOKEN_RBRACKET,         /* ] */
    TOKEN_COMMA,            /* , */
    TOKEN_DOT,              /* . */
    TOKEN_SEMICOLON,        /* ; (opcional) */

    /* Operadores aritméticos, atribuição composta e lógicos */
    TOKEN_PLUS,             /* + */
    TOKEN_PLUS_EQUAL,       /* += */
    TOKEN_MINUS,            /* - */
    TOKEN_MINUS_EQUAL,      /* -= */
    TOKEN_STAR,             /* * */
    TOKEN_STAR_EQUAL,       /* *= */
    TOKEN_SLASH,            /* / */
    TOKEN_SLASH_EQUAL,      /* /= */
    TOKEN_BANG,             /* ! */
    TOKEN_BANG_EQUAL,       /* != */
    TOKEN_EQUAL,            /* = */
    TOKEN_EQUAL_EQUAL,      /* == */
    TOKEN_LESS,             /* < */
    TOKEN_LESS_EQUAL,       /* <= */
    TOKEN_GREATER,          /* > */
    TOKEN_GREATER_EQUAL,    /* >= */
    TOKEN_AND_AND,          /* && */
    TOKEN_OR_OR,            /* || */

    /* Literais e identificadores */
    TOKEN_IDENTIFIER,
    TOKEN_INT_LIT,
    TOKEN_FLOAT_LIT,
    TOKEN_STRING_LIT,

    /* Palavras-chave de tipos */
    TOKEN_KW_INT,
    TOKEN_KW_FLOAT,
    TOKEN_KW_BOOL,
    TOKEN_KW_STR,
    TOKEN_KW_VEC2,
    TOKEN_KW_VEC3,
    TOKEN_KW_QUAT,
    TOKEN_KW_COLOR,
    TOKEN_KW_ENTITY,
    TOKEN_KW_CLIP,
    TOKEN_KW_SCENE,

    /* Palavras-chave de controle, funções, structs e lógica */
    TOKEN_KW_IF,
    TOKEN_KW_ELSE,
    TOKEN_KW_WHILE,
    TOKEN_KW_FOR,
    TOKEN_KW_BREAK,
    TOKEN_KW_CONTINUE,
    TOKEN_KW_FN,
    TOKEN_KW_RETURN,
    TOKEN_KW_STRUCT,
    TOKEN_KW_TRUE,
    TOKEN_KW_FALSE,
    TOKEN_KW_AND,
    TOKEN_KW_OR,
    TOKEN_KW_NOT,

    /* Controle */
    TOKEN_EOF,
    TOKEN_ERROR
} SiTokenType;

typedef struct {
    SiTokenType type;
    const char* start;
    uint32_t    length;
    uint32_t    line;
    bool        preceded_by_newline;
} SiToken;

typedef struct {
    const char* start;
    const char* current;
    uint32_t    line;
    bool        saw_newline;
} SiLexer;

void    si_lexer_init(SiLexer* lexer, const char* source);
SiToken si_lexer_next_token(SiLexer* lexer);

#endif /* SI_LEXER_H */
