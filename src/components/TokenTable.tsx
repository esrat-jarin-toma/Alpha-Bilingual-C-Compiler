import type { Token } from "@/lib/compiler";
import type { Lang } from "@/lib/i18n";
import { tr } from "@/lib/i18n";

const KIND_TONE: Record<string, string> = {
  keyword: "bg-primary/15 text-primary",
  identifier: "bg-chart-3/15 text-chart-3",
  number: "bg-chart-4/20 text-chart-4",
  string: "bg-chart-5/15 text-chart-5",
  operator: "bg-secondary text-secondary-foreground",
  punctuator: "bg-secondary text-secondary-foreground",
};

export function TokenTable({ tokens, lang }: { tokens: Token[]; lang: Lang }) {
  return (
    <div className="scroll-slim max-h-[30rem] overflow-auto rounded-xl border border-border">
      <table className="w-full border-collapse text-sm">
        <thead className="sticky top-0 z-10 bg-secondary/90 backdrop-blur">
          <tr className="text-left text-[11px] tracking-wider text-secondary-foreground uppercase">
            <th className="px-3 py-2 font-semibold">#</th>
            <th className="px-3 py-2 font-semibold">{tr("lexeme", lang)}</th>
            <th className="px-3 py-2 font-semibold">{tr("kind", lang)}</th>
            <th className="px-3 py-2 font-semibold">{tr("note", lang)}</th>
            <th className="px-3 py-2 text-right font-semibold">
              {tr("line", lang)}:{tr("col", lang)}
            </th>
          </tr>
        </thead>
        <tbody>
          {tokens.map((tk, i) => (
            <tr key={i} className="border-t border-border/70 even:bg-muted/40">
              <td className="px-3 py-1.5 font-mono text-xs text-muted-foreground">{i + 1}</td>
              <td className="px-3 py-1.5 font-mono font-medium break-all">{tk.lexeme}</td>
              <td className="px-3 py-1.5">
                <span
                  className={`rounded px-2 py-0.5 text-xs font-medium ${
                    KIND_TONE[tk.kind] ?? "bg-muted text-muted-foreground"
                  }`}
                >
                  {tk.kind}
                </span>
              </td>
              <td className="px-3 py-1.5 text-xs text-muted-foreground">{tk.note || "—"}</td>
              <td className="px-3 py-1.5 text-right font-mono text-xs text-muted-foreground">
                {tk.line}:{tk.col}
              </td>
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}
