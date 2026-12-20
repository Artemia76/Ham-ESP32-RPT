// Copyright (c) 2025 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

let currentUserRole = '';
let diagTimer = null;

const TABS = ['dashboard', 'announces', 'admin', 'system', 'account'];

// Returns false if the dashboard cannot be used
async function checkAuth() {
    try {
        const response = await fetch('/auth/status');
        const data = await response.json();
        if (!data.authenticated) {
            window.location.href = '/login.html';
            return false;
        }
        if (data.hostname) {
            document.title = `Administration du relais ${data.hostname}`;
            document.getElementById('hostName').textContent = data.hostname;
        }
        currentUserRole = data.role;
        document.getElementById('userRole').innerText = `Connecté en tant que : ${data.username} (${currentUserRole})`;

        if (data.mustChangePassword) {
            document.getElementById('tabDashboard').classList.add('hidden');
            document.getElementById('tabAnnounces').classList.add('hidden');
            document.getElementById('mustChange').classList.remove('hidden');
            showTab('account');
            return false;
        }
        if (currentUserRole === 'Administrateur') {
            document.getElementById('tabAdmin').classList.remove('hidden');
            document.getElementById('tabSystem').classList.remove('hidden');
        }
        return true;
    } catch (err) {
        console.error('Auth check failed', err);
        return false;
    }
}

function showTab(tab) {
    TABS.forEach(name => {
        const id = name.charAt(0).toUpperCase() + name.slice(1);
        document.getElementById('tab' + id).classList.toggle('active', name === tab);
        document.getElementById(name + 'Section').classList.toggle('hidden', name !== tab);
    });

    clearInterval(diagTimer);
    clearTimeout(announceTimer);
    if (tab === 'announces') loadAnnounces();
    if (tab === 'admin') loadUsers();
    if (tab === 'system') {
        loadDiag();
        loadStream();
        loadNetwork();
        diagTimer = setInterval(loadDiag, 5000);
    }
}

async function logout() {
    await fetch('/auth/logout', { method: 'POST' });
    window.location.href = '/login.html';
}

// Dashboard Logic
function sendCommand(key, value) {
    return fetch('/set', {
        method: 'POST',
        body: new URLSearchParams({ [key]: value })
    });
}

function initDashboard() {
    const RepControl = document.getElementById('RepControl');

    // Sliders: element ids, /set command and matching key in the /get Config answer
    const sliders = [
        { control: 'SqlControl',  label: 'SqlValue',   command: 'Sql',      key: 'squelch' },
        { control: 'MagControl',  label: 'MagValue',   command: 'Mag',      key: 'mag' },
        { control: 'TOTControl',  label: 'TOTValue',   command: 'TOT',      key: 'tot' },
        { control: 'StartVolume', label: 'StartValue', command: 'StartVol', key: 'StartVol' },
        { control: 'RBVolume',    label: 'RBValue',    command: 'RBVol',    key: 'RBVol' },
        { control: 'EndVolume',   label: 'EndValue',   command: 'EndVol',   key: 'EndVol' }
    ].map(s => ({
        ...s,
        control: document.getElementById(s.control),
        label: document.getElementById(s.label)
    }));

    sliders.forEach(s => {
        s.control.oninput = () => { s.label.innerText = s.control.value; showToneThreshold(); };
    });

    // Initial state, commands are only enabled once it is known
    fetch('/get', {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: 'Config=All'
    })
    .then(r => r.json())
    .then(data => {
        RepControl.checked = data.state;
        RepControl.onchange = () => sendCommand('Rep', RepControl.checked);

        sliders.forEach(s => {
            s.control.value = data[s.key];
            s.label.innerText = data[s.key];
            s.control.onchange = () => sendCommand(s.command, s.control.value);
        });
        showToneThreshold();

        document.getElementById('TestBtn').onclick = () => sendCommand('Test', 'true');
        document.getElementById('RstBtn').onclick = () => sendCommand('Restart', 'true');
    });

    // RSSI Polling
    setInterval(() => {
        if (document.getElementById('dashboardSection').classList.contains('hidden')) return;
        fetch('/get', {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body: 'RSSI=Signal'
        })
        .then(r => {
            if (!r.ok) throw new Error('RSSI: HTTP ' + r.status);
            return r.text();
        })
        .then(val => {
            const S = Number(val);
            document.getElementById('RSSIValue').innerText = S <= 9 ? 'S ' + val : 'S 9+' + (S - 9) * 10;
            document.getElementById('RSSIJauge').value = S;
        })
        .catch(err => console.error(err));
    }, 2000);

    pollTone();
}

// 1750 Hz tone
function showToneThreshold() {
    document.getElementById('ToneThreshold').style.left = document.getElementById('MagControl').value + '%';
}

function showTone(tone) {
    const set = (id, text) => { document.getElementById(id).innerText = text; };
    document.getElementById('ToneGauge').value = tone ? tone.level : 0;
    set('ToneLevel', tone ? tone.level : '--');
    set('TonePurity', tone ? tone.purity + ' %' : '--');
    // Without any tone, the frequency is only the one of the noise
    set('ToneFreq', tone && tone.purity >= 30 ? tone.freq + ' Hz' : '--');
    set('ToneDetected', tone && tone.detected ? 'Détecté' : 'Non détecté');
    document.getElementById('ToneDetected').classList.toggle('on', Boolean(tone && tone.detected));
}

// The next request only starts after the answer, not to pile them up on a slow link
async function pollTone() {
    if (!document.hidden && !document.getElementById('dashboardSection').classList.contains('hidden')) {
        try {
            const response = await fetch('/get', { method: 'POST', body: new URLSearchParams({ Tone: 'Signal' }) });
            if (!response.ok) throw new Error('Tone: HTTP ' + response.status);
            showTone(await response.json());
        } catch (err) {
            console.error(err);
            showTone(null);
        }
    }
    setTimeout(pollTone, 500);
}

// Admin Logic
async function loadUsers() {
    const response = await fetch('/admin/users');
    if (response.ok) {
        const users = await response.json();
        const tbody = document.getElementById('userListBody');
        tbody.innerHTML = '';
        users.forEach(user => {
            const row = tbody.insertRow();
            row.insertCell().textContent = user.username;
            row.insertCell().textContent = user.role;
            const actions = row.insertCell();
            if (user.username !== 'admin') {
                const button = document.createElement('button');
                button.className = 'btn-danger';
                button.textContent = 'Supprimer';
                button.onclick = () => deleteUser(user.username);
                actions.appendChild(button);
            }
        });
    }
}

async function addUser() {
    const username = document.getElementById('newUsername').value;
    const password = document.getElementById('newPassword').value;
    const role = document.getElementById('newRole').value;

    if (!username || password.length < 8) return alert('Nom requis, et mot de passe de 8 caractères minimum');

    const formData = new FormData();
    formData.append('username', username);
    formData.append('password', password);
    formData.append('role', role);

    const response = await fetch('/admin/users/add', {
        method: 'POST',
        body: formData
    });

    if (response.ok) {
        loadUsers();
        document.getElementById('newUsername').value = '';
        document.getElementById('newPassword').value = '';
    } else {
        alert('Erreur lors de l\'ajout');
    }
}

async function deleteUser(username) {
    if (!confirm(`Supprimer ${username} ?`)) return;
    const formData = new FormData();
    formData.append('username', username);
    const response = await fetch('/admin/users/delete', {
        method: 'POST',
        body: formData
    });
    if (response.ok) loadUsers();
    else alert('Suppression refusée');
}

async function exportConfig() {
    const response = await fetch('/admin/config/export');
    const data = await response.json();
    const blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
    const url = window.URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'users_config.json';
    a.click();
}

async function importConfig(input) {
    if (!input.files.length) return;
    const file = input.files[0];
    const text = await file.text();
    
    const formData = new FormData();
    formData.append('config', text);
    
    const response = await fetch('/admin/config/import', {
        method: 'POST',
        body: formData
    });
    
    if (response.ok) {
        alert('Configuration importée, reconnecte-toi');
        window.location.href = '/login.html';
    } else {
        alert('Importation refusée : fichier invalide, aucun compte modifié');
    }
}

// Account Logic
async function changePassword(event) {
    event.preventDefault();
    const password = document.getElementById('changedPassword').value;
    if (password !== document.getElementById('confirmPassword').value) {
        return alert('La confirmation est différente du nouveau mot de passe');
    }

    const response = await fetch('/auth/password', {
        method: 'POST',
        body: new URLSearchParams({
            current: document.getElementById('currentPassword').value,
            password: password
        })
    });

    if (response.ok) {
        alert('Mot de passe changé, reconnecte-toi');
        window.location.href = '/login.html';
    } else if (response.status === 429) {
        alert('Trop de tentatives, réessaie dans une minute');
    } else {
        alert(response.status === 403 ? 'Mot de passe actuel incorrect' : 'Mot de passe refusé');
    }
}

// System Logic
const RESET_REASONS = ['Inconnue', 'Mise sous tension', 'Externe', 'Logiciel', 'Plantage', 'Watchdog (interruption)',
    'Watchdog (tâche)', 'Watchdog', 'Réveil', 'Baisse de tension'];

const STREAM_STATES = {
    disabled: 'désactivée', connecting: 'connexion en cours', connected: 'connectée',
    unreachable: 'relais injoignable', refused: 'refusée par le relais (jeton ?)'
};

async function loadStream() {
    const response = await fetch('/admin/stream');
    if (!response.ok) return;
    const config = await response.json();
    document.getElementById('streamEnabled').checked = config.enabled;
    document.getElementById('streamHost').value = config.host;
    document.getElementById('streamPort').value = config.port;
    document.getElementById('streamToken').value = '';
    document.getElementById('streamToken').placeholder = config.hasToken ?
        'Jeton enregistré (vide : inchangé)' : 'Jeton (16 caractères min.)';
}

async function saveStream(event) {
    event.preventDefault();
    const response = await fetch('/admin/stream', {
        method: 'POST',
        body: new URLSearchParams({
            enabled: document.getElementById('streamEnabled').checked,
            host: document.getElementById('streamHost').value.trim(),
            port: document.getElementById('streamPort').value,
            token: document.getElementById('streamToken').value
        })
    });
    if (!response.ok) return alert('Réglages refusés : adresse et jeton (16 caractères minimum) requis');
    loadStream();
    loadDiag();
}

let savedSsid = '';

async function loadNetwork() {
    const response = await fetch('/admin/network');
    if (!response.ok) return;
    const network = await response.json();
    savedSsid = network.ssid;
    document.getElementById('networkSsid').value = network.ssid;
    document.getElementById('networkHostname').value = network.hostname;
    document.getElementById('networkPassword').value = '';
    document.getElementById('networkPassword').placeholder = network.hasPassword ?
        'Mot de passe (vide : inchangé)' : 'Mot de passe (réseau ouvert)';
    const failed = document.getElementById('networkFailed');
    failed.classList.toggle('hidden', !network.failed);
    failed.textContent = `Dernier essai : connexion impossible à « ${network.failed} », réglages précédents conservés.`;
}

async function saveNetwork(event) {
    event.preventDefault();
    const ssid = document.getElementById('networkSsid').value;
    const password = document.getElementById('networkPassword').value;
    const hostname = document.getElementById('networkHostname').value;
    const open = ssid !== savedSsid && !password ? ' SANS mot de passe (réseau ouvert)' : '';
    if (!confirm(`Redémarrer et se connecter à « ${ssid} »${open} ?`)) return;
    const response = await fetch('/admin/network', {
        method: 'POST',
        body: new URLSearchParams({ ssid, password, hostname })
    });
    if (!response.ok) return alert('Réglages refusés : mot de passe de 8 à 63 caractères sans accent');
    document.getElementById('networkStatus').textContent =
        `Redémarrage dès que le relais est au repos. Nouvelle adresse : http://${hostname}.local`;
}

async function loadDiag() {
    const response = await fetch('/admin/diag');
    if (!response.ok) return;
    const diag = await response.json();
    const hours = Math.floor(diag.uptime / 3600);
    const rows = [
        ['Version', diag.version],
        ['En service depuis', `${hours} h ${Math.floor(diag.uptime % 3600 / 60)} min`],
        ['Dernier redémarrage', RESET_REASONS[diag.reset] || `Code ${diag.reset}`],
        ['Durée max. de boucle (5 s)', `${diag.maxLoop} ms`],
        ['Mémoire interne libre / minimum', `${Math.round(diag.freeHeap / 1024)} / ${Math.round(diag.minHeap / 1024)} Ko`],
        ['Mesure RSSI (INA219)', diag.rssiOk ? 'OK' : 'ABSENTE'],
        ['Coupures de sécurité PTT', diag.txTrips],
        ['Mémoire des réglages (NVS)', diag.nvs ? `${diag.nvs.used} / ${diag.nvs.total} entrées` : '--'],
        ['Signal Wi-Fi', `${diag.wifi} dBm`],
        ['Blocs audio perdus par la diffusion', diag.stream.dropped]
    ];
    document.getElementById('streamState').textContent = STREAM_STATES[diag.stream.state] || diag.stream.state;
    const body = document.getElementById('diagBody');
    body.innerHTML = '';
    rows.forEach(([name, value]) => {
        const row = body.insertRow();
        row.insertCell().textContent = name;
        row.insertCell().textContent = value;
    });
}

window.onload = async () => {
    document.getElementById('passwordForm').onsubmit = changePassword;
    document.getElementById('streamForm').onsubmit = saveStream;
    document.getElementById('networkForm').onsubmit = saveNetwork;
    initAnnounces();
    if (await checkAuth()) initDashboard();
};
