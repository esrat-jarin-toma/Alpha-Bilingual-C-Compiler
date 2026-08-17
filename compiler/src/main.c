/* ============================================================
 *  main.c  —  Driver
 *  Runs all six compiler phases and serialises every phase's
 *  output (plus symbol table, diagnostics and program output)
 *  as a single JSON document for the web front end.
 *
 *  Exported to WebAssembly:  bhasha_compile()  /  bhasha_free()
 *  Also builds as a native CLI:  ./bhashac file.bc < input
 * ============================================================ */
#include "ast.h"
#include "ir.h"
#include "symbol-table.h"
#include "token-table.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

extern Node *g_ast;
extern int   yyparse(void);
extern void  yy_scan_string_wrapper(const char *s);
extern void  semantic_analyse(Node *root, Buf *log);
extern int   interp_run(Node *root, const char *stdin_text, Buf *out);

/* flex entry points */
typedef struct yy_buffer_state *YY_BUFFER_STATE;
extern YY_BUFFER_STATE yy_scan_string(const char *);
extern void yy_delete_buffer(YY_BUFFER_STATE);
extern void yyrestart(FILE *);
extern int  yylineno;
extern int  yycolumn;

static void json_field(Buf *o, const char *key, const char *val, int comma) {
  buf_printf(o, "\"%s\":\"", key);
  buf_json(o, val);
  buf_puts(o, comma ? "\"," : "\"");
}

static void emit_tokens(Buf *o) {
  buf_puts(o, "\"tokens\":[");
  int first = 1;
  for (Tok *t = tok_list(); t; t = t->next) {
    if (!first) buf_putc(o, ',');
    first = 0;
    buf_puts(o, "{\"lexeme\":\"");   buf_json(o, t->lexeme);
    buf_puts(o, "\",\"kind\":\"");   buf_json(o, t->kind);
    buf_puts(o, "\",\"note\":\"");   buf_json(o, t->note);
    buf_printf(o, "\",\"line\":%d,\"col\":%d}", t->line, t->col);
  }
  buf_puts(o, "],");
}

static void emit_symbols(Buf *o) {
  buf_puts(o, "\"symbols\":[");
  int first = 1;
  for (Sym *s = st_all(); s; s = s->hnext) {
    if (!first) buf_putc(o, ',');
    first = 0;
    buf_puts(o, "{\"name\":\"");        buf_json(o, s->name);
    buf_puts(o, "\",\"type\":\"");      buf_json(o, type_name(s->type));
    buf_puts(o, "\",\"kind\":\"");
    buf_json(o, s->is_func ? "function" : s->is_arr ? "array" : "variable");
    buf_puts(o, "\",\"scope\":\"");     buf_json(o, s->scope_name);
    buf_printf(o, "\",\"line\":%d,\"size\":%d,\"offset\":%d}",
               s->line, s->is_arr ? s->arrsize : 1, s->offset);
  }
  buf_puts(o, "],");
}

static void emit_diags(Buf *o) {
  buf_puts(o, "\"diagnostics\":[");
  int first = 1;
  for (Diag *d = diag_list(); d; d = d->next) {
    if (!first) buf_putc(o, ',');
    first = 0;
    buf_puts(o, "{\"phase\":\"");   buf_json(o, d->phase);
    buf_puts(o, "\",\"level\":\""); buf_json(o, d->level);
    buf_puts(o, "\",\"en\":\"");    buf_json(o, d->msg_en);
    buf_puts(o, "\",\"bn\":\"");    buf_json(o, d->msg_bn);
    buf_printf(o, "\",\"line\":%d,\"col\":%d}", d->line, d->col);
  }
  buf_puts(o, "],");
}

static void emit_keywords(Buf *o) {
  int n;
  const Keyword *k = kw_table(&n);
  buf_puts(o, "\"keywords\":[");
  for (int i = 0; i < n; i++) {
    if (i) buf_putc(o, ',');
    buf_puts(o, "{\"word\":\"");      buf_json(o, k[i].word);
    buf_puts(o, "\",\"english\":\""); buf_json(o, k[i].english);
    buf_puts(o, "\"}");
  }
  buf_puts(o, "],");
}

EXPORT char *bhasha_compile(const char *source, const char *stdin_text) {
  Buf out, tree, sem, semtree, tac, otac, opt, asmb, prog;
  buf_init(&out); buf_init(&tree); buf_init(&sem); buf_init(&semtree);
  buf_init(&tac); buf_init(&otac); buf_init(&opt);
  buf_init(&asmb); buf_init(&prog);

  diag_reset();
  tok_reset();
  st_reset();
  sdef_reset();
  g_ast = NULL;
  yylineno = 1;
  yycolumn = 1;

  /* ---- PHASE 1 + 2 : lexical & syntax ---- */
  YY_BUFFER_STATE b = yy_scan_string(source ? source : "");
  int parse_rc = yyparse();
  yy_delete_buffer(b);

  int lex_errors = 0, syn_errors = 0;
  for (Diag *d = diag_list(); d; d = d->next) {
    if (!strcmp(d->level, "error") && !strcmp(d->phase, "lexical"))  lex_errors++;
    if (!strcmp(d->level, "error") && !strcmp(d->phase, "syntax"))   syn_errors++;
  }

  if (parse_rc == 0 && g_ast) ast_dump(g_ast, &tree);
  else buf_puts(&tree, "parse failed — see the Errors panel\n");

  /* ---- PHASE 3 : semantic ---- */
  int parse_clean = parse_rc == 0 && g_ast && lex_errors == 0 && syn_errors == 0;
  int sem_errors = 0;
  if (g_ast) {
    semantic_analyse(g_ast, &sem);
    ast_dump(g_ast, &semtree);   /* same tree, now annotated with types */
    for (Diag *d = diag_list(); d; d = d->next)
      if (!strcmp(d->level, "error") && !strcmp(d->phase, "semantic")) sem_errors++;
  } else {
    buf_puts(&sem, "skipped — the program did not parse\n");
    buf_puts(&semtree, "skipped — the program did not parse\n");
  }

  int ok = (parse_clean && sem_errors == 0);

  /* ---- PHASE 4/5/6 : ICG, optimisation, target code ---- */
  IR ir, oir;
  ir_init(&ir);
  memset(&oir, 0, sizeof oir);
  if (ok) {
    icg_generate(g_ast, &ir);
    ir_print(&ir, &tac);
    optimize(&ir, &oir, &opt);
    ir_print(&oir, &otac);
    codegen(&oir, &asmb);
  } else {
    buf_puts(&tac,  "skipped — fix the errors above first\n");
    buf_puts(&opt,  "skipped — fix the errors above first\n");
    buf_puts(&otac, "skipped — fix the errors above first\n");
    buf_puts(&asmb, "skipped — fix the errors above first\n");
  }

  /* ---- execution ---- */
  int exit_code = -1;
  if (ok) exit_code = interp_run(g_ast, stdin_text ? stdin_text : "", &prog);

  /* ---- JSON ---- */
  buf_puts(&out, "{");
  buf_printf(&out, "\"ok\":%s,", ok ? "true" : "false");
  buf_printf(&out, "\"exitCode\":%d,", exit_code);
  buf_printf(&out, "\"tokenCount\":%d,", tok_count());
  buf_printf(&out, "\"irCount\":%d,", ir.n);
  int live = 0;
  for (int i = 0; i < oir.n; i++) if (!oir.q[i].dead) live++;
  buf_printf(&out, "\"irOptimizedCount\":%d,", live);
  buf_printf(&out, "\"registersUsed\":%d,", ok ? g_regs_used : 0);
  buf_printf(&out, "\"spillCount\":%d,", ok ? g_spills : 0);
  emit_tokens(&out);
  emit_symbols(&out);
  emit_diags(&out);
  emit_keywords(&out);
  json_field(&out, "parseTree", tree.data, 1);
  json_field(&out, "semantic",  sem.data, 1);
  json_field(&out, "semanticTree", semtree.data, 1);
  json_field(&out, "ir",        tac.data, 1);
  json_field(&out, "optimizeReport", opt.data, 1);
  json_field(&out, "irOptimized", otac.data, 1);
  json_field(&out, "assembly",  asmb.data, 1);
  json_field(&out, "output",    prog.data, 0);
  buf_puts(&out, "}");

  char *result = strdup(out.data);
  buf_free(&out); buf_free(&tree); buf_free(&sem); buf_free(&semtree); buf_free(&tac);
  buf_free(&otac); buf_free(&opt); buf_free(&asmb); buf_free(&prog);
  free(ir.q);
  free(oir.q);
  return result;
}

EXPORT void bhasha_free(char *p) { free(p); }

#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: bhashac <source.bc>\n"); return 1; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) { perror(argv[1]); return 1; }
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *src = (char *)malloc(n + 1);
  size_t rd = fread(src, 1, n, f);
  src[rd] = '\0';
  fclose(f);

  char in[65536];
  size_t got = fread(in, 1, sizeof in - 1, stdin);
  in[got] = '\0';

  char *json = bhasha_compile(src, in);
  puts(json);
  free(json);
  free(src);
  return 0;
}
#endif
