// Check the cyclomatic complexity of each function. The limit is 10 (see AGENTS.md).
// Use: node tools/complexity.mjs [files]      Without files, it checks all .blood and .c files.
// package.json calls this file from `npm test`.
//
// The tool `lizard` does the count. It does not know Blood, so this script gives it copies
// with the .rs extension. Blood and Rust functions look almost the same.
// `lizard` misses a function that has a `needs` or `fails` clause. The copies have no such clauses.
// The script compares the function names in the source and in the `lizard` output.
// A difference means that `lizard` missed a function, and the check fails.
//
// A `match` counts one branch for each arm after the first. `lizard` 1.26.2 does this, but other versions
// can differ. The script uses exactly that version, and `SAMPLE` proves the count in each run.
// `lizard` reads .c files directly. A C function has no name comparison.

import { spawnSync } from "node:child_process";
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, extname, join, relative, resolve } from "node:path";

const LIMIT = 10;
const LIZARD = "lizard@1.26.2";

// A function with a known complexity: 1, plus 3 for the arms after the first, plus 1 for the `if`.
const SAMPLE = "fn sample(n: u64) -> u64 {\n  match n {\n    .A { x } => 1\n    .B => { if x { 2 } }\n    .C => 3\n    _ => 4\n  }\n}\n";
const SAMPLE_COMPLEXITY = 5;
const root = resolve(import.meta.dirname, "..");
const SKIP = new Set([".git", ".blood", "_local", "node_modules"]);

// Find all .blood and .c files below a folder.
function findSources(dir) {
  return readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
    if (SKIP.has(entry.name)) return [];
    const path = join(dir, entry.name);
    if (entry.isDirectory()) return findSources(path);
    return [".blood", ".c"].includes(extname(entry.name)) ? [path] : [];
  });
}

// Remove comments and the text inside strings. A word such as "fn" in a comment is not code.
// The line breaks stay, so line numbers in the `lizard` output stay correct.
function stripText(source) {
  return source.replace(/"(?:\\.|[^"\\\n])*"|\/\/[^\n]*/g, (hit) => (hit.startsWith("//") ? "" : '""'));
}

// Remove `needs { .. }` and `fails { .. }`. These clauses contain no nested braces.
function stripClauses(code) {
  return code.replace(/\b(?:needs|fails)\s*\{[^{}]*\}/g, "");
}

// Remove the inside of `extern service X { .. }`. It declares C functions, which have no Blood body.
// The line breaks stay, so line numbers stay correct.
function stripExterns(code) {
  return code.replace(/\bextern\s+service\s+\w+\s*\{[^{}]*\}/g, (hit) => hit.replace(/[^\n]/g, ""));
}

// List the function names. `Type.name` becomes `name`, because `lizard` reports the last part.
function functionNames(code) {
  return [...code.matchAll(/\bfn\s+([\w.#]+)\s*(?:<[^(]*>)?\s*\(/g)].map((hit) => hit[1].split(".").pop());
}

// Read one line of CSV. A field can have quotes around it.
function csvFields(line) {
  return [...line.matchAll(/("(?:[^"]|"")*"|[^,]*)(?:,|$)/g)].map((hit) => hit[1].replace(/^"|"$/g, ""));
}

// Run `lizard` and return one record for each function.
// The columns are: lines, complexity, tokens, parameters, length, location, file, name, ...
function runLizard(paths) {
  const run = spawnSync("uvx", [LIZARD, "-C", String(LIMIT), "--csv", ...paths], { encoding: "utf8" });
  if (run.error || !run.stdout) {
    console.error(`lizard did not run: ${run.error ?? run.stderr}`);
    process.exit(1);
  }
  return run.stdout.split(/\r?\n/).filter(Boolean).map(csvFields).map((f) => ({
    complexity: Number(f[1]), file: resolve(f[6]), name: f[7].split(/::|\./).pop(), line: f[9],
  }));
}

// Write the copy of one Blood file. A number in the name keeps equal file names apart.
function makeCopy(path, index, folder) {
  const code = stripExterns(stripClauses(stripText(readFileSync(path, "utf8"))));
  const copy = join(folder, `${index}-${basename(path, ".blood")}.rs`);
  writeFileSync(copy, code);
  return { path, copy, names: functionNames(code) };
}

// Write the sample next to the copies.
function makeSample(folder) {
  const copy = join(folder, "sample.rs");
  writeFileSync(copy, SAMPLE);
  return copy;
}

// Take the sample out of the records and check its count. A wrong count makes all other counts useless.
function sampleProblem(copy, records) {
  const at = records.findIndex((r) => r.file === resolve(copy));
  const [found] = at < 0 ? [] : records.splice(at, 1);
  if (found?.complexity === SAMPLE_COMPLEXITY) return [];
  return [`${LIZARD} gives ${found?.complexity} for the sample. The correct count is ${SAMPLE_COMPLEXITY}.`];
}

// Compare the names in one source file with the `lizard` records for its copy.
function countProblem(item, records) {
  const seen = records.filter((r) => r.file === resolve(item.copy)).map((r) => r.name);
  const same = [...item.names].sort().join() === [...seen].sort().join();
  if (same) return [];
  return [`${relative(root, item.path)}: the source has ${item.names.length} functions, lizard found ${seen.length}`];
}

// List the functions above the limit.
function limitProblems(records, items) {
  return records.filter((r) => !(r.complexity <= LIMIT)).map((r) => {
    const item = items.find((i) => resolve(i.copy) === r.file);
    return `${relative(root, item?.path ?? r.file)}:${r.line} ${r.name} has complexity ${r.complexity}. The limit is ${LIMIT}.`;
  });
}

// Make the copies, run the check, and remove the folder with the copies.
function main() {
  const given = process.argv.slice(2).map((p) => resolve(p));
  const sources = given.length > 0 ? given : findSources(root);
  const folder = mkdtempSync(join(tmpdir(), "slides-complexity-"));
  try {
    mkdirSync(folder, { recursive: true });
    const items = sources.filter((p) => extname(p) === ".blood").map((p, i) => makeCopy(p, i, folder));
    const others = sources.filter((p) => extname(p) !== ".blood");
    const sample = makeSample(folder);
    const records = runLizard([sample, ...items.map((i) => i.copy), ...others]);
    const problems = [...sampleProblem(sample, records), ...items.flatMap((i) => countProblem(i, records)), ...limitProblems(records, items)];
    problems.forEach((p) => console.error(`complexity: ${p}`));
    const expected = items.reduce((sum, i) => sum + i.names.length, 0);
    const worst = Math.max(0, ...records.map((r) => r.complexity));
    console.log(`complexity: ${records.length} functions, ${expected} in Blood source, highest ${worst}, limit ${LIMIT}`);
    return problems.length > 0 ? 1 : 0;
  } finally {
    rmSync(folder, { recursive: true, force: true });
  }
}

process.exitCode = main();
