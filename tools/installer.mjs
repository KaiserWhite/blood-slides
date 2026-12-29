// Build the setup program with Inno Setup: dist/blood-slides-setup-<version>.exe
// Use:  npm run installer                 builds the real setup
//       node tools/installer.mjs --test   builds a setup with other names, for a check that
//                                         does not touch the installed program
// Install Inno Setup once:  scoop install inno-setup
// The version comes from tools/version.mjs. It stops when package.blood and src/update.blood differ. The file types come from install.ps1.

import { spawnSync } from "node:child_process";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { readVersion } from "./version.mjs";

const root = resolve(import.meta.dirname, "..");
const read = (name) => readFileSync(join(root, name), "utf8");

// ---------------------------------------------------------------- the facts

// Give the first match of `pattern` in a file, or stop with a message.
function find(name, pattern) {
  const found = read(name).match(pattern);
  if (!found) throw new Error(`cannot find ${pattern} in ${name}`);
  return found[1];
}

// The list in install.ps1 is the one list of types for both ways to install.
function fileTypes() {
  const list = find("install.ps1", /\$Types = @\(([\s\S]*?)\)/);
  return [...list.matchAll(/'([a-z0-9]+)'/g)].map((m) => m[1]);
}

// The real setup and the test setup differ only in these names.
function names(test) {
  if (!test) {
    return { AppName: "Blood-slides", ProgId: "BloodSlides.Picture", ExeName: "blood-slides.exe",
      AppId: "{{7C1B4E0A-6F2D-4C57-9E3A-B10D5A2F8C41}", suffix: "" };
  }
  return { AppName: "Blood-slides-test", ProgId: "BloodSlidesTest.Picture", ExeName: "blood-slides-test.exe",
    AppId: "{{0E9D2C77-13A5-4B8F-8C64-55F1A0B3D922}", suffix: "-test" };
}

// ---------------------------------------------------------------- the build

// Write the registry lines of each file type to an include file.
function writeTypes(path, types, n) {
  const lines = types.flatMap((t) => [
    `Root: HKCU; Subkey: "Software\\Classes\\.${t}\\OpenWithProgids"; ValueType: string; ValueName: "${n.ProgId}"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty`,
    `Root: HKCU; Subkey: "Software\\Classes\\Applications\\${n.ExeName}\\SupportedTypes"; ValueType: string; ValueName: ".${t}"; ValueData: ""`,
    `Root: HKCU; Subkey: "Software\\${n.AppName}\\Capabilities\\FileAssociations"; ValueType: string; ValueName: ".${t}"; ValueData: "${n.ProgId}"`,
  ]);
  writeFileSync(path, lines.join("\r\n") + "\r\n");
}

// Find the Inno Setup compiler.
function compiler() {
  const places = [
    join(process.env.USERPROFILE ?? "", "scoop", "apps", "inno-setup", "current", "ISCC.exe"),
    join(process.env.LOCALAPPDATA ?? "", "Programs", "Inno Setup 6", "ISCC.exe"),
    "C:\\Program Files (x86)\\Inno Setup 6\\ISCC.exe",
  ];
  const found = places.find((p) => existsSync(p));
  if (!found) throw new Error("Inno Setup is missing. Run: scoop install inno-setup");
  return found;
}

function main() {
  const test = process.argv.includes("--test");
  if (!existsSync(join(root, "blood-slides.exe"))) throw new Error("blood-slides.exe is missing. Run: npm run build");
  const version = readVersion();
  const n = names(test);
  const work = join(root, "_local", "installer");
  const out = test ? work : join(root, "dist");
  mkdirSync(work, { recursive: true });
  mkdirSync(out, { recursive: true });
  const typesFile = join(work, `types${n.suffix}.iss`);
  writeTypes(typesFile, fileTypes(), n);
  const output = `blood-slides-setup-${version}${n.suffix}`;
  const defines = { AppVersion: version, AppName: n.AppName, ProgId: n.ProgId, ExeName: n.ExeName,
    AppId: n.AppId, TypesFile: typesFile, OutputDir: out, OutputName: output };
  const args = ["/Qp", ...Object.entries(defines).map(([k, v]) => `/D${k}=${v}`), join(root, "installer", "blood-slides.iss")];
  const run = spawnSync(compiler(), args, { stdio: "inherit" });
  if (run.status !== 0) process.exit(run.status ?? 1);
  console.log(`ok: built ${join(out, output + ".exe")}`);
}

main();
