// Shared helpers for conformance runners.
import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

export interface Case {
  name: string;
  inputs: Record<string, unknown>;
  outputs?: Record<string, unknown>;
  error?: true;
}

export interface Suite {
  file: string;
  name: string;
  program: unknown;
  cases?: Case[];
  compile_error?: string;
}

export const CASES_DIR = join(import.meta.dirname, "cases");

export function loadSuites(filter?: string): Suite[] {
  return readdirSync(CASES_DIR)
    .filter((f) => f.endsWith(".json") && (!filter || f.includes(filter)))
    .sort()
    .map((f) => ({ file: f, ...JSON.parse(readFileSync(join(CASES_DIR, f), "utf8")) }));
}

/** Deep equality where numbers compare by value (3 == 3.0). */
export function same(a: unknown, b: unknown): boolean {
  if (typeof a === "number" && typeof b === "number") return a === b || (Number.isNaN(a) && Number.isNaN(b));
  if (Array.isArray(a) && Array.isArray(b)) return a.length === b.length && a.every((x, i) => same(x, b[i]));
  if (a && b && typeof a === "object" && typeof b === "object" && !Array.isArray(a) && !Array.isArray(b)) {
    const ka = Object.keys(a), kb = Object.keys(b);
    return ka.length === kb.length && ka.every((k) => same((a as any)[k], (b as any)[k]));
  }
  return a === b;
}

export class Report {
  passed = 0;
  failures: string[] = [];
  ok() { this.passed++; }
  fail(msg: string) { this.failures.push(msg); }
  print(label: string): number {
    for (const f of this.failures) console.log(`FAIL ${f}`);
    console.log(`${label}: ${this.passed} passed, ${this.failures.length} failed`);
    return this.failures.length ? 1 : 0;
  }
}
