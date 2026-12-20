// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Names and wav files made by the "Annonces" tab: node test/host/test_announces.js [file to write]
const fs = require('fs'), path = require('path'), vm = require('vm'), assert = require('assert');
const ctx = vm.createContext({ console });
vm.runInContext(fs.readFileSync(path.join(__dirname, '../../data/web/announces.js'), 'utf8'), ctx);

const names = {
    'Été à Évry.wav': 'Ete a Evry', '../../x.wav': 'x', 'a.b.wav': 'a-b', '-_ bip.WAV': 'bip', 'éé<img>.mp3': 'ee-img',
    'sans extension': 'sans extension', '???.wav': '', ['a'.repeat(40) + '.wav']: 'a'.repeat(32), ['a'.repeat(31) + ' b.wav']: 'a'.repeat(31)
};
for (const [from, to] of Object.entries(names)) assert.strictEqual(ctx.cleanAnnounceName(from), to, from);

// Same file as the delivered one when encoded again
const beep = fs.readFileSync(path.join(__dirname, '../../data/wav/beep.wav'));
const samples = new Float32Array((beep.length - 44) / 2);
for (let i = 0; i < samples.length; i++) samples[i] = beep.readInt16LE(44 + i * 2) / 32767;
assert(Buffer.from(ctx.encodeWav(samples)).equals(beep));

const clipped = Buffer.from(ctx.encodeWav(new Float32Array([2, -2, 0, NaN])));
assert.deepStrictEqual([0, 1, 2, 3].map(i => clipped.readInt16LE(44 + i * 2)), [32767, -32767, 0, 0]);
assert.deepStrictEqual(Array.from(ctx.mixChannels([new Float32Array([1, 0]), new Float32Array([0, -1])])), [0.5, -0.5]);

if (process.argv[2]) fs.writeFileSync(process.argv[2], ctx.encodeWav(new Float32Array(22050 * 10)));
console.log('test_announces.js: ok');
