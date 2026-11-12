// ==========================================
// 页面路由切换逻辑（支持刷新保持状态）
// ==========================================

/**
 * 切换到指定页面
 * @param {string} pageName - 对应 HTML 中的 data-page 值 (如 'dashboard', 'network')
 * @param {boolean} updateHash - 是否需要更新 URL hash
 */
function switchPage(pageName, updateHash = true) {
    // 1. 隐藏所有页面
    document.querySelectorAll('.page').forEach(page => {
        page.classList.remove('active-page');
    });

    // 2. 显示目标页面
    const targetPage = document.getElementById(`page-${pageName}`);
    if (targetPage) {
        targetPage.classList.add('active-page');
    } else {
        // 如果找不到目标页，降级显示 dashboard
        document.getElementById('page-dashboard').classList.add('active-page');
        pageName = 'dashboard';
    }

    // 3. 更新左侧菜单的高亮状态
    document.querySelectorAll('.nav-item').forEach(item => {
        item.classList.remove('active');
        if (item.getAttribute('data-page') === pageName) {
            item.classList.add('active');
        }
    });

    // 4. 更新 URL 的 Hash（不触发页面刷新）
    if (updateHash) {
        window.history.replaceState(null, '', `#${pageName}`);
    }
}

// 引入realtime.js
import { realtimeSyncHdl } from './js_app/realtime.js';
// 引入device.js
import { deviceSyncHdl } from './js_app/device.js';
// 引入sht30.js
import { SHT30HistoryChart } from './js_app/sht30.js';
// 引入network.js
import { networkSyncHdl } from "./js_app/network.js"
// 引入sysmon.js
import { sysmonSyncHdl } from "./js_app/sysmon.js"

document.addEventListener('DOMContentLoaded', function(){

    // 绑定左侧导航栏点击事件
    document.querySelectorAll('.nav-item').forEach(item => {
        item.addEventListener('click', (e) => {
            e.preventDefault();
            const pageName = item.getAttribute('data-page');
            switchPage(pageName);
        });
    });

    const currentHash = window.location.hash.substring(1);
    if (currentHash) {
        switchPage(currentHash, false);
    } else {
        switchPage('dashboard', false);
    }

    window.addEventListener('hashchange', () => {
        const hash = window.location.hash.substring(1);
        switchPage(hash || 'dashboard', false);
    });

    // 统一管理所有需要轮询的模块
    const syncModules = [
        realtimeSyncHdl,
        deviceSyncHdl,
        SHT30HistoryChart,
        networkSyncHdl,
        sysmonSyncHdl
    ];

    // 启动所有模块
    function startAllModules() {
        syncModules.forEach(mod => {
            if (mod && typeof mod.init === 'function') {
                mod.init();
            }
        });
    }

    // 停止所有模块
    function stopAllModules() {
        syncModules.forEach(mod => {
            if (mod && typeof mod.destroy === 'function') {
                mod.destroy();
            }
        });
    }

    // 初始启动
    startAllModules();

    // 监听页面可见性变化
    document.addEventListener('visibilitychange', () => {
        if (document.hidden) {
            console.debug('[APP] Page hidden, polling paused');
            stopAllModules();
        } else {
            console.debug('[APP] Page visible, polling resumed');
            startAllModules();
        }
    });
});