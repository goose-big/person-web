var STORAGE_KEY = 'portfolio_projects';
var STORAGE_KEY_CATEGORIES = 'portfolio_categories';

var defaultProjects = {
  'algorithm-shortest-path': {
    title: '最短路径算法可视化', category: '算法竞赛', cover: '', description: '基于 C++ 和 Qt 的可交互图论算法可视化工具，支持 Dijkstra、A*、Floyd-Warshall 等经典算法。',
    content: [
      { type: 'heading', value: '算法设计' },
      { type: 'text', value: '核心算法采用优先队列优化的 Dijkstra 算法，时间复杂度 O((V+E)logV)。A* 算法引入启发式函数 h(n) 为欧几里得距离，大幅减少搜索节点数。' },
      { type: 'heading', value: '技术实现' },
      { type: 'text', value: '后端 C++ 实现算法核心，通过信号槽机制将搜索过程实时传递给 Qt 前端。支持逐步演示和鼠标拖拽编辑图结构。' }
    ],
    downloadUrl: '', downloadLabel: '下载文件', tags: ['C++', 'Qt', '算法', '可视化']
  },
  'embedded-smart-home': {
    title: '智能家居控制系统', category: '嵌入式开发', cover: '', description: '基于 ESP32 和 FreeRTOS 的多传感器智能家居中控系统。',
    content: [
      { type: 'heading', value: '硬件架构' },
      { type: 'text', value: '主控采用 ESP32-WROOM-32E，外接 DHT22 温湿度传感器、BH1750 光照传感器、MQ-2 烟雾传感器。通过 I2C 和 GPIO 与各模块通信。' },
      { type: 'heading', value: '软件设计' },
      { type: 'text', value: '固件基于 FreeRTOS 多任务架构，Wi-Fi 连接任务、传感器采集任务和 MQTT 上报任务分别运行在独立线程中，确保实时性。' }
    ],
    downloadUrl: '', downloadLabel: '下载文件', tags: ['ESP32', 'FreeRTOS', 'MQTT']
  }
};

var defaultCategories = [
  { name: '嵌入式开发', icon: '🔌' },
  { name: '算法竞赛', icon: '🧮' },
  { name: '数学建模', icon: '📐' },
  { name: '软件工程', icon: '💻' },
  { name: '其他', icon: '📦' }
];

/**
 * 迁移旧格式内容块（{heading,text,image} → {type,value}）
 */
function migrateContent(oldContent) {
  if (!oldContent || !Array.isArray(oldContent)) return [];
  return oldContent.map(function(block) {
    if (block.type && (block.type === 'heading' || block.type === 'text' || block.type === 'image')) {
      return block;
    }
    var result = [];
    if (block.heading) result.push({ type: 'heading', value: block.heading });
    if (block.text) result.push({ type: 'text', value: block.text });
    if (block.image) result.push({ type: 'image', value: block.image });
    return result.length ? result : [{ type: 'text', value: '' }];
  }).flat();
}

function migrateProjects(data) {
  var migrated = false;
  for (var k in data) {
    if (data[k].content && data[k].content.length > 0 && data[k].content[0].heading !== undefined) {
      data[k].content = migrateContent(data[k].content);
      migrated = true;
    }
  }
  return migrated;
}

/**
 * 获取作品数据 — 返回深拷贝，防止外部修改污染默认值
 */
function getProjects() {
  var stored = safeLocalGet(STORAGE_KEY);
  if (stored && Object.keys(stored).length > 0) {
    if (migrateProjects(stored)) {
      safeLocalSet(STORAGE_KEY, stored);
    }
    return stored;
  }
  var legacyKeys = ['projects', 'project_data', 'portfolio_project', 'project'];
  for (var i = 0; i < legacyKeys.length; i++) {
    var legacy = safeLocalGet(legacyKeys[i]);
    if (legacy && typeof legacy === 'object' && Object.keys(legacy).length > 0) {
      if (migrateProjects(legacy)) {
        safeLocalSet(STORAGE_KEY, legacy);
      }
      return legacy;
    }
  }
  return deepClone(defaultProjects);
}

/**
 * 保存作品数据到 localStorage
 */
function saveProjects(data) {
  return safeLocalSet(STORAGE_KEY, data);
}

function resetProjects() {
  localStorage.removeItem(STORAGE_KEY);
  return deepClone(defaultProjects);
}

function getCategories() {
  var stored = safeLocalGet(STORAGE_KEY_CATEGORIES);
  if (stored && Array.isArray(stored) && stored.length > 0) return stored;
  return deepClone(defaultCategories);
}

function saveCategories(data) {
  return safeLocalSet(STORAGE_KEY_CATEGORIES, data);
}

function resetCategories() {
  localStorage.removeItem(STORAGE_KEY_CATEGORIES);
  return deepClone(defaultCategories);
}

var projects = getProjects();
