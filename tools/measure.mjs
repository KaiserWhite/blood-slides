// Measure memory use and open time of blood-slides.exe.
// Use: node tools/measure.mjs [--wait seconds] [--runs count] [file ...]
// The word "empty" measures a window without a file. Example:
//   node tools/measure.mjs empty photo.jpg anim.gif
//
// For each run the script starts the program, waits, reads the memory numbers and stops the program.
// The program prints "window" and "picture" with `--report` (see `report` in src/main.blood).
// The time starts before Windows creates the process, so it includes the program load.
// "picture" means that the program gave the frame to Windows. The screen shows it at the next refresh.

import { spawn, spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { basename, resolve } from "node:path";
import { setTimeout as sleep } from "node:timers/promises";

const exe = resolve(import.meta.dirname, "..", "blood-slides.exe");
const MB = 1024 * 1024;

// Read the options. Everything else is a file name or "empty".
function readOptions(argv) {
  const options = { wait: 3, runs: 3, files: [] };
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === "--wait") options.wait = Number(argv[++i]);
    else if (argv[i] === "--runs") options.runs = Number(argv[++i]);
    else options.files.push(argv[i]);
  }
  if (options.files.length === 0) options.files.push("empty");
  return options;
}

// Ask Windows for the memory numbers of one process.
function readMemory(pid) {
  const script = `$p = Get-Process -Id ${pid}; "$($p.PrivateMemorySize64) $($p.WorkingSet64) $($p.PeakWorkingSet64)"`;
  const run = spawnSync("powershell.exe", ["-NoProfile", "-Command", script], { encoding: "utf8" });
  const [priv, working, peak] = run.stdout.trim().split(" ").map((n) => Number(n) / MB);
  return { priv, working, peak };
}

// Start the program once and return its numbers.
async function runOnce(file, wait) {
  const args = file === "empty" ? ["--report"] : [resolve(file), "--report"];
  const times = {};
  const start = performance.now();
  const child = spawn(exe, args, { stdio: ["ignore", "ignore", "pipe"] });
  child.stderr.setEncoding("utf8");
  child.stderr.on("data", (text) => {
    for (const step of text.split(/\s+/).filter(Boolean)) times[step] ??= performance.now() - start;
  });
  await sleep(wait * 1000);
  if (child.exitCode !== null) throw new Error(`The program stopped early with code ${child.exitCode}`);
  const memory = readMemory(child.pid);
  child.kill();
  return { ...memory, window: times.window, picture: times.picture };
}

// Give the middle value. One slow run does not change it.
function median(values) {
  const sorted = values.filter((v) => v !== undefined).sort((a, b) => a - b);
  return sorted.length === 0 ? undefined : sorted[Math.floor(sorted.length / 2)];
}

const show = (value, unit) => (value === undefined ? "-" : `${value.toFixed(0)} ${unit}`);

// Measure each file and print one line with the middle values.
async function main() {
  if (!existsSync(exe)) throw new Error("blood-slides.exe is missing. Run: npm run build");
  const options = readOptions(process.argv.slice(2));
  for (const file of options.files) {
    const runs = [];
    for (let i = 0; i < options.runs; i++) runs.push(await runOnce(file, options.wait));
    const mid = (key) => median(runs.map((r) => r[key]));
    console.log(
      `${basename(file)}: private ${show(mid("priv"), "MB")}, working set ${show(mid("working"), "MB")}, ` +
      `peak working set ${show(mid("peak"), "MB")}, window ${show(mid("window"), "ms")}, picture ${show(mid("picture"), "ms")}`,
    );
  }
}

await main();
