/* ast.c : node constructors + parse-tree pretty printer (Phase 2 output) */
#include "ast.h"

Node *nd(NodeKind k, int line, int col) {
  Node *n = (Node *)calloc(1, sizeof(Node));
  n->kind = k;
  n->line = line;
  n->col = col;
  n->sid = -1;
  return n;
}

Node *nd_str(NodeKind k, int line, int col, const char *s) {
  Node *n = nd(k, line, col);
  n->sval = strdup(s ? s : "");
  return n;
}

Node *nd_append(Node *list, Node *item) {
  if (!list) return item;
  if (!item) return list;
  Node *p = list;
  while (p->next) p = p->next;
  p->next = item;
  return list;
}

const char *node_label(Node *n) {
  switch (n->kind) {
    case N_PROGRAM:  return "TranslationUnit";
    case N_FUNC:     return "FunctionDef";
    case N_PARAM:    return "Param";
    case N_BLOCK:    return "CompoundStmt";
    case N_VARDECL:  return "VarDecl";
    case N_IF:       return "IfStmt";
    case N_WHILE:    return "WhileStmt";
    case N_FOR:      return "ForStmt";
    case N_RETURN:   return "ReturnStmt";
    case N_BREAK:    return "BreakStmt";
    case N_CONTINUE: return "ContinueStmt";
    case N_EXPRSTMT: return "ExprStmt";
    case N_EMPTY:    return "Empty";
    case N_ASSIGN:   return "Assign";
    case N_BIN:      return "BinaryOp";
    case N_UN:       return "UnaryOp";
    case N_NUM:      return "IntLiteral";
    case N_FNUM:     return "FloatLiteral";
    case N_CHAR:     return "CharLiteral";
    case N_STR:      return "StringLiteral";
    case N_VAR:      return "Identifier";
    case N_CALL:     return "Call";
    case N_INDEX:    return "ArraySubscript";
    case N_SIZEOF:   return "SizeOf";
    case N_STRUCTDEF: return "StructDef";
    case N_FIELD:    return "FieldDecl";
    case N_MEMBER:   return "MemberAccess";
  }
  return "Node";
}

static void dump(Node *n, Buf *o, const char *prefix, int last) {
  if (!n) return;
  buf_printf(o, "%s%s%s", prefix, last ? "`-- " : "|-- ", node_label(n));

  switch (n->kind) {
    case N_FUNC:
      buf_printf(o, "  %s%s %s()", type_name(n->dtype), n->ptr ? " *" : "", n->sval);
      break;
    case N_PARAM:
    case N_VARDECL:
    case N_FIELD:
      if (n->dtype == T_STRUCT) buf_printf(o, "  struct %s", n->tname ? n->tname : "?");
      else buf_printf(o, "  %s", type_name(n->dtype));
      buf_printf(o, "%s %s", n->ptr ? " *" : "", n->sval);
      if (n->is_arr) {
        if (n->arrsize >= 0) buf_printf(o, "[%d]", n->arrsize);
        else buf_puts(o, "[...]");
      }
      break;
    case N_STRUCTDEF:
      buf_printf(o, "  struct %s", n->sval);
      break;
    case N_MEMBER:
      buf_printf(o, "  %s%s", n->ival ? "->" : ".", n->sval);
      break;
    case N_BIN:
    case N_UN:
    case N_ASSIGN:
      buf_printf(o, "  '%s'", n->sval ? n->sval : "=");
      break;
    case N_VAR:
    case N_CALL:
    case N_INDEX:
      buf_printf(o, "  %s", n->sval);
      break;
    case N_NUM:  buf_printf(o, "  %ld", n->ival); break;
    case N_FNUM: buf_printf(o, "  %g", n->fval);  break;
    case N_CHAR: buf_printf(o, "  '%c'", (char)n->ival); break;
    case N_STR:  buf_printf(o, "  \"%s\"", n->sval); break;
    default: break;
  }
  if (n->etype) buf_printf(o, "   : %s", type_name(n->etype));
  buf_printf(o, "   (line %d)\n", n->line);

  /* collect children: fixed kids then sibling chains */
  Node *ch[64];
  int c = 0;
  for (int i = 0; i < 4; i++)
    for (Node *k = n->kids[i]; k && c < 64; k = k->next) ch[c++] = k;

  char np[512];
  snprintf(np, sizeof np, "%s%s", prefix, last ? "    " : "|   ");
  for (int i = 0; i < c; i++) dump(ch[i], o, np, i == c - 1);
}

void ast_dump(Node *root, Buf *o) {
  if (!root) { buf_puts(o, "(empty)\n"); return; }
  buf_printf(o, "%s\n", node_label(root));
  Node *ch[256];
  int c = 0;
  for (int i = 0; i < 4; i++)
    for (Node *k = root->kids[i]; k && c < 256; k = k->next) ch[c++] = k;
  for (int i = 0; i < c; i++) dump(ch[i], o, "", i == c - 1);
}
