import { createFileRoute } from "@tanstack/react-router";
import { useCallback, useEffect, useMemo, useRef, useState } from "react";

import { CodeEditor, type CodeEditorHandle } from "@/components/CodeEditor";
import { CodeView } from "@/components/CodeView";
import { DiagnosticList } from "@/components/DiagnosticList";
import { KeywordReference } from "@/components/KeywordReference";
import { LineReport } from "@/components/LineReport";
import { SymbolTable } from "@/components/SymbolTable";
import { TokenTable } from "@/components/TokenTable";
import { TreeView } from "@/components/TreeView";
import { compile, warmUp, type CompileResult } from "@/lib/compiler";
import { PHASES, tr, type Lang } from "@/lib/i18n";
import { SAMPLES } from "@/lib/samples";
import { splitLines } from "@/lib/utils";

export const Route = createFileRoute("/")({
  head: () => ({
    meta: [
      { title: "Alpha Bilingual C Compiler — 6 Visible Phases" },
      {
        name: "description",
        content:
          "A bilingual C compiler that runs code written in English or Bangla and shows every phase: lexical, syntax, semantic, intermediate code, optimisation and minimal-register target code.",
      },
      { property: "og:title", content: "Alpha Bilingual C Compiler" },
      {
        property: "og:description",
        content:
          "Write C in English or বাংলা, run it in the browser and inspect all six compilation phases, the symbol table, the output console and detailed errors.",
      },
      { property: "og:type", content: "website" },
      { name: "twitter:card", content: "summary_large_image" },
    ],
  }),
  component: Studio,
});

type TabId = (typeof PHASES)[number]["id"] | "symbols" | "errors" | "lines" | "output";

function Studio() {
  const [lang, setLang] = useState<Lang>("en");
  const [dark, setDark] = useState(false);
  const [source, setSource] = useState(SAMPLES[0]!.code);
  const [stdin, setStdin] = useState(SAMPLES[0]!.stdin);
  const [sampleId, setSampleId] = useState(SAMPLES[0]!.id);
  const [result, setResult] = useState<CompileResult | null>(null);
  const [busy, setBusy] = useState(false);
  const [tab, setTab] = useState<TabId>("lexical");
  const [failure, setFailure] = useState<string | null>(null);

  useEffect(() => warmUp(), []);
  useEffect(() => {
    document.documentElement.classList.toggle("dark", dark);
  }, [dark]);

  const run = useCallback(async () => {
    setBusy(true);
    setFailure(null);
    try {
      const res = await compile(source, stdin);
      setResult(res);
      setTab(res.diagnostics.some((d) => d.level === "error") ? "errors" : "output");
    } catch (err) {
      setFailure(err instanceof Error ? err.message : String(err));
    } finally {
      setBusy(false);
    }
  }, [source, stdin]);

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if ((e.metaKey || e.ctrlKey) && e.key === "Enter") {
        e.preventDefault();
        void run();
      }
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [run]);

  const pickSample = (id: string) => {
    const s = SAMPLES.find((x) => x.id === id);
    if (!s) return;
    setSampleId(id);
    setSource(s.code);
    setStdin(s.stdin);
    setResult(null);
  };

  const errors = useMemo(
    () => result?.diagnostics.filter((d) => d.level === "error") ?? [],
    [result],
  );
  const warnings = useMemo(
    () => result?.diagnostics.filter((d) => d.level === "warning") ?? [],
    [result],
  );
  const errorLines = useMemo(() => errors.map((d) => d.line), [errors]);

  const sourceLines = useMemo(() => splitLines(source), [source]);
  const totalLines = sourceLines.length;
  const wrongLines = useMemo(() => new Set(errors.map((d) => d.line)).size, [errors]);
  const correctLines = Math.max(0, totalLines - wrongLines);

  const editorRef = useRef<CodeEditorHandle>(null);

  const phaseState = (index: number) => {
    if (!result) return "idle" as const;
    const failedAt = result.diagnostics.findIndex((d) => d.level === "error");
    if (failedAt < 0) return "ok" as const;
    const order = ["lexical", "syntax", "semantic"];
    const failPhase = order.indexOf(result.diagnostics[failedAt]!.phase);
    if (failPhase < 0) return "ok" as const;
    if (index === failPhase) return "fail" as const;
    return index < failPhase ? ("ok" as const) : ("skip" as const);
  };

  const tabs: { id: TabId; label: string; badge?: number | undefined }[] = [
    ...PHASES.map((p) => ({
      id: p.id as TabId,
      label: `${p.num}. ${lang === "bn" ? p.bn : p.en}`,
    })),
    { id: "output", label: tr("output", lang) },
    { id: "symbols", label: tr("symbols", lang), badge: result?.symbols.length },
    { id: "errors", label: tr("errors", lang), badge: result?.diagnostics.length },
    { id: "lines", label: tr("lineCheck", lang) },
  ];

  const activePhase = PHASES.find((p) => p.id === tab);

  return (
    <div className="min-h-screen">
      <header className="sticky top-0 z-30 border-b border-border/70 bg-background/80 backdrop-blur-xl">
        <div className="mx-auto flex max-w-[110rem] flex-wrap items-center gap-4 px-5 py-3">
          <div className="flex items-center gap-3">
            <img
              src="/favicon.svg"
              alt=""
              className="size-11 rounded-xl shadow-[var(--shadow-sky)]"
            />
            <div>
              <h1 className="text-lg font-bold leading-tight text-primary">
                Alpha Bilingual C Compiler
              </h1>
              <p className="max-w-xl text-xs text-muted-foreground">{tr("tagline", lang)}</p>
            </div>
          </div>

          <div className="ml-auto flex flex-wrap items-center gap-2">
            <div className="flex rounded-lg border border-border bg-card p-0.5">
              {(["en", "bn"] as const).map((l) => (
                <button
                  key={l}
                  onClick={() => setLang(l)}
                  className={`rounded-md px-3 py-1.5 text-xs font-semibold transition ${
                    lang === l
                      ? "bg-primary text-primary-foreground shadow-[var(--shadow-sky)]"
                      : "text-muted-foreground hover:text-foreground"
                  }`}
                >
                  {l === "en" ? "English" : "বাংলা"}
                </button>
              ))}
            </div>
            <button
              onClick={() => setDark((d) => !d)}
              aria-label="Toggle theme"
              className="rounded-lg border border-border bg-card px-3 py-2 text-sm transition hover:bg-accent"
            >
              {dark ? "☀" : "☾"}
            </button>
            <button
              onClick={() => void run()}
              disabled={busy}
              className="sky-gradient rounded-lg px-5 py-2.5 text-sm font-semibold text-white shadow-[var(--shadow-lift)] transition hover:brightness-110 disabled:opacity-60"
            >
              {busy ? tr("running", lang) : `▶ ${tr("run", lang)}`}
            </button>
          </div>
        </div>

        <div className="mx-auto flex max-w-[110rem] gap-1 overflow-x-auto px-5 pb-3">
          {PHASES.map((p, i) => {
            const st = phaseState(i);
            return (
              <button
                key={p.id}
                onClick={() => setTab(p.id as TabId)}
                className={`flex min-w-fit flex-1 items-center gap-2 rounded-lg border px-3 py-2 text-left transition ${
                  tab === p.id
                    ? "border-primary bg-primary/10"
                    : "border-border bg-card hover:bg-accent/40"
                }`}
              >
                <span
                  className={`flex size-6 shrink-0 items-center justify-center rounded-md text-[11px] font-bold ${
                    st === "ok"
                      ? "bg-success text-success-foreground"
                      : st === "fail"
                        ? "bg-destructive text-destructive-foreground"
                        : st === "skip"
                          ? "bg-muted text-muted-foreground"
                          : "bg-secondary text-secondary-foreground"
                  }`}
                >
                  {st === "ok" ? "✓" : st === "fail" ? "✕" : p.num}
                </span>
                <span className="text-xs font-medium whitespace-nowrap">
                  {lang === "bn" ? p.bn : p.en}
                </span>
              </button>
            );
          })}
        </div>
      </header>

      <main className="mx-auto grid max-w-[110rem] gap-5 px-5 py-5 lg:grid-cols-[minmax(0,1fr)_minmax(0,1.05fr)]">
        <section className="space-y-4">
          <div className="panel-surface rounded-2xl border border-border p-4">
            <div className="mb-3 flex flex-wrap items-center gap-2">
              <h2 className="font-display text-sm font-semibold">{tr("source", lang)}</h2>
              <select
                value={sampleId}
                onChange={(e) => pickSample(e.target.value)}
                className="ml-auto rounded-lg border border-border bg-card px-3 py-1.5 text-xs"
                aria-label={tr("samples", lang)}
              >
                {SAMPLES.map((s) => (
                  <option key={s.id} value={s.id}>
                    {lang === "bn" ? s.bn : s.en}
                  </option>
                ))}
              </select>
            </div>
            <div className="mb-3 flex flex-wrap items-center gap-2 text-xs">
              <span className="rounded-md bg-secondary px-2.5 py-1 font-semibold text-secondary-foreground">
                {tr("totalLines", lang)}: {totalLines}
              </span>
              <span className="rounded-md bg-success/15 px-2.5 py-1 font-semibold text-success">
                ✓ {correctLines} {tr("lineOk", lang)}
              </span>
              <span className="rounded-md bg-destructive/15 px-2.5 py-1 font-semibold text-destructive">
                ✕ {wrongLines} {tr("lineErr", lang)}
              </span>
            </div>
            <CodeEditor
              ref={editorRef}
              value={source}
              onChange={setSource}
              errorLines={errorLines}
              ariaLabel={tr("source", lang)}
            />
            <p className="mt-2 text-[11px] text-muted-foreground">Ctrl / ⌘ + Enter</p>
          </div>

          <div className="panel-surface rounded-2xl border border-border p-4">
            <h2 className="font-display text-sm font-semibold">{tr("stdin", lang)}</h2>
            <p className="mt-0.5 mb-2 text-xs text-muted-foreground">{tr("stdinHint", lang)}</p>
            <textarea
              value={stdin}
              onChange={(e) => setStdin(e.target.value)}
              rows={4}
              aria-label={tr("stdin", lang)}
              className="scroll-slim w-full resize-y rounded-xl border border-border bg-card px-3 py-2 font-mono text-[13px] outline-none focus:border-primary"
            />
          </div>

          <KeywordReference keywords={result?.keywords ?? DEFAULT_KEYWORDS} lang={lang} />
        </section>

        <section className="panel-surface flex flex-col rounded-2xl border border-border p-4">
          <div className="scroll-slim mb-3 flex gap-1 overflow-x-auto">
            {tabs.map((tb) => (
              <button
                key={tb.id}
                onClick={() => setTab(tb.id)}
                className={`flex items-center gap-1.5 rounded-lg px-3 py-1.5 text-xs font-medium whitespace-nowrap transition ${
                  tab === tb.id
                    ? "bg-primary text-primary-foreground"
                    : "text-muted-foreground hover:bg-accent/50 hover:text-foreground"
                }`}
              >
                {tb.label}
                {tb.badge ? (
                  <span
                    className={`rounded px-1.5 text-[10px] ${
                      tab === tb.id ? "bg-white/25" : "bg-secondary text-secondary-foreground"
                    }`}
                  >
                    {tb.badge}
                  </span>
                ) : null}
              </button>
            ))}
          </div>

          {activePhase && (
            <div className="mb-3 rounded-xl border border-border bg-accent/30 px-4 py-3">
              <div className="flex flex-wrap items-center gap-2">
                <span className="rounded-md bg-primary px-2 py-0.5 text-[11px] font-semibold text-primary-foreground">
                  Phase {activePhase.num}
                </span>
                <h3 className="font-display text-sm font-semibold">
                  {lang === "bn" ? activePhase.bn : activePhase.en}
                </h3>
                <span className="ml-auto font-mono text-[11px] text-muted-foreground">
                  {activePhase.toolEn}
                </span>
              </div>
              <p className="mt-1 text-xs text-muted-foreground">
                {lang === "bn" ? activePhase.descBn : activePhase.descEn}
              </p>
            </div>
          )}

          <div className="min-h-[26rem]">
            {failure && (
              <div className="mb-3 rounded-xl border border-destructive/40 bg-destructive/10 px-4 py-3 font-mono text-xs text-destructive">
                {failure}
              </div>
            )}
            {!result && !failure ? (
              <p className="rounded-xl border border-dashed border-border px-4 py-16 text-center text-sm text-muted-foreground">
                {busy ? tr("loading", lang) : tr("waiting", lang)}
              </p>
            ) : result ? (
              <PanelBody
                tab={tab}
                result={result}
                lang={lang}
                errors={errors}
                warnings={warnings}
                source={source}
                busy={busy}
                onJump={(n) => editorRef.current?.scrollToLine(n)}
              />
            ) : null}
          </div>

          {result && (
            <div className="mt-4 flex flex-wrap items-center gap-2 border-t border-border pt-3 text-xs">
              <span
                className={`rounded-md px-2 py-1 font-semibold ${
                  errors.length === 0
                    ? "bg-success/15 text-success"
                    : "bg-destructive/15 text-destructive"
                }`}
              >
                {errors.length === 0 ? tr("statusOk", lang) : tr("statusFail", lang)}
              </span>
              <Stat value={result.tokenCount} label={tr("tokensLabel", lang)} />
              <Stat value={result.symbols.length} label={tr("symbolsLabel", lang)} />
              <Stat value={`${result.irCount} → ${result.irOptimizedCount}`} label="TAC" />
              <Stat value={result.registersUsed} label={tr("registersLabel", lang)} />
              <Stat value={result.spillCount} label={tr("spillsLabel", lang)} />
              <span className="ml-auto font-mono text-muted-foreground">
                {tr("exit", lang)}: {result.exitCode}
              </span>
            </div>
          )}
        </section>
      </main>

      <footer className="mx-auto max-w-[110rem] px-5 pb-8 text-center text-xs text-muted-foreground">
        {tr("builtWith", lang)}
      </footer>
    </div>
  );
}

function Stat({ value, label }: { value: string | number; label: string }) {
  return (
    <span className="rounded-md bg-secondary px-2 py-1 text-secondary-foreground">
      <span className="font-mono font-semibold">{value}</span> {label}
    </span>
  );
}

function PanelBody({
  tab,
  result,
  lang,
  errors,
  warnings,
  source,
  busy,
  onJump,
}: {
  tab: TabId;
  result: CompileResult;
  lang: Lang;
  errors: CompileResult["diagnostics"];
  warnings: CompileResult["diagnostics"];
  source: string;
  busy: boolean;
  onJump: (line: number) => void;
}) {
  switch (tab) {
    case "lexical":
      return <TokenTable tokens={result.tokens} lang={lang} />;
    case "syntax":
      return <TreeView text={result.parseTree} lang={lang} />;
    case "semantic":
      return (
        <div className="space-y-3">
          <TreeView text={result.semanticTree} lang={lang} />
          <div>
            <p className="mb-1 text-xs font-semibold text-muted-foreground">
              {tr("semanticLog", lang)}
            </p>
            <CodeView text={result.semantic} lang={lang} />
          </div>
          {(errors.length > 0 || warnings.length > 0) && (
            <DiagnosticList
              diagnostics={result.diagnostics.filter((d) => d.phase === "semantic")}
              lang={lang}
            />
          )}
        </div>
      );
    case "icg":
      return <CodeView text={result.ir} lang={lang} />;
    case "optimize":
      return (
        <div className="space-y-3">
          <CodeView text={result.optimizeReport} lang={lang} />
          <CodeView text={result.irOptimized} lang={lang} />
        </div>
      );
    case "codegen":
      return <CodeView text={result.assembly} lang={lang} />;
    case "output":
      return (
        <div className="space-y-3">
          <div className="flex flex-wrap items-center gap-2">
            <span className="flex size-7 items-center justify-center rounded-lg bg-success/15 text-sm text-success">
              ▸
            </span>
            <div>
              <h2 className="font-display text-sm font-semibold">{tr("outputTitle", lang)}</h2>
              <p className="text-xs text-muted-foreground">{tr("outputHint", lang)}</p>
            </div>
            {result && (
              <span className="ml-auto font-mono text-[11px] text-muted-foreground">
                {tr("exit", lang)}: {result.exitCode}
              </span>
            )}
          </div>
          <pre className="scroll-slim max-h-[40rem] min-h-[12rem] overflow-auto rounded-xl border border-border bg-code-bg px-4 py-3 font-mono text-[13px] leading-6 whitespace-pre-wrap text-code-fg">
            {result?.output?.trim()
              ? result.output
              : busy
                ? tr("loading", lang)
                : tr("noOutput", lang)}
          </pre>
        </div>
      );
    case "symbols":
      return <SymbolTable symbols={result.symbols} lang={lang} />;
    case "errors":
      return <DiagnosticList diagnostics={result.diagnostics} lang={lang} source={source} />;
    case "lines":
      return (
        <LineReport source={source} diagnostics={result.diagnostics} lang={lang} onJump={onJump} />
      );
    default:
      return null;
  }
}

const DEFAULT_KEYWORDS = [
  { word: "int", english: "int" },
  { word: "পূর্ণসংখ্যা", english: "int" },
  { word: "float", english: "float" },
  { word: "ভগ্নাংশ", english: "float" },
  { word: "দশমিক", english: "float" },
  { word: "char", english: "char" },
  { word: "অক্ষর", english: "char" },
  { word: "বর্ণ", english: "char" },
  { word: "struct", english: "struct" },
  { word: "কাঠামো", english: "struct" },
  { word: "গঠন", english: "struct" },
  { word: "void", english: "void" },
  { word: "শূন্য", english: "void" },
  { word: "কিছুনা", english: "void" },
  { word: "if", english: "if" },
  { word: "যদি", english: "if" },
  { word: "else", english: "else" },
  { word: "নাহলে", english: "else" },
  { word: "অন্যথায়", english: "else" },
  { word: "while", english: "while" },
  { word: "যতক্ষণ", english: "while" },
  { word: "যতক্ষন", english: "while" },
  { word: "for", english: "for" },
  { word: "জন্য", english: "for" },
  { word: "প্রতিবার", english: "for" },
  { word: "return", english: "return" },
  { word: "ফেরত", english: "return" },
  { word: "ফিরাও", english: "return" },
  { word: "break", english: "break" },
  { word: "থামো", english: "break" },
  { word: "ভাঙো", english: "break" },
  { word: "continue", english: "continue" },
  { word: "চলো", english: "continue" },
  { word: "এগোও", english: "continue" },
];
