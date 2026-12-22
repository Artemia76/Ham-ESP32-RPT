// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by the public page and the widget: listening and state of the repeater.
// Expected elements: #play, #status, #state, #online, #sValue, #sBar, #rx, #tx
'use strict';
(() => {
    const $ = id => document.getElementById(id);
    const button = $('play'), status = $('status');
    const text = {
        connecting: 'Connexion...',
        playing: 'En écoute (quelques secondes de retard).',
        failed: 'Flux indisponible ou nombre maximal d\'auditeurs atteint, nouvel essai dans 10 s.',
        stopped: 'Arrêté.',
        ...(window.RELAY_TEXT || {}),
    };
    let audio = null, retry = null;
    function stop() {
        clearTimeout(retry);
        if (audio) { audio.onerror = audio.onended = null; audio.pause(); audio.removeAttribute('src'); audio.load(); audio = null; }
    }
    function start() {
        stop();
        status.textContent = text.connecting;
        // New address each time, to start live and not from a cache
        audio = new Audio('/repeater.mp3?t=' + Date.now());
        audio.onplaying = () => { status.textContent = text.playing; };
        audio.onerror = audio.onended = () => {
            status.textContent = text.failed;
            retry = setTimeout(start, 10000);
        };
        audio.play().catch(() => {});
    }

    // State of the repeater. The relay rewrites it each second: if it no longer changes,
    // the relay itself is stopped (no clock comparison, the visitor's one may be wrong)
    const STALE_MS = 10000;
    let lastTime = null, lastChange = Date.now();
    // Name of the repeater given by the relay (STREAM_NAME), "Répéteur" without it
    let name = 'Répéteur';
    function showName(state) {
        if (!state || typeof state.name !== 'string' || !state.name.trim()) return;
        const received = state.name.trim().slice(0, 60);
        if (received === name) return;
        name = received;
        // The widget keeps the title given in its address
        if (!window.RELAY_TITLE_FIXED) {
            if ($('title')) $('title').textContent = name;
            document.title = name;
        }
    }
    function showState(state) {
        const online = Boolean(state && state.online);
        showName(state);
        $('state').classList.toggle('offline', !online);
        $('online').textContent = state === null ? 'Relais de diffusion indisponible.' :
            name + (online ? ' en ligne.' : ' hors ligne.');
        const s = online ? state.s : 0;
        $('sValue').textContent = !online ? '--' : s <= 9 ? 'S' + s : 'S9+' + (s - 9) * 10;
        const bar = $('sBar');
        bar.style.width = (s / 13 * 100) + '%';
        // Red above S9, which is at 9/13 of the whole scale
        const red = 9 / s * 100;
        bar.style.background = s > 9 ? `linear-gradient(to right, green ${red}%, red ${red}%)` : '';
        // Like the LEDs of the repeater: RX while listening, blinking with a carrier,
        // TX while transmitting, blinking without carrier (state.rx is the carrier)
        const lamp = (id, on, blink) => {
            $(id).classList.toggle(id, on);
            $(id).classList.toggle('blink', on && blink);
        };
        lamp('rx', online && !state.tx, state?.rx);
        lamp('tx', online && state.tx, !state?.rx);
    }
    async function pollState() {
        try {
            const response = await fetch('/live/status.json?t=' + Date.now(), { cache: 'no-store' });
            if (!response.ok) throw new Error('HTTP ' + response.status);
            const state = await response.json();
            if (state.time !== lastTime) { lastTime = state.time; lastChange = Date.now(); }
            showState(Date.now() - lastChange > STALE_MS ? null : state);
        } catch (err) {
            showState(null);
        }
        setTimeout(pollState, document.hidden ? 10000 : 1000);
    }
    pollState();

    button.onclick = () => {
        const listen = !button.classList.contains('on');
        button.classList.toggle('on', listen);
        button.textContent = listen ? 'Arrêter' : 'Écouter';
        if (listen) start(); else { stop(); status.textContent = text.stopped; }
    };
})();
