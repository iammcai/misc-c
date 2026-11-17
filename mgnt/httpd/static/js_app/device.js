/**
 * @file device.js
 * @brief device页面逻辑
 */
import { 
    startPolling, 
    stopPolling 
} from '../js_lib/poll.js';

let pollTimer = null;
const POLL_INTERVAL = 1 * 1000;         // 1s一次

let led_status = null;
let led_toggle = null;
let sht30_temp = null;
let sht30_humi = null;
let bh1750_lux = null;

let led_pending = false;        // led是否处于切换状态

/**
 * @function        更新led
 */
function led_update(status) {
    if(status === 'on') {
        if(led_status)
            led_status.textContent = 'ON';
        if(led_toggle)
            led_toggle.checked = 1;
    } else if (status === 'off') {
        if(led_status)
            led_status.textContent = 'OFF';
        if(led_toggle)
            led_toggle.checked = 0;
    } else {
        if(led_status)
            led_status.textContent = '--';
        if(led_toggle)
            led_toggle.checked = 0;
    }
}

/**
 * @function        请求后端切换 LED
 * @param {boolean} isOn true=开 false=关
 */
async function led_turn_request(isOn) {
    const res = await fetch('/api/led/turn', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ on: isOn })
    });
    if (!res.ok) throw new Error(`LED turn HTTP ${res.status}`);
}

/**
 * @function        LED 开关 change 回调
 */
async function led_on_change(e) {
    const isOn = e.target.checked;          // true = 开, false = 关
    led_update(isOn ? 'on' : 'off');        // 先更新更新
    led_pending = true;
    try {
        await led_turn_request(isOn);
        console.log('[DEVICE] LED turn ok:', isOn);
    } catch (err) {
        console.error('[DEVICE] LED turn failed:', err);
        led_update(isOn ? 'off' : 'on');    // 失败回滚
    } finally {
        led_pending = false;
    }
}

/**
 * @function        device sync
 * @brief           拉取device数据进行更新
 */
async function deviceSyncData() {
    try {
        const response = await fetch('/api/device/sync', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
        });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const json = await response.json();

        // 更新数据
        if(!led_pending)    led_update(json.led.status);
        if(sht30_temp)      sht30_temp.textContent = `${json.sht30.temperature.toFixed(2)}`;
        if(sht30_humi)      sht30_humi.textContent = `${json.sht30.humidity.toFixed(2)}`;
        if(bh1750_lux)      bh1750_lux.textContent = `${json.bh1750.lux.toFixed(2)}`;
    } catch (err) {
        console.error("[DEVICE] Sync failed:", err);
        // 错误显示
        if(sht30_temp)      sht30_temp.textContent = `--`;
        if(sht30_humi)      sht30_humi.textContent = `--`;
        if(bh1750_lux)      bh1750_lux.textContent = `--`;
    }
}

export const deviceSyncHdl = {
    init: () => {
        led_status = document.getElementById('dev_led');
        led_toggle = document.getElementById('led_toggle');
        sht30_temp = document.getElementById('dev_temp');
        sht30_humi = document.getElementById('dev_humi');
        bh1750_lux = document.getElementById('dev_light');
        if(led_toggle)      led_toggle.addEventListener('change', led_on_change);
        pollTimer = startPolling(deviceSyncData, POLL_INTERVAL);
    },
    refresh: deviceSyncData,
    destroy: () => {
        if(led_toggle)      led_toggle.removeEventListener('change', led_on_change);
        stopPolling(pollTimer);
        pollTimer = null;
    }
};