/**
 * @file realtime.js
 * @brief realtime 时间显示逻辑
 */

import {
    startPolling,
    stopPolling
} from '../js_lib/poll.js';

let realtimeEl = null;

const SYNC_INTERVAL = 30 * 1000;   // 30s 校准一次服务器时间
const TICK_INTERVAL = 200;         // 200ms 检查一次，秒变化才写 DOM

const PLACEHOLDER = '-- : -- : -- -- : -- : --';

let syncTimer = null;    // 接口校准轮询
let tickTimer = null;    // 本地渲染定时器
let offset = 0;          // 服务器时间 - 本地时间（毫秒）
let synced = false;
let lastSecond = -1;

/**
 * @function   格式化日期时间为 "YYYY-MM-DD HH:mm:ss"
 * @param {Date} d
 * @returns {string}
 */
function formatDateTime(d) {
    const p = (n) => String(n).padStart(2, '0');
    return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())} ` +
           `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}`;
}

/**
 * @function   把后端返回的 timestamp 统一成毫秒；非法返回 null
 *             （后端一般返回毫秒，这里顺手兼容秒级）
 */
function normalizeToMs(value) {
    if (typeof value !== 'number' || !Number.isFinite(value)) return null;
    return value < 1e12 ? value * 1000 : value;
}

/**
 * @function   渲染时钟（秒变化才写 DOM，避免无谓的重排）
 */
function renderRealtime(force = false) {
    if (!realtimeEl) {
        realtimeEl = document.getElementById('realtime');
    }
    if (!realtimeEl) return;
    if (!synced) {
        if (force) realtimeEl.textContent = PLACEHOLDER;
        return;
    }
    const now = Date.now() + offset;
    const sec = Math.floor(now / 1000);
    if (!force && sec === lastSecond) return;
    lastSecond = sec;
    realtimeEl.textContent = formatDateTime(new Date(now));
}

/**
 * @function   GET /api/sys/realtime，校准本地时钟偏移
 *             失败时保留上一次 offset 继续走时，不清空显示
 */
async function realtimeSyncData() {
    try {
        const t0 = Date.now();
        const response = await fetch('/api/sys/realtime', {
            method: 'POST',
            cache: 'no-store'
        });
        const t1 = Date.now();
        if (!response.ok) throw new Error(`HTTP ${response.status}`);

        const json = await response.json();
        const serverMs = normalizeToMs(json?.realtime);
        if (serverMs == null) throw new Error('invalid timestamp');

        // RTT 校正：假设上下行延迟对称，用 (t0+t1)/2 代表服务器发响应的时刻
        offset = serverMs - (t0 + t1) / 2;
        synced = true;
        renderRealtime(true);
    } catch (err) {
        console.error('[REALTIME] Sync failed:', err);
    }
}

export const realtimeSyncHdl = {
    init: () => {
        realtimeEl = document.getElementById('realtime');

        if (tickTimer) clearInterval(tickTimer);
        if (syncTimer) stopPolling(syncTimer);

        renderRealtime(true);
        tickTimer = setInterval(() => renderRealtime(), TICK_INTERVAL);
        syncTimer = startPolling(realtimeSyncData, SYNC_INTERVAL);
    },
    refresh: realtimeSyncData,
    destroy: () => {
        if (syncTimer) {
            stopPolling(syncTimer);
            syncTimer = null;
        }
        if (tickTimer) {
            clearInterval(tickTimer);
            tickTimer = null;
        }
        // 重置状态，防止 bfcache 恢复时带着脏数据
        synced = false;
        lastSecond = -1;
        offset = 0;
        realtimeEl = null; 
    }
};