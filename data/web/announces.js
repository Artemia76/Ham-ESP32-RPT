// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

// "Annonces" tab. Files are converted and played by the browser, the repeater only stores them.

// Same values as include/wavfile.hpp
const WAV_RATE = 22050;
const WAV_HEADER = 44;
const WAV_MAX_S = 10;
const ANNOUNCE_NAME_MAX = 32;

const ANNOUNCE_SLOTS = [
    { key: 'start', label: 'Annonce de début' },
    { key: 'beep', label: 'Roger beep' },
    { key: 'end', label: 'Annonce de fin' }
];

const ANNOUNCE_ERRORS = {
    busy: 'Une autre opération est en cours : réessaie dans un instant',
    exists: 'Ce nom est déjà pris',
    factory: 'Cette annonce est fournie avec le firmware : elle ne peut pas être modifiée',
    full: 'Espace insuffisant : supprime des fichiers',
    invalid: 'Fichier refusé',
    memory: 'Mémoire insuffisante, réessaie plus tard',
    missing: 'Ce fichier n\'existe plus',
    name: 'Nom refusé : 32 caractères maximum, lettres sans accent, chiffres, espaces, - et _',
    size: `Fichier trop long (${WAV_MAX_S} s maximum)`,
    used: 'Cette annonce est utilisée : choisis-en une autre avant de la supprimer',
    write: 'Échec de l\'écriture'
};

let announceFiles = [];
let announceReady = null; // Converted file, ready to be sent
let announceUrl = '';     // File being played
let announceTimer = null;

// Name accepted by the repeater, from the one of a file
function cleanAnnounceName(filename) {
    return filename.replace(/\.[^.]*$/, '')
        .normalize('NFD').replace(/[\u0300-\u036f]/g, '')
        .replace(/[^A-Za-z0-9 _-]+/g, '-')
        .replace(/^[^A-Za-z0-9]+/, '')
        .slice(0, ANNOUNCE_NAME_MAX).replace(/[ -]+$/, '');
}

// Whole wav file from samples between -1 and 1
function encodeWav(samples) {
    const view = new DataView(new ArrayBuffer(WAV_HEADER + samples.length * 2));
    const text = (offset, value) => { for (let i = 0; i < value.length; i++) view.setUint8(offset + i, value.charCodeAt(i)); };
    text(0, 'RIFF');
    view.setUint32(4, view.byteLength - 8, true);
    text(8, 'WAVEfmt ');
    view.setUint32(16, 16, true);
    view.setUint16(20, 1, true); // PCM
    view.setUint16(22, 1, true); // Mono
    view.setUint32(24, WAV_RATE, true);
    view.setUint32(28, WAV_RATE * 2, true);
    view.setUint16(32, 2, true);
    view.setUint16(34, 16, true);
    text(36, 'data');
    view.setUint32(40, samples.length * 2, true);
    for (let i = 0; i < samples.length; i++) {
        const value = Math.max(-1, Math.min(1, samples[i]));
        view.setInt16(WAV_HEADER + i * 2, Math.round(value * 32767), true);
    }
    return new Uint8Array(view.buffer);
}

// Average of the channels
function mixChannels(channels) {
    if (channels.length === 1) return channels[0];
    const mono = new Float32Array(channels[0].length);
    channels.forEach(channel => { for (let i = 0; i < mono.length; i++) mono[i] += channel[i] / channels.length; });
    return mono;
}

function announceDuration(size) {
    return ((size - WAV_HEADER) / (WAV_RATE * 2)).toFixed(1).replace('.', ',') + ' s';
}

// Any format known by the browser. The decoder also converts the sample rate
async function convertAnnounce(file) {
    const context = new OfflineAudioContext(1, 1, WAV_RATE);
    let audio;
    try {
        audio = await context.decodeAudioData(await file.arrayBuffer());
    } catch (err) {
        throw new Error('Ce fichier n\'est pas un son lisible par le navigateur');
    }
    // The conversion may add some samples to a file of exactly 10 s
    if (audio.duration > WAV_MAX_S + 0.05) {
        throw new Error(`Fichier trop long : ${audio.duration.toFixed(1).replace('.', ',')} s, ${WAV_MAX_S} s maximum`);
    }
    if (!audio.length) throw new Error('Ce fichier est vide');
    const channels = [];
    for (let i = 0; i < audio.numberOfChannels; i++) channels.push(audio.getChannelData(i));
    return encodeWav(mixChannels(channels).subarray(0, WAV_MAX_S * WAV_RATE));
}

function canManageAnnounces() {
    return currentUserRole === 'Administrateur' || currentUserRole === 'Modérateur';
}

async function loadAnnounces() {
    clearTimeout(announceTimer);
    let data;
    try {
        const response = await fetch('/announces');
        if (!response.ok) return;
        data = await response.json();
    } catch (err) {
        console.error(err);
        announceTimer = setTimeout(loadAnnounces, 2000);
        return;
    }
    announceFiles = data.files;
    showAnnounces(data);

    const status = document.getElementById('announceStatus');
    if (data.busy) {
        status.textContent = data.busy === 'writing' ? 'Écriture en cours...' : 'En attente de la fin de l\'émission...';
        announceTimer = setTimeout(loadAnnounces, 500);
    } else {
        status.textContent = data.error ? ANNOUNCE_ERRORS[data.error] || data.error : '';
    }
}

function showAnnounces(data) {
    const manage = canManageAnnounces();
    document.getElementById('announceUpload').classList.toggle('hidden', !manage);
    document.getElementById('announceFree').textContent = `Espace libre : ${Math.floor(data.free / 1024)} Ko`;

    const slots = document.getElementById('announceSlots');
    slots.innerHTML = '';
    ANNOUNCE_SLOTS.forEach(slot => {
        const row = slots.insertRow();
        row.insertCell().textContent = slot.label;
        const select = document.createElement('select');
        select.id = 'announce-' + slot.key;
        select.add(new Option('Aucune', ''));
        data.files.forEach(file => select.add(new Option(file.name, file.name)));
        select.value = data.slots[slot.key];
        select.disabled = !manage || Boolean(data.busy);
        select.onchange = () => changeAnnounce('assign', { slot: slot.key, name: select.value });
        row.insertCell().appendChild(select);
    });

    const list = document.getElementById('announceFiles');
    list.innerHTML = '';
    data.files.forEach(file => {
        const row = list.insertRow();
        const uses = ANNOUNCE_SLOTS.filter(slot => data.slots[slot.key] === file.name).map(slot => slot.label);
        row.insertCell().textContent = file.name;
        row.insertCell().textContent = announceDuration(file.size);
        row.insertCell().textContent = uses.join(', ');
        const actions = row.insertCell();
        const add = (text, style, action, disabled) => {
            const button = document.createElement('button');
            button.className = style;
            button.textContent = text;
            button.onclick = action;
            button.disabled = Boolean(disabled);
            actions.append(button, ' ');
        };
        add('Écouter', 'btn-action', () => playAnnounce(file.name));
        add('Télécharger', 'btn-logout', () => downloadAnnounce(file.name));
        if (file.factory) actions.append('fournie');
        else if (manage) {
            add('Renommer', 'btn-logout', () => renameAnnounce(file.name), data.busy);
            add('Supprimer', 'btn-danger', () => deleteAnnounce(file.name), data.busy || uses.length);
        }
    });
}

async function announceError(response) {
    if (response.status === 401) return 'Session expirée, reconnecte-toi';
    let message = '';
    try { message = (await response.json()).message; } catch (err) { /* Not JSON */ }
    return ANNOUNCE_ERRORS[message] || 'Opération refusée';
}

async function changeAnnounce(action, values) {
    try {
        const response = await fetch('/announces/' + action, { method: 'POST', body: new URLSearchParams(values) });
        if (!response.ok) alert(await announceError(response));
    } catch (err) {
        alert('Connexion perdue');
    }
    loadAnnounces();
}

function renameAnnounce(name) {
    const target = prompt(`Nouveau nom de « ${name} »`, name);
    if (target !== null && target.trim() !== name) changeAnnounce('rename', { name, target: target.trim() });
}

function deleteAnnounce(name) {
    if (confirm(`Supprimer « ${name} » ?`)) changeAnnounce('delete', { name });
}

// The whole file is read first: some browsers need partial reads, which the repeater does not have
async function fetchAnnounce(name) {
    const response = await fetch('/announces/file?' + new URLSearchParams({ name }));
    if (!response.ok) throw new Error(await announceError(response));
    return new Blob([await response.arrayBuffer()], { type: 'audio/wav' });
}

function playBlob(blob, name) {
    const player = document.getElementById('announcePlayer');
    URL.revokeObjectURL(announceUrl);
    announceUrl = URL.createObjectURL(blob);
    document.getElementById('announcePlaying').textContent = name;
    document.getElementById('announcePlayerCard').classList.remove('hidden');
    player.src = announceUrl;
    player.play().catch(err => console.error(err));
}

async function playAnnounce(name) {
    try {
        playBlob(await fetchAnnounce(name), name);
    } catch (err) {
        alert(err.message);
    }
}

async function downloadAnnounce(name) {
    try {
        const url = URL.createObjectURL(await fetchAnnounce(name));
        const link = document.createElement('a');
        link.href = url;
        link.download = name + '.wav';
        link.click();
        setTimeout(() => URL.revokeObjectURL(url), 10000);
    } catch (err) {
        alert(err.message);
    }
}

async function chooseAnnounce() {
    const file = document.getElementById('announceFile').files[0];
    const info = document.getElementById('announceInfo');
    const name = document.getElementById('announceName');
    const buttons = ['announcePreview', 'announceSend'].map(id => document.getElementById(id));
    announceReady = null;
    buttons.forEach(button => { button.disabled = true; });
    info.textContent = '';
    if (!file) return;
    // Not to read a huge file for nothing: 10 s in 192 kHz, 32 bits, stereo is under 16 MB
    if (file.size > 20e6) {
        info.textContent = ANNOUNCE_ERRORS.size;
        return;
    }
    info.textContent = 'Conversion...';
    try {
        const wav = await convertAnnounce(file);
        if (document.getElementById('announceFile').files[0] !== file) return; // Another one was chosen
        announceReady = wav;
        name.value = cleanAnnounceName(file.name);
        info.textContent = `Durée ${announceDuration(wav.length)}, ${Math.ceil(wav.length / 1024)} Ko`;
        buttons.forEach(button => { button.disabled = false; });
    } catch (err) {
        info.textContent = err.message;
    }
}

function sendAnnounce(event) {
    event.preventDefault();
    if (!announceReady) return;
    const name = document.getElementById('announceName').value.trim();
    const info = document.getElementById('announceInfo');
    const progress = document.getElementById('announceProgress');
    const button = document.getElementById('announceSend');
    if (announceFiles.some(file => file.name.toLowerCase() === name.toLowerCase())) {
        info.textContent = ANNOUNCE_ERRORS.exists;
        return;
    }
    button.disabled = true;
    info.textContent = 'Envoi...';
    const request = new XMLHttpRequest();
    const failed = message => { info.textContent = message; button.disabled = false; };
    request.open('POST', '/announces/upload?' + new URLSearchParams({ name }));
    request.setRequestHeader('Content-Type', 'application/octet-stream');
    request.upload.onprogress = e => { progress.value = 100 * e.loaded / e.total; };
    request.onerror = () => failed('Connexion perdue : fichier non envoyé');
    request.onload = async () => {
        progress.value = 0;
        if (request.status === 200) {
            document.getElementById('announceForm').reset();
            await chooseAnnounce();
            info.textContent = 'Fichier reçu';
        } else {
            failed(await announceError(new Response(request.responseText, { status: request.status })));
        }
        loadAnnounces();
    };
    request.send(announceReady);
}

function initAnnounces() {
    document.getElementById('announceFile').onchange = chooseAnnounce;
    document.getElementById('announceForm').onsubmit = sendAnnounce;
    document.getElementById('announcePreview').onclick = () => {
        if (announceReady) playBlob(new Blob([announceReady], { type: 'audio/wav' }), 'avant envoi');
    };
}
