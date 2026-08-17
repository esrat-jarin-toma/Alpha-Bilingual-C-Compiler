# Alpha C Compiler — Presentation Script (English)

**Topic:** `main.c`, `symbol-table.c`, `code-generator.c` — how the core of the compiler works

---

## Slide 1 — Introduction

> Good morning everyone, and welcome. Today I'll be presenting my project **Alpha** — a bilingual (English + বাংলা) C compiler.
>
> This compiler is written **from scratch in C**, using Flex and Bison. It is compiled to **WebAssembly**, so the entire compiler runs **inside the browser** — no server, no database, no backend computation.
>
> The compiler has **six phases**:
> 1. Lexical Analysis
> 2. Syntax Analysis
> 3. Semantic Analysis
> 4. Intermediate Code Generation (ICG)
> 5. Optimization
> 6. Code Generation
>
> Today I'll walk you through three key files: **`main.c`** (the driver), **`symbol-table.c`** (the symbol table), and **`code-generator.c`** (target code generation).

---

## Slide 2 — `main.c`: The Compiler Driver

> `main.c` is the **control center** of the compiler. It doesn't do any phase itself — instead it **runs all six phases in the correct order** and serializes every phase's output into a **single JSON report** that the React front end displays.

### Key points:
- **`bhasha_compile()`** — the WebAssembly entry point. The browser sends source code + stdin, and this function drives the whole pipeline.
- **`bhasha_free()`** — releases memory (essential to avoid memory leaks in WASM).

### Phase-by-phase flow (inside `bhasha_compile`):
```
1. diag_reset(); tok_reset(); st_reset();   → clear all state
2. yy_scan_string(source) + yyparse()        → Phase 1+2 (Lexical + Syntax)
3. semantic_analyse(g_ast, &sem)             → Phase 3 (Semantic)
4. icg_generate()   → Phase 4 (IR)
5. optimize()       → Phase 5 (Optimize)
6. codegen()        → Phase 6 (Assembly)
7. interp_run()     → actually runs the program and produces output
8. serialize everything into JSON and return
```

### Smart behavior:
- `ok = (parse_clean && sem_errors == 0)` — if an earlier phase has errors, **later phases are skipped** with the message "fix the errors above first". No wasted work.
- `emit_tokens()` / `emit_symbols()` / `emit_diags()` — tokens, symbol table, and diagnostics all go out as JSON arrays.
- `registersUsed`, `spillCount`, `irCount` — statistics also sent to the UI for the status chips.

---

## Slide 3 — `symbol-table.c`: Scoped Symbol Table

> The symbol table is the compiler's **address book**. Every variable, function, and struct — its name, type, scope, and offset — is recorded here.

### Data structures:
- **`g_live[MAX_SCOPE]`** — one **linked list per scope** (currently active variables).
- **`g_hist_head/tail`** — a **history chain** that keeps every declaration in declaration order for the UI's Symbol Table panel.
- **`g_offset[]`** — tracks how many bytes have been allocated in each scope.

### The three main operations:

**1. `st_push()` / `st_pop()` — scope entry/exit**
```c
void st_push(const char *scope_name) {
  g_depth++;                 // enter a new level
  g_live[g_depth] = NULL;    // fresh empty scope
}
```
> On entering a function we call `st_push("main")`, on leaving `st_pop()`.

**2. `st_declare()` — registering a variable**
```c
s->offset = (g_offset[g_depth] += 4);   // offset grows by 4 bytes
s->next = g_live[g_depth];              // pushed onto the live chain
```
> Every variable gets a **stack offset**. Later, the code generator turns that offset into a memory address.

**3. `st_lookup()` — name lookup (shadowing-aware)**
```c
for (int d = g_depth; d >= 0; d--)   // innermost scope first
  for (Sym *s = g_live[d]; s; s = s->next)
    if (strcmp(s->name, name) == 0) return s;
```
> Search starts from the innermost scope and works outward, so a variable declared in an inner scope shadows the outer one of the same name.

> In `main.c`, `emit_symbols()` reads this history chain via `st_all()` and builds the UI table — name, type, scope, line, size, offset.

---

## Slide 4 — `code-generator.c`: Phase 6, Target Code Generation

> This is the most interesting part — turning the optimized IR (three-address code) into **x86-style assembly**. The special trick is **minimal-register allocation**: a very small set of registers is **recycled** over and over.

### 5 big ideas:

**1. Split into basic blocks**
```
is_leader():  starts at label/func, or after goto/iffalse/ret/endfunc
```
> Code is split into small blocks. At the end of every block, all registers are **spilled to memory**, because nothing is guaranteed live across a block edge.

**2. Last-use analysis**
```c
LU lu[256];
if (is_temp(q->a)) nlu = lu_add(lu, nlu, 256, q->a, k);
```
> The **last use** of every temporary is computed. As soon as a temporary is done, its register is **freed** immediately.

**3. If an operand is already in a register — no reload**
```c
static const char *loc(const char *name, char *tmp, size_t cap) {
  int r = reg_of(name);
  if (r >= 0) { snprintf(tmp, cap, "%s", REG[r]); return tmp; }
  snprintf(tmp, cap, "[%s]", name);   // otherwise memory
  return tmp;
}
```
> If the operand already lives in a register, we use it directly. Memory/immediate operands are **folded into the instruction** itself (`ADD EAX, [x]`) instead of occupying a second register.

**4. Register recycling**
```c
int rd = alloc_reg(b, q->r);
buf_printf(b, "    MOV   %s, %s\n", REG[rd], la);
```
> For binary operations, the destination **reuses the first operand's register**. For `t3 = t1 + t2`, the addition happens in `t1`'s register — no new register needed.

**5. Spill — only when necessary**
```c
static void spill_all(Buf *o) {
  for (int i = 0; i < NREG; i++)
    if (busy[i]) {
      buf_printf(o, "    MOV   [%s], %s          ; spill\n", owner[i], REG[i]);
      g_spills++;
      free_reg(i);
    }
}
```
> At calls, gotos, and block ends, registers are **written back to memory**. The count is tracked in `g_spills`, which `main.c` sends as `"spillCount"` in the JSON.

### Special cases — the interesting bits:
- **`/` and `%`**: the EAX/EDX pair with `CDQ` + `IDIV` — `XCHG` swaps if EAX is occupied.
- **`load` / `store`** (arrays): `MOV EDI, [x]` → `MOV EAX, [arr + EDI*4]` — EDI is the **SCRATCH** register (for address arithmetic).
- **`=` (copy)**: memory→memory copies go through SCRATCH in between.
- **`call`**: all registers are spilled (caller-saved), parameters are `PUSH`ed, then `ADD ESP, n*4`.

### Report header:
```
;   registers used      : 3  (EAX, ECX, EDX)
;   peak live registers : 2 of 5 available
;   spills to memory    : 1
```
> Finally `main.c` shows these numbers in the UI's "registers used" chip — the whole pipeline working together.

---

## Slide 5 — How the Three Files Work Together

```
               main.c (driver)
     ─────────────────────────────────
     st_reset()        → symbol-table.c   (clear scope stack)
     yyparse()         → Phase 1+2
     semantic_analyse  → Phase 3   (uses st_push/pop/declare/lookup)
     icg_generate()    → Phase 4   (build IR)
     optimize()        → Phase 5
     codegen()         → code-generator.c   (assembly, spills, registers)
     emit_symbols()    → symbol-table.c's st_all() → the table
     JSON report       → React UI in the browser
```

> The **symbol table** decides each variable's offset — the **code generator** uses that offset as the `[name]` memory address — and **main.c** coordinates everything into one JSON report. All three are links in one chain.

---

## Slide 6 — Demo

> Now let me show you a live demo.
>
> 1. I'll write a program using Bengali keywords — for example a loop with `পূর্ণসংখ্যা`.
> 2. Press "Compile & Run".
> 3. We'll watch: Lexical → tokens, Syntax → parse tree, Semantic → symbol table, ICG → IR, Optimize → constant folding, Codegen → assembly, Output → program result.
> 4. I'll deliberately introduce an error (a missing semicolon) to show exact line/column error reporting with a fix suggestion.
> 5. And I'll switch between English and Bengali UI.

---

## Slide 7 — Summary and Limitations

> What we learned:
> - **main.c** — the orchestrator: runs the six phases and builds the JSON report.
> - **symbol-table.c** — the address book: scope, shadowing, offsets, history.
> - **code-generator.c** — the engine: minimal-register allocation + spills to produce assembly.

### Limitations (better to be honest):
- Pointers/arrays are limited; no `switch`, `goto`, `typedef`.
- `printf` requires a literal format string.
- Single-file compilation; no linker or standard-library headers.
- Register allocation is **not optimal** — simple but effective (5 registers, spill-based).

### Future work:
- Full register allocation (graph coloring), real x86-64 output, multi-file compilation.

---

## Closing

> Thank you everyone. I'm happy to take any questions.