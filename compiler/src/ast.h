/* ast.h : abstract syntax tree shared by every phase */
#ifndef BHASHAC_AST_H
#define BHASHAC_AST_H

#include "common-utils.h"

typedef enum {
  N_PROGRAM, N_FUNC, N_PARAM, N_BLOCK, N_VARDECL,
  N_IF, N_WHILE, N_FOR, N_RETURN, N_BREAK, N_CONTINUE,
  N_EXPRSTMT, N_EMPTY,
  N_ASSIGN, N_BIN, N_UN, N_NUM, N_FNUM, N_CHAR, N_STR,
  N_VAR, N_CALL, N_INDEX, N_SIZEOF,
  N_STRUCTDEF, N_FIELD, N_MEMBER
} NodeKind;

typedef struct Node {
  NodeKind      kind;
  int           line;
  int           col;
  char         *sval;    /* identifier / operator / literal text  */
  char         *tname;   /* struct tag when dtype == T_STRUCT     */
  long          ival;
  double        fval;
  int           dtype;   /* declared type                         */
  int           etype;   /* type inferred by the semantic phase   */
  int           sid;     /* struct id (see below), -1 when none   */
  int           ptr;     /* pointer depth (0 or 1)                */
  int           arrsize; /* >0 when the declaration is an array   */
  int           is_arr;
  struct Node  *kids[4];
  struct Node  *next;    /* sibling in a statement / argument list*/
} Node;

Node *nd(NodeKind k, int line, int col);
Node *nd_str(NodeKind k, int line, int col, const char *s);
Node *nd_append(Node *list, Node *item);
const char *node_label(Node *n);

/* phase 2 output: pretty parse tree */
void ast_dump(Node *root, Buf *out);

/* ---------- struct type registry (shared by phases 3 and the runtime) ----- */
typedef struct Field {
  char  *name;
  int    type;      /* T_INT / T_FLOAT / T_CHAR / T_STRUCT */
  int    sid;       /* nested struct id, -1 when none      */
  int    ptr;
  int    is_arr, arrsize;
  int    offset;    /* slot offset inside the struct       */
  int    slots;     /* slots occupied by this field        */
  struct Field *next;
} Field;

typedef struct {
  char  *tag;
  Field *fields;
  int    slots;
  int    line;
} StructDef;

void        sdef_reset(void);
int         sdef_add(const char *tag, int line);   /* -1 when already defined */
int         sdef_find(const char *tag);
StructDef  *sdef_get(int id);
int         sdef_count(void);
Field      *sdef_field(int id, const char *name);
void        sdef_add_field(int id, const char *name, int type, int sid,
                           int ptr, int is_arr, int arrsize);
int         type_slots(int type, int sid, int ptr);

#endif
