/* common-utils.c : buffers + diagnostics implementation */
#include "common-utils.h"
#include <stdarg.h>

const char *type_name(int t) {
  switch (t) {
    case T_INT:   return "int";
    case T_FLOAT: return "float";
    case T_CHAR:  return "char";
    case T_VOID:  return "void";
    case T_STR:   return "char*";
    case T_STRUCT: return "struct";
    default:      return "<error>";
  }
}

/* ---------------- Buf ---------------- */
void buf_init(Buf *b) {
  b->cap = 256;
  b->len = 0;
  b->data = (char *)malloc(b->cap);
  b->data[0] = '\0';
}

void buf_free(Buf *b) {
  free(b->data);
  b->data = NULL;
  b->len = b->cap = 0;
}

static void buf_grow(Buf *b, size_t need) {
  if (b->len + need + 1 <= b->cap) return;
  while (b->len + need + 1 > b->cap) b->cap *= 2;
  b->data = (char *)realloc(b->data, b->cap);
}

void buf_puts(Buf *b, const char *s) {
  if (!s) return;
  size_t n = strlen(s);
  buf_grow(b, n);
  memcpy(b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
}

void buf_putc(Buf *b, char c) {
  buf_grow(b, 1);
  b->data[b->len++] = c;
  b->data[b->len] = '\0';
}

void buf_printf(Buf *b, const char *fmt, ...) {
  char tmp[2048];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof tmp, fmt, ap);
  va_end(ap);
  buf_puts(b, tmp);
}

/* JSON-escape; UTF-8 bytes pass through untouched so বাংলা survives */
void buf_json(Buf *b, const char *s) {
  if (!s) return;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    switch (*p) {
      case '"':  buf_puts(b, "\\\""); break;
      case '\\': buf_puts(b, "\\\\"); break;
      case '\n': buf_puts(b, "\\n");  break;
      case '\r': buf_puts(b, "\\r");  break;
      case '\t': buf_puts(b, "\\t");  break;
      default:
        if (*p < 0x20) buf_printf(b, "\\u%04x", *p);
        else           buf_putc(b, (char)*p);
    }
  }
}

/* ---------------- Diagnostics ---------------- */
static Diag *g_head = NULL, *g_tail = NULL;
static int   g_errors = 0;

void diag_add(const char *phase, const char *level, int line, int col,
              const char *en, const char *bn) {
  Diag *d = (Diag *)calloc(1, sizeof(Diag));
  snprintf(d->phase, sizeof d->phase, "%s", phase);
  snprintf(d->level, sizeof d->level, "%s", level);
  d->line = line;
  d->col = col;
  d->msg_en = strdup(en ? en : "");
  d->msg_bn = strdup(bn ? bn : "");
  if (!g_head) g_head = g_tail = d;
  else { g_tail->next = d; g_tail = d; }
  if (strcmp(level, "error") == 0) g_errors++;
}

Diag *diag_list(void)      { return g_head; }
int   diag_error_count(void) { return g_errors; }

void diag_reset(void) {
  Diag *d = g_head;
  while (d) {
    Diag *n = d->next;
    free(d->msg_en);
    free(d->msg_bn);
    free(d);
    d = n;
  }
  g_head = g_tail = NULL;
  g_errors = 0;
}
