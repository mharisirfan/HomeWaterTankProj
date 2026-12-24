// Smart Water Tank iOS PWA Client
const state = {
    history: [],
    maxHistoryPoints: 120,
    lastTimestamp: null,
    chart: null,
    pollInterval: null
};

const STATUS_LABELS = {
    NORMAL: 'Normal',
    TARGET_FULL_STABLE: 'Tank Full',
    LOW_STABLE: 'Low Water',
    FULL_RED_SENSOR_CONFIRMED: 'Overflow Alert',
    SENSOR_ERROR: 'Sensor Error',
    UNKNOWN: 'Waiting'
};

document.addEventListener('DOMContentLoaded', () => {
    registerServiceWorker();
    setupIOSInstallBanner();
    setupRefreshButton();
    initChart();
    loadInitialHistory().then(() => startPolling());
});

// Register Service Worker for PWA install & fast shell startup
function registerServiceWorker() {
    if ('serviceWorker' in navigator) {
        navigator.serviceWorker.register('/sw.js').catch(() => {});
    }
}

// Show compact Add-to-Home-Screen guide only on iOS Safari when not yet installed
function setupIOSInstallBanner() {
    const banner = document.getElementById('ios-install-banner');
    const dismissBtn = document.getElementById('dismiss-install');
    if (!banner || !dismissBtn) return;

    const isIOS = /iPad|iPhone|iPod/.test(navigator.userAgent) && !window.MSStream;
    const isStandalone = window.navigator.standalone === true ||
        window.matchMedia('(display-mode: standalone)').matches;
    const dismissed = localStorage.getItem('wt_ios_install_dismissed') === '1';

    if (isIOS && !isStandalone && !dismissed) {
        banner.classList.remove('hidden');
    }

    dismissBtn.addEventListener('click', () => {
        banner.classList.add('hidden');
        localStorage.setItem('wt_ios_install_dismissed', '1');
    });
}

function setupRefreshButton() {
    const btn = document.getElementById('refresh-btn');
    if (!btn) return;
    btn.addEventListener('click', async () => {
        btn.classList.add('spinning');
        await fetchStatus();
        setTimeout(() => btn.classList.remove('spinning'), 600);
    });
}

async function loadInitialHistory() {
    try {
        const res = await fetch('/api/history', { cache: 'no-store' });
        if (!res.ok) return;
        const json = await res.json();
        if (Array.isArray(json.history) && json.history.length > 0) {
            state.history = json.history.slice(-state.maxHistoryPoints).map((item) => ({
                level: Number(item.level ?? 0),
                distance: Number(item.distance ?? 0),
                timestamp: new Date(item.timestamp)
            }));
            state.lastTimestamp = json.history[json.history.length - 1].timestamp;
            updateChart();
        }
    } catch (err) {
        console.warn('History fetch skipped:', err);
    }
}

function startPolling() {
    fetchStatus();
    state.pollInterval = setInterval(fetchStatus, 2000);
}

// Immediately refresh when returning to the iPhone app from background
document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible') {
        loadInitialHistory().then(() => fetchStatus());
    }
});

async function fetchStatus() {
    try {
        const response = await fetch('/api/status', { cache: 'no-store' });
        if (response.status === 401) {
            window.location.replace('/');
            return;
        }
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const data = await response.json();
        updateDashboard(data);
    } catch (error) {
        console.error('Fetch error:', error);
        updateDashboard({connected: false});
    }
}

function updateDashboard(data) {
    const connected = Boolean(data.connected);
    const sensorOnline = Boolean(data.sensorOnline);
    const ageSec = data.lastUpdateAgeSec;

    updateConnectionPill(connected, sensorOnline, ageSec);

    const level = clamp(Math.round(Number(data.waterLevel ?? 0)), 0, 100);
    const distance = Number(data.distance ?? 0);
    const waterHeight = Number(data.waterHeight ?? 0);
    const status = String(data.status || 'UNKNOWN');
    const motor = String(data.motor || 'OFF');
    const redSensor = String(data.redSensorConfirmed || 'NO_WATER');
    const updates = Number(data.updateCount ?? 0);

    document.getElementById('stat-updates').textContent = updates;
    document.getElementById('raw-data').textContent = JSON.stringify(data, null, 2);
    if (!sensorOnline || !data.timestamp || status === 'SENSOR_ERROR') {
        const fault = status === 'SENSOR_ERROR';
        updateTankVisual(0, 0, false);
        updateStatusBadge(fault ? status : 'UNKNOWN');
        for (const id of ['water-level','water-height-value','distance-value','motor-value','red-sensor-value']) {
            const el = document.getElementById(id);
            if (el) el.textContent = '—';
        }
        document.getElementById('tank-sublabel').textContent = fault ? 'Check sensor' : 'No live reading';
        document.getElementById('last-update').textContent = data.timestamp ? formatTime(new Date(data.timestamp)) : '—';
        document.getElementById('header-updated').textContent = !connected ? 'Dashboard offline' :
            !data.timestamp ? 'Waiting for sensor…' : 'Last report ' + formatAge(ageSec) + ' ago';
        if (fault && sensorOnline) {
            document.getElementById('mqtt-text').textContent = 'Sensor error';
            document.getElementById('connection-pill').className = 'connection-pill stale';
        }
        return;
    }

    // Update tank visual & bar
    updateTankVisual(level, waterHeight, data.timestamp);
    updateStatusBadge(status);

    // Update metric tiles
    document.getElementById('water-level').textContent = `${level}%`;
    document.getElementById('water-height-value').textContent = `${waterHeight.toFixed(1)} cm`;
    document.getElementById('distance-value').textContent = `${distance.toFixed(1)} cm`;
    if (document.getElementById('motor-value')) {
        document.getElementById('motor-value').textContent = motor;
        const redEl = document.getElementById('red-sensor-value');
        const redTile = document.getElementById('red-sensor-tile');
        if (redSensor === 'WATER_DETECTED') {
            redEl.textContent = 'Overflow!';
            redTile.classList.add('alert');
        } else {
            redEl.textContent = 'Clear';
            redTile.classList.remove('alert');
        }
    }

    if (data.timestamp) {
        const tsDate = new Date(data.timestamp);
        document.getElementById('last-update').textContent = formatTime(tsDate);
        document.getElementById('header-updated').textContent =
            ageSec === null || ageSec === undefined
                ? `Updated ${formatTime(tsDate)}`
                : ageSec <= 3
                    ? 'Updated just now'
                    : `Updated ${formatAge(ageSec)} ago`;

        // Append to chart ONLY when a new sensor message arrives
        if (data.timestamp !== state.lastTimestamp) {
            state.lastTimestamp = data.timestamp;
            state.history.push({
                level,
                distance,
                timestamp: tsDate
            });
            if (state.history.length > state.maxHistoryPoints) {
                state.history.shift();
            }
            updateChart();
        }
    }

}

function updateTankVisual(level, waterHeight, hasTimestamp) {
    const frame = document.getElementById('tank-frame');
    const water = document.getElementById('tank-water');
    const barFill = document.getElementById('level-bar-fill');
    const sublabel = document.getElementById('tank-sublabel');

    water.style.height = `${level}%`;
    barFill.style.width = `${level}%`;

    frame.classList.remove('level-low', 'level-mid', 'level-high');
    if (level < 20) {
        frame.classList.add('level-low');
        barFill.style.background = 'linear-gradient(90deg, #f87171, #dc2626)';
    } else if (level < 45) {
        frame.classList.add('level-mid');
        barFill.style.background = 'linear-gradient(90deg, #fbbf24, #d97706)';
    } else {
        frame.classList.add('level-high');
        barFill.style.background = 'linear-gradient(90deg, #38bdf8, #0284c7)';
    }

    sublabel.textContent = hasTimestamp ? `${waterHeight.toFixed(1)} cm water` : 'Waiting for sensor';
}

function updateStatusBadge(status) {
    const badge = document.getElementById('status-badge');
    badge.textContent = STATUS_LABELS[status] || status;
    badge.className = `status-badge ${status}`;
}

function updateConnectionPill(connected, sensorOnline, ageSec) {
    const pill = document.getElementById('connection-pill');
    const text = document.getElementById('mqtt-text');

    if (!connected) {
        pill.className = 'connection-pill disconnected';
        text.textContent = 'Offline';
    } else if (sensorOnline) {
        pill.className = 'connection-pill live';
        text.textContent = 'Live';
    } else if (ageSec !== null && ageSec !== undefined) {
        pill.className = 'connection-pill stale';
        text.textContent = 'Sensor Stale';
    } else {
        pill.className = 'connection-pill stale';
        text.textContent = 'Waiting';
    }
}

function initChart() {
    if (typeof Chart === 'undefined') return;
    const canvas = document.getElementById('historyChart');
    if (!canvas) return;
    const ctx = canvas.getContext('2d');
    const isDark = window.matchMedia('(prefers-color-scheme: dark)').matches;
    const gridColor = isDark ? 'rgba(148, 163, 184, 0.14)' : 'rgba(15, 23, 42, 0.08)';
    const tickColor = isDark ? '#94a3b8' : '#64748b';

    state.chart = new Chart(ctx, {
        type: 'line',
        data: {
            labels: [],
            datasets: [
                {
                    label: 'Water Level (%)',
                    data: [],
                    borderColor: '#0ea5e9',
                    backgroundColor: 'rgba(14, 165, 233, 0.16)',
                    borderWidth: 2.5,
                    fill: true,
                    tension: 0.35,
                    pointRadius: 0,
                    pointHitRadius: 12,
                    yAxisID: 'y'
                },
                {
                    label: 'Distance (cm)',
                    data: [],
                    borderColor: '#8b5cf6',
                    backgroundColor: 'transparent',
                    borderWidth: 1.8,
                    borderDash: [4, 4],
                    fill: false,
                    tension: 0.35,
                    pointRadius: 0,
                    pointHitRadius: 12,
                    yAxisID: 'y1'
                }
            ]
        },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            interaction: { mode: 'index', intersect: false },
            plugins: {
                legend: {
                    display: true,
                    position: 'top',
                    labels: {
                        color: tickColor,
                        usePointStyle: true,
                        boxWidth: 8,
                        padding: 14,
                        font: { size: 12, weight: '600' }
                    }
                }
            },
            scales: {
                y: {
                    type: 'linear',
                    position: 'left',
                    min: 0,
                    max: 100,
                    ticks: { color: tickColor, callback: (v) => `${v}%` },
                    grid: { color: gridColor }
                },
                y1: {
                    type: 'linear',
                    position: 'right',
                    ticks: { color: tickColor, callback: (v) => `${v} cm` },
                    grid: { drawOnChartArea: false }
                },
                x: {
                    ticks: { color: tickColor, maxTicksLimit: 6 },
                    grid: { display: false }
                }
            }
        }
    });
}

function updateChart() {
    if (!state.chart) return;
    state.chart.data.labels = state.history.map((pt) => formatTime(pt.timestamp));
    state.chart.data.datasets[0].data = state.history.map((pt) => pt.level);
    state.chart.data.datasets[1].data = state.history.map((pt) => pt.distance);
    state.chart.update('none');

    const subtitle = document.getElementById('history-subtitle');
    if (subtitle) {
        subtitle.textContent = state.history.length > 0
            ? `Showing ${state.history.length} recent readings`
            : 'Waiting for readings';
    }
}

function formatTime(date) {
    return date.toLocaleTimeString('en-US', {
        hour: '2-digit',
        minute: '2-digit',
        second: '2-digit',
        hour12: false
    });
}

function formatAge(seconds) {
    if (seconds < 60) return `${seconds}s`;
    const mins = Math.floor(seconds / 60);
    if (mins < 60) return `${mins}m`;
    const hrs = Math.floor(mins / 60);
    return `${hrs}h`;
}

function clamp(val, min, max) {
    return Math.min(max, Math.max(min, val));
}

window.addEventListener('beforeunload', () => {
    if (state.pollInterval) clearInterval(state.pollInterval);
});
