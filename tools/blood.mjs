// Run the Blood compiler with the build settings this PC needs.
// Use: node tools/blood.mjs <blood arguments>     for example: node tools/blood.mjs test
// package.json scripts call this file, so `npm test` works from a plain shell.

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { homedir } from "node:os";
import { join } from "node:path";

// Folders this PC uses. AGENTS.md explains why the newer Windows SDK is needed.
const home = homedir();
const bloodBin = join(home, "AppData", "Local", "Programs", "Blood", "bin");
const llvmBin = join(home, "scoop", "apps", "llvm", "current", "bin");
const msvc = "C:\\Program Files (x86)\\Microsoft Visual Studio\\2019\\BuildTools\\VC\\Tools\\MSVC\\14.29.30133";
const sdk = join(home, "Tools", "winsdk-10.0.26100");
const sdkInclude = join(sdk, "Include", "10.0.26100.0");
const sdkLib = join(sdk, "Lib", "10.0.26100.0");

// Windows names the search path "Path" or "PATH". Keep the name that exists.
const pathKey = Object.keys(process.env).find((k) => k.toLowerCase() === "path") ?? "Path";

// The settings for clang (headers) and the linker (libraries).
const env = {
  ...process.env,
  [pathKey]: [bloodBin, llvmBin, process.env[pathKey]].join(";"),
  BLOOD_CC: join(llvmBin, "clang.exe"),
  INCLUDE: [join(msvc, "include"), ...["ucrt", "um", "shared", "winrt"].map((d) => join(sdkInclude, d))].join(";"),
  LIB: [join(msvc, "lib", "x64"), join(sdkLib, "ucrt", "x64"), join(sdkLib, "um", "x64")].join(";"),
};

// Stop early with a clear message when the compiler is missing.
const blood = join(bloodBin, "blood.exe");
if (!existsSync(blood)) {
  console.error(`blood.exe not found: ${blood}`);
  process.exit(1);
}

// Run blood and pass its exit code to the caller.
const run = spawnSync(blood, process.argv.slice(2), { stdio: "inherit", env });
process.exit(run.status ?? 1);
