// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

// Firmware and web files update, shared by the main page and the recovery page.
// Served from the firmware itself, so that it stays available if the web files are lost.

const SHA256_K = new Uint32Array(64);
const SHA256_H = new Uint32Array(8);
(function initSha256() {
    // Fractional parts of square and cube roots of the first primes
    const fraction = x => ((x - Math.floor(x)) * 0x100000000) >>> 0;
    let count = 0;
    for (let n = 2; count < 64; n++) {
        let prime = true;
        for (let d = 2; d * d <= n; d++) if (n % d === 0) prime = false;
        if (!prime) continue;
        if (count < 8) SHA256_H[count] = fraction(Math.sqrt(n));
        SHA256_K[count++] = fraction(Math.cbrt(n));
    }
})();

// The browser crypto API is only available over HTTPS
function sha256(bytes) {
    const padded = new Uint8Array(((bytes.length + 8 >> 6) + 1) * 64);
    padded.set(bytes);
    padded[bytes.length] = 0x80;
    const view = new DataView(padded.buffer);
    view.setUint32(padded.length - 8, Math.floor(bytes.length / 0x20000000));
    view.setUint32(padded.length - 4, bytes.length << 3 >>> 0);

    const h = new Uint32Array(SHA256_H);
    const w = new Uint32Array(64);
    const rotr = (x, n) => x >>> n | x << 32 - n;
    for (let offset = 0; offset < padded.length; offset += 64) {
        for (let i = 0; i < 16; i++) w[i] = view.getUint32(offset + i * 4);
        for (let i = 16; i < 64; i++) {
            const a = w[i - 15], b = w[i - 2];
            w[i] = w[i - 16] + (rotr(a, 7) ^ rotr(a, 18) ^ a >>> 3) +
                w[i - 7] + (rotr(b, 17) ^ rotr(b, 19) ^ b >>> 10);
        }
        let [a, b, c, d, e, f, g, k] = h;
        for (let i = 0; i < 64; i++) {
            const t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + (e & f ^ ~e & g) + SHA256_K[i] + w[i] | 0;
            const t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + (a & b ^ a & c ^ b & c) | 0;
            k = g; g = f; f = e; e = d + t1 | 0; d = c; c = b; b = a; a = t1 + t2 | 0;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
    }
    return Array.from(h, x => x.toString(16).padStart(8, '0')).join('');
}

// Quick check, to not send the wrong file
function checkImage(type, bytes) {
    if (type === 'firmware') return bytes.length > 65536 && bytes[0] === 0xE9;
    return String.fromCharCode(...bytes.subarray(8, 16)) === 'littlefs';
}

// The sessions are lost by the restart: the repeater is back once this one is refused
async function waitRestart() {
    const limit = Date.now() + 180000;
    while (Date.now() < limit) {
        await new Promise(resolve => setTimeout(resolve, 2000));
        try {
            const response = await fetch('/auth/status', { signal: AbortSignal.timeout(4000) });
            if (response.ok && !(await response.json()).authenticated) break;
        } catch (err) { /* Restarting */ }
    }
    window.location.href = '/';
}

async function sendUpdate(type) {
    const file = document.getElementById(type + 'File').files[0];
    const status = document.getElementById('otaStatus');
    const progress = document.getElementById('otaProgress');
    if (!file) return;

    const bytes = new Uint8Array(await file.arrayBuffer());
    if (!checkImage(type, bytes)) {
        status.innerText = type === 'firmware' ?
            'Ce fichier n\'est pas un firmware (attendu : firmware.bin)' :
            'Ce fichier n\'est pas une image de fichiers web (attendu : littlefs.bin)';
        return;
    }
    if (!confirm('Le répéteur sera arrêté pendant la mise à jour, puis redémarré. Continuer ?')) return;

    const buttons = document.querySelectorAll('.ota-button');
    buttons.forEach(b => b.disabled = true);
    const finish = message => {
        status.innerText = message;
        buttons.forEach(b => b.disabled = false);
    };

    status.innerText = 'Envoi en cours, ne pas couper l\'alimentation...';
    const request = new XMLHttpRequest();
    request.open('POST', '/admin/ota/' + type);
    request.setRequestHeader('Content-Type', 'application/octet-stream');
    request.setRequestHeader('X-SHA256', sha256(bytes));
    request.upload.onprogress = e => { progress.value = 100 * e.loaded / e.total; };
    request.onerror = () => finish('Connexion perdue : mise à jour annulée');
    request.onload = () => {
        if (request.status === 200) {
            status.innerText = 'Mise à jour réussie, redémarrage...';
            waitRestart();
            return;
        }
        let message = '';
        try { message = JSON.parse(request.responseText).message; } catch (err) { /* Not JSON */ }
        finish({
            401: 'Session expirée, reconnecte-toi',
            403: 'Compte non autorisé, ou mot de passe par défaut encore actif',
            409: 'Répéteur en émission ou mise à jour déjà en cours : réessaie plus tard'
        }[request.status] || 'Échec de la mise à jour : ' + message);
    };
    request.send(bytes);
}
