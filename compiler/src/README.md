# C Compiler Source — `compiler/src/`

This is the heart of the project: a **bilingual (English + বাংলা) C compiler
written from scratch in C99** using **Flex** (lexer) and **Bison** (parser).

It is compiled twice:

- with **emcc** into `src/lib/wasm/bhashac.js` + `bhashac.wasm`
  so it runs in the browser, and
- with **gcc/cc** into `compiler/build/bhashac` as a native CLI.

The driver (`main.c`) runs all six phases and serializes every result into a
single JSON report consumed by the frontend.

---

## The six phases — where the code lives

| Phase | Files | What it does |
|-------|-------|--------------|
| 1 · Lexical | `lexical-analyzer.l`, `token-table.c/h` | Splits source into tokens; recognizes English + বাংলা keywords, Bengali identifiers and digits |
| 2 · Syntax | `syntax-analyzer.y`, `ast.c/h` | Builds the AST from tokens using the Bison grammar |
| 3 · Semantic | `semantic-analyzer.c`, `symbol-table.c/h`, `struct-type.c` | Type checking, declarations, symbol table, struct support |
| 4 · ICG | `ir-generator.c`, `ir.h` | Converts the AST into three-address code (TAC) |
| 5 · Optimize | `optimizer.c` | Dead-code elimination, constant folding |
| 6 · Codegen | `code-generator.c` | Emits minimal-register assembly-style target code |
| run | `interpreter.c` | Interprets the AST to produce real program output |
| driver | `main.c`, `common-utils.c/h` | Runs all phases, builds the JSON report, WASM exports |

---

## What was done, file by file

### `lexical-analyzer.l` (Flex — Phase 1)

- Tokenizes C source into keywords, identifiers, numbers (decimal, floating,
  Bengali digits), strings, characters, operators and punctuation.
- **Bilingual keywords**: `int`/`পূর্ণসংখ্যা`, `float`/`ভগ্নাংশ`,
  `if`/`যদি`, `while`/`যতক্ষণ`, `for`/`জন্য`, `return`/`ফেরত`,
  `struct`/`কাঠামো`, `break`/`থামো`, `continue`/`চলো`, …
- Tracks **every token's line/column**, and remembers the **previous token's
  position** (`yyprev_line` / `yyprev_col`) so a syntax error is blamed on the
  line that actually contains the problem (not the line *after* it).
- Produces the token table shown in the frontend's Phase 1 tab.

### `syntax-analyzer.y` (Bison — Phase 2)

- Full expression grammar with precedence/associativity, struct definitions,
  function definitions, statements (`if`, `while`, `for`, `return`, `break`,
  `continue`), assignments, and `printf`-style calls.
- Builds the AST.
- **Error recovery** so parsing does not stop at the first bad line:
  - `stmt: error { yyerrok; }` and `ext_decl: error { yyerrok; }` skip a
    malformed statement/declaration and keep going.
  - A **lookahead-reuse guard**: when Bison would re-use the same offending
    token (e.g. `)`, `,`, `;`, EOF) and loop forever, the parser detects the
    repeated token position, discards it (`yyclearin`), and aborts cleanly at
    end of input.
- **Detailed error messages**: `%define parse.error detailed` with friendly
  token aliases (`keyword 'int'`, `identifier`, `end of file`, …), plus a
  message parser (`take_until_comma`) that extracts the first expected token so
  `yyerror` can produce *"unexpected keyword 'int' — missing ';'"* in both
  English and Bengali.

### `token-table.c` / `token-table.h`

- The token-list data structure and the English ↔ বাংলা keyword lookup table.

### `ast.c` / `ast.h`

- AST node creation/linking, and a human-readable dump (the parse tree the
  frontend displays).

### `symbol-table.c` / `symbol-table.h`

- The symbol table: variables, functions and structs with name, type, scope,
  size and declared line.

### `semantic-analyzer.c` (Phase 3)

- Type checking, undeclared-identifier detection, duplicate/redeclaration
  checks, struct member checks, VLA restrictions, and `printf` argument
  validation — all with bilingual error messages.

### `struct-type.c`

- End-to-end support for the `struct` data type.

### `ir-generator.c` / `ir.h` (Phase 4)

- Converts the AST into three-address code (TAC) using temporary registers.

### `optimizer.c` (Phase 5)

- Dead-code elimination and constant folding over the IR.

### `code-generator.c` (Phase 6)

- Emits minimal-register, assembly-style target code from the optimized IR.

### `interpreter.c` (run)

- Executes the AST directly so the program's real output is shown (including
  `printf` with `%d` / `%s` style placeholders).

### `common-utils.c` / `common-utils.h`

- Shared helpers: dynamic string buffer, diagnostic list, data-type enum.

### `main.c` (driver)

- Runs all six phases in order, serializes tokens/parse tree/symbol table/IR/
  assembly/output/diagnostics into a JSON report.
- Exports `bhasha_compile()` and `bhasha_free()` for the WASM build.
- Skips later phases when an earlier one failed (semantics only run when the
  program parsed cleanly).

---

## What was NOT done

- No `switch`, `goto`, `typedef`, bit-fields, or full pointer arithmetic.
- `char name[size] = "…"` initializers are unsupported — only
  `char name[] = "…"` works.
- `printf` requires a literal format string.
- A missing `}` can still cascade extra errors onto later lines.
- No multi-file compilation, no linker, no standard-library headers.
