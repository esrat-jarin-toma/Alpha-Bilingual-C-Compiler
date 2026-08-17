#!/usr/bin/env bash
# Builds BhashaC:
#   1. bison  syntax-analyzer.y  -> parser.tab.c / parser.tab.h   (PHASE 2)
#   2. flex   lexical-analyzer.l  -> lex.yy.c                      (PHASE 1)
#   3. emcc   *.c       -> src/lib/wasm/bhashac.js + bhashac.wasm  (runs in the browser)
#   4. cc     *.c       -> compiler/build/bhashac        (native CLI, optional)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/compiler/src"
GEN="$ROOT/compiler/build"
mkdir -p "$GEN" "$ROOT/src/lib/wasm"

if ! command -v bison >/dev/null; then BISON="nix shell nixpkgs#bison -c bison"; else BISON=bison; fi
if ! command -v flex  >/dev/null; then FLEX="nix shell nixpkgs#flex -c flex";   else FLEX=flex;   fi
if ! command -v emcc  >/dev/null; then EMCC="nix shell nixpkgs#emscripten -c emcc"; else EMCC=emcc; fi

echo "==> bison (syntax analyser)"
$BISON -d -Wno-conflicts-sr -o "$GEN/parser.tab.c" "$SRC/syntax-analyzer.y"

echo "==> flex (lexical analyser)"
$FLEX -o "$GEN/lex.yy.c" "$SRC/lexical-analyzer.l"

CFILES=("$SRC/common-utils.c" "$SRC/ast.c" "$SRC/struct-type.c" "$SRC/symbol-table.c" "$SRC/token-table.c"
        "$SRC/semantic-analyzer.c" "$SRC/ir-generator.c" "$SRC/optimizer.c" "$SRC/code-generator.c"
        "$SRC/interpreter.c" "$SRC/main.c" "$GEN/parser.tab.c" "$GEN/lex.yy.c")

echo "==> emcc (WebAssembly build)"
# STACK_SIZE: emscripten's 64 KiB default is far too small for this compiler —
# the parser recursion plus the code-generator's per-block buffers overflow the
# stack and silently corrupt the AST heap, so the interpreter can no longer find
# main().  8 MiB gives deep recursion and large basic blocks plenty of headroom.
$EMCC "${CFILES[@]}" \
  -I"$SRC" -I"$GEN" -O2 -std=gnu99 -Wno-unused-function \
  -s WASM=1 -s ENVIRONMENT=web -s MODULARIZE=1 -s EXPORT_ES6=1 \
  -s ALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=8388608 \
  -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","UTF8ToString","stringToNewUTF8"]' \
  -s EXPORTED_FUNCTIONS='["_bhasha_compile","_bhasha_free","_malloc","_free"]' \
  -o "$ROOT/src/lib/wasm/bhashac.js"

echo "==> native CLI build"
cc "${CFILES[@]}" -I"$SRC" -I"$GEN" -O2 -std=gnu99 -w -o "$GEN/bhashac" -lm || true

echo "done."
