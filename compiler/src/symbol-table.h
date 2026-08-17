/* symbol-table.h : scoped symbol table (shared by semantic analysis + codegen) */
#ifndef BHASHAC_SYMTAB_H
#define BHASHAC_SYMTAB_H

#include "common-utils.h"

typedef struct Sym {
  char *name;
  int   type;
  int   is_func;
  int   is_arr;
  int   ptr;
  int   sid;
  int   arrsize;
  int   nparams;
  int   ptype[8];    /* parameter kinds: 0 = numeric, 1 = string, 2 = struct */
  int   scope;      /* 0 = global */
  char  scope_name[64];
  int   line;
  int   offset;     /* stack / data offset used by the code generator */
  struct Sym *next;
  struct Sym *hnext;   /* declaration-order history chain */
} Sym;

void  st_reset(void);
void  st_push(const char *scope_name);
void  st_pop(void);
int   st_depth(void);
Sym  *st_declare(const char *name, int type, int line);
Sym  *st_lookup(const char *name);            /* all visible scopes */
Sym  *st_lookup_current(const char *name);    /* innermost scope only */
Sym  *st_all(void);                           /* every symbol ever declared */

#endif
