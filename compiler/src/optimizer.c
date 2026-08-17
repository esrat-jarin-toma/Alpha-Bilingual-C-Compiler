/* ============================================================
 *  optimizer.c  —  PHASE 5 : Code Optimisation
 *  Constant folding, algebraic identities, copy propagation and
 *  dead-code elimination over the three-address code.
 * ============================================================ */
#include "ir.h"
#include <ctype.h>
#include <math.h>

static int is_num(const char *s, double *v) {
  if (!s || !*s) return 0;
  char *end;
  double d = strtod(s, &end);
  if (*end) return 0;
  *v = d;
  return 1;
}

static void fmt_num(char *out, size_t n, double v) {
  if (v == (long)v) snprintf(out, n, "%ld", (long)v);
  else              snprintf(out, n, "%g", v);
}

static int is_temp(const char *s) {
  return s[0] == 't' && isdigit((unsigned char)s[1]);
}

void optimize(IR *in, IR *out, Buf *rep) {
  out->n = 0;
  out->cap = in->n > 16 ? in->n : 16;
  out->q = (Quad *)calloc(out->cap, sizeof(Quad));
  for (int i = 0; i < in->n; i++) out->q[out->n++] = in->q[i];


  int folded = 0, algebraic = 0, copies = 0, dead = 0;

  /* --- 1. constant folding + algebraic identities --- */
  for (int i = 0; i < out->n; i++) {
    Quad *q = &out->q[i];
    double x, y;
    const char *op = q->op;
    int arith = strchr("+-*/%", op[0]) && op[1] == '\0';
    int cmp = !strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") ||
              !strcmp(op, ">=") || !strcmp(op, "==") || !strcmp(op, "!=");
    if ((arith || cmp) && is_num(q->a, &x) && is_num(q->b, &y)) {
      double r = 0;
      switch (op[0]) {
        case '+': r = x + y; break;
        case '-': r = x - y; break;
        case '*': r = x * y; break;
        case '/': r = (y != 0) ? x / y : 0; break;
        case '%': r = (y != 0) ? (double)((long)x % (long)y) : 0; break;
        case '<': r = op[1] == '=' ? (x <= y) : (x < y); break;
        case '>': r = op[1] == '=' ? (x >= y) : (x > y); break;
        case '=': r = (x == y); break;
        case '!': r = (x != y); break;
      }
      char buf[64];
      fmt_num(buf, sizeof buf, r);
      buf_printf(rep, "constant folding : %s = %s %s %s  ->  %s = %s\n",
                 q->r, q->a, q->op, q->b, q->r, buf);
      snprintf(q->a, sizeof q->a, "%s", buf);
      q->b[0] = '\0';
      snprintf(q->op, sizeof q->op, "=");
      folded++;
      continue;
    }
    if (arith) {
      int ident = 0;
      if ((op[0] == '*' && is_num(q->b, &y) && y == 1) ||
          (op[0] == '+' && is_num(q->b, &y) && y == 0) ||
          (op[0] == '-' && is_num(q->b, &y) && y == 0) ||
          (op[0] == '/' && is_num(q->b, &y) && y == 1)) { ident = 1; }
      else if ((op[0] == '*' && is_num(q->a, &x) && x == 1) ||
               (op[0] == '+' && is_num(q->a, &x) && x == 0)) {
        snprintf(q->a, sizeof q->a, "%s", q->b);
        ident = 1;
      }
      if (ident) {
        buf_printf(rep, "algebraic simpl. : %s = %s %s %s  ->  %s = %s\n",
                   q->r, q->a, q->op, q->b, q->r, q->a);
        q->b[0] = '\0';
        snprintf(q->op, sizeof q->op, "=");
        algebraic++;
      }
      if (op[0] == '*' && ((is_num(q->b, &y) && y == 0) || (is_num(q->a, &x) && x == 0))) {
        buf_printf(rep, "algebraic simpl. : %s = %s * %s  ->  %s = 0\n", q->r, q->a, q->b, q->r);
        snprintf(q->a, sizeof q->a, "0");
        q->b[0] = '\0';
        snprintf(q->op, sizeof q->op, "=");
        algebraic++;
      }
    }
  }

  /* --- 2. copy propagation for single-use temporaries --- */
  for (int i = 0; i < out->n; i++) {
    Quad *q = &out->q[i];
    if (strcmp(q->op, "=") || !is_temp(q->r)) continue;
    /* the temp must not be reassigned before it is read */
    for (int j = i + 1; j < out->n; j++) {
      Quad *p = &out->q[j];
      if (!strcmp(p->op, "label") || !strcmp(p->op, "func")) break;
      int used = 0;
      if (!strcmp(p->a, q->r)) { snprintf(p->a, sizeof p->a, "%s", q->a); used = 1; }
      if (!strcmp(p->b, q->r)) { snprintf(p->b, sizeof p->b, "%s", q->a); used = 1; }
      if (used) copies++;
      if (!strcmp(p->r, q->r)) break;
    }
  }

  /* --- 3. dead code elimination : temps that are never read --- */
  for (int i = 0; i < out->n; i++) {
    Quad *q = &out->q[i];
    if (!q->r[0] || !is_temp(q->r) || q->dead) continue;
    if (!strcmp(q->op, "call")) continue;   /* calls have side effects */
    int used = 0;
    for (int j = 0; j < out->n && !used; j++) {
      if (j == i || out->q[j].dead) continue;
      if (!strcmp(out->q[j].a, q->r) || !strcmp(out->q[j].b, q->r)) used = 1;
    }
    if (!used) {
      buf_printf(rep, "dead code elim.  : removed  %s = %s %s %s\n",
                 q->r, q->a, q->op, q->b);
      q->dead = 1;
      dead++;
    }
  }

  int live = 0;
  for (int i = 0; i < out->n; i++) if (!out->q[i].dead) live++;

  buf_printf(rep,
    "\nsummary\n"
    "  constant folding       : %d\n"
    "  algebraic simplification: %d\n"
    "  copy propagation       : %d\n"
    "  dead instructions removed: %d\n"
    "  instructions %d -> %d\n",
    folded, algebraic, copies, dead, in->n, live);

  if (!folded && !algebraic && !copies && !dead)
    buf_puts(rep, "\nno optimisation opportunity found — the intermediate code is already minimal.\n");
}
