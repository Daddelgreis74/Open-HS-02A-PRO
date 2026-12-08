#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');

const inPath  = process.argv[2] || path.join(__dirname, '..', 'build', 'hs02a_custom.bin');
const outPath = process.argv[3] || path.join(__dirname, '..', 'build', 'APP_HS_02A_CUSTOM.bin');

const payload = fs.readFileSync(inPath);
if (payload.length < 64) {
  throw new Error(`Input binary too small: ${payload.length} bytes`);
}
if (payload.length > 0x1A000) {
  throw new Error(`Payload exceeds 104 KB app flash limit (0x1A000): ${payload.length} bytes`);
}

const sp    = payload.readUInt32LE(0);
const reset = payload.readUInt32LE(4);
if (sp < 0x20000000 || sp > 0x20008000) {
  throw new Error(`Invalid initial SP: 0x${sp.toString(16)}`);
}
if (reset < 0x08005800 || reset >= 0x0801F800 || (reset & 1) === 0) {
  throw new Error(`Invalid Reset_Handler vector: 0x${reset.toString(16)}`);
}

const header = Buffer.alloc(16, 0);
header.write('bin\0', 0, 'ascii');
header.writeUInt32LE(payload.length, 4);

const trailer = Buffer.alloc(12, 0);
const packed = Buffer.concat([header, payload, trailer]);

fs.mkdirSync(path.dirname(outPath), { recursive: true });
fs.writeFileSync(outPath, packed);

console.log(`Packed ${outPath}`);
console.log(`  Payload : ${payload.length} bytes (0x${payload.length.toString(16)})`);
console.log(`  Total   : ${packed.length} bytes`);
console.log(`  SP      : 0x${sp.toString(16).toUpperCase()}`);
console.log(`  Reset   : 0x${reset.toString(16).toUpperCase()}`);
