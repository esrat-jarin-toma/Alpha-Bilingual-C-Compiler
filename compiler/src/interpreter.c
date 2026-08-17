/* ============================================================
 *  interpreter.c  —  Execution engine
 *  Runs the checked AST so the website can show real program
 *  output, using the text supplied in the "Program input" box
 *  as stdin for scanf() / নাও().
 *
 *  Every value lives in a flat array of "slots" (one double per
 *  scalar).  Arrays and structs simply occupy several slots, so
 *  members, array elements and pointers all reduce to a slot
 *  address — which keeps the runtime small and easy to follow.
 * ============================================================ */
#include "ast.h"
#include <ctype.h>
#include <math.h>

#define MAX_VARS   256
#define MAX_FRAMES 128
#define MAX_PTRS   8192
#define STEP_LIMIT 20000000

typedef struct {
  char    name[96];
  int     type;
  int     sid;
  int     ptr;
  int     is_arr, size;
  int     slots;
  double  v;        /* storage for a plain scalar */
  double *cells;    /* storage for arrays and structs */
} Var;

typedef struct { Var v[MAX_VARS]; int n; } Frame;

/* an lvalue: where a value lives plus what it is */
typedef struct {
  double *slot;
  int     type;
  int     sid;
  int     ptr;
  int     is_arr, size;
  int     unit;     /* slots per element */
} LV;

typedef struct { double *slot; int type; int sid; } PtrRec;

static Frame  g_frames[MAX_FRAMES];
static int    g_fp;
static int    g_base;
static Buf   *OUT;
static const char *IN;
static size_t IN_POS;
static long   g_steps;
static int    g_halt;
static Node  *g_program;
static PtrRec g_ptrs[MAX_PTRS];
static int    g_nptrs;

enum { SIG_NONE, SIG_BREAK, SIG_CONT, SIG_RET };
static int    g_sig;
static double g_retval;

static void rt_error(int line, const char *en, const char *bn) {
  if (g_halt) return;
  g_halt = 1;
  diag_add("runtime", "error", line, 1, en, bn);
}

static double *var_base(Var *v) { return v->cells ? v->cells : &v->v; }

static Var *find_var(const char *name) {
  for (int f = g_fp; f >= g_base; f--)
    for (int i = g_frames[f].n - 1; i >= 0; i--)
      if (!strcmp(g_frames[f].v[i].name, name)) return &g_frames[f].v[i];
  for (int i = g_frames[0].n - 1; i >= 0; i--)
    if (!strcmp(g_frames[0].v[i].name, name)) return &g_frames[0].v[i];
  return NULL;
}

static Var *make_var(const char *name, int type, int sid, int ptr,
                     int is_arr, int size) {
  Frame *f = &g_frames[g_fp];
  if (f->n >= MAX_VARS) return NULL;
  Var *v = &f->v[f->n++];
  memset(v, 0, sizeof *v);
  snprintf(v->name, sizeof v->name, "%s", name);
  v->type = type;
  v->sid = sid;
  v->ptr = ptr;
  v->is_arr = is_arr;
  v->size = is_arr ? (size > 0 ? size : 1) : 0;
  int unit = type_slots(type, sid, ptr);
  v->slots = is_arr ? unit * v->size : unit;
  if (v->slots > 1) v->cells = (double *)calloc((size_t)v->slots, sizeof(double));
  return v;
}

static void frame_trunc(int fp, int mark) {
  Frame *f = &g_frames[fp];
  for (int i = mark; i < f->n; i++) {
    free(f->v[i].cells);
    f->v[i].cells = NULL;
  }
  f->n = mark;
}

static Node *find_func(const char *name) {
  for (Node *e = g_program->kids[0]; e; e = e->next)
    if (e->kind == N_FUNC && !strcmp(e->sval, name)) return e;
  return NULL;
}

static double eval(Node *n);
static void   exec(Node *n);
static double call_func(Node *call);

/* ---------------- lvalue resolution ---------------- */
static int lvalue(Node *n, LV *out) {
  if (!n || g_halt) return 0;
  memset(out, 0, sizeof *out);
  out->sid = -1;
  out->unit = 1;

  switch (n->kind) {
    case N_VAR: {
      Var *v = find_var(n->sval);
      if (!v) {
        rt_error(n->line, "Use of an undeclared variable", "অঘোষিত ভেরিয়েবল ব্যবহার");
        return 0;
      }
      out->slot = var_base(v);
      out->type = v->type;
      out->sid = v->sid;
      out->ptr = v->ptr;
      out->is_arr = v->is_arr;
      out->size = v->size;
      out->unit = type_slots(v->type, v->sid, v->ptr);
      return 1;
    }
    case N_INDEX: {
      LV base;
      if (n->kids[1]) { if (!lvalue(n->kids[1], &base)) return 0; }
      else {
        Node tmp;
        memset(&tmp, 0, sizeof tmp);
        tmp.kind = N_VAR; tmp.sval = n->sval; tmp.line = n->line;
        if (!lvalue(&tmp, &base)) return 0;
      }
      int ix = (int)eval(n->kids[0]);
      if (base.ptr) {                    /* indexing through a pointer */
        int h = (int)base.slot[0];
        if (h <= 0 || h > g_nptrs) {
          rt_error(n->line, "Dereferencing an invalid pointer", "অবৈধ pointer ব্যবহার");
          return 0;
        }
        PtrRec *pr = &g_ptrs[h - 1];
        out->slot = pr->slot + ix;
        out->type = pr->type;
        out->sid = pr->sid;
        out->unit = 1;
        return 1;
      }
      if (base.is_arr && (ix < 0 || ix >= base.size)) {
        rt_error(n->line, "Array index out of bounds", "অ্যারের index সীমার বাইরে");
        return 0;
      }
      out->slot = base.slot + (size_t)ix * base.unit;
      out->type = base.type;
      out->sid = base.sid;
      out->unit = base.unit;
      return 1;
    }
    case N_MEMBER: {
      LV base;
      if (!lvalue(n->kids[0], &base)) return 0;
      double *p = base.slot;
      int sid = base.sid;
      if (n->ival) {                      /* the '->' form */
        int h = (int)base.slot[0];
        if (h <= 0 || h > g_nptrs) {
          rt_error(n->line, "Dereferencing an invalid struct pointer",
                            "অবৈধ struct pointer ব্যবহার");
          return 0;
        }
        p = g_ptrs[h - 1].slot;
        sid = g_ptrs[h - 1].sid;
      }
      Field *f = sdef_field(sid, n->sval);
      if (!f) {
        rt_error(n->line, "Unknown struct member", "struct এ এমন member নেই");
        return 0;
      }
      out->slot = p + f->offset;
      out->type = f->type;
      out->sid = f->sid;
      out->ptr = f->ptr;
      out->is_arr = f->is_arr;
      out->size = f->arrsize;
      out->unit = type_slots(f->type, f->sid, f->ptr);
      return 1;
    }
    case N_UN:
      if (n->sval && !strcmp(n->sval, "*")) {
        LV base;
        if (!lvalue(n->kids[0], &base)) return 0;
        int h = (int)base.slot[0];
        if (h <= 0 || h > g_nptrs) {
          rt_error(n->line, "Dereferencing an invalid pointer", "অবৈধ pointer ব্যবহার");
          return 0;
        }
        out->slot = g_ptrs[h - 1].slot;
        out->type = g_ptrs[h - 1].type;
        out->sid = g_ptrs[h - 1].sid;
        out->unit = 1;
        return 1;
      }
      return 0;
    default:
      return 0;
  }
}

static double take_address(Node *target) {
  LV lv;
  if (!lvalue(target, &lv)) return 0;
  double *p = lv.slot;
  if (lv.ptr) {                       /* already a pointer -> point at its target */
    int h = (int)lv.slot[0];
    if (h <= 0 || h > g_nptrs) {
      rt_error(target->line, "Taking the address of an invalid pointer",
                           "অবৈধ pointer-এর ঠিকানা নেওয়া হয়েছে");
      return 0;
    }
    p = g_ptrs[h - 1].slot;
  }
  if (g_nptrs >= MAX_PTRS) {
    rt_error(target->line, "Too many live pointers", "অনেক বেশি pointer ব্যবহার");
    return 0;
  }
  g_ptrs[g_nptrs].slot = p;
  g_ptrs[g_nptrs].type = lv.type;
  g_ptrs[g_nptrs].sid = lv.sid;
  g_nptrs++;
  return (double)g_nptrs;
}

static void store_slot(LV *lv, double val) {
  lv->slot[0] = (lv->type == T_FLOAT) ? val : (double)(long)val;
}

/* ---------------- stdin helpers ---------------- */
static int read_number(double *out) {
  while (IN[IN_POS] && isspace((unsigned char)IN[IN_POS])) IN_POS++;
  if (!IN[IN_POS]) return 0;
  char *end;
  double d = strtod(IN + IN_POS, &end);
  if (end == IN + IN_POS) return 0;
  IN_POS = (size_t)(end - IN);
  *out = d;
  return 1;
}

static int read_word(char *buf, size_t cap) {
  while (IN[IN_POS] && isspace((unsigned char)IN[IN_POS])) IN_POS++;
  if (!IN[IN_POS]) return 0;
  size_t j = 0;
  while (IN[IN_POS] && !isspace((unsigned char)IN[IN_POS]) && j + 1 < cap)
    buf[j++] = IN[IN_POS++];
  buf[j] = '\0';
  return 1;
}

/* reads everything up to (but not including) the next newline */
static int read_line_text(char *buf, size_t cap) {
  if (!IN[IN_POS]) return 0;
  size_t j = 0;
  while (IN[IN_POS] && IN[IN_POS] != '\n' && j + 1 < cap) buf[j++] = IN[IN_POS++];
  buf[j] = '\0';
  return 1;
}

/* ---------------- string helpers ---------------- */
static void write_cstr(LV *lv, const char *s) {
  double *p = lv->slot;
  int cap;
  if (lv->ptr) {
    int h = (int)lv->slot[0];
    if (h <= 0 || h > g_nptrs) return;
    p = g_ptrs[h - 1].slot;
    cap = (int)strlen(s) + 1;
  } else {
    cap = lv->is_arr ? lv->size : 1;
  }
  int i = 0;
  for (; s[i] && i < cap - 1; i++) p[i] = (double)(unsigned char)s[i];
  if (cap > 0) p[i < cap ? i : cap - 1] = 0;
}

static int read_cstr(Node *arg, char *buf, size_t cap) {
  if (!arg) return 0;
  if (arg->kind == N_STR) { snprintf(buf, cap, "%s", arg->sval); return 1; }
  Node *t = (arg->kind == N_UN && arg->sval && !strcmp(arg->sval, "&")) ? arg->kids[0] : arg;
  LV lv;
  if (!lvalue(t, &lv)) return 0;
  double *p = lv.slot;
  int limit = lv.is_arr ? lv.size : 1;
  if (lv.ptr) {
    int h = (int)lv.slot[0];
    if (h <= 0 || h > g_nptrs) return 0;
    p = g_ptrs[h - 1].slot;
    limit = (int)cap - 1;
  }
  size_t j = 0;
  for (int i = 0; i < limit && j + 1 < cap; i++) {
    int c = (int)p[i];
    if (c == 0) break;
    buf[j++] = (char)c;
  }
  buf[j] = '\0';
  return 1;
}

/* ---------------- printf / scanf ---------------- */
static void do_printf(Node *call) {
  Node *fmt = call->kids[0];
  if (!fmt || fmt->kind != N_STR) return;
  Node *arg = fmt->next;
  const char *p = fmt->sval;
  char spec[32], tmp[1024], sbuf[512];

  while (*p && !g_halt) {
    if (*p != '%') { buf_putc(OUT, *p++); continue; }
    if (p[1] == '%') { buf_putc(OUT, '%'); p += 2; continue; }

    size_t k = 0;
    spec[k++] = *p++;
    while (*p && !strchr("diouxXfFeEgGcs", *p) && k < sizeof spec - 2) spec[k++] = *p++;
    if (!*p) break;
    char conv = *p++;
    spec[k++] = conv;
    spec[k] = '\0';

    if (conv == 's') {
      if (read_cstr(arg, sbuf, sizeof sbuf)) snprintf(tmp, sizeof tmp, spec, sbuf);
      else snprintf(tmp, sizeof tmp, "%s", "(null)");
      buf_puts(OUT, tmp);
    } else if (conv == 'c') {
      double v = arg ? eval(arg) : 0;
      snprintf(tmp, sizeof tmp, spec, (int)v);
      buf_puts(OUT, tmp);
    } else if (strchr("fFeEgG", conv)) {
      double v = arg ? eval(arg) : 0;
      snprintf(tmp, sizeof tmp, spec, v);
      buf_puts(OUT, tmp);
    } else {
      double v = arg ? eval(arg) : 0;
      char ispec[36];
      snprintf(ispec, sizeof ispec, "%.*sld", (int)(strlen(spec) - 1), spec);
      snprintf(tmp, sizeof tmp, ispec, (long)v);
      buf_puts(OUT, tmp);
    }
    if (arg) arg = arg->next;
  }
}

static void do_scanf(Node *call) {
  Node *fmt = call->kids[0];
  if (!fmt || fmt->kind != N_STR) return;
  Node *arg = fmt->next;
  const char *p = fmt->sval;
  char text[1024];

  while (*p && !g_halt) {
    if (isspace((unsigned char)*p)) {
      while (IN[IN_POS] && isspace((unsigned char)IN[IN_POS])) IN_POS++;
      p++;
      continue;
    }
    if (*p != '%') { p++; continue; }
    p++;
    if (*p == '%') { p++; continue; }
    while (*p && (isdigit((unsigned char)*p) || *p == '*' || *p == 'l' || *p == 'h')) p++;
    if (!*p) break;

    /* scan set:  %[^\n]  /  %[abc] */
    char stop[64] = "";
    int negated = 0, is_set = 0;
    if (*p == '[') {
      is_set = 1;
      p++;
      if (*p == '^') { negated = 1; p++; }
      size_t j = 0;
      while (*p && *p != ']' && j + 1 < sizeof stop) {
        if (*p == '\\') {
          p++;
          char c = *p ? *p : 0;
          stop[j++] = (c == 'n') ? '\n' : (c == 't') ? '\t' : c;
          if (*p) p++;
        } else stop[j++] = *p++;
      }
      stop[j] = '\0';
      if (*p == ']') p++;
    }
    char conv = is_set ? '[' : *p++;

    Node *target = (arg && arg->kind == N_UN && arg->sval && !strcmp(arg->sval, "&"))
                     ? arg->kids[0] : arg;
    if (!target) break;
    LV lv;
    if (!lvalue(target, &lv)) { arg = arg->next; continue; }

    if (conv == '[' || conv == 's') {
      size_t j = 0;
      if (conv == 's')
        while (IN[IN_POS] && isspace((unsigned char)IN[IN_POS])) IN_POS++;
      while (IN[IN_POS] && j + 1 < sizeof text) {
        char c = IN[IN_POS];
        if (conv == 's' && isspace((unsigned char)c)) break;
        if (conv == '[') {
          int inset = strchr(stop, c) != NULL;
          if (negated ? inset : !inset) break;
        }
        text[j++] = c;
        IN_POS++;
      }
      text[j] = '\0';
      if (j == 0 && !IN[IN_POS]) {
        rt_error(call->line, "scanf: not enough input provided",
                             "scanf: পর্যাপ্ত input দেওয়া হয়নি");
        return;
      }
      write_cstr(&lv, text);
    } else if (conv == 'c') {
      char w[8];
      if (!read_word(w, sizeof w)) {
        rt_error(call->line, "scanf: not enough input provided",
                             "scanf: পর্যাপ্ত input দেওয়া হয়নি");
        return;
      }
      lv.slot[0] = (double)(unsigned char)w[0];
    } else {
      double val = 0;
      if (!read_number(&val)) {
        rt_error(call->line, "scanf: not enough input provided",
                             "scanf: পর্যাপ্ত input দেওয়া হয়নি");
        return;
      }
      if (conv == 'd' || conv == 'i' || conv == 'u') val = (double)(long)val;
      store_slot(&lv, val);
    }
    arg = arg->next;
  }
  (void)read_line_text;
}

/* ---------------- built-in string functions ---------------- */
#define STRFUN_BUF 4096

static double do_strlen(Node *call) {
  char buf[STRFUN_BUF];
  if (!read_cstr(call->kids[0], buf, sizeof buf)) return 0;
  return (double)(long)strlen(buf);
}

static double do_strcmp(Node *call, int limit) {
  char a[STRFUN_BUF], b[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  if (!read_cstr(call->kids[0]->next, b, sizeof b)) return 0;
  if (limit > 0) return (double)(long)strncmp(a, b, (size_t)limit);
  return (double)(long)strcmp(a, b);
}

static double do_strchr(Node *call, int whole) {
  char a[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  if (whole) {
    char b[STRFUN_BUF];
    if (!read_cstr(call->kids[0]->next, b, sizeof b)) return 0;
    char *hit = strstr(a, b);
    return hit ? (double)(long)(hit - a) : -1.0;
  }
  int c = (int)eval(call->kids[0]->next);
  char *hit = strchr(a, c);
  return hit ? (double)(long)(hit - a) : -1.0;
}

static double do_strcopy(Node *call, int append) {
  char dst[STRFUN_BUF], src[STRFUN_BUF];
  if (!read_cstr(call->kids[0], dst, sizeof dst)) return 0;
  if (!read_cstr(call->kids[0]->next, src, sizeof src)) return 0;
  if (append) strncat(dst, src, sizeof dst - strlen(dst) - 1);
  else        snprintf(dst, sizeof dst, "%s", src);
  LV lv;
  if (!lvalue(call->kids[0], &lv)) return 0;
  write_cstr(&lv, dst);
  return take_address(call->kids[0]);
}

static double do_strcspn(Node *call) {
  char a[STRFUN_BUF], b[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  if (!read_cstr(call->kids[0]->next, b, sizeof b)) return 0;
  return (double)(long)strcspn(a, b);
}

static double do_strrev(Node *call) {
  char a[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  size_t n = strlen(a);
  for (size_t i = 0, j = n; i < j; i++, j--) {
    char t = a[i]; a[i] = a[j - 1]; a[j - 1] = t;
  }
  LV lv;
  if (!lvalue(call->kids[0], &lv)) return 0;
  write_cstr(&lv, a);
  return take_address(call->kids[0]);
}

static double do_puts(Node *call) {
  char a[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  buf_puts(OUT, a);
  buf_putc(OUT, '\n');
  return (double)(long)strlen(a) + 1;
}

static double do_gets(Node *call, int fgets_mode) {
  if (!IN[IN_POS]) return 0;                       /* EOF -> NULL */
  char buf[STRFUN_BUF];
  size_t cap = STRFUN_BUF;
  if (fgets_mode && call->kids[0]->next) {          /* fgets(s, n, stdin) */
    double n = eval(call->kids[0]->next);
    if (n > 0 && n < (double)cap) cap = (size_t)n;
  }
  size_t j = 0;
  while (IN[IN_POS] && IN[IN_POS] != '\n' && j + 1 < cap) buf[j++] = IN[IN_POS++];
  if (fgets_mode && IN[IN_POS] == '\n' && j + 1 < cap) buf[j++] = '\n';
  if (IN[IN_POS] == '\n') IN_POS++;
  buf[j] = '\0';
  LV lv;
  if (!lvalue(call->kids[0], &lv)) return 0;
  write_cstr(&lv, buf);
  return take_address(call->kids[0]);
}

static double do_atof(Node *call) {
  char a[STRFUN_BUF];
  if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
  return atof(a);
}

static double strfun_dispatch(Node *call) {
  const char *f = call->sval;
  char a[STRFUN_BUF];

  if (!strcmp(f, "strlen"))   return do_strlen(call);
  if (!strcmp(f, "strcmp"))   return do_strcmp(call, 0);
  if (!strcmp(f, "strncmp"))  return do_strcmp(call, (int)eval(call->kids[0]->next->next));
  if (!strcmp(f, "strchr"))   return do_strchr(call, 0);
  if (!strcmp(f, "strstr"))   return do_strchr(call, 1);
  if (!strcmp(f, "strcspn"))  return do_strcspn(call);
  if (!strcmp(f, "strcpy"))   return do_strcopy(call, 0);
  if (!strcmp(f, "strcat"))   return do_strcopy(call, 1);
  if (!strcmp(f, "strrev"))   return do_strrev(call);
  if (!strcmp(f, "puts"))     return do_puts(call);
  if (!strcmp(f, "gets"))     return do_gets(call, 0);
  if (!strcmp(f, "fgets"))    return do_gets(call, 1);
  if (!strcmp(f, "atoi")) {
    if (!read_cstr(call->kids[0], a, sizeof a)) return 0;
    return (double)(long)atoi(a);
  }
  if (!strcmp(f, "atof"))     return do_atof(call);

  if (!strcmp(f, "toupper"))  return (double)toupper((int)eval(call->kids[0]));
  if (!strcmp(f, "tolower"))  return (double)tolower((int)eval(call->kids[0]));
  if (!strcmp(f, "isdigit"))  return (double)!!isdigit((int)eval(call->kids[0]));
  if (!strcmp(f, "isalpha"))  return (double)!!isalpha((int)eval(call->kids[0]));
  if (!strcmp(f, "isalnum"))  return (double)!!isalnum((int)eval(call->kids[0]));
  if (!strcmp(f, "isspace"))  return (double)!!isspace((int)eval(call->kids[0]));
  if (!strcmp(f, "isupper"))  return (double)!!isupper((int)eval(call->kids[0]));
  if (!strcmp(f, "islower"))  return (double)!!islower((int)eval(call->kids[0]));
  if (!strcmp(f, "sqrt"))     return sqrt(eval(call->kids[0]));
  if (!strcmp(f, "fabs"))     return fabs(eval(call->kids[0]));
  if (!strcmp(f, "floor"))    return floor(eval(call->kids[0]));
  if (!strcmp(f, "ceil"))     return ceil(eval(call->kids[0]));
  if (!strcmp(f, "round"))    return round(eval(call->kids[0]));
  if (!strcmp(f, "abs"))      return (double)abs((int)eval(call->kids[0]));
  if (!strcmp(f, "pow"))      return pow(eval(call->kids[0]), eval(call->kids[0]->next));
  return call_func(call);   /* not a library function -> user-defined call */
}

/* ---------------- function call ---------------- */
static double call_func(Node *call) {
  Node *fn = find_func(call->sval);
  if (!fn) {
    rt_error(call->line, "Call to an undefined function", "অসংজ্ঞায়িত ফাংশন কল করা হয়েছে");
    return 0;
  }
  if (g_fp + 1 >= MAX_FRAMES) {
    rt_error(call->line, "Stack overflow: recursion is too deep",
                         "স্ট্যাক ওভারফ্লো: রিকার্শন খুব গভীর");
    return 0;
  }

  /* evaluate arguments in the caller's frame */
  double  argv[32];
  double *acopy[32];
  int     aslots[32], argc = 0;
  Node   *param = fn->kids[0];
  for (Node *a = call->kids[0]; a && argc < 32; a = a->next) {
    acopy[argc] = NULL;
    aslots[argc] = 0;
    argv[argc] = 0;
    if (param && param->dtype == T_STRUCT && !param->ptr) {
      LV lv;
      if (lvalue(a, &lv)) {
        int slots = type_slots(T_STRUCT, lv.sid, 0);
        acopy[argc] = (double *)calloc((size_t)slots, sizeof(double));
        memcpy(acopy[argc], lv.slot, (size_t)slots * sizeof(double));
        aslots[argc] = slots;
      }
    } else if (param && param->ptr && a->kind == N_STR) {
      /* string literal passed to a char* / char[] parameter */
      if (g_nptrs < MAX_PTRS) {
        const char *s = a->sval;
        size_t len = strlen(s);
        double *cell = (double *)calloc(len + 1, sizeof(double));
        for (size_t k = 0; k < len; k++) cell[k] = (double)(unsigned char)s[k];
        g_ptrs[g_nptrs].slot = cell;
        g_ptrs[g_nptrs].type = T_CHAR;
        g_ptrs[g_nptrs].sid = -1;
        argv[argc] = (double)(g_nptrs + 1);
        g_nptrs++;
      }
    } else if (param && param->ptr &&
               (a->kind == N_VAR || a->kind == N_INDEX || a->kind == N_MEMBER)) {
      /* an array (or addressable lvalue) decays to its address */
      argv[argc] = take_address(a);
    } else {
      argv[argc] = eval(a);
    }
    argc++;
    if (param) param = param->next;
  }
  if (g_halt) { for (int i = 0; i < argc; i++) free(acopy[i]); return 0; }

  int saved_base = g_base;
  g_fp++;
  g_frames[g_fp].n = 0;
  g_base = g_fp;

  int i = 0;
  for (Node *p = fn->kids[0]; p; p = p->next, i++) {
    Var *v = make_var(p->sval, p->dtype, p->sid, p->ptr, p->is_arr, p->arrsize);
    if (!v || i >= argc) continue;
    if (acopy[i]) {
      int n = aslots[i] < v->slots ? aslots[i] : v->slots;
      memcpy(var_base(v), acopy[i], (size_t)n * sizeof(double));
    } else {
      var_base(v)[0] = (p->dtype == T_FLOAT || p->ptr) ? argv[i] : (double)(long)argv[i];
    }
  }
  for (int k = 0; k < argc; k++) free(acopy[k]);

  double saved_ret = g_retval;
  g_retval = 0;
  exec(fn->kids[1]->kids[0]);
  if (g_sig == SIG_RET) g_sig = SIG_NONE;
  double result = g_retval;
  g_retval = saved_ret;

  frame_trunc(g_fp, 0);
  g_fp--;
  g_base = saved_base;
  return result;
}

/* ---------------- expressions ---------------- */
static double eval(Node *n) {
  if (!n || g_halt) return 0;
  if (++g_steps > STEP_LIMIT) {
    rt_error(n->line, "Execution limit reached (possible infinite loop)",
                      "নির্বাহের সীমা অতিক্রম (সম্ভবত অসীম লুপ)");
    return 0;
  }
  switch (n->kind) {
    case N_NUM: case N_CHAR: return (double)n->ival;
    case N_FNUM: return n->fval;
    case N_STR:  return 0;
    case N_SIZEOF: return (double)n->ival;

    case N_VAR: case N_INDEX: case N_MEMBER: {
      LV lv;
      if (!lvalue(n, &lv)) return 0;
      return lv.slot[0];
    }

    case N_UN: {
      const char *op = n->sval;
      if (!strcmp(op, "-")) return -eval(n->kids[0]);
      if (!strcmp(op, "!")) return eval(n->kids[0]) == 0 ? 1 : 0;
      if (!strcmp(op, "&")) return take_address(n->kids[0]);
      if (!strcmp(op, "*")) {
        LV lv;
        if (!lvalue(n, &lv)) return 0;
        return lv.slot[0];
      }
      if (!strcmp(op, "++") || !strcmp(op, "--")) {
        LV lv;
        if (!lvalue(n->kids[0], &lv)) return 0;
        double old = lv.slot[0];
        store_slot(&lv, old + (op[0] == '+' ? 1 : -1));
        return old;
      }
      return 0;
    }

    case N_BIN: {
      const char *op = n->sval;
      if (!strcmp(op, "&&")) return (eval(n->kids[0]) != 0 && eval(n->kids[1]) != 0) ? 1 : 0;
      if (!strcmp(op, "||")) return (eval(n->kids[0]) != 0 || eval(n->kids[1]) != 0) ? 1 : 0;
      double a = eval(n->kids[0]), b = eval(n->kids[1]);
      switch (op[0]) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/':
          if (b == 0) { rt_error(n->line, "Division by zero at run time", "রানটাইমে শূন্য দিয়ে ভাগ"); return 0; }
          return (n->etype == T_INT) ? (double)((long)a / (long)b) : a / b;
        case '%':
          if ((long)b == 0) { rt_error(n->line, "Modulo by zero at run time", "রানটাইমে শূন্য দিয়ে ভাগশেষ"); return 0; }
          return (double)((long)a % (long)b);
        case '<': return op[1] == '=' ? (a <= b) : (a < b);
        case '>': return op[1] == '=' ? (a >= b) : (a > b);
        case '=': return a == b;
        case '!': return a != b;
      }
      return 0;
    }

    case N_ASSIGN: {
      Node *lhs = n->kids[0];
      LV lv;
      if (!lvalue(lhs, &lv)) return 0;
      /* whole struct assignment copies every slot */
      if (lv.type == T_STRUCT && !lv.ptr) {
        LV rv;
        if (!lvalue(n->kids[1], &rv)) return 0;
        int slots = type_slots(T_STRUCT, lv.sid, 0);
        memmove(lv.slot, rv.slot, (size_t)slots * sizeof(double));
        return lv.slot[0];
      }
      double val = eval(n->kids[1]);
      if (lv.ptr) { lv.slot[0] = val; return val; }
      store_slot(&lv, val);
      return lv.slot[0];
    }

    case N_CALL: {
      if (!strcmp(n->sval, "printf") || !strcmp(n->sval, "দেখাও") || !strcmp(n->sval, "লেখো")) { do_printf(n); return 0; }
      if (!strcmp(n->sval, "scanf")  || !strcmp(n->sval, "নাও") || !strcmp(n->sval, "পড়ো")) { do_scanf(n);  return 0; }
      return strfun_dispatch(n);
    }
    default: return 0;
  }
}

/* ---------------- statements ---------------- */
static void declare(Node *n) {
  int size = n->arrsize;
  if (n->is_arr && n->arrsize == 0 && n->kids[0] && n->kids[0]->kind == N_STR)
    size = (int)strlen(n->kids[0]->sval) + 1;
  if (n->is_arr && n->arrsize < 0) {
    if (!n->kids[1]) {
      rt_error(n->line, "Variable-length array has no size",
                       "পরিবর্তনশীল আকারের অ্যারেতে size দেওয়া হয়নি");
      return;
    }
    size = (int)eval(n->kids[1]);
    if (size <= 0) {
      rt_error(n->line, "Array size must be a positive integer",
                       "অ্যারের size ধনাত্মক integer হতে হবে");
      return;
    }
  }
  Var *v = make_var(n->sval, n->dtype, n->sid, n->ptr, n->is_arr, size);
  if (v && n->kids[0]) {
    if (n->kids[0]->kind == N_STR && n->dtype == T_CHAR && n->is_arr) {
      LV lv = { var_base(v), T_CHAR, -1, 0, 1, v->size, 1 };
      write_cstr(&lv, n->kids[0]->sval);
      return;
    }
    double val = eval(n->kids[0]);
    var_base(v)[0] = (n->dtype == T_FLOAT || n->ptr) ? val : (double)(long)val;
  }
}

static void exec(Node *n) {
  for (; n && !g_halt && g_sig == SIG_NONE; n = n->next) {
    if (++g_steps > STEP_LIMIT) {
      rt_error(n->line, "Execution limit reached (possible infinite loop)",
                        "নির্বাহের সীমা অতিক্রম (সম্ভবত অসীম লুপ)");
      return;
    }
    switch (n->kind) {
      case N_VARDECL: declare(n); break;
      case N_EXPRSTMT: eval(n->kids[0]); break;
      case N_BLOCK: {
        int mark = g_frames[g_fp].n;
        exec(n->kids[0]);
        frame_trunc(g_fp, mark);
        break;
      }
      case N_IF:
        if (eval(n->kids[0]) != 0) exec(n->kids[1]);
        else if (n->kids[2])       exec(n->kids[2]);
        break;
      case N_WHILE:
        while (!g_halt && eval(n->kids[0]) != 0) {
          exec(n->kids[1]);
          if (g_sig == SIG_BREAK) { g_sig = SIG_NONE; break; }
          if (g_sig == SIG_CONT)  g_sig = SIG_NONE;
          if (g_sig == SIG_RET)   return;
        }
        break;
      case N_FOR: {
        int mark = g_frames[g_fp].n;
        if (n->kids[0]) {
          if (n->kids[0]->kind == N_VARDECL) {
            for (Node *d = n->kids[0]; d; d = d->next) declare(d);
          } else eval(n->kids[0]);
        }
        while (!g_halt) {
          if (n->kids[1] && eval(n->kids[1]) == 0) break;
          exec(n->kids[3]);
          if (g_sig == SIG_BREAK) { g_sig = SIG_NONE; break; }
          if (g_sig == SIG_CONT)  g_sig = SIG_NONE;
          if (g_sig == SIG_RET)   { frame_trunc(g_fp, mark); return; }
          if (n->kids[2]) eval(n->kids[2]);
        }
        frame_trunc(g_fp, mark);
        break;
      }
      case N_RETURN:
        g_retval = n->kids[0] ? eval(n->kids[0]) : 0;
        g_sig = SIG_RET;
        return;
      case N_BREAK:    g_sig = SIG_BREAK; return;
      case N_CONTINUE: g_sig = SIG_CONT;  return;
      default: break;
    }
  }
}

/* returns the exit status of main() */
int interp_run(Node *root, const char *stdin_text, Buf *out) {
  g_program = root;
  OUT = out;
  IN = stdin_text ? stdin_text : "";
  IN_POS = 0;
  g_fp = 0;
  g_base = 0;
  g_steps = 0;
  g_halt = 0;
  g_nptrs = 0;
  g_sig = SIG_NONE;
  g_frames[0].n = 0;

  for (Node *e = root->kids[0]; e; e = e->next)
    if (e->kind == N_VARDECL) declare(e);

  Node *m = find_func("main");
  if (!m) m = find_func("প্রধান");
  if (!m) {
    rt_error(1, "No 'main' function to execute", "চালানোর জন্য 'main' ফাংশন নেই");
    return -1;
  }
  g_fp = 1;
  g_base = 1;
  g_frames[1].n = 0;
  g_retval = 0;
  exec(m->kids[1]->kids[0]);
  return (int)g_retval;
}
