import { useState } from "react";

import type { Lang } from "@/lib/i18n";
import { tr } from "@/lib/i18n";

/** Monospace viewer used by every phase panel, with a copy button. */
export function CodeView({ text, lang }: { text: string; lang: Lang }) {
  const [copied, setCopied] = useState(false);
  const body = text?.trim() ? text : "—";

  return (
    <div className="group relative">
      <button
        type="button"
        onClick={() => {
          void navigator.clipboard.writeText(body);
          setCopied(true);
          setTimeout(() => setCopied(false), 1200);
        }}
        className="absolute top-2 right-2 z-10 rounded-md border border-white/15 bg-white/10 px-2 py-1 text-[11px] text-code-fg opacity-0 transition group-hover:opacity-100 hover:bg-white/20"
      >
        {copied ? tr("copied", lang) : tr("copy", lang)}
      </button>
      <pre className="scroll-slim max-h-[30rem] overflow-auto rounded-xl border border-border bg-code-bg px-4 py-3 font-mono text-[12.5px] leading-6 whitespace-pre text-code-fg">
        {body}
      </pre>
    </div>
  );
}
