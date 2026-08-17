# Backend — `src/server/`

This folder contains the **only backend code** in the project. It is the SSR
(server-side rendering) entry for the deployment host (Vercel). The compiler
itself runs **entirely in the browser** — the backend never compiles anything.

---

## What was done

### `server.ts` — SSR entry

The TanStack Start server entry. Every incoming request goes through a
`fetch` handler that:

1. Resolves the server entry and processes the request normally.
2. **Normalizes catastrophic failures**: h3 (the HTTP framework) swallows
   in-handler exceptions into a generic JSON 500 body like
   `{"unhandled":true,"message":"HTTPError"}`. This wrapper detects that shape
   and replaces it with a friendly HTML error page, while logging the real
   error (recovered from `error-capture.ts`).
3. Falls back to the error page for any other unexpected exception.

### `start.ts` — Start instance + middleware

Creates the TanStack Start instance and registers two server middlewares:

- **`errorMiddleware`** — catches unhandled server errors; re-throws errors
  that already carry an HTTP `statusCode` (let those pass through), otherwise
  returns a clean 500 HTML page instead of a bare JSON body.
- **`csrfMiddleware`** — Cross-Site Request Forgery protection for server
  functions. TanStack Start installs this automatically when `src/start.ts`
  is absent; defining the file opts out, so it is re-added explicitly to keep
  server functions safe from cross-site requests.

### `error-capture.ts` — capturing the real error

h3's serialized error has no stack and no cause. This module:

- Wraps `console.error` so any `Error` that is logged is:
  1. recorded for later recovery, and
  2. expanded into a string that preserves the message, stack, and the full
     cause chain (up to 5 levels / 8 KB).
- Listens for global `error` and `unhandledrejection` events and records those
  too.
- Exposes `consumeLastCapturedError()` so `server.ts` can re-log the original
  error even after h3 swallowed it. Records expire after 5 seconds.

### `error-page.ts` — fallback page

A small self-contained HTML page ("This page didn't load") used whenever the
SSR shell cannot be rendered. No external assets — it works even if the
bundle is broken.

---

## What was NOT done

- **No server functions (`createServerFn`) and no API routes.** The compiler is
  100% client-side; the backend only renders the initial HTML shell.
- No database, no users, no authentication, no analytics, no rate limiting.

---

## How it is wired in

- `vite.config.ts` → `tanstackStart({ server: { entry: "server/server" } })`
  points the build at `src/server/server.ts`.
- `src/routeTree.gen.ts` imports `startInstance` from `src/server/start.ts` for
  the TanStack Start router registration.
