#!/usr/bin/env node
// usage: make-icons.mjs <file.exe> <res/mipmap-* root>
// Writes the launcher icons of the Android package from the icon of the retail executable: an .ico
// holds a PNG of the largest size, which is the ic_launcher of the mipmap folder of that density.
// The macOS app takes its icon the same way (platform/macos/tron-app.sh).
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const [exe, resDir] = process.argv.slice(2);
if (!exe || !resDir) {
  console.error("usage: make-icons.mjs <file.exe> <res/mipmap-* root>");
  process.exit(1);
}
const here = dirname(fileURLToPath(import.meta.url));
const tmp = join(resDir, "..", ".icon.ico");
execFileSync(process.execPath, [join(here, "..", "macos", "pe-icon.mjs"), exe, tmp], { stdio: "inherit" });

// The .ico of pe-icon.mjs is a header and one PNG: 6 byte ICONDIR, 16 byte ICONDIRENTRY, then the bytes.
const ico = readFileSync(tmp);
const size = ico.readUInt32LE(6 + 8);   // dwBytesInRes of the entry
const offset = ico.readUInt32LE(6 + 12); // dwImageOffset of the entry
if (ico.readUInt32LE(offset) !== 0x474e5089) {
  console.error("make-icons: the icon of the executable is not a PNG");
  process.exit(1);
}
const png = ico.subarray(offset, offset + size);

// The launcher icon of each density folder; Android scales the one of the density of the screen.
for (const density of ["mdpi", "hdpi", "xhdpi", "xxhdpi", "xxxhdpi"]) {
  const dir = join(resDir, `mipmap-${density}`);
  mkdirSync(dir, { recursive: true });
  writeFileSync(join(dir, "ic_launcher.png"), png);
}
console.log(`Icons written under ${resDir} (${size} bytes each)`);
