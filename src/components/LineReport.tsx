import { useMemo, useState } from "react";

import type { Diagnostic } from "@/lib/compiler";
import { fixSuggestion, genericFix } from "@/lib/fix-suggestion";
import { tr, type Lang } from "@/lib/i18n";
import { splitLines } from "@/lib/utils";

type Status = "ok" | "warning" | "error" | "skip";

type LineRow = {
  no: number;
  text: string;
  status: Status;
  reasons: Diagnostic[];
};

const STYLE: Record<Status, { dot: string; row: string; badge: string }> = {
  ok: {
    dot: "bg-success text-success-foreground",
    row: "border-success/30 bg-success/5",
    badge: "bg-success/15 text-success",
  },
  warning: {
    dot: "bg-warning text-warning-foreground",
    row: "border-warning/45 bg-warning/10",
    badge: "bg-warning/20 text-warning-foreground",
  },
  error: {
    dot: "bg-destructive text-destructive-foreground",
    row: "border-destructive/45 bg-destructive/8",
    badge: "bg-destructive/15 text-destructive",
  },
  skip: {
    dot: "bg-muted text-muted-foreground",
    row: "border-border bg-card",
    badge: "bg-secondary text-secondary-foreground",
  },
};

function classifyText(raw: string): Status | null {
  const s = raw.trim();
  if (!s) return "skip";
  if (s.startsWith("//") || s.startsWith("/*") || s.startsWith("*") || s.startsWith("#"))
    return "skip";
  if (s === "{" || s === "}" || s === "};") return "skip";
  return null;
}

export function LineReport({
  source,
  diagnostics,
  lang,
  onJump,
}: {
  source: string;
  diagnostics: Diagnostic[];
  lang: Lang;
  onJump?: (line: number) => void;
}) {
  const [onlyProblems, setOnlyProblems] = useState(false);

  const rows = useMemo<LineRow[]>(() => {
    const lines = splitLines(source);
    return lines.map((text, i) => {
      const no = i + 1;
      const reasons = diagnostics.filter((d) => d.line === no);
      let status: Status;
      if (reasons.some((d) => d.level === "error")) status = "error";
      else if (reasons.length > 0) status = "warning";
      else status = classifyText(text) ?? "ok";
      return { no, text, status, reasons };
    });
  }, [source, diagnostics]);

  const counts = useMemo(() => {
    const c = { ok: 0, warning: 0, error: 0, skip: 0 };
    rows.forEach((r) => c[r.status]++);
    return c;
  }, [rows]);

  const visible = onlyProblems
    ? rows.filter((r) => r.status === "error" || r.status === "warning")
    : rows;

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center gap-2 text-xs">
        <span className={`rounded-md px-2 py-1 font-semibold ${STYLE.ok.badge}`}>
          ✓ {counts.ok} {tr("lineOk", lang)}
        </span>
        <span className={`rounded-md px-2 py-1 font-semibold ${STYLE.warning.badge}`}>
          ? {counts.warning} {tr("lineWarn", lang)}
        </span>
        <span className={`rounded-md px-2 py-1 font-semibold ${STYLE.error.badge}`}>
          ! {counts.error} {tr("lineErr", lang)}
        </span>
        <span className={`rounded-md px-2 py-1 ${STYLE.skip.badge}`}>
          · {counts.skip} {tr("lineSkip", lang)}
        </span>
        <button
          type="button"
          onClick={() => setOnlyProblems((v) => !v)}
          className="ml-auto rounded-lg border border-border bg-card px-3 py-1.5 font-medium transition hover:bg-accent"
        >
          {onlyProblems ? tr("allLines", lang) : tr("onlyProblems", lang)}
        </button>
      </div>

      <p className="text-xs text-muted-foreground">{tr("lineCheckHint", lang)}</p>

      <ul className="scroll-slim max-h-[40rem] space-y-1.5 overflow-auto pr-1">
        {visible.map((r) => {
          const st = STYLE[r.status];
          return (
            <li key={r.no}>
              <button
                type="button"
                onClick={() => onJump?.(r.no)}
                className={`flex w-full gap-3 rounded-xl border px-3 py-2 text-left transition hover:shadow-[var(--shadow-sky)] ${st.row}`}
              >
                <span className="w-8 shrink-0 pt-0.5 text-right font-mono text-[11px] text-muted-foreground">
                  {r.no}
                </span>
                <span
                  className={`mt-0.5 flex size-5 shrink-0 items-center justify-center rounded-md text-[11px] font-bold ${st.dot}`}
                >
                  {r.status === "ok"
                    ? "✓"
                    : r.status === "error"
                      ? "!"
                      : r.status === "warning"
                        ? "?"
                        : "·"}
                </span>
                <span className="min-w-0 flex-1">
                  <code className="block truncate font-mono text-[12.5px] text-foreground">
                    {r.text.trim() || "\u00a0"}
                  </code>
                  {r.reasons.map((d, i) => (
                    <span key={i} className="mt-1 block text-[12px] text-foreground/85">
                      <span className="mr-1.5 rounded bg-secondary px-1.5 py-0.5 text-[10px] tracking-wide text-secondary-foreground uppercase">
                        {d.phase}
                      </span>
                      {lang === "bn" ? d.bn : d.en}
                    </span>
                  ))}
                  {r.status === "error" && r.reasons.length > 0 && (
                    <span className="mt-2 block rounded-lg border border-primary/30 bg-primary/10 px-3 py-2 text-[12px]">
                      <span className="font-semibold text-primary">💡 {tr("fixLabel", lang)}:</span>{" "}
                      <span className="text-foreground/90">
                        {lang === "bn"
                          ? (fixSuggestion(r.reasons[0]!, r.text) ?? genericFix).bn
                          : (fixSuggestion(r.reasons[0]!, r.text) ?? genericFix).en}
                      </span>
                    </span>
                  )}
                </span>
              </button>
            </li>
          );
        })}
      </ul>
    </div>
  );
}
