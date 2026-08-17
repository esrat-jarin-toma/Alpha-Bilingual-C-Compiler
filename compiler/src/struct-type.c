/* ============================================================
 *  struct-type.c  —  struct type registry
 *  Filled in by the semantic phase, read by the code generator
 *  and by the execution engine.
 * ============================================================ */
#include "ast.h"

#define MAX_STRUCTS 64

static StructDef g_sd[MAX_STRUCTS];
static int       g_n;

void sdef_reset(void) {
  for (int i = 0; i < g_n; i++) {
    Field *f = g_sd[i].fields;
    while (f) { Field *nx = f->next; free(f->name); free(f); f = nx; }
    free(g_sd[i].tag);
  }
  memset(g_sd, 0, sizeof g_sd);
  g_n = 0;
}

int sdef_find(const char *tag) {
  if (!tag) return -1;
  for (int i = 0; i < g_n; i++)
    if (g_sd[i].tag && !strcmp(g_sd[i].tag, tag)) return i;
  return -1;
}

int sdef_add(const char *tag, int line) {
  if (sdef_find(tag) >= 0 || g_n >= MAX_STRUCTS) return -1;
  g_sd[g_n].tag = strdup(tag ? tag : "");
  g_sd[g_n].fields = NULL;
  g_sd[g_n].slots = 0;
  g_sd[g_n].line = line;
  return g_n++;
}

StructDef *sdef_get(int id) {
  if (id < 0 || id >= g_n) return NULL;
  return &g_sd[id];
}

int sdef_count(void) { return g_n; }

Field *sdef_field(int id, const char *name) {
  StructDef *s = sdef_get(id);
  if (!s || !name) return NULL;
  for (Field *f = s->fields; f; f = f->next)
    if (!strcmp(f->name, name)) return f;
  return NULL;
}

int type_slots(int type, int sid, int ptr) {
  if (ptr) return 1;
  if (type == T_STRUCT) {
    StructDef *s = sdef_get(sid);
    return s && s->slots > 0 ? s->slots : 1;
  }
  return 1;
}

void sdef_add_field(int id, const char *name, int type, int sid,
                    int ptr, int is_arr, int arrsize) {
  StructDef *s = sdef_get(id);
  if (!s) return;
  Field *f = (Field *)calloc(1, sizeof(Field));
  f->name = strdup(name ? name : "");
  f->type = type;
  f->sid = sid;
  f->ptr = ptr;
  f->is_arr = is_arr;
  f->arrsize = is_arr ? (arrsize > 0 ? arrsize : 1) : 0;
  int unit = type_slots(type, sid, ptr);
  f->slots = is_arr ? unit * f->arrsize : unit;
  f->offset = s->slots;
  s->slots += f->slots;

  Field **tail = &s->fields;
  while (*tail) tail = &(*tail)->next;
  *tail = f;
}
