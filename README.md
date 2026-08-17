# Alpha — Bilingual (English + বাংলা) C Compiler

A complete **C compiler written in C** (Flex + Bison) that is compiled to
**WebAssembly** and runs 100% inside the browser. You can write C using either
**English** or **Bengali** keywords, and watch every stage of the compilation
pipeline — lexical, syntax, semantic, intermediate code, optimization and code
generation — live in a clean React studio.

No server, no database, no backend computation: the whole compiler executes on
the client machine inside the browser.

---


## Table of Contents

1. [What was done — overview](#what-was-done--overview)
2. [How it works (architecture)](#how-it-works-architecture)
3. [Frontend analysis](#frontend-analysis--react)
4. [Backend analysis](#backend-analysis--ssr)
5. [Source / compiler analysis](#source-analysis--c-compiler)
6. [What was NOT done](#what-was-not-done--limitations)
7. [File-by-file reference](#file-by-file-reference)
8. [How to run](#how-to-run)
9. [How to rebuild the compiler](#how-to-rebuild-the-compiler)

---

## What was done — overview

- A **real six-phase C compiler** written from scratch in C99:
  1. Lexical analysis (Flex)
  2. Syntax analysis (Bison → AST)
  3. Semantic analysis (type checking, symbol table)
  4. Intermediate code generation (three-address code)
  5. Optimization (dead-code elimination, constant folding)
  6. Code generation (minimal-register assembly-style target code)
- Plus an **interpreter** that actually runs the program and prints output.
- **Bilingual language**: every keyword works in English *and* Bengali
  (`int` / `পূর্ণসংখ্যা`, `return` / `ফেরত`, `struct` / `কাঠামো`, …), including
  Bengali identifiers and Bengali digits.
- A **WebAssembly build** (`bhashac.wasm`) so the entire compiler runs in the
  browser, producing a structured **JSON report** of every phase.
- A polished **React studio** that renders all six phases as tabs, a token
  table, a parse tree, a symbol table, IR, assembly, program output, an
  error list and a line-by-line error report.
- **Precise error reporting**: errors are blamed on the exact source line and
  column, every bad line is reported (not just the first), and the UI suggests
  the exact fix ("missing `;`", "missing `)`", "did you mean `return`?").
- **Gutter + line-number fixes**: the editor's line numbers stay locked to the
  source even while scrolling, and a trailing newline is no longer counted as
  an extra line.

---

## How it works (architecture)

```
┌───────────────────┐     ┌───────────────────────────┐     ┌─────────────────┐
│   React Frontend  │────▶│  C Compiler (WebAssembly) │────▶│  (browser only) │
│  English / বাংলা UI│    │  runs all six phases       │     │   output + logs │
└───────────────────┘     └───────────────────────────┘     └─────────────────┘
        ▲                                │
        └─────────── JSON report ────────┘
```

1. The user types C code (English or Bengali keywords) in the editor.
2. `src/lib/compiler.ts` sends the source to the Emscripten-built
   `bhashac.wasm` and calls the exported `bhasha_compile()` function.
3. Inside the WASM binary, the C compiler runs all six phases.
4. Every phase's output (tokens, parse tree, symbol table, IR, assembly,
   program output, diagnostics) is serialized into one JSON report.
5. The React UI renders each phase in its own tab.

---

## Frontend analysis — React

Location: `src/routes/`, `src/components/`, `src/lib/`

### What was done

- **Main studio page** (`src/routes/index.tsx`)
  - Source-code editor with clickable line numbers and a red marker on every
    line that contains an error.
  - "Compile & Run" button with busy state.
  - Header chips showing token count, line count and per-phase stats
    (IR count, registers used, etc.).
  - Tabs for every phase: Lexical, Syntax, Semantic, ICG, Optimize, Codegen,
    Symbols, Errors, Output.
  - English / Bengali UI language switcher.
  - Built-in example programs (English, Bengali, mixed, input, error samples).
- **Editor** (`src/components/CodeEditor.tsx`)
  - Textarea with a custom gutter of line numbers.
  - The gutter uses `translateY(-scrollTop)` so line numbers never drift out of
    alignment while scrolling.
  - Fixed editor height so the gutter and the textarea always share the same
    viewport.
- **Phase viewers**
  - `TokenTable.tsx` — every token (lexeme, kind, note, line, column).
  - `TreeView.tsx` — the parse tree as an indented hierarchy.
  - `SymbolTable.tsx` — variables/functions, type, scope, size, line.
  - `CodeView.tsx` — IR (three-address code) and generated assembly.
- **Diagnostics**
  - `DiagnosticList.tsx` — error list with phase, line, column, English and
    Bengali messages, a "How to fix" hint, and click-to-jump-to-line.
  - `LineReport.tsx` — a line-by-line report that groups every error by the
    source line it belongs to.
  - `KeywordReference.tsx` — a searchable English ↔ Bengali keyword table.
- **Logic layer** (`src/lib/`)
  - `compiler.ts` — WASM bridge: loads the module, calls `bhasha_compile()`
    through `ccall`, decodes the JSON report, parses diagnostics.
  - `fix-suggestion.ts` — maps every diagnostic to an exact fix suggestion,
    including keyword-typo detection ("retrun" → "return") using a
    Damerau-Levenshtein distance of 1.
  - `i18n.ts` — all UI strings and error messages in English and Bengali.
  - `samples.ts` — the bundled example programs.
  - `utils.ts` — `cn()` class helper and `splitLines()` (ignores a trailing
    newline when counting lines).

### What was not done (frontend)

- No editor autocomplete / IntelliSense.
- No syntax highlighting in the editor (plain textarea).
- No ability to save / load files from disk (copy-paste only).
- No mobile-specific layout tuning beyond the responsive grid.

---

## Backend analysis — SSR

Location: `src/server/`

### What was done

- **Server entry** (`src/server/server.ts`) — the TanStack Start SSR entry.
  It wraps every request and normalizes catastrophic failures: if h3 swallows
  an in-handler exception into a generic JSON 500, it is re-captured and a
  friendly HTML error page is returned instead.
- **Start instance** (`src/server/start.ts`) — creates the TanStack Start
  instance and registers two server middlewares:
  - an **error middleware** that turns unhandled server errors into a clean
    500 HTML page (instead of a bare JSON body), and
  - a **CSRF middleware** that protects server functions from cross-site
    requests.
- **Error capture** (`src/server/error-capture.ts`) — intercepts
  `console.error` and global `error`/`unhandledrejection` events, keeps the
  most recent original `Error` for 5 seconds, and expands error objects (with
  their full cause chain) before they reach the log pipeline — because h3
  serializes errors to a stack-less `{"unhandled":true,"message":"HTTPError"}`.
- **Error page** (`src/server/error-page.ts`) — a small self-contained,
  unstyled-looking HTML fallback used whenever the SSR shell cannot be
  rendered.

### What was not done (backend)

- **No server functions or API routes.** The compiler runs entirely client-side;
  the backend only renders the initial HTML shell for SEO and resilience.
- No database, no user accounts, no authentication.
- No rate limiting or analytics.

---

## Source analysis — C compiler

Location: `compiler/src/`

### What was done

- **Lexer** (`lexical-analyzer.l`, Flex)
  - Tokenizes C with English keywords and Bengali keywords/identifiers/digits.
  - Tracks every token's line/column, plus the *previous* token's position
    (`yyprev_line` / `yyprev_col`) so error messages point at the line where
    the problem actually is — not the line after it.
  - Builds a token table that the UI shows in Phase 1.
- **Parser** (`syntax-analyzer.y`, Bison)
  - Full expression grammar with precedence and associativity, struct
    definitions, function definitions, statements, `printf`-style calls.
  - Builds the AST shown in Phase 2.
  - **Error recovery** that keeps going after a bad line so *all* bad lines are
    reported: `stmt: error` and `ext_decl: error` productions with `yyerrok`,
    plus a guard that detects when Bison reuses the same offending lookahead
    token (which would otherwise loop forever) and discards it, aborting at
    end of input.
  - `%define parse.error detailed` with friendly token names (`keyword 'int'`,
    `identifier`, `end of file`, …) and a message parser that extracts the
    first expected token so the message reads *"unexpected keyword 'int' —
    missing ';'"*.
- **AST** (`ast.c` / `ast.h`) — node creation, linking and a human-readable
  dump used by the parse-tree tab.
- **Token table + keywords** (`token-table.c` / `token-table.h`) — token list
  and the English ↔ Bengali keyword lookup.
- **Symbol table** (`symbol-table.c` / `symbol-table.h`) — variables, functions,
  structs, their types, scope, size and declared line.
- **Semantic analysis** (`semantic-analyzer.c`) — type checking, undeclared
  identifiers, duplicate declarations, struct member checks, VLA
  restrictions; produces bilingual error messages.
- **Structs** (`struct-type.c`) — struct type support end to end.
- **Intermediate code** (`ir-generator.c`, `ir.h`) — converts the AST into
  three-address code (TAC) with temporary registers.
- **Optimizer** (`optimizer.c`) — dead-code elimination and constant folding
  over the IR.
- **Code generator** (`code-generator.c`) — emits minimal-register,
  assembly-style target code from the optimized IR.
- **Interpreter** (`interpreter.c`) — executes the AST directly so the
  program's real output is shown, including `printf` with format placeholders.
- **Shared utilities** (`common-utils.c` / `common-utils.h`) — dynamic buffers,
  diagnostic list, data-type enum.
- **Driver** (`main.c`) — runs all six phases in order, serializes every
  result into the JSON report, and exports `bhasha_compile()` / `bhasha_free()`
  for the WASM build.

### What was not done (compiler)

- No pointers/arrays beyond simple cases, no `switch`, no `goto`, no `typedef`,
  no bit-fields.
- `char name[size] = "…"` initializers are not supported — only
  `char name[] = "…"`.
- `printf` requires a literal format string (no `printf(expr)`).
- A missing `}` can still cascade extra errors onto following lines.
- No multi-file compilation, no linker, no standard-library headers.

---

## File-by-file reference

### C compiler — `compiler/src/`

| File | Phase | Responsibility |
|------|-------|----------------|
| `lexical-analyzer.l` | 1 | Flex lexer: English + বাংলা keywords, Bengali identifiers/digits, token positions |
| `syntax-analyzer.y` | 2 | Bison grammar: AST builder, error recovery, exact missing-token messages |
| `token-table.c` / `token-table.h` | 1–2 | Token list and bilingual keyword table |
| `ast.c` / `ast.h` | 2 | AST node creation and pretty-print dump |
| `symbol-table.c` / `symbol-table.h` | 3 | Symbol table (name, type, scope, size) |
| `semantic-analyzer.c` | 3 | Type checking and semantic diagnostics |
| `struct-type.c` | 3 | Struct data-type support |
| `ir-generator.c` / `ir.h` | 4 | Three-address intermediate code |
| `optimizer.c` | 5 | Dead-code elimination, constant folding |
| `code-generator.c` | 6 | Minimal-register assembly-style target code |
| `interpreter.c` | run | AST interpreter for real program output |
| `common-utils.c` / `common-utils.h` | — | Shared buffers, diagnostics, data types |
| `main.c` | driver | Runs all phases, builds the JSON report, WASM exports |

### Frontend — `src/`

| File | Responsibility |
|------|----------------|
| `routes/index.tsx` | Main studio page: editor, tabs, chips, compile button |
| `routes/__root.tsx` | Root layout, head/fonts/meta, 404 and error components |
| `components/CodeEditor.tsx` | Editor with locked-to-source line-number gutter |
| `components/TokenTable.tsx` | Phase 1 token table |
| `components/TreeView.tsx` | Phase 2 parse tree |
| `components/SymbolTable.tsx` | Phase 3 symbol table |
| `components/CodeView.tsx` | IR + assembly viewer |
| `components/DiagnosticList.tsx` | Error list with fix hints and jump-to-line |
| `components/LineReport.tsx` | Line-by-line error report |
| `components/KeywordReference.tsx` | English ↔ বাংলা keyword reference |
| `lib/compiler.ts` | WASM bridge (`bhasha_compile`) with cache-busted wasm URL |
| `lib/fix-suggestion.ts` | Diagnostic → exact fix suggestion (incl. typos) |
| `lib/i18n.ts` | English/Bengali UI strings |
| `lib/samples.ts` | Bundled example programs |
| `lib/utils.ts` | `cn()`, `splitLines()` |
| `lib/wasm/bhashac.js` / `.d.ts` / `.wasm` | Emscripten module loader + the compiled compiler binary |
| `router.tsx` | TanStack Router setup |
| `routeTree.gen.ts` | Auto-generated route tree |
| `styles.css` | Global Tailwind styles |

### Backend — `src/server/`

| File | Responsibility |
|------|----------------|
| `server.ts` | SSR entry: normalizes catastrophic h3 errors |
| `start.ts` | Start instance + error & CSRF middleware |
| `error-page.ts` | 500 fallback HTML |
| `error-capture.ts` | Captures the original error before h3 swallows it |

### Config & build

| File | Responsibility |
|------|----------------|
| `compiler/build.sh` | bison → flex → emcc → cc build script |
| `vite.config.ts` | Vite + TanStack Start + Nitro (Vercel preset) |
| `package.json` | npm scripts and dependencies |
| `tsconfig.json` / `eslint.config.js` / `.prettierrc` | TypeScript, lint, format config |
| `.gitignore` / `.prettierignore` | Which files npm/git tools should skip |
| `package-lock.json` | Locked dependency versions (auto-generated) |
| `public/favicon.svg` | Browser tab icon |

---

## How to run

Requirements: **Node.js 20+** and npm.

```sh
npm install     # install dependencies (once)
npm run dev     # start the development server
```

Then open **http://localhost:3000** in a browser.

Production build:

```sh
npm run build   # builds the SSR + static output
npm run start   # runs it locally (node .output/server/index.mjs)
```

---

## How to rebuild the compiler

If you change the C compiler source, regenerate the lexer/parser and rebuild
the WebAssembly:

```sh
bash compiler/build.sh
```

This runs `flex` + `bison`, compiles all C files with `emcc` into
`src/lib/wasm/bhashac.js` and `bhashac.wasm` (bundled into the app with a
content-hashed URL so the browser always gets the latest build), and
also builds a native CLI (`compiler/build/bhashac`). You need **Flex**, **Bison**
and the **Emscripten SDK** installed (or via `nix shell`).

> Note: the `compiler/emsdk` folder is intentionally not bundled with the
> project — reinstall it (or use your system emscripten) whenever you need to
> rebuild the compiler.
