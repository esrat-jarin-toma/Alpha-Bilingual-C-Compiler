/* ============================================================
 *  BhashaC  —  Bilingual (English + বাংলা) C Compiler
 *  common-utils.h : shared types, dynamic buffers, diagnostics
 *  Language: C99   |   Frontend generators: flex + bison
 * ============================================================ */
#ifndef BHASHAC_COMMON_H
#define BHASHAC_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- data types ---------- */
enum { T_ERR = 0, T_INT, T_FLOAT, T_CHAR, T_VOID, T_STR, T_STRUCT };
const char *type_name(int t);

/* ---------- growable text buffer ---------- */
typedef struct {
  char  *data;
  size_t len, cap;
} Buf;

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_puts(Buf *b, const char *s);
void buf_putc(Buf *b, char c);
void buf_printf(Buf *b, const char *fmt, ...);
void buf_json(Buf *b, const char *s); /* escaped, no quotes */

/* ---------- diagnostics ---------- */
typedef struct Diag {
  char  phase[32];   /* lexical | syntax | semantic */
  char  level[16];   /* error | warning */
  int   line, col;
  char *msg_en;
  char *msg_bn;
  struct Diag *next;
} Diag;

void  diag_add(const char *phase, const char *level, int line, int col,
               const char *en, const char *bn);
Diag *diag_list(void);
int   diag_error_count(void);
void  diag_reset(void);

#endif
