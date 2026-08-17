%{
/* ============================================================
 *  lexical-analyzer.l  —  PHASE 1 : Lexical Analysis  (flex)
 *  Recognises English and বাংলা keywords, বাংলা identifiers and
 *  বাংলা numerals, and records every token for the UI.
 * ============================================================ */
#include "ast.h"
#include "token-table.h"
#include "parser.tab.h"

int  yycolumn = 1;
static int utf8_len(const char *s);

/* Bracket tracking for precise "missing ')'" / "missing '}'" errors.
 * g_open_stack  — every still-open bracket seen in the source text;
 * g_last_bracket — the bracket character of the current lookahead token
 *                  (0 when the lookahead is not a bracket);
 * g_last_matched — 1 when the lookahead bracket balanced the top of the stack;
 * g_top_before   — the stack top just before the lookahead bracket was read;
 * g_prev_class / g_cur_class — coarse classification of the previous and the
 *                  current token (used to spot "missing ';'" cases).        */
char g_open_stack[256];
int  g_open_sp  = 0;
int  g_open_line[256];   /* line where each still-open bracket was opened */
int  g_last_bracket  = 0;
int  g_last_matched  = 0;
char g_top_before    = 0;
int  g_cur_class = 0;
int  g_prev_class = 0;

enum { TK_NONE = 0, TK_EXPR_END = 1, TK_STMT_KW = 2, TK_NEEDS_EXPR = 3, TK_OTHER = 4 };

static int text_class(const char *text);

static void note_bracket(char c) {
  g_last_bracket = c;
  g_top_before   = g_open_sp ? g_open_stack[g_open_sp - 1] : 0;
  if (c == '(' || c == '{' || c == '[') {
    if (g_open_sp < 255) { g_open_line[g_open_sp] = yylineno; g_open_stack[g_open_sp++] = c; }
    g_last_matched = 1;
  } else {
    char want = (c == ')') ? '(' : (c == ']') ? '[' : '{';
    if (g_top_before == want) { g_open_sp--; g_last_matched = 1; }
    else                      { g_last_matched = 0; }
  }
}

/* yylloc  = location of the token just lexed (the parser's lookahead);
 * yyprev  = location of the previous token (the last token the parser
 *           consumed) — that is the line a missing ';' or '(' really sits on. */
#define TRACK() do { yyprev_line = yylloc_line; yyprev_col = yylloc_col; \
                     yylloc_line = yylineno; yylloc_col = yycolumn; \
                     yycolumn += utf8_len(yytext); \
                     g_prev_class = g_cur_class; \
                     g_cur_class = text_class(yytext); \
                     g_last_bracket = 0; g_last_matched = 0; g_top_before = 0; \
                   } while (0)

int yylloc_line = 1, yylloc_col = 1;
int yyprev_line = 1, yyprev_col = 1;

/* classify a token by its text — used to guess whether a ";" is missing */
static int text_class(const char *text) {
  if (!text || !text[0]) return TK_OTHER;
  const Keyword *k = kw_lookup(text);
  if (k) {
    if (k->token == KW_RETURN || k->token == KW_BREAK || k->token == KW_CONTINUE)
      return TK_STMT_KW;
    return TK_OTHER;
  }
  unsigned char c = (unsigned char)text[0];
  if (c == '"' || c == '\'') return TK_EXPR_END;      /* string / char literal */
  if (c >= '0' && c <= '9')   return TK_EXPR_END;      /* number                */
  if (c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
    return TK_EXPR_END;                                /* identifier            */
  if (c >= 0x80) {                                     /* UTF-8                 */
    if (text[0] == '\xE2' && text[1] == '\x80' &&
        (text[2] == '\x9C' || text[2] == '\x98'))      /* smart quotes          */
      return TK_EXPR_END;
    if (text[0] == '\xE0' && (unsigned char)text[1] >= 0xA6 &&
        (unsigned char)text[1] <= 0xA7)                /* বাংলা digits/letters  */
      return TK_EXPR_END;
    return TK_OTHER;
  }
  switch (c) {
    case ')': case ']': return TK_EXPR_END;
    case ';': case '{': case '}': case '.': return TK_OTHER;
    case '+': case '-':
      return (text[1] == '+' || text[1] == '-') ? TK_EXPR_END : TK_NEEDS_EXPR;
    default:
      return TK_NEEDS_EXPR;   /* = ( < > * / % ! & , [ etc. */
  }
}

/* decode C escape sequences inside a string literal (n, t, r, 0, \\, ", ')
 * so the value stored in the AST is the real character — e.g. "\n" becomes a
 * single newline instead of the two characters '\' and 'n'.  Anything that is
 * not a recognised escape is kept verbatim. */
static char *unescape_str(const char *inner, size_t len) {
  char *out = (char *)malloc(len + 1);
  size_t j = 0;
  for (size_t i = 0; i < len; i++) {
    if (inner[i] == '\\' && i + 1 < len) {
      switch (inner[i + 1]) {
        case 'n': out[j++] = '\n'; i++; break;
        case 't': out[j++] = '\t'; i++; break;
        case 'r': out[j++] = '\r'; i++; break;
        case '0': out[j++] = '\0'; i++; break;
        case '\\': out[j++] = '\\'; i++; break;
        case '"': out[j++] = '"'; i++; break;
        case '\'': out[j++] = '\''; i++; break;
        default: out[j++] = inner[i]; break;
      }
    } else {
      out[j++] = inner[i];
    }
  }
  out[j] = '\0';
  return out;
}

#define YY_USER_ACTION  yylloc.first_line = yylloc.last_line = yylineno; \
                        yylloc.first_column = yylloc.last_column = yycolumn;
%}

%option noyywrap
%option yylineno
%option nounput noinput

BN      \xE0[\xA6-\xA7][\x80-\xBF]
BNDIG   \xE0\xA7[\xA6-\xAF]
DIG     ([0-9]|{BNDIG})
LETTER  ([A-Za-z_]|{BN})
ID      {LETTER}({LETTER}|{DIG})*

%%

[ \t\r]+            { yycolumn += yyleng; }
\n                  { yycolumn = 1; }
"//"[^\n]*          { /* line comment */ }
"/*"([^*]|\*+[^*/])*\*+"/"  { for (int i = 0; i < yyleng; i++) if (yytext[i]=='\n') yycolumn = 1; }

{DIG}+"."{DIG}+     { TRACK(); char *d = normalize_digits(yytext);
                      tok_add(yytext, "FLOAT_LITERAL", "", yylloc_line, yylloc_col);
                      yylval.fval = atof(d); free(d); return FLOAT_LIT; }

{DIG}+              { TRACK(); char *d = normalize_digits(yytext);
                      tok_add(yytext, "INT_LITERAL", "", yylloc_line, yylloc_col);
                      yylval.ival = atol(d); free(d); return INT_LIT; }

\"([^"\\\n]|\\.)*\" { TRACK();
                      tok_add(yytext, "STRING_LITERAL", "", yylloc_line, yylloc_col);
                      size_t len = (size_t)yyleng - 2;
                      yylval.sval = unescape_str(yytext + 1, len); return STRING_LIT; }

\xEF\xBB\xBF        { /* UTF-8 BOM (EF BB BF) at the start of a file is skipped */ }

\xE2\x80\x9C([^"\\\n]|\\.)*\xE2\x80\x9D { TRACK();
                      tok_add(yytext, "STRING_LITERAL", "", yylloc_line, yylloc_col);
                      size_t clen = (size_t)yyleng - 6;
                      yylval.sval = unescape_str(yytext + 3, clen); return STRING_LIT; }

'([^'\\\n]|\\.)'    { TRACK();
                      tok_add(yytext, "CHAR_LITERAL", "", yylloc_line, yylloc_col);
                      char c = yytext[1];
                      if (c == '\\') {
                        switch (yytext[2]) {
                          case 'n': c = '\n'; break; case 't': c = '\t'; break;
                          case '0': c = '\0'; break; default: c = yytext[2];
                        }
                      }
                      yylval.ival = (long)c; return CHAR_LIT; }

\xE2\x80\x98([^'\\\n]|\\.)\xE2\x80\x99 { TRACK();
                      tok_add(yytext, "CHAR_LITERAL", "", yylloc_line, yylloc_col);
                      char c = yytext[3];
                      if (c == '\\') {
                        switch (yytext[4]) {
                          case 'n': c = '\n'; break; case 't': c = '\t'; break;
                          case '0': c = '\0'; break; default: c = yytext[4];
                        }
                      }
                      yylval.ival = (long)c; return CHAR_LIT; }

{ID}                { TRACK();
                      const Keyword *k = kw_lookup(yytext);
                      if (k) {
                        int bn = strcmp(k->word, k->english) != 0;
                        tok_add(yytext, "KEYWORD", bn ? k->english : "",
                                yylloc_line, yylloc_col);
                        yylval.sval = strdup(k->english);
                        return k->token;
                      }
                      tok_add(yytext, "IDENTIFIER", "", yylloc_line, yylloc_col);
                      yylval.sval = strdup(yytext);
                      return IDENT; }

"->"                { TRACK(); tok_add(yytext,"OPERATOR","member of pointer",yylloc_line,yylloc_col); return ARROW; }
"=="                { TRACK(); tok_add(yytext,"OPERATOR","equality",yylloc_line,yylloc_col); return EQ; }
"!="                { TRACK(); tok_add(yytext,"OPERATOR","inequality",yylloc_line,yylloc_col); return NE; }
"<="                { TRACK(); tok_add(yytext,"OPERATOR","relational",yylloc_line,yylloc_col); return LE; }
">="                { TRACK(); tok_add(yytext,"OPERATOR","relational",yylloc_line,yylloc_col); return GE; }
"&&"                { TRACK(); tok_add(yytext,"OPERATOR","logical and",yylloc_line,yylloc_col); return AND; }
"||"                { TRACK(); tok_add(yytext,"OPERATOR","logical or",yylloc_line,yylloc_col); return OR; }
"++"                { TRACK(); tok_add(yytext,"OPERATOR","increment",yylloc_line,yylloc_col); return INC; }
"--"                { TRACK(); tok_add(yytext,"OPERATOR","decrement",yylloc_line,yylloc_col); return DEC; }

[-+*/%<>=!&(){}\[\];,.] { TRACK();
                      if (strchr("(){}[]", yytext[0])) note_bracket(yytext[0]);
                      tok_add(yytext,
                              strchr("(){}[];,.", yytext[0]) ? "PUNCTUATOR" : "OPERATOR",
                              "", yylloc_line, yylloc_col);
                      return yytext[0]; }

#[^\n]*             { /* preprocessor directives are accepted and ignored */
                      tok_add(yytext, "DIRECTIVE", "ignored", yylineno, yycolumn); }

.                   { TRACK();
                      char en[128], bn[160];
                      snprintf(en, sizeof en, "Illegal character '%s'", yytext);
                      snprintf(bn, sizeof bn, "অবৈধ অক্ষর '%s'", yytext);
                      diag_add("lexical", "error", yylloc_line, yylloc_col, en, bn);
                      tok_add(yytext, "UNKNOWN", "illegal", yylloc_line, yylloc_col); }

%%

/* count UTF-8 characters (not bytes) so বাংলা columns stay meaningful */
static int utf8_len(const char *s) {
  int n = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++)
    if ((*p & 0xC0) != 0x80) n++;
  return n;
}
