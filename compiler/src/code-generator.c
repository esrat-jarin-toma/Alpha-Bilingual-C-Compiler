/* ============================================================
 *  code-generator.c  —  PHASE 6 : Target Code Generation
 *
 *  Emits x86-style assembly from the optimised quadruples using a
 *  *minimal register* strategy:
 *
 *    1. the quadruple list is split into basic blocks;
 *    2. inside a block the last use of every temporary is computed;
 *    3. a temporary is given a register at its definition and the
 *       register is released again at its last use, so the same few
 *       registers are recycled over and over;
 *    4. an operand that already lives in a register is used directly –
 *       no reload – and memory / immediate operands are folded into the
 *       instruction itself (ADD EAX, [x]) instead of occupying a second
 *       register;
 *    5. registers are only written back to memory when a temporary is
 *       still live at the end of a block or across a call (a spill).
 *
 *  The header of the generated listing reports how many registers the
 *  program actually needed.
 * ============================================================ */
#include "ir.h"
#include <ctype.h>

#define NREG 5
static const char *REG[NREG]  = { "EAX", "EBX", "ECX", "EDX", "ESI" };
static const char *REG8[NREG] = { "AL",  "BL",  "CL",  "DL",  "SIL" };
#define SCRATCH "EDI"

int g_regs_used = 0;   /* distinct registers the allocator needed */
int g_spills    = 0;   /* register -> memory write-backs           */

static char  owner[NREG][96];   /* temp currently held in each register */
static int   busy[NREG];
static int   ever[NREG];
static int   max_live = 0;

static int is_const(const char *s) {
  if (!s || !*s) return 0;
  if (*s == '-') s++;
  if (!*s) return 0;
  for (; *s; s++) if (!isdigit((unsigned char)*s) && *s != '.') return 0;
  return 1;
}

static int is_temp(const char *s) {
  if (!s || s[0] != 't' || !isdigit((unsigned char)s[1])) return 0;
  for (const char *p = s + 1; *p; p++) if (!isdigit((unsigned char)*p)) return 0;
  return 1;
}

static int reg_of(const char *name) {
  if (!name || !*name) return -1;
  for (int i = 0; i < NREG; i++)
    if (busy[i] && !strcmp(owner[i], name)) return i;
  return -1;
}

static void note_live(void) {
  int live = 0;
  for (int i = 0; i < NREG; i++) if (busy[i]) live++;
  if (live > max_live) max_live = live;
}

static void free_reg(int i) { if (i >= 0) { busy[i] = 0; owner[i][0] = 0; } }

/* spill every register that is still holding a value */
static void spill_all(Buf *o) {
  for (int i = 0; i < NREG; i++)
    if (busy[i]) {
      buf_printf(o, "    MOV   [%s], %s          ; spill\n", owner[i], REG[i]);
      g_spills++;
      free_reg(i);
    }
}

/* give `name` a register; spills the oldest holder when the pool is full */
static int alloc_reg(Buf *o, const char *name) {
  for (int i = 0; i < NREG; i++)
    if (!busy[i]) {
      busy[i] = 1; ever[i] = 1;
      snprintf(owner[i], sizeof owner[i], "%s", name);
      note_live();
      return i;
    }
  buf_printf(o, "    MOV   [%s], %s          ; spill\n", owner[0], REG[0]);
  g_spills++;
  snprintf(owner[0], sizeof owner[0], "%s", name);
  return 0;
}

/* textual location of an operand: immediate, register or memory */
static const char *loc(const char *name, char *tmp, size_t cap) {
  if (!name || !*name) return "";
  if (is_const(name) || name[0] == '"') { snprintf(tmp, cap, "%s", name); return tmp; }
  int r = reg_of(name);
  if (r >= 0) { snprintf(tmp, cap, "%s", REG[r]); return tmp; }
  snprintf(tmp, cap, "[%s]", name);
  return tmp;
}

/* ---------- last-use analysis inside one basic block ---------- */
typedef struct { char name[64]; int last; } LU;

static int lu_last(LU *t, int n, const char *name) {
  for (int i = 0; i < n; i++) if (!strcmp(t[i].name, name)) return t[i].last;
  return -1;
}

static int lu_add(LU *t, int n, int cap, const char *name, int idx) {
  for (int i = 0; i < n; i++)
    if (!strcmp(t[i].name, name)) { t[i].last = idx; return n; }
  if (n < cap) { snprintf(t[n].name, sizeof t[n].name, "%s", name); t[n].last = idx; n++; }
  return n;
}

static int is_leader(IR *ir, int i) {
  if (i == 0) return 1;
  const char *op = ir->q[i].op;
  if (!strcmp(op, "label") || !strcmp(op, "func")) return 1;
  const char *p = ir->q[i - 1].op;
  return !strcmp(p, "goto") || !strcmp(p, "iffalse") ||
         !strcmp(p, "ret")  || !strcmp(p, "endfunc");
}

void codegen(IR *ir, Buf *o) {
  Buf body;
  buf_init(&body);
  memset(owner, 0, sizeof owner);
  memset(busy, 0, sizeof busy);
  memset(ever, 0, sizeof ever);
  max_live = 0; g_spills = 0; g_regs_used = 0;

  int pending_params = 0;
  char la[128], lb[128];

  for (int i = 0; i < ir->n; ) {
    if (ir->q[i].dead) { i++; continue; }

    /* ---- collect the next basic block (indices of live quads) ---- */
    int idx[4096], nb = 0;
    idx[nb++] = i;
    int j = i + 1;
    while (j < ir->n && nb < 4096) {
      if (ir->q[j].dead) { j++; continue; }
      if (is_leader(ir, j)) break;
      idx[nb++] = j;
      j++;
    }

    /* ---- last use of every temporary in this block ---- */
    LU lu[256]; int nlu = 0;
    for (int k = 0; k < nb; k++) {
      Quad *q = &ir->q[idx[k]];
      if (is_temp(q->a)) nlu = lu_add(lu, nlu, 256, q->a, k);
      if (is_temp(q->b)) nlu = lu_add(lu, nlu, 256, q->b, k);
    }

    for (int k = 0; k < nb; k++) {
      Quad *q = &ir->q[idx[k]];
      const char *op = q->op;
      Buf *b = &body;

      if (!strcmp(op, "func")) {
        buf_printf(b, "%s:\n    PUSH  EBP\n    MOV   EBP, ESP\n", q->a);
        continue;
      }
      if (!strcmp(op, "endfunc")) {
        buf_puts(b, "    MOV   ESP, EBP\n    POP   EBP\n    RET\n\n");
        continue;
      }
      if (!strcmp(op, "label")) { buf_printf(b, "%s:\n", q->a); continue; }
      if (!strcmp(op, "goto"))  { spill_all(b); buf_printf(b, "    JMP   %s\n", q->a); continue; }

      if (!strcmp(op, "iffalse")) {
        buf_printf(b, "    CMP   %s, 0\n", loc(q->a, la, sizeof la));
        if (is_temp(q->a) && lu_last(lu, nlu, q->a) == k) free_reg(reg_of(q->a));
        spill_all(b);
        buf_printf(b, "    JE    %s\n", q->b);
        continue;
      }

      if (!strcmp(op, "param")) {
        if (q->a[0] == '"') buf_printf(b, "    PUSH  OFFSET %s\n", q->a);
        else                buf_printf(b, "    PUSH  %s\n", loc(q->a, la, sizeof la));
        if (is_temp(q->a) && lu_last(lu, nlu, q->a) == k) free_reg(reg_of(q->a));
        pending_params++;
        continue;
      }

      if (!strcmp(op, "call")) {
        spill_all(b);                       /* registers are caller-saved */
        buf_printf(b, "    CALL  %s\n", q->a);
        if (pending_params) buf_printf(b, "    ADD   ESP, %d\n", pending_params * 4);
        pending_params = 0;
        if (q->r[0]) {
          if (is_temp(q->r)) {
            int rd = alloc_reg(b, q->r);
            if (rd != 0) buf_printf(b, "    MOV   %s, EAX\n", REG[rd]);
            else         ever[0] = 1;
          } else {
            buf_printf(b, "    MOV   [%s], EAX\n", q->r);
          }
        }
        continue;
      }

      if (!strcmp(op, "ret")) {
        if (q->a[0]) buf_printf(b, "    MOV   EAX, %s\n", loc(q->a, la, sizeof la));
        ever[0] = 1;
        for (int r = 0; r < NREG; r++) free_reg(r);
        buf_puts(b, "    MOV   ESP, EBP\n    POP   EBP\n    RET\n");
        continue;
      }

      if (!strcmp(op, "=")) {
        loc(q->a, la, sizeof la);
        int src_free = is_temp(q->a) && lu_last(lu, nlu, q->a) == k;
        if (is_temp(q->r)) {
          /* a copy into a temporary just renames the register when possible */
          int rs = reg_of(q->a);
          if (rs >= 0 && src_free) { snprintf(owner[rs], sizeof owner[rs], "%s", q->r); continue; }
          int rd = alloc_reg(b, q->r);
          buf_printf(b, "    MOV   %s, %s\n", REG[rd], la);
          if (src_free) free_reg(reg_of(q->a));
          continue;
        }
        if (la[0] == '[') {              /* memory -> memory needs a scratch */
          buf_printf(b, "    MOV   %s, %s\n    MOV   [%s], %s\n", SCRATCH, la, q->r, SCRATCH);
        } else {
          buf_printf(b, "    MOV   [%s], %s\n", q->r, la);
        }
        if (src_free) free_reg(reg_of(q->a));
        continue;
      }

      if (!strcmp(op, "load")) {            /* r = a[b] */
        buf_printf(b, "    MOV   %s, %s\n", SCRATCH, loc(q->b, lb, sizeof lb));
        if (is_temp(q->b) && lu_last(lu, nlu, q->b) == k) free_reg(reg_of(q->b));
        if (is_temp(q->r)) {
          int rd = alloc_reg(b, q->r);
          buf_printf(b, "    MOV   %s, [%s + %s*4]\n", REG[rd], q->a, SCRATCH);
        } else {
          buf_printf(b, "    MOV   %s, [%s + %s*4]\n", SCRATCH, q->a, SCRATCH);
          buf_printf(b, "    MOV   [%s], %s\n", q->r, SCRATCH);
        }
        continue;
      }

      if (!strcmp(op, "store")) {           /* r[a] = b */
        buf_printf(b, "    MOV   %s, %s\n", SCRATCH, loc(q->a, la, sizeof la));
        if (is_temp(q->a) && lu_last(lu, nlu, q->a) == k) free_reg(reg_of(q->a));
        loc(q->b, lb, sizeof lb);
        if (lb[0] == '[') {
          int rd = alloc_reg(b, "#store");
          buf_printf(b, "    MOV   %s, %s\n", REG[rd], lb);
          buf_printf(b, "    MOV   [%s + %s*4], %s\n", q->r, SCRATCH, REG[rd]);
          free_reg(rd);
        } else {
          buf_printf(b, "    MOV   [%s + %s*4], %s\n", q->r, SCRATCH, lb);
        }
        if (is_temp(q->b) && lu_last(lu, nlu, q->b) == k) free_reg(reg_of(q->b));
        continue;
      }

      /* ---------- unary / binary : destination reuses an operand register ---------- */
      loc(q->a, la, sizeof la);
      int freeA = is_temp(q->a) && lu_last(lu, nlu, q->a) == k;
      int freeB = is_temp(q->b) && lu_last(lu, nlu, q->b) == k;

      if (!strcmp(op, "neg") || !strcmp(op, "not")) {
        int ra = reg_of(q->a);
        int rd;
        if (ra >= 0 && freeA) { rd = ra; snprintf(owner[rd], sizeof owner[rd], "%s", q->r[0] ? q->r : "#t"); }
        else { rd = alloc_reg(&body, q->r[0] ? q->r : "#t"); buf_printf(b, "    MOV   %s, %s\n", REG[rd], la); }
        if (!strcmp(op, "neg")) buf_printf(b, "    NEG   %s\n", REG[rd]);
        else buf_printf(b, "    CMP   %s, 0\n    SETE  %s\n    MOVZX %s, %s\n",
                        REG[rd], REG8[rd], REG[rd], REG8[rd]);
        if (!is_temp(q->r)) { buf_printf(b, "    MOV   [%s], %s\n", q->r, REG[rd]); free_reg(rd); }
        continue;
      }

      loc(q->b, lb, sizeof lb);
      int ra = reg_of(q->a);
      int rd;
      if (ra >= 0 && freeA) {
        rd = ra;                                  /* recycle the operand register */
        snprintf(owner[rd], sizeof owner[rd], "%s", q->r[0] ? q->r : "#t");
      } else {
        if (freeA) free_reg(reg_of(q->a));
        rd = alloc_reg(b, q->r[0] ? q->r : "#t");
        buf_printf(b, "    MOV   %s, %s\n", REG[rd], la);
      }
      /* the second operand stays in memory / immediate form – no register needed */
      const char *rhs = lb;
      char keep[128];
      if (freeB) { snprintf(keep, sizeof keep, "%s", lb); rhs = keep; }

      if      (!strcmp(op, "+"))  buf_printf(b, "    ADD   %s, %s\n", REG[rd], rhs);
      else if (!strcmp(op, "-"))  buf_printf(b, "    SUB   %s, %s\n", REG[rd], rhs);
      else if (!strcmp(op, "*"))  buf_printf(b, "    IMUL  %s, %s\n", REG[rd], rhs);
      else if (!strcmp(op, "&&")) buf_printf(b, "    AND   %s, %s\n", REG[rd], rhs);
      else if (!strcmp(op, "||")) buf_printf(b, "    OR    %s, %s\n", REG[rd], rhs);
      else if (!strcmp(op, "/") || !strcmp(op, "%")) {
        const char *div = rhs;
        if (is_const(rhs)) { buf_printf(b, "    MOV   %s, %s\n", SCRATCH, rhs); div = SCRATCH; }
        if (rd != 0) buf_printf(b, "    XCHG  EAX, %s\n", REG[rd]);
        ever[0] = 1; ever[3] = 1;
        buf_printf(b, "    CDQ\n    IDIV  %s\n", div);
        if (!strcmp(op, "%")) buf_puts(b, "    MOV   EAX, EDX\n");
        if (rd != 0) buf_printf(b, "    XCHG  EAX, %s\n", REG[rd]);
      } else {
        const char *cc = !strcmp(op, "<")  ? "SETL"  : !strcmp(op, ">")  ? "SETG" :
                         !strcmp(op, "<=") ? "SETLE" : !strcmp(op, ">=") ? "SETGE" :
                         !strcmp(op, "==") ? "SETE"  : "SETNE";
        buf_printf(b, "    CMP   %s, %s\n    %-5s %s\n    MOVZX %s, %s\n",
                   REG[rd], rhs, cc, REG8[rd], REG[rd], REG8[rd]);
      }

      if (freeB) free_reg(reg_of(q->b));
      if (!is_temp(q->r)) {
        buf_printf(b, "    MOV   [%s], %s\n", q->r, REG[rd]);
        free_reg(rd);
      }
    }

    spill_all(&body);   /* nothing stays in a register across a block edge */
    i = j;
  }

  for (int r = 0; r < NREG; r++) if (ever[r]) g_regs_used++;

  buf_puts(o, "; ------------------------------------------------------\n"
              "; Alpha target assembly (x86-style, 32-bit pseudo ISA)\n"
              "; minimal-register allocation report\n");
  buf_printf(o, ";   registers used      : %d  (", g_regs_used);
  for (int r = 0, first = 1; r < NREG; r++)
    if (ever[r]) { buf_printf(o, "%s%s", first ? "" : ", ", REG[r]); first = 0; }
  buf_puts(o, ")\n");
  buf_printf(o, ";   peak live registers : %d of %d available\n", max_live, NREG);
  buf_printf(o, ";   scratch register    : %s (address / memory-to-memory moves)\n", SCRATCH);
  buf_printf(o, ";   spills to memory    : %d\n", g_spills);
  buf_puts(o, "; ------------------------------------------------------\n"
              "        .section .text\n"
              "        .global  main\n\n");
  buf_puts(o, body.data ? body.data : "");
  buf_puts(o, "        .end\n");
  buf_free(&body);
}
