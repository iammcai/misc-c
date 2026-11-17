/**
 * @file network.js
 * @brief network页面逻辑
 */

import { 
    createLineChart, 
    updateChartData, 
    destroyChart,
    HistoryBuffer
} from '../js_lib/line_chart.js';

import { 
    startPolling, 
    stopPolling 
} from '../js_lib/poll.js';

let cardEth0 = null;
let cardWlan0 = null;

// 保留最近 120 个点 120s
const MAX_POINTS = 120;
// eth0 的收发缓存，增加第二个参数作为 sessionStorage 的唯一标识
const eth0RxRateBuffer = new HistoryBuffer(MAX_POINTS, 'net_eth0_rx');
const eth0TxRateBuffer = new HistoryBuffer(MAX_POINTS, 'net_eth0_tx');
const eth0RxCountBuffer = new HistoryBuffer(MAX_POINTS, 'net_eth0_rx_count');
const eth0TxCountBuffer = new HistoryBuffer(MAX_POINTS, 'net_eth0_tx_count');
// wlan0 的收发缓存
const wlan0RxBuffer = new HistoryBuffer(MAX_POINTS, 'net_wlan0_rx');
const wlan0TxBuffer = new HistoryBuffer(MAX_POINTS, 'net_wlan0_tx');

let eth0RateChartInstance = null;
let eth0CountChartInstance = null;
let wlan0RateChartInstance = null;
let pollTimer = null;
const POLL_INTERVAL = 1 * 1000;         // 1s一次

/**
 * @brief   RATE折线图配置
 */
const RATE_CHART_CONFIG = {
    theme: 'default',
    options: {
        animation: false
    },
    datasets: [
        {
            label: 'RX Rate',
            data: [],
            yAxisID: 'yLeft',
            pointRadius: 0,
            pointHoverRadius: 3,
            spanGaps: false // 遇到 null 时断开线条，防止对数坐标轴错误连线
        },
        {
            label: 'TX Rate',
            data: [],
            yAxisID: 'yRight',
            pointRadius: 0,
            pointHoverRadius: 3,
            spanGaps: false
        }
    ],
    scales: {
        yLeft: { 
            type: 'logarithmic',
            position: 'left',
            title: { display: true, text: 'Bytes/s (Log)' },
            ticks: {
                callback: function(value) {
                    if (value >= 1024 * 1024) return (value / (1024 * 1024)).toFixed(1) + ' MB/s';
                    if (value >= 1024) return (value / 1024).toFixed(1) + ' KB/s';
                    return value + ' B/s';
                }
            }
        },
        yRight: { 
            type: 'logarithmic',
            position: 'right',
            title: { display: true, text: 'Bytes/s (Log)' },
            ticks: {
                callback: function(value) {
                    if (value >= 1024 * 1024) return (value / (1024 * 1024)).toFixed(1) + ' MB/s';
                    if (value >= 1024) return (value / 1024).toFixed(1) + ' KB/s';
                    return value + ' B/s';
                }
            }
        }
    }
};

/**
 * @brief   COUNT折线图配置
 */
const COUNT_CHART_CONFIG = {
    theme: 'default',
    options: {
        animation: false
    },
    datasets: [
        {
            label: 'RX Size',
            data: [],
            yAxisID: 'yLeft',
            pointRadius: 0,
            pointHoverRadius: 3,
            spanGaps: false // 遇到 null 时断开线条，防止对数坐标轴错误连线
        },
        {
            label: 'TX Size',
            data: [],
            yAxisID: 'yRight',
            pointRadius: 0,
            pointHoverRadius: 3,
            spanGaps: false
        }
    ],
    scales: {
        yLeft: { 
            type: 'logarithmic',
            position: 'left',
            title: { display: true, text: 'BYTES (Log)' },
            ticks: {
                callback: function(value) {
                    if (value >= 1000 * 1000) return (value / (1000 * 1000)).toFixed(2) + ' MB';
                    if (value >= 1000) return (value / 1000).toFixed(2) + ' KB';
                    return value + ' B';
                }
            }
        },
        yRight: { 
            type: 'logarithmic',
            position: 'right',
            title: { display: true, text: 'BYTES (Log)' },
            ticks: {
                callback: function(value) {
                    if (value >= 1000 * 1000) return (value / (1000 * 1000)).toFixed(2) + ' MB';
                    if (value >= 1000) return (value / 1000).toFixed(2) + ' KB';
                    return value + ' B';
                }
            }
        }
    }
};

/**
 * @function        判断值是否为"有内容的普通对象"
 * @param {*} obj
 * @param {string[]|null} requiredKeys 可选，必须同时具备的字段名
 * @returns {boolean}
 */
function hasObject(obj, requiredKeys = null) {
    if (obj === null || typeof obj !== 'object' || Array.isArray(obj)) return false;
    if (requiredKeys) {
        return requiredKeys.every(k => obj[k] !== undefined && obj[k] !== null);
    }
    return Object.keys(obj).length > 0;
}

// 页面加载时请求后端全量历史数据并灌入前端缓存
async function fetchInitialHistory() {
    try {
        const response = await fetch('/api/network/history', { method: 'POST' });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const json = await response.json();

        if (json.eth0) {
            eth0RxRateBuffer.loadHistory(json.eth0.rx.rate || []);
            eth0RxCountBuffer.loadHistory(json.eth0.rx.size || []);
            eth0TxRateBuffer.loadHistory(json.eth0.tx.rate || []);
            eth0TxCountBuffer.loadHistory(json.eth0.tx.size || []);
        }
        if (json.wlan0) {
            wlan0RxBuffer.loadHistory(json.wlan0.rx.rate || []);
            wlan0TxBuffer.loadHistory(json.wlan0.tx.rate || []);
        }

        renderCharts();
    } catch (err) {
        console.warn("[NETWORK] fetch history failed:", err);
    }
}

// 提取公共渲染逻辑，供初始化和每秒轮询复用
function renderCharts() {
    if (eth0RateChartInstance) {
        updateChartData(eth0RateChartInstance, {
            labels: eth0RxRateBuffer.getLabels(),
            values: [eth0RxRateBuffer.getValues(), eth0TxRateBuffer.getValues()]
        });
    }
    if (eth0CountChartInstance) {
        updateChartData(eth0CountChartInstance, {
            labels: eth0RxCountBuffer.getLabels(),
            values: [eth0RxCountBuffer.getValues(), eth0TxCountBuffer.getValues()]
        });
    }
    if (wlan0RateChartInstance) {
        updateChartData(wlan0RateChartInstance, {
            labels: wlan0RxBuffer.getLabels(),
            values: [wlan0RxBuffer.getValues(), wlan0TxBuffer.getValues()]
        });
    }
}

async function networkSyncData() {

    if (!cardEth0 || !cardWlan0) {
        cardEth0 = document.getElementById('card-eth0');
        cardWlan0 = document.getElementById('card-wlan0');
        if (!cardEth0 && !cardWlan0) return; 
    }

    try {
        const response = await fetch('/api/network/sync', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
        });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const json = await response.json();

        // 更新数据

        // 控制eth0/wlan0页面的展示和隐藏
        const eth0Online = hasObject(json?.eth0);
        const wlan0Online = hasObject(json?.wlan0);
        if(cardEth0)    cardEth0.style.display = eth0Online ? '' : 'none';
        if(cardWlan0)   cardWlan0.style.display = wlan0Online ? '' : 'none';
        // eth0
        if(eth0Online && cardEth0)
        {
            const rx_rate = document.getElementById('eth0_rx_rate');
            const rx_size = document.getElementById('eth0_total_rx_size');
            const rx_cnt = document.getElementById('eth0_total_rx_count');
            const rx_avg_size = document.getElementById('eth0_rx_avg_size');
            const tx_rate = document.getElementById('eth0_tx_rate');
            const tx_size = document.getElementById('eth0_total_tx_size');
            const tx_cnt = document.getElementById('eth0_total_tx_count');
            const tx_avg_size = document.getElementById('eth0_tx_avg_size');

            if(rx_rate)     rx_rate.textContent = `${(Number(json.eth0.rx.rate) / 1000).toFixed(2)}`;          // kB/s
            if(rx_size)     rx_size.textContent = `${(Number(json.eth0.rx.size) / 1000 / 1000).toFixed(2)}`;   // MB
            if(rx_cnt)      rx_cnt.textContent = `${json.eth0.rx.count}`;
            // 增加 || 1 防止 count 为 0 时除以零产生 NaN
            if(rx_avg_size) rx_avg_size.textContent = `${(Number(json.eth0.rx.size) / Number(json.eth0.rx.count || 1)).toFixed(2)}`;
            if(tx_rate)     tx_rate.textContent = `${(Number(json.eth0.tx.rate) / 1000).toFixed(2)}`;          // kB/s
            if(tx_size)     tx_size.textContent = `${(Number(json.eth0.tx.size) / 1000 / 1000).toFixed(2)}`;   // MB
            if(tx_cnt)      tx_cnt.textContent = `${json.eth0.tx.count}`;
            if(tx_avg_size) tx_avg_size.textContent = `${(Number(json.eth0.tx.size) / Number(json.eth0.tx.count || 1)).toFixed(2)}`;

            // tx/rx折线图，不再读取后端的 history 数组，改为将当前 rate 推入前端缓存
            if(eth0RateChartInstance)
            {
                const rxVal = Number(json.eth0.rx.rate);
                const txVal = Number(json.eth0.tx.rate);
                eth0RxRateBuffer.push(rxVal > 0 ? rxVal : null);
                eth0TxRateBuffer.push(txVal > 0 ? txVal : null);
            }
            if(eth0CountChartInstance)
            {
                const rxVal = Number(json.eth0.rx.size);
                const txVal = Number(json.eth0.tx.size);
                eth0RxCountBuffer.push(rxVal > 0 ? rxVal : null);
                eth0TxCountBuffer.push(txVal > 0 ? txVal : null);
            }
        }

        // wlan0
        if(wlan0Online && cardWlan0)
        {
            const rx_rate = document.getElementById('wlan0_rx_rate');
            const rx_size = document.getElementById('wlan0_total_rx_size');
            const rx_cnt = document.getElementById('wlan0_total_rx_count');
            const rx_avg_size = document.getElementById('wlan0_rx_avg_size');
            const tx_rate = document.getElementById('wlan0_tx_rate');
            const tx_size = document.getElementById('wlan0_total_tx_size');
            const tx_cnt = document.getElementById('wlan0_total_tx_count');
            const tx_avg_size = document.getElementById('wlan0_tx_avg_size');

            if(rx_rate)     rx_rate.textContent = `${(Number(json.wlan0.rx.rate) / 1000).toFixed(2)}`;          // kB/s
            if(rx_size)     rx_size.textContent = `${(Number(json.wlan0.rx.size) / 1000 / 1000).toFixed(2)}`;   // MB
            if(rx_cnt)      rx_cnt.textContent = `${json.wlan0.rx.count}`;
            if(rx_avg_size) rx_avg_size.textContent = `${(Number(json.wlan0.rx.size) / Number(json.wlan0.rx.count || 1)).toFixed(2)}`;
            if(tx_rate)     tx_rate.textContent = `${(Number(json.wlan0.tx.rate) / 1000).toFixed(2)}`;          // kB/s
            if(tx_size)     tx_size.textContent = `${(Number(json.wlan0.tx.size) / 1000 / 1000).toFixed(2)}`;   // MB
            if(tx_cnt)      tx_cnt.textContent = `${json.wlan0.tx.count}`;
            if(tx_avg_size) tx_avg_size.textContent = `${(Number(json.wlan0.tx.size) / Number(json.wlan0.tx.count || 1)).toFixed(2)}`;

            // tx/rx折线图，同上改为推入前端缓存
            if(wlan0RateChartInstance && cardWlan0)
            {
                const rxVal = Number(json.wlan0.rx.rate);
                const txVal = Number(json.wlan0.tx.rate);
                wlan0RxBuffer.push(rxVal > 0 ? rxVal : null);
                wlan0TxBuffer.push(txVal > 0 ? txVal : null);
            }
        }

        // 每次轮询拿到新数据推入 Buffer 后，统一触发一次图表重绘
        renderCharts();

    } catch (err) {
        console.error("[NETWORK] Sync failed:", err);
    }
}

// 处理浏览器往返缓存恢复导致的定时器假死
function handlePageShow(event) {
    if (event.persisted) {
        networkSyncHdl.destroy();
        networkSyncHdl.init();
    }
}

export const networkSyncHdl = {
    init: () => {
        cardEth0 = document.getElementById('card-eth0');
        cardWlan0 = document.getElementById('card-wlan0');

        // 安全销毁旧实例，防止重复初始化导致定时器叠加或 Chart.js 报错
        try {
            if (pollTimer) { stopPolling(pollTimer); pollTimer = null; }
            if (eth0RateChartInstance) { destroyChart(eth0RateChartInstance); eth0RateChartInstance = null; }
            if (eth0CountChartInstance) { destroyChart(eth0CountChartInstance); eth0CountChartInstance = null; }
            if (wlan0RateChartInstance) { destroyChart(wlan0RateChartInstance); wlan0RateChartInstance = null; }
        } catch(e) {}

        eth0RateChartInstance = createLineChart('eth0-rate-line-chart', RATE_CHART_CONFIG);
        eth0CountChartInstance = createLineChart('eth0-count-line-chart', COUNT_CHART_CONFIG);
        wlan0RateChartInstance = createLineChart('wlan0-rate-line-chart', RATE_CHART_CONFIG);

        // 等待后端历史数据下发并渲染完毕
        fetchInitialHistory();
        pollTimer = startPolling(networkSyncData, POLL_INTERVAL);

        window.removeEventListener('pageshow', handlePageShow);
        window.addEventListener('pageshow', handlePageShow);
    },
    refresh: networkSyncData,
    destroy: () => {
        window.removeEventListener('pageshow', handlePageShow);

        if (pollTimer) { stopPolling(pollTimer); pollTimer = null; }
        eth0RateChartInstance = destroyChart(eth0RateChartInstance);
        eth0CountChartInstance = destroyChart(eth0CountChartInstance);
        wlan0RateChartInstance = destroyChart(wlan0RateChartInstance);

        cardEth0 = null;
        cardWlan0 = null;
    }
};
