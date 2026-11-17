/**
 * @file sysmon.js
 * @brief sysmon页面逻辑
 */
import { 
    startPolling, 
    stopPolling 
} from '../js_lib/poll.js';

let pollTimer = null;
const POLL_INTERVAL = 1 * 1000;         // 1s一次

const cpu_total = document.getElementById('cpu_total');
const cpu0 = document.getElementById('cpu0');
const cpu1 = document.getElementById('cpu1');
const cpu2 = document.getElementById('cpu2');
const cpu3 = document.getElementById('cpu3');

/**
 * @function        device sync
 * @brief           拉取device数据进行更新
 */
async function sysmonSyncData() {
    try {
        const response = await fetch('/api/sysmon/sync', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
        });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const json = await response.json();

        // TODO: 更新数据

        if(cpu_total)       cpu_total.textContent = `${json.cpu_usage.total.toFixed(2)}`;
        if(cpu0)            cpu0.textContent = `${json.cpu_usage.cpu0.toFixed(2)}`;
        if(cpu1)            cpu1.textContent = `${json.cpu_usage.cpu1.toFixed(2)}`;
        if(cpu2)            cpu2.textContent = `${json.cpu_usage.cpu2.toFixed(2)}`;
        if(cpu3)            cpu3.textContent = `${json.cpu_usage.cpu3.toFixed(2)}`;

    } catch (err) {
        console.error("[SYSMON] Sync failed:", err);
    }
}

export const sysmonSyncHdl = {
    init: () => {
        pollTimer = startPolling(sysmonSyncData, POLL_INTERVAL);
    },
    refresh: sysmonSyncData,
    destroy: () => {
        stopPolling(pollTimer);
        pollTimer = null;
    }
};