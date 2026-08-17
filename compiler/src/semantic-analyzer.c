/* ============================================================
 *  semantic-analyzer.c  —  PHASE 3 : Semantic Analysis
 *  Scope + type checking, struct registration, symbol table
 *  construction and a human readable annotation log for the UI.
 * ============================================================ */
#include "ast.h"
#include "symbol-table.h"

static Buf *LOG;
static int  cur_ret_type = T_INT;
static int  loop_depth = 0;
static int  cur_func_returns = 0;

static int is_print(const char *n) {
  return !strcmp(n, "printf") || !strcmp(n, "দেখাও") || !strcmp(n, "লেখো");
}
static int is_scan(const char *n) {
  return !strcmp(n, "scanf") || !strcmp(n, "নাও") || !strcmp(n, "পড়ো");
}

/* size (in value slots) of the value an expression denotes — used by sizeof */
static long sizeof_of_expr(Node *x) {
  if (!x || x->etype == T_ERR) return 1;
  switch (x->kind) {
    case N_STR:
      return (long)strlen(x->sval) + 1;
    case N_VAR:
      if (x->is_arr && x->arrsize > 0)
        return (long)x->arrsize * type_slots(x->etype, x->sid, x->ptr);
      return (long)type_slots(x->etype, x->sid, x->ptr);
    case N_MEMBER:
      if (x->is_arr && x->arrsize > 0)
        return (long)x->arrsize * type_slots(x->etype, x->sid, x->ptr);
      return (long)type_slots(x->etype, x->sid, x->ptr);
    case N_INDEX:
      return (long)type_slots(x->etype, x->sid, x->ptr);
    case N_UN:
      if (!strcmp(x->sval, "&")) return 1;          /* a pointer */
      return sizeof_of_expr(x->kids[0]);
    default:
      return (long)type_slots(x->etype, x->sid, x->ptr);
  }
}

/* built-in library functions commonly used in basic C programs
 * p[0..2] : expected argument kinds (0 = numeric, 1 = string/char*, -1 = skip) */
static const struct { const char *name; int argc; int ret; int p[3]; } LIBFUNS[] = {
  /* string */
  { "strlen", 1, T_INT,   { 1, -1, -1 } }, { "strcpy", 2, T_CHAR, { 1, 1, -1 } },
  { "strcat", 2, T_CHAR,  { 1, 1, -1 } },  { "strcmp", 2, T_INT,  { 1, 1, -1 } },
  { "strncmp", 3, T_INT,  { 1, 1, 0 } },   { "strchr", 2, T_INT,  { 1, 0, -1 } },
  { "strstr", 2, T_INT,   { 1, 1, -1 } },  { "strcspn", 2, T_INT,  { 1, 1, -1 } },
  { "strrev", 1, T_CHAR, { 1, -1, -1 } },
  { "toupper", 1, T_INT,  { 0, -1, -1 } }, { "tolower", 1, T_INT, { 0, -1, -1 } },
  { "puts", 1, T_INT,     { 1, -1, -1 } },
  { "gets", 1, T_CHAR,    { 1, -1, -1 } }, { "fgets", 3, T_CHAR,  { 1, 0, 0 } },
  /* conversion */
  { "atoi", 1, T_INT,     { 1, -1, -1 } }, { "atof", 1, T_FLOAT,  { 1, -1, -1 } },
  /* ctype */
  { "isdigit", 1, T_INT,  { 0, -1, -1 } }, { "isalpha", 1, T_INT, { 0, -1, -1 } },
  { "isalnum", 1, T_INT,  { 0, -1, -1 } }, { "isspace", 1, T_INT, { 0, -1, -1 } },
  { "isupper", 1, T_INT,  { 0, -1, -1 } }, { "islower", 1, T_INT, { 0, -1, -1 } },
  /* basic math */
  { "sqrt", 1, T_FLOAT,   { 0, -1, -1 } }, { "pow", 2, T_FLOAT,   { 0, 0, -1 } },
  { "abs", 1, T_INT,      { 0, -1, -1 } }, { "fabs", 1, T_FLOAT,  { 0, -1, -1 } },
  { "floor", 1, T_FLOAT,  { 0, -1, -1 } }, { "ceil", 1, T_FLOAT,  { 0, -1, -1 } },
  { "round", 1, T_FLOAT,  { 0, -1, -1 } },
  { NULL, 0, 0, { -1, -1, -1 } }
};

static int libfun(const char *n, int *argc_out, int *ret_out) {
  for (int i = 0; LIBFUNS[i].name; i++)
    if (!strcmp(n, LIBFUNS[i].name)) {
      *argc_out = LIBFUNS[i].argc;
      *ret_out = LIBFUNS[i].ret;
      return i + 1;   /* 1-based index, 0 = not a library function */
    }
  return 0;
}

static void err(int line, int col, const char *en, const char *bn) {
  diag_add("semantic", "error", line, col, en, bn);
}
static void warn(int line, int col, const char *en, const char *bn) {
  diag_add("semantic", "warning", line, col, en, bn);
}

static int check_expr(Node *n);
static void check_stmt(Node *n);

/* a condition (if / while / for) must be a numeric expression */
static void check_cond(Node *c) {
  if (!c) return;
  int t = check_expr(c);
  if (t == T_STR)
    err(c->line, c->col, "Condition cannot be a string",
                "condition হিসেবে string ব্যবহার করা যাবে না");
  else if (t == T_STRUCT)
    err(c->line, c->col, "Condition cannot be a struct",
                "condition হিসেবে struct ব্যবহার করা যাবে না");
  else if (t == T_VOID)
    err(c->line, c->col, "Condition cannot be a void value",
                "condition হিসেবে void মান ব্যবহার করা যাবে না");
}

/* true when the last statement of a statement list is a return */
static int stmt_last_is_return(Node *n) {
  if (!n) return 0;
  while (n->next) n = n->next;
  return n->kind == N_RETURN;
}

static int numeric_result(int a, int b) {
  if (a == T_FLOAT || b == T_FLOAT) return T_FLOAT;
  if (a == T_ERR || b == T_ERR) return T_ERR;
  return T_INT;
}

static void tdesc(Node *n, char *buf, size_t cap) {
  if (n->etype == T_STRUCT) snprintf(buf, cap, "struct %s%s", n->tname ? n->tname : "?", n->ptr ? " *" : "");
  else snprintf(buf, cap, "%s%s", type_name(n->etype), n->ptr ? " *" : "");
}

static int is_lvalue(Node *n) {
  if (!n) return 0;
  if (n->kind == N_VAR || n->kind == N_INDEX || n->kind == N_MEMBER) return 1;
  if (n->kind == N_UN && n->sval && !strcmp(n->sval, "*")) return 1;
  return 0;
}

/* argument-kind helpers used by the N_CALL type checks */
static int arg_is_string(Node *a) {
  if (a->etype == T_STR) return 1;                              /* "..." literal */
  if (a->etype == T_CHAR && (a->is_arr || a->ptr)) return 1;    /* char[] or char * */
  return 0;
}
static int arg_is_numeric(Node *a) {
  int t = a->etype;
  if (t == T_INT || t == T_FLOAT) return 1;
  if (t == T_CHAR && !a->is_arr && !a->ptr) return 1;           /* char scalar */
  return 0;
}

/* compare printf / scanf format specifiers with the actual arguments */
static void check_print_format(Node *fmt, Node *args, int is_scan, int line) {
  const char *f = fmt->sval;
  int convs = 0;
  Node *a = args;
  for (const char *p = f; *p; p++) {
    if (*p != '%') continue;
    p++;
    if (*p == '%') continue;                                    /* %% -> literal % */
    while (*p && strchr("-+ 0#0123456789.*hlLjzt", *p)) p++;
    char conv = *p;
    if (!conv) break;
    convs++;
    if (is_scan) {
      if ((conv == 's' || conv == '[') && a && a->etype != T_ERR && !arg_is_string(a))
        err(line, 1, "scanf: this format needs a char array argument",
                  "scanf: এই format-এর জন্য char array argument দরকার");
      else if (conv != 's' && conv != '[' && a && a->etype != T_ERR &&
               !(a->ptr >= 1 || a->is_arr))
        err(line, 1, "scanf: this format needs a pointer argument (use &var)",
                  "scanf: এই format-এর জন্য pointer argument দরকার (&var ব্যবহার করুন)");
    } else {
      if (conv == 's' && a && a->etype != T_ERR && !arg_is_string(a))
        err(line, 1, "printf: format '%s' expects a string, not a number",
                  "printf: '%s' format-এ string দরকার, সংখ্যা নয়");
      else if (conv != 's' && conv != '[' && a && a->etype != T_ERR && !arg_is_numeric(a))
        err(line, 1, "printf: this format expects a number, not a string",
                  "printf: এই format-এ সংখ্যা দরকার, string নয়");
    }
    if (a) a = a->next;
  }
  int argc = 0;
  for (Node *x = args; x; x = x->next) argc++;
  if (convs != argc) {
    char en[256], bn[320];
    snprintf(en, sizeof en, "%s format expects %d argument(s) but %d given",
             is_scan ? "scanf" : "printf", convs, argc);
    snprintf(bn, sizeof bn, "%s format-এ %d টি argument দরকার, দেওয়া হয়েছে %d",
             is_scan ? "scanf" : "printf", convs, argc);
    warn(line, 1, en, bn);
  }
}

/* -------------------------------------------------------------- */
static int check_expr(Node *n) {
  if (!n) return T_VOID;
  char en[320], bn[420];

  switch (n->kind) {
    case N_NUM:  return n->etype = T_INT;
    case N_FNUM: return n->etype = T_FLOAT;
    case N_CHAR: return n->etype = T_CHAR;
    case N_STR:  return n->etype = T_STR;

    case N_VAR: {
      Sym *s = st_lookup(n->sval);
      if (!s) {
        if (!strcmp(n->sval, "stdin")) {          /* built-in input stream */
          n->etype = T_INT;
          n->ptr = 1;
          return T_INT;
        }
        snprintf(en, sizeof en, "Undeclared identifier '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' ঘোষণা করা হয়নি", n->sval);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = s->sid;
      n->ptr = s->ptr;
      n->is_arr = s->is_arr;
      n->arrsize = s->arrsize;
      if (s->type == T_STRUCT) {
        StructDef *sd = sdef_get(s->sid);
        if (sd && !n->tname) n->tname = strdup(sd->tag);
      }
      buf_printf(LOG, "line %-3d  use of '%s' resolved to %s %s (scope: %s)\n",
                 n->line, n->sval, type_name(s->type),
                 s->is_func ? "function" : s->is_arr ? "array" : s->ptr ? "pointer" : "variable",
                 s->scope_name);
      return n->etype = s->type;
    }

    case N_INDEX: {
      int bt;
      Node *base = n->kids[1];
      check_expr(n->kids[0]);
      if (base) {
        bt = check_expr(base);
        n->sid = base->sid;
        n->tname = base->tname ? strdup(base->tname) : NULL;
        if (!base->is_arr && !base->ptr && bt != T_ERR)
          warn(n->line, n->col, "Subscript applied to a non-array value",
                        "অ্যারে নয় এমন মানে index ব্যবহার করা হয়েছে");
        if (base->is_arr && base->arrsize >= 0 && n->kids[0]->kind == N_NUM &&
            (n->kids[0]->ival < 0 || n->kids[0]->ival >= base->arrsize)) {
          snprintf(en, sizeof en, "Index %ld is out of bounds (size %d)",
                   n->kids[0]->ival, base->arrsize);
          snprintf(bn, sizeof bn, "index %ld সীমার বাইরে (size %d)",
                   n->kids[0]->ival, base->arrsize);
          warn(n->line, n->col, en, bn);
        }
        return n->etype = bt;
      }
      Sym *s = st_lookup(n->sval);
      if (!s) {
        snprintf(en, sizeof en, "Undeclared array '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' নামের অ্যারে ঘোষণা করা হয়নি", n->sval);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = s->sid;
      if (n->kids[0]->kind == N_NUM && s->is_arr && s->arrsize >= 0 &&
          (n->kids[0]->ival < 0 || n->kids[0]->ival >= s->arrsize)) {
        snprintf(en, sizeof en, "Index %ld is out of bounds for '%s[%d]'",
                 n->kids[0]->ival, n->sval, s->arrsize);
        snprintf(bn, sizeof bn, "'%s[%d]' এর জন্য index %ld সীমার বাইরে",
                 n->sval, s->arrsize, n->kids[0]->ival);
        warn(n->line, n->col, en, bn);
      }
      return n->etype = s->type;
    }

    case N_MEMBER: {
      int bt = check_expr(n->kids[0]);
      Node *b = n->kids[0];
      if (bt == T_ERR) return n->etype = T_ERR;
      if (bt != T_STRUCT) {
        snprintf(en, sizeof en, "'%s%s' requires a struct on the left",
                 n->ival ? "->" : ".", n->sval);
        snprintf(bn, sizeof bn, "'%s%s' এর বাঁ পাশে struct থাকতে হবে",
                 n->ival ? "->" : ".", n->sval);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      if (n->ival && !b->ptr) {
        err(n->line, n->col, "'->' needs a pointer to a struct; use '.' instead",
                     "'->' এর জন্য struct pointer দরকার; এখানে '.' ব্যবহার করুন");
      } else if (!n->ival && b->ptr) {
        err(n->line, n->col, "'.' used on a struct pointer; use '->' instead",
                     "struct pointer এ '.' ব্যবহার হয়েছে; '->' ব্যবহার করুন");
      }
      Field *f = sdef_field(b->sid, n->sval);
      if (!f) {
        StructDef *sd = sdef_get(b->sid);
        snprintf(en, sizeof en, "struct %s has no member named '%s'",
                 sd ? sd->tag : "?", n->sval);
        snprintf(bn, sizeof bn, "struct %s এ '%s' নামে কোনো member নেই",
                 sd ? sd->tag : "?", n->sval);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = f->sid;
      n->ptr = f->ptr;
      n->is_arr = f->is_arr;
      n->arrsize = f->arrsize;
      if (f->type == T_STRUCT) {
        StructDef *sd = sdef_get(f->sid);
        if (sd) n->tname = strdup(sd->tag);
      }
      buf_printf(LOG, "line %-3d  member '%s' of struct resolved to %s%s\n",
                 n->line, n->sval, type_name(f->type), f->is_arr ? "[]" : "");
      return n->etype = f->type;
    }

    case N_ASSIGN: {
      int lt = check_expr(n->kids[0]);
      int rt = check_expr(n->kids[1]);
      Node *l = n->kids[0], *r = n->kids[1];
      if (!is_lvalue(l)) {
        err(n->line, n->col, "Left side of '=' is not assignable",
                     "'=' এর বাঁ পাশে assign করা যায় এমন কিছু নেই");
        return n->etype = T_ERR;
      }
      if (lt == T_ERR || rt == T_ERR) return n->etype = T_ERR;
      n->sid = l->sid; n->ptr = l->ptr;
      if (lt == T_VOID || rt == T_VOID) {
        err(n->line, n->col, "Cannot assign a void value",
                     "void মান assign করা যায় না");
        return n->etype = T_ERR;
      }
      if (l->ptr || r->ptr) return n->etype = lt;                 /* pointer assignment */
      if (lt == T_STRUCT || rt == T_STRUCT) {
        if (lt == T_STRUCT && rt == T_STRUCT) return n->etype = lt;   /* whole struct copy */
        snprintf(en, sizeof en, "Cannot assign %s to %s",
                 type_name(rt), type_name(lt));
        snprintf(bn, sizeof bn, "%s কে %s এ assign করা যায় না",
                 type_name(rt), type_name(lt));
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      if (rt == T_STR && !(lt == T_CHAR && l->is_arr)) {
        snprintf(en, sizeof en, "Cannot assign a string to %s", type_name(lt));
        snprintf(bn, sizeof bn, "%s এ string assign করা যায় না", type_name(lt));
        err(n->line, n->col, en, bn);
      } else if (lt != rt && rt != T_STR) {
        snprintf(en, sizeof en, "Implicit conversion %s -> %s", type_name(rt), type_name(lt));
        snprintf(bn, sizeof bn, "স্বয়ংক্রিয় রূপান্তর %s -> %s", type_name(rt), type_name(lt));
        warn(n->line, n->col, en, bn);
        buf_printf(LOG, "line %-3d  implicit cast %s -> %s inserted\n",
                   n->line, type_name(rt), type_name(lt));
      }
      return n->etype = lt;
    }

    case N_BIN: {
      int a = check_expr(n->kids[0]);
      int b = check_expr(n->kids[1]);
      const char *op = n->sval;
      if (a == T_STR || b == T_STR) {
        snprintf(en, sizeof en, "Operator '%s' cannot be applied to a string", op);
        snprintf(bn, sizeof bn, "'%s' অপারেটর string এ ব্যবহার করা যায় না", op);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      if (a == T_STRUCT || b == T_STRUCT) {
        snprintf(en, sizeof en, "Operator '%s' cannot be applied to a whole struct", op);
        snprintf(bn, sizeof bn, "'%s' অপারেটর পুরো struct এ ব্যবহার করা যায় না", op);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      if (a == T_VOID || b == T_VOID) {
        err(n->line, n->col, "Void value used in an expression",
                     "এক্সপ্রেশনে void মান ব্যবহার করা যাবে না");
        return n->etype = T_ERR;
      }
      if (!strcmp(op, "%") && (a == T_FLOAT || b == T_FLOAT)) {
        err(n->line, n->col, "Operator '%' requires integer operands",
                     "'%' অপারেটরের জন্য পূর্ণসংখ্যা প্রয়োজন");
        return n->etype = T_ERR;
      }
      if (!strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") ||
          !strcmp(op, ">=") || !strcmp(op, "==") || !strcmp(op, "!=") ||
          !strcmp(op, "&&") || !strcmp(op, "||"))
        return n->etype = T_INT;
      if (n->kids[1] && n->kids[1]->kind == N_NUM && n->kids[1]->ival == 0 &&
          (!strcmp(op, "/") || !strcmp(op, "%")))
        err(n->line, n->col, "Division by zero", "শূন্য দিয়ে ভাগ করা হচ্ছে");
      return n->etype = numeric_result(a, b);
    }

    case N_UN: {
      int t = check_expr(n->kids[0]);
      Node *k = n->kids[0];
      if (!strcmp(n->sval, "!")) return n->etype = T_INT;
      if (!strcmp(n->sval, "&")) {
        if (!is_lvalue(k))
          err(n->line, n->col, "'&' needs a variable, not a temporary value",
                       "'&' এর জন্য ভেরিয়েবল দরকার");
        n->sid = k->sid;
        n->ptr = k->ptr + 1;
        if (k->tname) n->tname = strdup(k->tname);
        return n->etype = t;
      }
      if (!strcmp(n->sval, "*")) {
        if (!k->ptr)
          err(n->line, n->col, "'*' used on a value that is not a pointer",
                       "pointer নয় এমন মানে '*' ব্যবহার করা হয়েছে");
        n->sid = k->sid;
        n->ptr = k->ptr > 0 ? k->ptr - 1 : 0;
        if (k->tname) n->tname = strdup(k->tname);
        return n->etype = t;
      }
      if (!strcmp(n->sval, "++") || !strcmp(n->sval, "--")) {
        if (!is_lvalue(k))
          err(n->line, n->col, "'++' / '--' need a variable",
                       "'++' / '--' এর জন্য ভেরিয়েবল দরকার");
      }
      n->sid = k->sid;
      n->ptr = k->ptr;
      return n->etype = (t == T_ERR ? T_ERR : t);
    }

    case N_SIZEOF: {
      if (n->kids[0]) {
        check_expr(n->kids[0]);
        n->ival = sizeof_of_expr(n->kids[0]);
      } else {
        if (n->dtype == T_VOID) {
          err(n->line, n->col, "Cannot take the size of void",
                       "void টাইপের sizeof নেওয়া যায় না");
          return n->etype = T_ERR;
        }
        int sid = -1;
        if (n->dtype == T_STRUCT) {
          sid = n->tname ? sdef_find(n->tname) : -1;
          if (sid < 0) {
            snprintf(en, sizeof en, "Unknown struct '%s' in sizeof",
                     n->tname ? n->tname : "?");
            snprintf(bn, sizeof bn, "sizeof এ অচেনা struct '%s'",
                     n->tname ? n->tname : "?");
            err(n->line, n->col, en, bn);
            return n->etype = T_ERR;
          }
        }
        n->ival = (long)type_slots(n->dtype, sid, n->ptr);
      }
      n->etype = T_INT;
      buf_printf(LOG, "line %-3d  sizeof evaluates to %ld slots\n",
                 n->line, n->ival);
      return T_INT;
    }

    case N_CALL: {
      int argc = 0;
      for (Node *a = n->kids[0]; a; a = a->next) { check_expr(a); argc++; }
      if (is_print(n->sval) || is_scan(n->sval)) {
        if (argc == 0) {
          snprintf(en, sizeof en, "'%s' needs at least a format string", n->sval);
          snprintf(bn, sizeof bn, "'%s' এ অন্তত একটি format string দিতে হবে", n->sval);
          err(n->line, n->col, en, bn);
        } else if (n->kids[0]->kind != N_STR) {
          snprintf(en, sizeof en, "First argument of '%s' must be a string literal", n->sval);
          snprintf(bn, sizeof bn, "'%s' এর প্রথম argument string হতে হবে", n->sval);
          err(n->line, n->col, en, bn);
        } else {
          check_print_format(n->kids[0], n->kids[0]->next, is_scan(n->sval), n->line);
        }
        buf_printf(LOG, "line %-3d  built-in %s called with %d argument(s)\n",
                   n->line, n->sval, argc);
        return n->etype = T_INT;
      }
      int need, ret, li;
      if ((li = libfun(n->sval, &need, &ret)) != 0) {
        if (argc < need) {
          snprintf(en, sizeof en, "'%s' expects %d argument(s) but got %d",
                   n->sval, need, argc);
          snprintf(bn, sizeof bn, "'%s' এ %d টি argument দরকার, দেওয়া হয়েছে %d",
                   n->sval, need, argc);
          err(n->line, n->col, en, bn);
        }
        Node *a = n->kids[0];
        for (int i = 0; a && i < need && i < 3; i++, a = a->next) {
          int spec = LIBFUNS[li - 1].p[i];
          if (spec == 1 && a->etype != T_ERR && !arg_is_string(a)) {
            snprintf(en, sizeof en, "Argument %d of '%s' must be a string (char array)", i + 1, n->sval);
            snprintf(bn, sizeof bn, "'%s' এর %d-তম argument string হতে হবে", n->sval, i + 1);
            err(n->line, n->col, en, bn);
          } else if (spec == 0 && a->etype != T_ERR && !arg_is_numeric(a)) {
            snprintf(en, sizeof en, "Argument %d of '%s' must be a number", i + 1, n->sval);
            snprintf(bn, sizeof bn, "'%s' এর %d-তম argument সংখ্যা হতে হবে", n->sval, i + 1);
            err(n->line, n->col, en, bn);
          }
        }
        buf_printf(LOG, "line %-3d  library function %s called with %d argument(s)\n",
                   n->line, n->sval, argc);
        if (ret == T_CHAR) n->ptr = 1;
        return n->etype = ret;
      }
      Sym *f = st_lookup(n->sval);
      if (!f || !f->is_func) {
        snprintf(en, sizeof en, "Call to undefined function '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' নামের কোনো ফাংশন নেই", n->sval);
        err(n->line, n->col, en, bn);
        return n->etype = T_ERR;
      }
      if (f->nparams != argc) {
        snprintf(en, sizeof en, "Function '%s' expects %d argument(s) but got %d",
                 n->sval, f->nparams, argc);
        snprintf(bn, sizeof bn, "'%s' ফাংশনে %d টি argument দরকার, দেওয়া হয়েছে %d",
                 n->sval, f->nparams, argc);
        err(n->line, n->col, en, bn);
      }
      Node *a = n->kids[0];
      for (int i = 0; a && i < f->nparams && i < 8; i++, a = a->next) {
        if (f->ptype[i] == 1 && a->etype != T_ERR && !arg_is_string(a)) {
          snprintf(en, sizeof en, "Argument %d of '%s' must be a string (char array)", i + 1, n->sval);
          snprintf(bn, sizeof bn, "'%s' এর %d-তম argument string হতে হবে", n->sval, i + 1);
          err(n->line, n->col, en, bn);
        } else if (f->ptype[i] == 0 && a->etype != T_ERR &&
                   !arg_is_numeric(a) && a->etype != T_STRUCT && a->etype != T_VOID) {
          snprintf(en, sizeof en, "Argument %d of '%s' must be a number", i + 1, n->sval);
          snprintf(bn, sizeof bn, "'%s' এর %d-তম argument সংখ্যা হতে হবে", n->sval, i + 1);
          err(n->line, n->col, en, bn);
        }
      }
      n->sid = f->sid;
      n->ptr = f->ptr;
      buf_printf(LOG, "line %-3d  call '%s' -> %s\n", n->line, n->sval, type_name(f->type));
      return n->etype = f->type;
    }
    default: return T_VOID;
  }
}

/* -------------------------------------------------------------- */
static void resolve_struct_tag(Node *d) {
  char en[256], bn[320];
  if (d->dtype != T_STRUCT) { d->sid = -1; return; }
  d->sid = sdef_find(d->tname);
  if (d->sid < 0) {
    snprintf(en, sizeof en, "Unknown struct type 'struct %s'", d->tname ? d->tname : "?");
    snprintf(bn, sizeof bn, "'struct %s' নামের কোনো type নেই", d->tname ? d->tname : "?");
    err(d->line, d->col, en, bn);
  }
}

static void declare_var(Node *d) {
  char en[256], bn[320];
  resolve_struct_tag(d);
  if (st_lookup_current(d->sval)) {
    snprintf(en, sizeof en, "Redeclaration of '%s'", d->sval);
    snprintf(bn, sizeof bn, "'%s' আগেই ঘোষণা করা হয়েছে", d->sval);
    err(d->line, d->col, en, bn);
    return;
  }
  if (d->is_arr && d->arrsize < 0) {
    if (d->kids[1]) {
      int st = check_expr(d->kids[1]);
      if (st == T_FLOAT || st == T_STR || st == T_VOID)
        err(d->line, d->col, "Array size must be an integer expression",
                     "অ্যারের size integer এক্সপ্রেশন হতে হবে");
    } else {
      err(d->line, d->col, "Variable-length array needs a size",
                   "পরিবর্তনশীল আকারের অ্যারের জন্য size দরকার");
    }
  }
  Sym *s = st_declare(d->sval, d->dtype, d->line);
  s->is_arr = d->is_arr;
  s->arrsize = d->arrsize;
  s->ptr = d->ptr;
  s->sid = d->sid;
  if (d->is_arr && d->arrsize == 0) {
    if (d->kids[0] && d->kids[0]->kind == N_STR) {
      d->arrsize = (int)strlen(d->kids[0]->sval) + 1;   /* "abc" -> char a[] = 4 cells */
      s->arrsize = d->arrsize;
      buf_printf(LOG, "line %-3d  size of '%s' inferred from the string initializer (%d)\n",
                 d->line, d->sval, d->arrsize);
    } else {
      err(d->line, d->col, "Array size missing; use a[n], a[10] or a[] = \"...\"",
                   "অ্যারের size দেওয়া হয়নি; a[n], a[10] বা a[] = \"...\" ব্যবহার করুন");
    }
  }
  if (d->is_arr && d->arrsize < 0)
    buf_printf(LOG, "line %-3d  %s[] is a variable-length array (size is evaluated at run time)\n",
               d->line, d->sval);
  buf_printf(LOG, "line %-3d  declare %s%s %s%s in scope '%s'\n",
             d->line,
             d->dtype == T_STRUCT ? "struct " : "",
             d->dtype == T_STRUCT ? (d->tname ? d->tname : "?") : type_name(d->dtype),
             d->ptr ? "*" : "", d->sval, s->scope_name);
  if (d->kids[0]) {
    int rt = check_expr(d->kids[0]);
    if (rt == T_VOID) {
      snprintf(en, sizeof en, "Initialising '%s' with a void value",
               d->sval);
      snprintf(bn, sizeof bn, "'%s' কে void মান দিয়ে initialise করা যাবে না",
               d->sval);
      err(d->line, d->col, en, bn);
    } else if (!d->ptr && d->dtype != T_STRUCT && rt == T_STRUCT) {
      snprintf(en, sizeof en, "Cannot initialise %s '%s' with a struct",
               type_name(d->dtype), d->sval);
      snprintf(bn, sizeof bn, "%s '%s' কে struct দিয়ে initialise করা যাবে না",
               type_name(d->dtype), d->sval);
      err(d->line, d->col, en, bn);
    } else if (!d->ptr && d->dtype == T_STRUCT && rt != T_STRUCT && rt != T_ERR) {
      snprintf(en, sizeof en, "Cannot initialise struct '%s' with %s",
               d->sval, type_name(rt));
      snprintf(bn, sizeof bn, "struct '%s' কে %s দিয়ে initialise করা যাবে না",
               d->sval, type_name(rt));
      err(d->line, d->col, en, bn);
    } else if (rt != T_ERR && rt != d->dtype && rt != T_VOID && !d->ptr &&
        d->dtype != T_STRUCT && rt != T_STR) {
      snprintf(en, sizeof en, "Initialising %s '%s' with %s", type_name(d->dtype), d->sval, type_name(rt));
      snprintf(bn, sizeof bn, "%s '%s' কে %s দিয়ে initialise করা হচ্ছে", type_name(d->dtype), d->sval, type_name(rt));
      warn(d->line, d->col, en, bn);
    }
  }
}

static void register_struct(Node *sd) {
  char en[256], bn[320];
  int id = sdef_add(sd->sval, sd->line);
  if (id < 0) {
    snprintf(en, sizeof en, "Redefinition of 'struct %s'", sd->sval);
    snprintf(bn, sizeof bn, "'struct %s' একাধিকবার সংজ্ঞায়িত", sd->sval);
    err(sd->line, 1, en, bn);
    return;
  }
  sd->sid = id;
  int nf = 0;
  for (Node *f = sd->kids[0]; f; f = f->next) {
    int fsid = -1;
    if (f->dtype == T_STRUCT) {
      fsid = sdef_find(f->tname);
      if (fsid < 0 && !f->ptr) {
        snprintf(en, sizeof en, "Unknown struct type 'struct %s' in field '%s'",
                 f->tname ? f->tname : "?", f->sval);
        snprintf(bn, sizeof bn, "'%s' field এ অজানা type 'struct %s'",
                 f->sval, f->tname ? f->tname : "?");
        err(f->line, f->col, en, bn);
      }
    }
    f->sid = fsid;
    if (f->is_arr && f->arrsize < 0) {
      snprintf(en, sizeof en, "Struct field '%s' cannot be a variable-length array",
               f->sval);
      snprintf(bn, sizeof bn, "struct field '%s' পরিবর্তনশীল আকারের অ্যারে হতে পারে না",
               f->sval);
      err(f->line, f->col, en, bn);
      continue;
    }
    if (sdef_field(id, f->sval)) {
      snprintf(en, sizeof en, "Duplicate member '%s' in struct %s", f->sval, sd->sval);
      snprintf(bn, sizeof bn, "struct %s এ '%s' member একাধিকবার আছে", sd->sval, f->sval);
      err(f->line, f->col, en, bn);
      continue;
    }
    sdef_add_field(id, f->sval, f->dtype, fsid, f->ptr, f->is_arr, f->arrsize);
    nf++;
  }
  StructDef *S = sdef_get(id);
  buf_printf(LOG, "line %-3d  declare struct %s with %d member(s), %d slot(s)\n",
             sd->line, sd->sval, nf, S ? S->slots : 0);
}

static void check_stmt(Node *n) {
  for (; n; n = n->next) {
    switch (n->kind) {
      case N_VARDECL: declare_var(n); break;
      case N_BLOCK:   st_push("block"); check_stmt(n->kids[0]); st_pop(); break;
      case N_EXPRSTMT: check_expr(n->kids[0]); break;
      case N_IF:
        check_cond(n->kids[0]);
        check_stmt(n->kids[1]);
        check_stmt(n->kids[2]);
        break;
      case N_WHILE:
        check_cond(n->kids[0]); loop_depth++; check_stmt(n->kids[1]); loop_depth--; break;
      case N_FOR:
        st_push("for");
        if (n->kids[0] && n->kids[0]->kind == N_VARDECL) check_stmt(n->kids[0]);
        else check_expr(n->kids[0]);
        check_cond(n->kids[1]); check_expr(n->kids[2]);
        loop_depth++; check_stmt(n->kids[3]); loop_depth--;
        st_pop();
        break;
      case N_RETURN: {
        cur_func_returns++;
        char en[256], bn[320];
        int t = n->kids[0] ? check_expr(n->kids[0]) : T_VOID;
        if (cur_ret_type == T_VOID && t != T_VOID)
          warn(n->line, n->col, "Returning a value from a void function",
                        "void ফাংশন থেকে মান ফেরত দেওয়া হচ্ছে");
        else if (cur_ret_type != T_VOID && t == T_VOID)
          err(n->line, n->col, "Missing return value", "return এ মান দেওয়া হয়নি");
        else if (cur_ret_type != T_VOID && t != T_ERR && t != T_VOID &&
                 !((cur_ret_type == T_INT || cur_ret_type == T_CHAR || cur_ret_type == T_FLOAT) &&
                   (t == T_INT || t == T_CHAR || t == T_FLOAT))) {
          snprintf(en, sizeof en, "Returning '%s' from a function declared '%s'",
                   type_name(t), type_name(cur_ret_type));
          snprintf(bn, sizeof bn, "'%s' ঘোষিত ফাংশন থেকে '%s' ফেরত দেওয়া হচ্ছে",
                   type_name(cur_ret_type), type_name(t));
          warn(n->line, n->col, en, bn);
        }
        break;
      }
      case N_BREAK:
        if (!loop_depth) err(n->line, n->col, "'break' used outside a loop",
                                      "লুপের বাইরে 'break' ব্যবহার করা হয়েছে");
        break;
      case N_CONTINUE:
        if (!loop_depth) err(n->line, n->col, "'continue' used outside a loop",
                                      "লুপের বাইরে 'continue' ব্যবহার করা হয়েছে");
        break;
      default: break;
    }
  }
}

void semantic_analyse(Node *root, Buf *log) {
  LOG = log;
  loop_depth = 0;
  if (!root) return;

  /* pass 0 — struct types */
  for (Node *e = root->kids[0]; e; e = e->next)
    if (e->kind == N_STRUCTDEF) register_struct(e);

  /* pass 1 — hoist functions so they may call each other in any order */
  for (Node *e = root->kids[0]; e; e = e->next) {
    if (e->kind == N_FUNC) {
      if (st_lookup_current(e->sval)) {
        char en[256], bn[320];
        snprintf(en, sizeof en, "Redefinition of function '%s'", e->sval);
        snprintf(bn, sizeof bn, "'%s' ফাংশন একাধিকবার সংজ্ঞায়িত", e->sval);
        err(e->line, 1, en, bn);
        continue;
      }
      Sym *s = st_declare(e->sval, e->dtype, e->line);
      s->is_func = 1;
      s->ptr = e->ptr;
      s->sid = e->dtype == T_STRUCT ? sdef_find(e->tname) : -1;
      int pi = 0;
      for (Node *p = e->kids[0]; p; p = p->next) {
        s->nparams++;
        if (pi < 8) {
          if (p->dtype == T_CHAR && (p->ptr || p->is_arr)) s->ptype[pi] = 1;  /* string */
          else if (p->dtype == T_STRUCT) s->ptype[pi] = 2;                     /* struct */
          else s->ptype[pi] = 0;                                               /* numeric */
          pi++;
        }
      }
      buf_printf(log, "line %-3d  declare function %s %s(%d param)\n",
                 e->line, type_name(e->dtype), e->sval, s->nparams);
    }
  }

  int has_main = 0;
  char en[256], bn[320];
  /* pass 2 — bodies */
  for (Node *e = root->kids[0]; e; e = e->next) {
    if (e->kind == N_VARDECL) { declare_var(e); continue; }
    if (e->kind != N_FUNC) continue;
    if (!strcmp(e->sval, "main") || !strcmp(e->sval, "প্রধান")) has_main = 1;
    cur_ret_type = e->dtype;
    cur_func_returns = 0;
    st_push(e->sval);
    for (Node *p = e->kids[0]; p; p = p->next) {
      resolve_struct_tag(p);
      if (st_lookup_current(p->sval)) {
        snprintf(en, sizeof en, "Duplicate parameter name '%s'", p->sval);
        snprintf(bn, sizeof bn, "'%s' প্যারামিটার একাধিকবার আছে", p->sval);
        err(p->line, p->col, en, bn);
        continue;
      }
      Sym *ps = st_declare(p->sval, p->dtype, p->line);
      ps->ptr = p->ptr;
      ps->sid = p->sid;
      ps->is_arr = p->is_arr;
      ps->arrsize = p->arrsize;
      buf_printf(log, "line %-3d  parameter %s%s %s of '%s'\n",
                 p->line, type_name(p->dtype), p->ptr ? " *" : "", p->sval, e->sval);
    }
    check_stmt(e->kids[1]->kids[0]);
    if (e->dtype != T_VOID) {
      if (cur_func_returns == 0) {
        snprintf(en, sizeof en, "Function '%s' is missing a 'return' statement",
                 e->sval);
        snprintf(bn, sizeof bn, "'%s' ফাংশনে কোনো 'return' statement নেই", e->sval);
        if (strcmp(e->sval, "main") == 0 || strcmp(e->sval, "প্রধান") == 0)
          warn(e->line, 1, en, bn);
        else
          err(e->line, 1, en, bn);
      } else if (!stmt_last_is_return(e->kids[1]->kids[0])) {
        warn(e->line, 1, "Control may reach the end of a non-void function",
                     "non-void ফাংশনের শেষ পর্যন্ত পৌঁছাতে পারে (return দেওয়ার কথা)");
      }
    }
    st_pop();
  }

  if (!has_main)
    err(1, 1, "No 'main' function found", "কোনো 'main' ফাংশন পাওয়া যায়নি");

  buf_printf(log, "\nsemantic analysis finished with %d error(s)\n", diag_error_count());
  (void)tdesc;
}
