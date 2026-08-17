import { forwardRef, useEffect, useImperativeHandle, useRef } from "react";

import { splitLines } from "@/lib/utils";

type Props = {
  value: string;
  onChange: (v: string) => void;
  errorLines: number[];
  ariaLabel: string;
};

export type CodeEditorHandle = {
  scrollToLine: (n: number) => void;
};

/** Height of one line in the editor (leading-6 = 24px). */
const LINE_HEIGHT = 24;
/** Height of the whole editor box (38rem). */
const EDITOR_HEIGHT = "38rem";

/** Plain textarea editor with a synced gutter and error line highlighting. */
export const CodeEditor = forwardRef<CodeEditorHandle, Props>(function CodeEditor(
  { value, onChange, errorLines, ariaLabel },
  ref,
) {
  const taRef = useRef<HTMLTextAreaElement>(null);
  const gutterInnerRef = useRef<HTMLDivElement>(null);
  const lines = splitLines(value);

  useImperativeHandle(ref, () => ({
    scrollToLine: (n: number) => {
      const ta = taRef.current;
      if (!ta) return;
      ta.scrollTop = Math.max(0, (n - 1) * LINE_HEIGHT - 24);
    },
  }));

  useEffect(() => {
    const ta = taRef.current;
    const inner = gutterInnerRef.current;
    if (!ta || !inner) return;
    // The gutter is transformed by the same amount as the textarea scrolls,
    // so line numbers always stay glued to their code lines.
    const sync = () => {
      inner.style.transform = `translateY(${-ta.scrollTop}px)`;
    };
    sync();
    ta.addEventListener("scroll", sync);
    return () => ta.removeEventListener("scroll", sync);
  }, []);

  const handleKey = (e: React.KeyboardEvent<HTMLTextAreaElement>) => {
    if (e.key !== "Tab") return;
    e.preventDefault();
    const ta = e.currentTarget;
    const s = ta.selectionStart;
    const next = value.slice(0, s) + "    " + value.slice(ta.selectionEnd);
    onChange(next);
    requestAnimationFrame(() => {
      ta.selectionStart = ta.selectionEnd = s + 4;
    });
  };

  const gutterWidth = Math.max(48, String(lines.length).length * 9 + 24);

  return (
    <div
      className="relative flex overflow-hidden rounded-xl border border-border bg-code-bg font-mono text-[13px] leading-6"
      style={{ height: EDITOR_HEIGHT }}
    >
      <div
        aria-hidden
        className="shrink-0 overflow-hidden border-r border-white/10 bg-black/20 py-3 text-right select-none"
        style={{ width: gutterWidth, height: EDITOR_HEIGHT }}
      >
        <div ref={gutterInnerRef} className="will-change-transform">
          {lines.map((_, i) => (
            <div
              key={i}
              className={
                errorLines.includes(i + 1)
                  ? "bg-destructive/30 px-3 text-code-fg"
                  : "px-3 text-code-fg/40"
              }
            >
              {i + 1}
            </div>
          ))}
        </div>
      </div>
      <textarea
        ref={taRef}
        aria-label={ariaLabel}
        spellCheck={false}
        wrap="off"
        value={value}
        onChange={(e) => onChange(e.target.value)}
        onKeyDown={handleKey}
        className="scroll-slim w-full resize-none bg-transparent px-4 py-3 text-code-fg caret-primary outline-none"
        style={{ height: EDITOR_HEIGHT }}
      />
    </div>
  );
});
