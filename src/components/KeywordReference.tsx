import { useMemo, useState } from "react";

import type { KeywordPair } from "@/lib/compiler";
import { tr, type Lang } from "@/lib/i18n";

type Group = { en: string; bn: string; rows: { word: string; english: string; note?: string }[] };

/** Static fallback + extra reference rows the backend table does not carry. */
const BUILTINS: Group["rows"] = [
  { word: "printf", english: "printf", note: "print / আউটপুট" },
  { word: "দেখাও", english: "printf", note: "print / আউটপুট" },
  { word: "লেখো", english: "printf", note: "print / আউটপুট" },
  { word: "scanf", english: "scanf", note: "input / ইনপুট" },
  { word: "নাও", english: "scanf", note: "input / ইনপুট" },
  { word: "পড়ো", english: "scanf", note: "input / ইনপুট" },
];

const FORMATS: Group["rows"] = [
  { word: "%d", english: "int", note: "10, ১০" },
  { word: "%f / %.2f", english: "float", note: "3.14" },
  { word: "%c", english: "char", note: "'A'" },
  { word: "%s", english: "string", note: '"text"' },
  { word: "\\n", english: "newline", note: "line break" },
  { word: "\\t", english: "tab", note: "tab space" },
];

const OPERATORS: Group["rows"] = [
  { word: "+  -  *  /  %", english: "arithmetic", note: "যোগ বিয়োগ গুণ ভাগ ভাগশেষ" },
  { word: "==  !=  <  >  <=  >=", english: "relational", note: "তুলনা" },
  { word: "&&  ||  !", english: "logical", note: "যুক্তি" },
  { word: "=  ++  --", english: "assignment", note: "মান বসানো" },
  { word: "&x", english: "address-of", note: "scanf / নাও এ ব্যবহার" },
  { word: "a[i]", english: "array index", note: "অ্যারে" },
];

const NUMERALS: Group["rows"] = [
  { word: "০ ১ ২ ৩ ৪", english: "0 1 2 3 4", note: "বাংলা সংখ্যা চলে" },
  { word: "৫ ৬ ৭ ৮ ৯", english: "5 6 7 8 9", note: "বাংলা সংখ্যা চলে" },
];

const TYPE_WORDS = ["int", "float", "char", "void"];

/** Bilingual keyword / operator reference, grouped and searchable. */
export function KeywordReference({ keywords, lang }: { keywords: KeywordPair[]; lang: Lang }) {
  const [open, setOpen] = useState(false);
  const [q, setQ] = useState("");

  const groups = useMemo<Group[]>(() => {
    const types = keywords.filter((k) => TYPE_WORDS.includes(k.english));
    const flow = keywords.filter((k) => !TYPE_WORDS.includes(k.english));
    return [
      { en: "Data types", bn: "ডেটা টাইপ", rows: types },
      { en: "Control flow", bn: "নিয়ন্ত্রণ", rows: flow },
      { en: "Built-in functions", bn: "বিল্ট-ইন ফাংশন", rows: BUILTINS },
      { en: "Format specifiers", bn: "ফরম্যাট", rows: FORMATS },
      { en: "Operators", bn: "অপারেটর", rows: OPERATORS },
      { en: "Bangla numerals", bn: "বাংলা সংখ্যা", rows: NUMERALS },
    ];
  }, [keywords]);

  const needle = q.trim().toLowerCase();
  const filtered = groups
    .map((g) => ({
      ...g,
      rows: needle
        ? g.rows.filter((r) =>
            `${r.word} ${r.english} ${r.note ?? ""}`.toLowerCase().includes(needle),
          )
        : g.rows,
    }))
    .filter((g) => g.rows.length > 0);

  const total = groups.reduce((n, g) => n + g.rows.length, 0);

  return (
    <div className="panel-surface rounded-2xl border border-border">
      <button
        onClick={() => setOpen((v) => !v)}
        className="flex w-full items-center justify-between gap-2 px-4 py-3 text-left"
      >
        <span className="font-display text-sm font-semibold">{tr("keywords", lang)}</span>
        <span className="ml-auto text-[11px] text-muted-foreground">{total}</span>
        <span className="text-muted-foreground">{open ? "−" : "+"}</span>
      </button>

      {open && (
        <div className="border-t border-border px-4 py-3">
          <input
            value={q}
            onChange={(e) => setQ(e.target.value)}
            placeholder={lang === "bn" ? "খুঁজুন…" : "Search…"}
            aria-label={lang === "bn" ? "কীওয়ার্ড খুঁজুন" : "Search keywords"}
            className="mb-3 w-full rounded-lg border border-border bg-card px-3 py-1.5 text-xs outline-none focus:border-primary"
          />
          <div className="scroll-slim max-h-96 space-y-4 overflow-auto pr-1">
            {filtered.map((g) => (
              <div key={g.en}>
                <p className="mb-1.5 text-[11px] font-semibold tracking-wide text-muted-foreground uppercase">
                  {lang === "bn" ? g.bn : g.en}
                </p>
                <div className="grid gap-x-6 gap-y-1 sm:grid-cols-2">
                  {g.rows.map((r, i) => (
                    <div
                      key={`${r.word}-${i}`}
                      className="flex items-baseline justify-between gap-2 border-b border-border/50 py-0.5 text-sm"
                    >
                      <span className="font-mono font-medium text-primary">{r.word}</span>
                      <span className="font-mono text-[11px] text-muted-foreground">
                        {r.note ?? r.english}
                      </span>
                    </div>
                  ))}
                </div>
              </div>
            ))}
            {!filtered.length && (
              <p className="py-4 text-center text-xs text-muted-foreground">—</p>
            )}
          </div>
        </div>
      )}
    </div>
  );
}
