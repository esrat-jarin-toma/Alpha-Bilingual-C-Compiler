/* symbol-table.c : scope stack implementation */
#include "symbol-table.h"

#define MAX_SCOPE 64

static Sym *g_live[MAX_SCOPE];          /* per-scope linked list */
static char g_names[MAX_SCOPE][64];
static int  g_depth = 0;
static Sym *g_hist_head, *g_hist_tail;  /* full history for the UI panel */
static int  g_offset[MAX_SCOPE];

void st_reset(void) {
  for (int i = 0; i < MAX_SCOPE; i++) { g_live[i] = NULL; g_offset[i] = 0; }
  g_depth = 0;
  snprintf(g_names[0], 64, "global");
  g_hist_head = g_hist_tail = NULL;
}

void st_push(const char *scope_name) {
  if (g_depth + 1 >= MAX_SCOPE) return;
  g_depth++;
  g_live[g_depth] = NULL;
  g_offset[g_depth] = 0;
  snprintf(g_names[g_depth], 64, "%s", scope_name ? scope_name : "block");
}

void st_pop(void) { if (g_depth > 0) g_live[g_depth--] = NULL; }
int  st_depth(void) { return g_depth; }

Sym *st_declare(const char *name, int type, int line) {
  Sym *s = (Sym *)calloc(1, sizeof(Sym));
  s->name  = strdup(name);
  s->type  = type;
  s->line  = line;
  s->scope = g_depth;
  s->offset = (g_offset[g_depth] += 4);
  snprintf(s->scope_name, sizeof s->scope_name, "%s", g_names[g_depth]);

  /* live chain (shadowing-aware lookup) */
  s->next = g_live[g_depth];
  g_live[g_depth] = s;

  /* declaration-order history chain used by the Symbol Table panel */
  if (!g_hist_head) g_hist_head = g_hist_tail = s;
  else { g_hist_tail->hnext = s; g_hist_tail = s; }
  return s;
}

Sym *st_lookup(const char *name) {
  for (int d = g_depth; d >= 0; d--)
    for (Sym *s = g_live[d]; s; s = s->next)
      if (strcmp(s->name, name) == 0) return s;
  return NULL;
}

Sym *st_lookup_current(const char *name) {
  for (Sym *s = g_live[g_depth]; s; s = s->next)
    if (strcmp(s->name, name) == 0) return s;
  return NULL;
}

Sym *st_all(void) { return g_hist_head; }
