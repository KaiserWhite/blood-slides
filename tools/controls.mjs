// Build tests/controls_check.blood and run it. It opens a real window, so it needs a screen.
// Do not move the mouse over the window during a check.
// Use: node tools/controls.mjs photo <file> <prefix for screenshots>
//      node tools/controls.mjs late <file>
//      node tools/controls.mjs memory <file>
//      node tools/controls.mjs rest <file>
//      node tools/controls.mjs idle <file> [seconds]
// `memory` prints the private bytes before, during and after a scroll through all files of the folder.
// `rest` shows the controls, waits until they hide, and prints the processor time of the next 20 seconds.
// `idle` starts blood-slides.exe and prints its processor time while nobody touches it.

import { spawn, spawnSync } from "node:child_process";
import { mkdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { setTimeout as sleep } from "node:timers/promises";

const root = resolve(import.meta.dirname, "..");
const exe = join(root, "_local", "controls_check.exe");

// Build the check program. Blood does no work when nothing changed.
function build() {
  mkdirSync(join(root, "_local"), { recursive: true });
  const args = [join(root, "tools", "blood.mjs"), "build", "slides.controls_check.main", "--release", "-o", exe];
  if (spawnSync("node", args, { cwd: root, stdio: "inherit" }).status !== 0) process.exit(1);
}

// Ask Windows for the private bytes (in MB) and the processor time (in ms) of a process.
function ask(pid) {
  const script = `$p = Get-Process -Id ${pid}; $p.PrivateMemorySize64 / 1MB; $p.TotalProcessorTime.TotalMilliseconds`;
  const run = spawnSync("powershell.exe", ["-NoProfile", "-Command", script], { encoding: "utf8" });
  return run.stdout.trim().split(/\s+/).map(Number);
}

// Run the check program. A line with "memory" asks for the private bytes and the processor time at that moment.
function run(args) {
  const child = spawn(exe, args, { cwd: root, stdio: ["ignore", "inherit", "pipe"] });
  createInterface({ input: child.stderr }).on("line", (line) => {
    if (!line.startsWith("memory ")) return console.log(line);
    const [bytes, time] = ask(child.pid);
    console.log(`${bytes.toFixed(1)} MB, processor time ${time} ms: ${line.slice(7)}`);
  });
  child.on("close", (code) => {
    console.log(`exit code ${code}`);
    process.exitCode = code ?? 1;
  });
}

// Measure the processor time of the program. The first 4 seconds are the start and do not count.
async function idle(file, seconds) {
  const child = spawn(join(root, "blood-slides.exe"), [resolve(file)], { stdio: "ignore" });
  await sleep(4000);
  const [, before] = ask(child.pid);
  await sleep(seconds * 1000);
  const [bytes, after] = ask(child.pid);
  child.kill();
  console.log(`processor time in ${seconds} s: ${after - before} ms, private bytes ${bytes.toFixed(1)} MB`);
}

const [command, ...rest] = process.argv.slice(2);
if (command === "idle") {
  await idle(rest[0], Number(rest[1] ?? 20));
} else {
  build();
  run([command, ...rest]);
}
