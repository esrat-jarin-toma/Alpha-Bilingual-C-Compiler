/* token-table.c : token stream + the bilingual keyword table
 *
 * Every C keyword this compiler supports has an English spelling and a
 * বাংলা spelling.  Both map to the exact same bison token, so a single
 * source file may freely mix the two languages.
 */
#include "token-table.h"
#include "parser.tab.h"

static Tok *g_head, *g_tail;
static int  g_count;

void tok_reset(void) {
  Tok *t = g_head;
  while (t) { Tok *n = t->next; free(t->lexeme); free(t->kind); free(t->note); free(t); t = n; }
  g_head = g_tail = NULL;
  g_count = 0;
}

void tok_add(const char *lexeme, const char *kind, const char *note, int line, int col) {
  Tok *t = (Tok *)calloc(1, sizeof(Tok));
  t->lexeme = strdup(lexeme ? lexeme : "");
  t->kind   = strdup(kind ? kind : "");
  t->note   = strdup(note ? note : "");
  t->line = line;
  t->col  = col;
  if (!g_head) g_head = g_tail = t;
  else { g_tail->next = t; g_tail = t; }
  g_count++;
}

Tok *tok_list(void) { return g_head; }
int  tok_count(void) { return g_count; }

static const Keyword KW[] = {
  /* types */
  { "int",        "int",      KW_INT      }, { "পূর্ণসংখ্যা",  "int",      KW_INT      },
  { "float",      "float",    KW_FLOAT    }, { "ভগ্নাংশ",      "float",    KW_FLOAT    },
  { "char",       "char",     KW_CHAR     }, { "অক্ষর",        "char",     KW_CHAR     },
  { "void",       "void",     KW_VOID     }, { "শূন্য",        "void",     KW_VOID     },
  { "struct",     "struct",   KW_STRUCT   }, { "কাঠামো",       "struct",   KW_STRUCT   },
  { "sizeof",     "sizeof",   KW_SIZEOF   }, { "আকার",         "sizeof",   KW_SIZEOF   },
  /* control flow */
  { "if",         "if",       KW_IF       }, { "যদি",          "if",       KW_IF       },
  { "else",       "else",     KW_ELSE     }, { "নাহলে",        "else",     KW_ELSE     },
  { "while",      "while",    KW_WHILE    }, { "যতক্ষণ",       "while",    KW_WHILE    },
  { "for",        "for",      KW_FOR      }, { "জন্য",         "for",      KW_FOR      },
  { "return",     "return",   KW_RETURN   }, { "ফেরত",         "return",   KW_RETURN   },
  { "break",      "break",    KW_BREAK    }, { "থামো",         "break",    KW_BREAK    },
  { "continue",   "continue", KW_CONTINUE }, { "চলো",          "continue", KW_CONTINUE },
  /* extra বাংলা synonyms — same tokens, alternative spellings */
  { "দশমিক",      "float",    KW_FLOAT    }, { "বর্ণ",         "char",     KW_CHAR     },
  { "কিছুনা",      "void",     KW_VOID     }, { "যতক্ষন",       "while",    KW_WHILE    },
  { "প্রতিবার",     "for",      KW_FOR      }, { "ফিরাও",        "return",   KW_RETURN   },
  { "ভাঙো",        "break",    KW_BREAK    }, { "এগোও",         "continue", KW_CONTINUE },
  { "অন্যথায়",     "else",     KW_ELSE     }, { "গঠন",          "struct",   KW_STRUCT   },
};

const Keyword *kw_lookup(const char *w) {
  for (size_t i = 0; i < sizeof KW / sizeof KW[0]; i++)
    if (strcmp(KW[i].word, w) == 0) return &KW[i];
  return NULL;
}

const Keyword *kw_table(int *count) {
  *count = (int)(sizeof KW / sizeof KW[0]);
  return KW;
}

/* বাংলা numerals are U+09E6..U+09EF -> UTF-8  E0 A7 A6 .. E0 A7 AF */
char *normalize_digits(const char *s) {
  size_t n = strlen(s);
  char *out = (char *)malloc(n + 1);
  size_t j = 0;
  for (size_t i = 0; i < n; ) {
    unsigned char a = (unsigned char)s[i];
    if (a == 0xE0 && i + 2 < n &&
        (unsigned char)s[i + 1] == 0xA7 &&
        (unsigned char)s[i + 2] >= 0xA6 && (unsigned char)s[i + 2] <= 0xAF) {
      out[j++] = (char)('0' + ((unsigned char)s[i + 2] - 0xA6));
      i += 3;
    } else {
      out[j++] = s[i++];
    }
  }
  out[j] = '\0';
  return out;
}
