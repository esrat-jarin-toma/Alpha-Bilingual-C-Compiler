import type { Symbol as Sym } from "@/lib/compiler";
import type { Lang } from "@/lib/i18n";
import { tr } from "@/lib/i18n";

export function SymbolTable({ symbols, lang }: { symbols: Sym[]; lang: Lang }) {
  if (symbols.length === 0) {
    return (
      <p className="rounded-xl border border-dashed border-border px-4 py-8 text-center text-sm text-muted-foreground">
        —
      </p>
    );
  }
  return (
    <div className="scroll-slim max-h-[30rem] overflow-auto rounded-xl border border-border">
      <table className="w-full border-collapse text-sm">
        <thead className="sticky top-0 z-10 bg-secondary/90 backdrop-blur">
          <tr className="text-left text-[11px] tracking-wider text-secondary-foreground uppercase">
            <th className="px-3 py-2 font-semibold">{tr("name", lang)}</th>
            <th className="px-3 py-2 font-semibold">{tr("type", lang)}</th>
            <th className="px-3 py-2 font-semibold">{tr("category", lang)}</th>
            <th className="px-3 py-2 font-semibold">{tr("scope", lang)}</th>
            <th className="px-3 py-2 text-right font-semibold">{tr("line", lang)}</th>
            <th className="px-3 py-2 text-right font-semibold">{tr("size", lang)}</th>
            <th className="px-3 py-2 text-right font-semibold">{tr("offset", lang)}</th>
          </tr>
        </thead>
        <tbody>
          {symbols.map((s, i) => (
            <tr key={i} className="border-t border-border/70 even:bg-muted/40">
              <td className="px-3 py-1.5 font-mono font-medium break-all">{s.name}</td>
              <td className="px-3 py-1.5 font-mono text-xs text-primary">{s.type}</td>
              <td className="px-3 py-1.5 text-xs">
                <span className="rounded bg-secondary px-2 py-0.5 text-secondary-foreground">
                  {s.kind}
                </span>
              </td>
              <td className="px-3 py-1.5 text-xs text-muted-foreground">{s.scope}</td>
              <td className="px-3 py-1.5 text-right font-mono text-xs text-muted-foreground">
                {s.line}
              </td>
              <td className="px-3 py-1.5 text-right font-mono text-xs text-muted-foreground">
                {s.size < 0 ? "var" : s.size}
              </td>
              <td className="px-3 py-1.5 text-right font-mono text-xs text-muted-foreground">
                {s.offset}
              </td>
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}
