// Build tests/browse_check.blood and run it. It opens a real window, so it needs a screen.
// Use: node tools/browse.mjs photo <new file>
//      node tools/browse.mjs same <prefix for screenshots> <reference> <files>
//      node tools/browse.mjs input <file> <prefix for screenshots>
//      node tools/browse.mjs steps <file> <count> [pause in turns of about 16 ms]
// `steps` prints the time from the Right key to the new picture, and the memory after some steps.

import { spawn, spawnSync } from "node:child_process";
import { mkdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { createInterface } from "node:readline";

const root = resolve(import.meta.dirname, "..");
const exe = join(root, "_local", "browse_check.exe");

// Build the check program. Blood does no work when nothing changed.
function build() {
  mkdirSync(join(root, "_local"), { recursive: true });
  const args = [join(root, "tools", "blood.mjs"), "build", "slides.browse_check.main", "--release", "-o", exe];
  if (spawnSync("node", args, { cwd: root, stdio: "inherit" }).status !== 0) process.exit(1);
}

// Ask Windows for the private bytes of one process, in MB.
function privateMegabytes(pid) {
  const run = spawnSync("powershell.exe", ["-NoProfile", "-Command", `(Get-Process -Id ${pid}).PrivateMemorySize64`], { encoding: "utf8" });
  return (Number(run.stdout) / 1024 / 1024).toFixed(1);
}

// Give the value at a part of the sorted list: 0.5 is the middle value, 1 is the largest value.
function part(values, share) {
  const sorted = [...values].sort((a, b) => a - b);
  return sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * share))];
}

// Collect the times. Each file has its own line, because a video opens in a different way than a photo.
const times = new Map();
function addStep([, , us, ...title]) {
  const name = title.join(" ");
  times.set(name, [...(times.get(name) ?? []), Number(us) / 1000]);
}

function printTimes() {
  for (const [name, list] of times) {
    console.log(`${name}: middle ${part(list, 0.5).toFixed(0)} ms, largest ${part(list, 1).toFixed(0)} ms, ${list.length} steps`);
  }
}

// Run the check program and handle each line that it prints.
function run(args) {
  const child = spawn(exe, args, { cwd: root, stdio: ["ignore", "inherit", "pipe"] });
  createInterface({ input: child.stderr }).on("line", (line) => {
    const words = line.split(" ");
    if (words[0] === "step") addStep(words);
    else if (words[0] === "memory") console.log(`private bytes after ${words[1]} steps: ${privateMegabytes(child.pid)} MB`);
    else console.log(line);
  });
  child.on("close", (code) => {
    printTimes();
    console.log(`exit code ${code}`);
    process.exitCode = code ?? 1;
  });
}

build();
run(process.argv.slice(2));
