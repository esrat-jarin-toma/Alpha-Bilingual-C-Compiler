/* token-table.h : token stream captured by the lexical phase (Phase 1 output) */
#ifndef BHASHAC_TOKENS_H
#define BHASHAC_TOKENS_H

#include "common-utils.h"

typedef struct Tok {
  char *lexeme;
  char *kind;      /* KEYWORD, IDENTIFIER, INT_LITERAL, OPERATOR, ... */
  char *note;      /* e.g. the English equivalent of a বাংলা keyword   */
  int   line, col;
  struct Tok *next;
} Tok;

void  tok_reset(void);
void  tok_add(const char *lexeme, const char *kind, const char *note,
              int line, int col);
Tok  *tok_list(void);
int   tok_count(void);

/* bilingual keyword table */
typedef struct {
  const char *word;     /* source spelling (English or বাংলা) */
  const char *english;  /* canonical English keyword           */
  int         token;    /* bison token id                      */
} Keyword;

const Keyword *kw_lookup(const char *word);
const Keyword *kw_table(int *count);

/* বাংলা numerals ০১২৩৪৫৬৭৮৯ -> ASCII */
char *normalize_digits(const char *s);

#endif
