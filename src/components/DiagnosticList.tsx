import type { Diagnostic } from "@/lib/compiler";
import { fixSuggestion, genericFix } from "@/lib/fix-suggestion";
import { tr } from "@/lib/i18n";
import type { Lang as UILang } from "@/lib/i18n";
import { splitLines } from "@/lib/utils";

const PHASE_LABEL: Record<string, string> = {
  lexical: "Phase 1 · Lexical",
  syntax: "Phase 2 · Syntax",
  semantic: "Phase 3 · Semantic",
  runtime: "Runtime",
};

export function DiagnosticList({
  diagnostics,
  lang,
  onJump,
  source,
}: {
  diagnostics: Diagnostic[];
  lang: UILang;
  onJump?: (line: number) => void;
  source?: string;
}) {
  const sourceLines = source ? splitLines(source) : [];
  if (diagnostics.length === 0) {
    return (
      <div className="rounded-xl border border-success/40 bg-success/10 px-4 py-6 text-center text-sm text-success">
        ✓ {tr("noErrors", lang)}
      </div>
    );
  }

  return (
    <ul className="space-y-2">
      {diagnostics.map((d, i) => {
        const isError = d.level === "error";
        const fix = fixSuggestion(d, sourceLines[d.line - 1]) ?? genericFix;
        return (
          <li key={i}>
            <button
              type="button"
              onClick={() => onJump?.(d.line)}
              className={`flex w-full gap-3 rounded-xl border px-4 py-3 text-left transition hover:shadow-[var(--shadow-sky)] ${
                isError
                  ? "border-destructive/40 bg-destructive/8"
                  : "border-warning/45 bg-warning/10"
              }`}
            >
              <span
                className={`mt-0.5 flex size-6 shrink-0 items-center justify-center rounded-md text-xs font-bold ${
                  isError
                    ? "bg-destructive text-destructive-foreground"
                    : "bg-warning text-warning-foreground"
                }`}
              >
                {isError ? "!" : "?"}
              </span>
              <span className="min-w-0 flex-1">
                <span className="flex flex-wrap items-center gap-2 text-[11px] tracking-wide text-muted-foreground uppercase">
                  <span className="rounded bg-secondary px-1.5 py-0.5 font-medium text-secondary-foreground">
                    {PHASE_LABEL[d.phase] ?? d.phase}
                  </span>
                  <span>
                    {tr("line", lang)} {d.line} · {tr("col", lang)} {d.col}
                  </span>
                </span>
                <span className="mt-1 block text-sm font-medium text-foreground">
                  {lang === "bn" ? d.bn : d.en}
                </span>
                <span className="mt-0.5 block font-mono text-xs text-muted-foreground">
                  {lang === "bn" ? d.en : d.bn}
                </span>
                <span className="mt-2 block rounded-lg border border-primary/30 bg-primary/10 px-3 py-2 text-xs">
                  <span className="font-semibold text-primary">💡 {tr("fixLabel", lang)}:</span>{" "}
                  <span className="text-foreground/90">{lang === "bn" ? fix.bn : fix.en}</span>
                </span>
              </span>
            </button>
          </li>
        );
      })}
    </ul>
  );
}
