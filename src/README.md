# Frontend — `src/`

The React + TypeScript frontend. It is the face of the compiler: you write C
code (English or বাংলা keywords), press **Compile & Run**, and every phase of
the compilation is shown live.

- `routes/` — the pages (React Router file-based routing).
- `components/` — reusable UI pieces (editors, phase viewers, error lists).
- `lib/` — the brain: WASM bridge, i18n, fix suggestions, samples, utils.
- `server/` — the tiny SSR/backend layer (see `src/server/README.md`).

---

## What was done

### `routes/index.tsx` — the main studio page

- Source editor with a **line-number gutter** and a **red marker on every line
  that contains an error**.
- **Compile & Run** button with a busy spinner while the WASM compiler runs.
- **Summary chips**: token count, line count, IR count, registers used,
  spill count, and more.
- **Tabs** for every phase: Lexical, Syntax, Semantic, ICG, Optimize, Codegen,
  Symbols, Errors, Output.
- English / বাংলা UI switcher.
- Built-in **sample programs** loader (English, Bengali, mixed, input, error).
- Jump-to-line when you click an error.

### `routes/__root.tsx` — layout and shell

- Root HTML shell with fonts (Space Grotesk, Inter, JetBrains Mono,
  Noto Sans Bengali).
- Meta tags, Open Graph tags, favicon.
- `404` and error boundary components.
- Wraps the app in a `QueryClientProvider`.

### `components/` — UI components

| Component | What it does |
|-----------|--------------|
| `CodeEditor.tsx` | Textarea + gutter of line numbers. The gutter is synced with `translateY(-scrollTop)` so numbers stay locked to lines while scrolling. |
| `TokenTable.tsx` | Phase 1 — every token: lexeme, kind, note, line, column. |
| `TreeView.tsx` | Phase 2 — the parse tree as an indented tree. |
| `SymbolTable.tsx` | Phase 3 — variables/functions: type, scope, size, line. |
| `CodeView.tsx` | Phase 4/5/6 — IR (three-address code) and generated assembly. |
| `DiagnosticList.tsx` | Error list: phase, line, column, EN/BN message, "How to fix" hint, click-to-jump. |
| `LineReport.tsx` | Groups every diagnostic by the source line it belongs to. |
| `KeywordReference.tsx` | Searchable English ↔ বাংলা keyword reference table. |

### `lib/` — logic layer

- `compiler.ts` — the WASM bridge. Loads `bhashac.js`, calls the exported
  `bhasha_compile()` via `ccall`, decodes the returned JSON report, and
  exposes typed `CompileResult` / `Diagnostic` structures.
- `fix-suggestion.ts` — converts a diagnostic into an exact fix suggestion in
  English and Bengali:
  - exact token fixes (`;`, `)`, `(`, `}`, `,`, `=`, …),
  - semantic fixes (undeclared identifier, struct field, `printf` format, …),
  - keyword-typo detection via Damerau-Levenshtein distance 1
    (`retrun` → "Did you mean the keyword `return`?").
- `i18n.ts` — every UI string and compiler message in English and Bengali.
- `samples.ts` — the bundled example programs shown in the samples dropdown.
- `utils.ts` — `cn()` (Tailwind class merging) and `splitLines()` (line
  counting that ignores a trailing newline).
- `wasm/` — the Emscripten module loader (`bhashac.js`), its TypeScript
  types (`bhashac.d.ts`) and the compiler binary (`bhashac.wasm`, bundled
  with a content-hashed URL so the browser never serves a stale build).

---

## What was NOT done

- No editor autocomplete or IntelliSense.
- No syntax highlighting in the editor (plain textarea).
- No file save/load from disk.
- No undo/redo history in the editor.
