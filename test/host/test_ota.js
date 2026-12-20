// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Check the JavaScript SHA-256 and the image checks: node test/host/test_ota.js [firmware.bin littlefs.bin]
const fs = require('fs'), path = require('path'), vm = require('vm'), crypto = require('crypto'), assert = require('assert');
const ctx = vm.createContext({ console });
vm.runInContext(fs.readFileSync(path.join(__dirname, '../../embed/ota.js'), 'utf8'), ctx);
const same = b => assert.strictEqual(ctx.sha256(b), crypto.createHash('sha256').update(b).digest('hex'), 'length ' + b.length);
for (let n = 0; n < 200; n++) same(new Uint8Array(crypto.randomBytes(n)));
same(new Uint8Array(crypto.randomBytes(3538944)));
const [firmware, files] = process.argv.slice(2).map(f => new Uint8Array(fs.readFileSync(f)));
if (firmware && files) {
    assert(ctx.checkImage('firmware', firmware) && ctx.checkImage('files', files));
    assert(!ctx.checkImage('firmware', files) && !ctx.checkImage('files', firmware));
    same(firmware); same(files);
}
console.log('test_ota.js: ok');
