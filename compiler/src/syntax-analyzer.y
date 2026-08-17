%{
/* ============================================================
 *  syntax-analyzer.y  —  PHASE 2 : Syntax Analysis  (bison, LALR(1))
 *  Builds the abstract syntax tree consumed by phases 3-6.
 * ============================================================ */
#include <string.h>
#include "ast.h"
#include "token-table.h"

int  yylex(void);
extern int yylineno;
extern int yylloc_line, yylloc_col;
extern int yyprev_line, yyprev_col;
static int g_err_line = -1, g_err_col = -1;
static int g_reused = 0;   /* the offending lookahead was already the cause of
                              the previous error (reused by recovery) */
static int g_report_lines[32];   /* lines that already emitted a syntax error —
                                    recovery often re-blames the same line */
static int g_report_count = 0;
void yyerror(const char *s);

/* bracket stack / token classification shared with the lexer */
extern char g_open_stack[];
extern int  g_open_sp;
extern int  g_open_line[];
extern int  g_last_bracket, g_last_matched;
extern char g_top_before;
extern int  g_prev_class;
enum { TK_EXPR_END = 1, TK_STMT_KW = 2, TK_NEEDS_EXPR = 3 };

/* Guess which token is missing when bison's expected-token list is empty
   (LALR default reductions hide it).  Uses the lexer's bracket stack and the
   classification of the previous token, so "return 0 }" (a dropped ';') is
   reported as missing ';' instead of blaming the '}'. */
static const char *missing_hint(const char *unexp) {
  if (!unexp || !unexp[0]) return NULL;
  char uchar = 0;
  if (unexp[0] == '\'' && unexp[2] == '\'') uchar = unexp[1];

  /* 1) end of file: close whatever is still open (innermost first) */
  if (strcmp(unexp, "end of file") == 0) {
    if (g_open_sp > 0)
      switch (g_open_stack[g_open_sp - 1]) {
        case '(': return "')'";
        case '[': return "']'";
        case '{': return "'}'";
      }
    return NULL;
  }

  /* 2) the offending token is itself a bracket */
  if (g_last_bracket && g_last_bracket == uchar) {
    if (uchar == ')' || uchar == '}' || uchar == ']') {
      if (!g_last_matched) {
        /* a closer that does not match the bracket that is open */
        if (g_top_before == '(') return "')'";
        if (g_top_before == '[') return "']'";
        if (g_top_before == '{' &&
            (g_prev_class == TK_EXPR_END || g_prev_class == TK_STMT_KW))
          return "'}'";   /* e.g. "return 0 )" — meant to close the block */
        return NULL;      /* stray extra / mis-placed closer */
      }
      /* a legit closer — the statement before it was never finished */
      if (g_prev_class == TK_EXPR_END || g_prev_class == TK_STMT_KW) return "';'";
      if (g_prev_class == TK_NEEDS_EXPR) return "an expression";
      return NULL;
    }
    /* an opener placed while a '(' was still open (e.g. "if (a {") */
    if (g_top_before == '(') return "')'";
    if (g_prev_class == TK_EXPR_END || g_prev_class == TK_STMT_KW) return "';'";
    if (g_prev_class == TK_NEEDS_EXPR) return "an expression";
    return NULL;
  }

  /* 3) a '(' or '[' is still open in the text (unfinished call / condition /
        array index) — the innermost one tells us what was dropped */
  if (g_open_sp > 0) {
    char top = g_open_stack[g_open_sp - 1];
    if (top == '(') return "')'";
    if (top == '[') return "']'";
  }

  /* 4) the previous token ended an expression -> a ';' was dropped */
  if (g_prev_class == TK_EXPR_END || g_prev_class == TK_STMT_KW) return "';'";
  if (g_prev_class == TK_NEEDS_EXPR) return "an expression";
  return NULL;
}

static const char *missing_bn(const char *m) {
  if (!m) return "";
  if (strcmp(m, "an expression") == 0) return "একটি এক্সপ্রেশন";
  return m;
}

Node *g_ast = NULL;

/* copy the type carried by a type specifier onto a declarator */
static void apply_type(Node *list, Node *ts) {
  for (Node *p = list; p; p = p->next) {
    p->dtype = ts->dtype;
    p->sid   = ts->sid;
    if (ts->sval && *ts->sval) p->tname = strdup(ts->sval);
  }
}

/* copy a sub-string up to the first ',' or the first " or " (bison separates
   expected tokens with " or "), or up to a newline, and trim trailing space */
static void take_until_comma(const char *src, char *dst, size_t n) {
  size_t i = 0;
  while (src && src[i] && i + 1 < n) {
    if (src[i] == '\n' || src[i] == ',') break;
    if (src[i] == ' ' && src[i + 1] == 'o' && src[i + 2] == 'r' && src[i + 3] == ' ') break;
    dst[i] = src[i];
    i++;
  }
  dst[i] = '\0';
  while (i > 0 && (dst[i - 1] == ' ')) dst[--i] = '\0';
}
%}

%locations
%define parse.error detailed

%union {
  long          ival;
  double        fval;
  char         *sval;
  struct Node  *node;
  int           itype;
}

%token KW_INT "keyword 'int'" KW_FLOAT "keyword 'float'" KW_CHAR "keyword 'char'" KW_VOID "keyword 'void'" KW_STRUCT "keyword 'struct'"
%token KW_IF "keyword 'if'" KW_ELSE "keyword 'else'" KW_WHILE "keyword 'while'" KW_FOR "keyword 'for'" KW_RETURN "keyword 'return'" KW_BREAK "keyword 'break'" KW_CONTINUE "keyword 'continue'"
%token <sval> IDENT "identifier" STRING_LIT "string literal"
%token <ival> INT_LIT "integer literal" CHAR_LIT "character literal"
%token <fval> FLOAT_LIT "floating-point number"
%token EQ "==" NE "!=" LE "<=" GE ">=" AND "&&" OR "||" INC "++" DEC "--" ARROW "->"
%token KW_SIZEOF "keyword 'sizeof'"

%type <node> program ext_list ext_decl func_def param_list param
%type <node> block stmt_list stmt var_decl init_list init_decl struct_def
%type <node> field_list field type_spec
%type <node> expr expr_opt arg_list primary postfix unary
%type <itype> ptr_opt

%right '='
%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%right '!' UMINUS
%left '.' ARROW '[' 
%nonassoc NO_ELSE
%nonassoc KW_ELSE

%start program
%%

program
  : ext_list                       { g_ast = nd(N_PROGRAM, 1, 1); g_ast->kids[0] = $1; $$ = g_ast; }
  ;

ext_list
  : ext_decl                       { $$ = $1; }
  | ext_list ext_decl              { $$ = nd_append($1, $2); }
  ;

ext_decl
  : func_def                       { $$ = $1; }
  | var_decl ';'                   { $$ = $1; }
  | struct_def ';'                 { $$ = $1; }
  | error                          { /* skip a bad top-level declaration */
                                     if (yychar == YYEOF) { yyclearin; YYABORT; }
                                     if (g_reused) yyclearin;
                                     yyerrok;
                                     $$ = nd(N_EMPTY, @$.first_line, @$.first_column); }
  ;

struct_def
  : KW_STRUCT IDENT '{' field_list '}'
      { $$ = nd_str(N_STRUCTDEF, @$.first_line, @$.first_column, $2); $$->kids[0] = $4; }
  ;

field_list
  : field                          { $$ = $1; }
  | field_list field               { $$ = nd_append($1, $2); }
  ;

field
  : type_spec init_list ';'
      { apply_type($2, $1);
        for (Node *p = $2; p; p = p->next) p->kind = N_FIELD;
        $$ = $2; }
  ;

type_spec
  : KW_INT                         { $$ = nd(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_INT; }
  | KW_FLOAT                       { $$ = nd(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_FLOAT; }
  | KW_CHAR                        { $$ = nd(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_CHAR; }
  | KW_VOID                        { $$ = nd(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_VOID; }
  | KW_STRUCT IDENT                { $$ = nd_str(N_EMPTY, @$.first_line, @$.first_column, $2); $$->dtype = T_STRUCT; }
  ;

ptr_opt
  : /* empty */                    { $$ = 0; }
  | '*'                            { $$ = 1; }
  ;

func_def
  : type_spec ptr_opt IDENT '(' param_list ')' block
      { $$ = nd_str(N_FUNC, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype;
        $$->ptr = $2;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval);
        $$->kids[0] = $5; $$->kids[1] = $7; }
  ;

param_list
  : /* empty */                    { $$ = NULL; }
  | KW_VOID                        { $$ = NULL; }
  | param                          { $$ = $1; }
  | param_list ',' param           { $$ = nd_append($1, $3); }
  ;

param
  : type_spec ptr_opt IDENT
      { $$ = nd_str(N_PARAM, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype; $$->ptr = $2;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval); }
  | type_spec ptr_opt IDENT '[' ']'
      { $$ = nd_str(N_PARAM, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype; $$->ptr = 1;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval); }
  ;

block
  : '{' stmt_list '}'              { $$ = nd(N_BLOCK, @$.first_line, @$.first_column); $$->kids[0] = $2; }
  | '{' '}'                        { $$ = nd(N_BLOCK, @$.first_line, @$.first_column); }
  ;

stmt_list
  : stmt                           { $$ = $1; }
  | stmt_list stmt                 { $$ = nd_append($1, $2); }
  ;

var_decl
  : type_spec init_list            { apply_type($2, $1); $$ = $2; }
  ;

init_list
  : init_decl                      { $$ = $1; }
  | init_list ',' init_decl        { $$ = nd_append($1, $3); }
  ;

init_decl
  : ptr_opt IDENT                  { $$ = nd_str(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1; }
  | ptr_opt IDENT '=' expr         { $$ = nd_str(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1;
                                     $$->kids[0] = $4; }
  | ptr_opt IDENT '[' expr ']'     { $$ = nd_str(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1;
                                     $$->is_arr = 1;
                                     if ($4->kind == N_NUM) { $$->arrsize = (int)$4->ival; }
                                     else { $$->arrsize = -1; $$->kids[1] = $4; } }
  | ptr_opt IDENT '[' ']' '=' expr { $$ = nd_str(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1;
                                     $$->is_arr = 1; $$->arrsize = 0; $$->kids[0] = $6; }
  ;

stmt
  : var_decl ';'                   { $$ = $1; }
  | expr ';'                       { $$ = nd(N_EXPRSTMT, @$.first_line, @$.first_column); $$->kids[0] = $1; }
  | ';'                            { $$ = nd(N_EMPTY, @$.first_line, @$.first_column); }
  | block                          { $$ = $1; }
  | KW_IF '(' expr ')' stmt %prec NO_ELSE
                                   { $$ = nd(N_IF, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5; }
  | KW_IF '(' expr ')' stmt KW_ELSE stmt
                                   { $$ = nd(N_IF, @$.first_line, @$.first_column); $$->kids[0] = $3;
                                     $$->kids[1] = $5; $$->kids[2] = $7; }
  | KW_WHILE '(' expr ')' stmt     { $$ = nd(N_WHILE, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5; }
  | KW_FOR '(' var_decl ';' expr_opt ';' expr_opt ')' stmt
                                   { $$ = nd(N_FOR, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5;
                                     $$->kids[2] = $7; $$->kids[3] = $9; }
  | KW_FOR '(' expr_opt ';' expr_opt ';' expr_opt ')' stmt
                                   { $$ = nd(N_FOR, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5;
                                     $$->kids[2] = $7; $$->kids[3] = $9; }
  | KW_RETURN expr ';'             { $$ = nd(N_RETURN, @$.first_line, @$.first_column); $$->kids[0] = $2; }
  | KW_RETURN ';'                  { $$ = nd(N_RETURN, @$.first_line, @$.first_column); }
  | KW_BREAK ';'                   { $$ = nd(N_BREAK, @$.first_line, @$.first_column); }
  | KW_CONTINUE ';'                { $$ = nd(N_CONTINUE, @$.first_line, @$.first_column); }
  | error                          { /* skip a malformed statement */
                                     if (yychar == YYEOF) { yyclearin; YYABORT; }
                                     if (g_reused) yyclearin;
                                     yyerrok;
                                     $$ = nd(N_EMPTY, @$.first_line, @$.first_column); }
  ;

expr_opt
  : /* empty */                    { $$ = NULL; }
  | expr                           { $$ = $1; }
  ;

expr
  : expr '=' expr                  { $$ = nd_str(N_ASSIGN, @$.first_line, @$.first_column, "=");
                                     $$->kids[0] = $1; $$->kids[1] = $3; }
  | expr '+' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "+");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '-' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "-");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '*' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "*");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '/' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "/");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '%' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "%");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '<' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "<");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '>' expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, ">");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr LE expr                   { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "<="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr GE expr                   { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, ">="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr EQ expr                   { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "=="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr NE expr                   { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "!="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr AND expr                  { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "&&"); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr OR expr                   { $$ = nd_str(N_BIN, @$.first_line, @$.first_column, "||"); $$->kids[0]=$1; $$->kids[1]=$3; }
  | '-' expr %prec UMINUS          { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "-"); $$->kids[0] = $2; }
  | '!' expr                       { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "!"); $$->kids[0] = $2; }
  | '&' expr %prec UMINUS          { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "&"); $$->kids[0] = $2; }
  | '*' expr %prec UMINUS          { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "*"); $$->kids[0] = $2; }
  | unary                          { $$ = $1; }
  ;

unary
  : postfix                        { $$ = $1; }
  | postfix INC                    { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "++"); $$->kids[0] = $1; }
  | postfix DEC                    { $$ = nd_str(N_UN, @$.first_line, @$.first_column, "--"); $$->kids[0] = $1; }
  | KW_SIZEOF unary %prec UMINUS   { $$ = nd_str(N_SIZEOF, @$.first_line, @$.first_column, "sizeof");
                                     $$->kids[0] = $2; }
  | KW_SIZEOF '(' type_spec ptr_opt ')' %prec UMINUS
      { $$ = nd_str(N_SIZEOF, @$.first_line, @$.first_column, "sizeof");
        $$->dtype = $3->dtype;
        $$->ptr = $4;
        if ($3->dtype == T_STRUCT) $$->tname = $3->sval ? strdup($3->sval) : NULL; }
  ;

postfix
  : primary                        { $$ = $1; }
  | postfix '[' expr ']'
      { if ($1->kind == N_VAR) { $$ = nd_str(N_INDEX, @$.first_line, @$.first_column, $1->sval); $$->kids[0] = $3; }
        else { $$ = nd_str(N_INDEX, @$.first_line, @$.first_column, ""); $$->kids[0] = $3; $$->kids[1] = $1; } }
  | postfix '.' IDENT
      { $$ = nd_str(N_MEMBER, @$.first_line, @$.first_column, $3); $$->kids[0] = $1; $$->ival = 0; }
  | postfix ARROW IDENT
      { $$ = nd_str(N_MEMBER, @$.first_line, @$.first_column, $3); $$->kids[0] = $1; $$->ival = 1; }
  ;

primary
  : INT_LIT                        { $$ = nd(N_NUM, @$.first_line, @$.first_column);  $$->ival = $1; }
  | FLOAT_LIT                      { $$ = nd(N_FNUM, @$.first_line, @$.first_column); $$->fval = $1; }
  | CHAR_LIT                       { $$ = nd(N_CHAR, @$.first_line, @$.first_column); $$->ival = $1; }
  | STRING_LIT                     { $$ = nd_str(N_STR, @$.first_line, @$.first_column, $1); }
  | IDENT                          { $$ = nd_str(N_VAR, @$.first_line, @$.first_column, $1); }
  | IDENT '(' arg_list ')'         { $$ = nd_str(N_CALL, @$.first_line, @$.first_column, $1); $$->kids[0] = $3; }
  | '(' expr ')'                   { $$ = $2; }
  ;

arg_list
  : /* empty */                    { $$ = NULL; }
  | expr                           { $$ = $1; }
  | arg_list ',' expr              { $$ = nd_append($1, $3); }
  ;

%%

void yyerror(const char *s) {
  g_reused = (yylloc_line == g_err_line && yylloc_col == g_err_col);
  g_err_line = yylloc_line;
  g_err_col = yylloc_col;
  if (g_reused) return;   /* the same offending token was already reported */

  /* A dropped statement only produces one error on its line: when bison
     recovers it re-blames every leftover token of a single broken line as a
     fresh error (e.g. "return 0\n}" or a string missing its opening quote).
     Report the first error on each line and silently absorb the rest. */
  int seen_line = 0;
  for (int i = 0; i < g_report_count; i++)
    if (g_report_lines[i] == yylloc_line) { seen_line = 1; break; }
  if (seen_line) {
    /* still advance recovery state but skip emitting a duplicate message */
    return;
  }
  if (g_report_count < 32) g_report_lines[g_report_count++] = yylloc_line;
  char en[384], bn[448];
  const char *unexp = NULL, *expect = NULL;
  if (s) {
    unexp = strstr(s, "unexpected ");
    expect = strstr(s, "expecting ");
  }
  if (unexp || expect) {
    char uu[64] = "", ee[160] = "";
    if (unexp) {
      const char *p = unexp + 11;
      take_until_comma(p, uu, sizeof uu);
    }
    if (expect) take_until_comma(expect + 10, ee, sizeof ee);
    if (!ee[0] && unexp) {
      /* bison often leaves the expected-token list empty (LALR default
         reductions) — infer the missing token from the bracket stack */
      const char *hint = missing_hint(uu);
      if (hint) {
        snprintf(en, sizeof en, "Syntax error: unexpected %s — missing %s", uu, hint);
        snprintf(bn, sizeof bn, "সিনট্যাক্স ত্রুটি: %s অপ্রত্যাশিত — %s লাগবে",
                 uu, missing_bn(hint));
        /* "missing '}' / ')' / ']'" at end of file: say which line opened it */
        if (strcmp(uu, "end of file") == 0 && g_open_sp > 0) {
          int l = g_open_line[g_open_sp - 1];
          char open_ch = g_open_stack[g_open_sp - 1];
          char extra_en[160], extra_bn[160];
          snprintf(extra_en, sizeof extra_en,
                   " — the '%c' on line %d was never closed", open_ch, l);
          snprintf(extra_bn, sizeof extra_bn,
                   " — %d নং লাইনের '%c' বন্ধ করা হয়নি", l, open_ch);
          strncat(en, extra_en, sizeof en - strlen(en) - 1);
          strncat(bn, extra_bn, sizeof bn - strlen(bn) - 1);
        }
      } else {
        /* message like "syntax error, unexpected X" with no expecting list */
        snprintf(en, sizeof en, "Syntax error: unexpected %s", uu);
        snprintf(bn, sizeof bn, "সিনট্যাক্স ত্রুটি: %s অপ্রত্যাশিত", uu);
      }
    } else {
      snprintf(en, sizeof en, "Syntax error: unexpected %s — missing %s", uu, ee);
      snprintf(bn, sizeof bn, "সিনট্যাক্স ত্রুটি: %s অপ্রত্যাশিত — %s লাগবে", uu, ee);
    }
  } else {
    snprintf(en, sizeof en, "Syntax error: %s", s ? s : "");
    snprintf(bn, sizeof bn, "সিনট্যাক্স ত্রুটি: %s", s ? s : "");
  }
  diag_add("syntax", "error", yyprev_line, yyprev_col, en, bn);
}
