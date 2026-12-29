// Read the version of the program. A release has the same number in two places:
// package.blood (Windows shows it) and `VERSION` in src/update.blood (the program compares it with a new release).
// tools/installer.mjs and tools/release.mjs use this file.

import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname, "..");

// Give the first match of `pattern` in a file, or stop with a message.
function find(name, pattern) {
  const found = readFileSync(join(root, name), "utf8").match(pattern);
  if (!found) throw new Error(`cannot find ${pattern} in ${name}`);
  return found[1];
}

// Give the version, or stop when the two numbers differ.
export function readVersion() {
  const inPackage = find("package.blood", /version:\s*"([0-9.]+)"/);
  const inProgram = find("src/update.blood", /const VERSION: str = "([0-9.]+)"/);
  if (inPackage !== inProgram) {
    throw new Error(`package.blood has version ${inPackage}, but src/update.blood has ${inProgram}. Make them equal and build again.`);
  }
  return inPackage;
}
