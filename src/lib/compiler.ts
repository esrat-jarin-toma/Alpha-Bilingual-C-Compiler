/**
 * Bridge between the React front end and the C compiler that runs as
 * WebAssembly.  The whole compilation pipeline lives in C (compiler/src);
 * this file only ships the source text in and reads the JSON report out.
 */

import bhashacWasmUrl from "./wasm/bhashac.wasm?url";

export type Token = { lexeme: string; kind: string; note: string; line: number; col: number };
export type Symbol = {
  name: string;
  type: string;
  kind: string;
  scope: string;
  line: number;
  size: number;
  offset: number;
};
export type Diagnostic = {
  phase: string;
  level: "error" | "warning";
  en: string;
  bn: string;
  line: number;
  col: number;
};
export type KeywordPair = { word: string; english: string };

export type CompileResult = {
  ok: boolean;
  exitCode: number;
  tokenCount: number;
  irCount: number;
  irOptimizedCount: number;
  registersUsed: number;
  spillCount: number;
  tokens: Token[];
  symbols: Symbol[];
  diagnostics: Diagnostic[];
  keywords: KeywordPair[];
  parseTree: string;
  semantic: string;
  semanticTree: string;
  ir: string;
  optimizeReport: string;
  irOptimized: string;
  assembly: string;
  output: string;
};

type EmscriptenModule = {
  ccall: (name: string, ret: string | null, argTypes: string[], args: unknown[]) => unknown;
  UTF8ToString: (ptr: number) => string;
};

let modulePromise: Promise<EmscriptenModule> | null = null;

async function getModule(): Promise<EmscriptenModule> {
  if (!modulePromise) {
    modulePromise = import("./wasm/bhashac.js").then((m) =>
      (m.default as (opts: Record<string, unknown>) => Promise<EmscriptenModule>)({
        locateFile: (path: string) => (path === "bhashac.wasm" ? bhashacWasmUrl : `/wasm/${path}`),
      }),
    );
  }
  return modulePromise;
}

export async function compile(source: string, stdinText: string): Promise<CompileResult> {
  const mod = await getModule();
  const ptr = mod.ccall(
    "bhasha_compile",
    "number",
    ["string", "string"],
    [source, stdinText],
  ) as number;
  const json = mod.UTF8ToString(ptr);
  mod.ccall("bhasha_free", null, ["number"], [ptr]);
  return JSON.parse(json) as CompileResult;
}

export function warmUp() {
  void getModule();
}
