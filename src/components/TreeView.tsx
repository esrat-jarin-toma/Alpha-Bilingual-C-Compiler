import { useMemo, useState } from "react";

import type { Lang } from "@/lib/i18n";
import { tr } from "@/lib/i18n";

type TNode = {
  id: string;
  name: string;
  detail: string;
  type: string;
  line: string;
  kids: TNode[];
};

/** Parses the ASCII tree produced by the C backend (ast.c) into real nodes. */
function parseTree(text: string): TNode[] {
  const roots: TNode[] = [];
  const stack: { depth: number; node: TNode }[] = [];
  let counter = 0;

  for (const raw of text.split("\n")) {
    if (!raw.trim()) continue;
    let idx = raw.indexOf("|-- ");
    if (idx < 0) idx = raw.indexOf("`-- ");
    const depth = idx < 0 ? 0 : Math.floor(idx / 4) + 1;
    const label = idx < 0 ? raw.trim() : raw.slice(idx + 4);

    const lineMatch = label.match(/\(line (\d+)\)\s*$/);
    let rest = lineMatch ? label.slice(0, lineMatch.index).trimEnd() : label.trim();
    const typeMatch = rest.match(/:\s*([A-Za-z_][\w*[\]]*)\s*$/);
    if (typeMatch) rest = rest.slice(0, typeMatch.index).trimEnd();
    const parts = rest.split(/\s{2,}/);

    const node: TNode = {
      id: `n${counter++}`,
      name: parts[0]?.trim() ?? rest,
      detail: parts.slice(1).join(" ").trim(),
      type: typeMatch?.[1] ?? "",
      line: lineMatch?.[1] ?? "",
      kids: [],
    };

    while (stack.length && stack[stack.length - 1]!.depth >= depth) stack.pop();
    if (!stack.length) roots.push(node);
    else stack[stack.length - 1]!.node.kids.push(node);
    stack.push({ depth, node });
  }
  return roots;
}

function collectIds(nodes: TNode[], out: string[] = []): string[] {
  for (const n of nodes) {
    out.push(n.id);
    collectIds(n.kids, out);
  }
  return out;
}

function Branch({
  node,
  open,
  toggle,
  depth,
}: {
  node: TNode;
  open: Set<string>;
  toggle: (id: string) => void;
  depth: number;
}) {
  const expanded = open.has(node.id);
  const hasKids = node.kids.length > 0;

  return (
    <li className="relative">
      <div
        className="group flex items-center gap-2 rounded-md px-1 py-0.5 hover:bg-accent/50"
        style={{ paddingLeft: depth ? 4 : 0 }}
      >
        <button
          type="button"
          onClick={() => hasKids && toggle(node.id)}
          aria-label={expanded ? "Collapse" : "Expand"}
          className={`flex size-4 shrink-0 items-center justify-center rounded text-[10px] ${
            hasKids
              ? "border border-border bg-card text-muted-foreground hover:border-primary hover:text-primary"
              : "text-muted-foreground/40"
          }`}
        >
          {hasKids ? (expanded ? "−" : "+") : "•"}
        </button>
        <span className="font-mono text-[12.5px] font-semibold text-primary">{node.name}</span>
        {node.detail && (
          <span className="font-mono text-[12.5px] text-foreground">{node.detail}</span>
        )}
        {node.type && (
          <span className="rounded bg-success/15 px-1.5 py-0.5 font-mono text-[10.5px] font-semibold text-success">
            {node.type}
          </span>
        )}
        {node.line && (
          <span className="ml-auto shrink-0 font-mono text-[10.5px] text-muted-foreground opacity-60">
            L{node.line}
          </span>
        )}
      </div>
      {hasKids && expanded && (
        <ul className="ml-[9px] border-l border-border pl-3">
          {node.kids.map((k) => (
            <Branch key={k.id} node={k} open={open} toggle={toggle} depth={depth + 1} />
          ))}
        </ul>
      )}
    </li>
  );
}

/** Interactive, collapsible tree view for the syntax and semantic phases. */
export function TreeView({ text, lang }: { text: string; lang: Lang }) {
  const roots = useMemo(() => parseTree(text ?? ""), [text]);
  const allIds = useMemo(() => collectIds(roots), [roots]);
  const [open, setOpen] = useState<Set<string>>(() => new Set(allIds));
  const [raw, setRaw] = useState(false);
  const [key, setKey] = useState(text);

  if (key !== text) {
    setKey(text);
    setOpen(new Set(allIds));
  }

  const toggle = (id: string) =>
    setOpen((prev) => {
      const next = new Set(prev);
      if (next.has(id)) next.delete(id);
      else next.add(id);
      return next;
    });

  if (!roots.length) {
    return (
      <p className="rounded-xl border border-dashed border-border px-4 py-10 text-center text-sm text-muted-foreground">
        —
      </p>
    );
  }

  return (
    <div className="rounded-xl border border-border bg-card">
      <div className="flex flex-wrap items-center gap-2 border-b border-border px-3 py-2">
        <span className="text-xs font-semibold">{tr("treeView", lang)}</span>
        <span className="text-[11px] text-muted-foreground">
          {allIds.length} {tr("nodesLabel", lang)}
        </span>
        <div className="ml-auto flex gap-1">
          <button
            type="button"
            onClick={() => setOpen(new Set(allIds))}
            className="rounded-md border border-border px-2 py-1 text-[11px] hover:bg-accent"
          >
            {tr("expandAll", lang)}
          </button>
          <button
            type="button"
            onClick={() => setOpen(new Set())}
            className="rounded-md border border-border px-2 py-1 text-[11px] hover:bg-accent"
          >
            {tr("collapseAll", lang)}
          </button>
          <button
            type="button"
            onClick={() => setRaw((v) => !v)}
            className="rounded-md border border-border px-2 py-1 text-[11px] hover:bg-accent"
          >
            {raw ? tr("treeView", lang) : tr("rawView", lang)}
          </button>
        </div>
      </div>
      {raw ? (
        <pre className="scroll-slim max-h-[30rem] overflow-auto rounded-b-xl bg-code-bg px-4 py-3 font-mono text-[12.5px] leading-6 whitespace-pre text-code-fg">
          {text}
        </pre>
      ) : (
        <ul className="scroll-slim max-h-[30rem] overflow-auto px-3 py-2">
          {roots.map((r) => (
            <Branch key={r.id} node={r} open={open} toggle={toggle} depth={0} />
          ))}
        </ul>
      )}
    </div>
  );
}
