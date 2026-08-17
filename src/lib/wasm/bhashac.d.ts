declare const Module: (options?: Record<string, unknown>) => Promise<{
  ccall: (name: string, ret: string | null, argTypes: string[], args: unknown[]) => unknown;
  UTF8ToString: (ptr: number) => string;
}>;
export default Module;
