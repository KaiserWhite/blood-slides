// Publish the setup program as a release on GitHub. Installed copies then find it (src/update.blood).
// Use:  node tools/release.mjs         checks everything and prints what it would do
//       node tools/release.mjs --yes   makes the release. Everybody can then download it.
// Run first:  npm test, npm run build, npm run installer
// The GitHub program `gh` does the upload with the account of the user.

import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { readVersion } from "./version.mjs";

const root = resolve(import.meta.dirname, "..");
// The same repo as `API` and `FILES` in src/update.blood.
const REPO = "KaiserWhite/blood-slides-releases";

// ---------------------------------------------------------------- checks

// Read the version inside an .exe file. Windows marks this block with the number 0xFEEF04BD.
// The file version stands 8 bytes after the mark, as four numbers of 2 bytes.
function versionInside(path) {
  const bytes = readFileSync(path);
  const at = bytes.indexOf(Buffer.from([0xbd, 0x04, 0xef, 0xfe]));
  if (at < 0) return "none";
  return [10, 8, 14].map((n) => bytes.readUInt16LE(at + n)).join(".");
}

// Find the setup file of this version, or stop with a message.
function findSetup(version) {
  const path = join(root, "dist", `blood-slides-setup-${version}.exe`);
  if (!existsSync(path)) throw new Error(`${path} is missing. Run: npm run build, then npm run installer`);
  const inside = versionInside(path);
  if (inside !== version) throw new Error(`${path} has version ${inside}, not ${version}. Run: npm run installer`);
  return path;
}

// Give the public text of a release: the "Purpose:" line of the first section of CHANGELOG.md.
// The rest of the section names files of the private code repo, so it does not go to the public one.
// The title of the section must have this version.
function readNotes(version) {
  const text = readFileSync(join(root, "CHANGELOG.md"), "utf8").replace(/\r\n/g, "\n");
  const [title, ...lines] = text.split(/^## /m)[1]?.split("\n") ?? [""];
  if (title.split(" ")[0] !== version) throw new Error(`The first section of CHANGELOG.md is "${title}", not ${version}`);
  const purpose = lines.find((line) => line.startsWith("Purpose: "));
  if (!purpose) throw new Error(`The section ${version} of CHANGELOG.md has no "Purpose:" line`);
  const short = purpose.slice("Purpose: ".length);
  return short.charAt(0).toUpperCase() + short.slice(1);
}

// ---------------------------------------------------------------- release

function main() {
  const version = readVersion();
  const setup = findSetup(version);
  const notes = readNotes(version);
  const args = ["release", "create", `v${version}`, setup, "--repo", REPO, "--title", `Blood-slides ${version}`, "--notes", notes];
  if (!process.argv.includes("--yes")) {
    console.log(`Would run: gh ${args.slice(0, -1).join(" ")} <notes>\n\nNotes:\n${notes}\n\nNothing is published. Add --yes to publish.`);
    return 0;
  }
  const run = spawnSync("gh", args, { stdio: "inherit" });
  if (run.error) throw run.error;
  return run.status ?? 1;
}

try {
  process.exitCode = main();
} catch (error) {
  console.error(`release: ${error.message}`);
  process.exitCode = 1;
}
