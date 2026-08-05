var STORAGE_KEY_ARTWORKS = 'portfolio_artworks';

var defaultArtworks = [
  {
    id: 'sketch-landscape',
    title: '素描风景练习',
    date: '2025-12-20',
    category: '素描',
    cover: '', description: '一组以自然山水为主题的素描习作，注重线条肌理和明暗层次的表达。',
    content: [
      { type: 'heading', value: '创作背景' },
      { type: 'text', value: '灵感来源于西北旅行时看到的戈壁与雪山，想用最简单的黑白灰捕捉那些辽阔而安静的景象。' },
      { type: 'heading', value: '技法说明' },
      { type: 'text', value: '主要使用 2B-6B 铅笔，交叉排线与渐变过渡结合。重点练习了近景岩石的粗犷质感与远处山体的朦胧层次。' }
    ],
    tags: ['素描', '风景', '练习']
  },
  {
    id: 'ink-painting',
    title: '水墨山水',
    date: '2025-11-15',
    category: '水墨',
    cover: '', description: '写意风格的水墨山水画，探索留白与空间感。',
    content: [
      { type: 'heading', value: '创作理念' },
      { type: 'text', value: '追求"计白当黑"的传统美学。大片的留白不是空无，而是云雾、水面的暗示，给人以想象的余地。' }
    ],
    tags: ['水墨', '山水', '写意']
  },
  {
    id: 'oil-painting-still',
    title: '静物油画',
    date: '2025-10-08',
    category: '油画',
    cover: '', description: '莫兰迪式静物组合，探索色彩的克制与和谐。',
    content: [
      { type: 'heading', value: '色彩探索' },
      { type: 'text', value: '整幅画使用低饱和度的灰色调为主，辅以少量的暖色点缀。这种克制的色彩表达尝试减少视觉噪音，让观众更专注于物体的形态和光影。' }
    ],
    tags: ['油画', '静物', '莫兰迪']
  },
  {
    id: 'digital-art-01',
    title: '赛博城市',
    date: '2025-09-22',
    category: '数字绘画',
    cover: '', description: 'Procreate 绘制的未来都市概念图。',
    content: [
      { type: 'heading', value: '创作过程' },
      { type: 'text', value: '先用灰阶确定构图和光影，再逐层上色。通过多层叠加和混合模式实现霓虹灯光在潮湿街道上的反射效果。' }
    ],
    tags: ['数字绘画', '科幻', 'Procreate']
  }
];

function getArtworks() {
  // 1. 优先读当前 key
  var stored = safeLocalGet(STORAGE_KEY_ARTWORKS);
  if (stored && Array.isArray(stored) && stored.length > 0) {
    return stored;
  }

  // 2. 尝试所有已知的旧 key
  var legacyKeys = [
    'artworks', 'artwork_data', 'portfolio_artwork', 'artwork',
    'portfolio_artwork_data', 'artworkItems', 'artworks_data',
    'artworkList', 'artwork_list', 'painting_data', 'paintings'
  ];
  for (var i = 0; i < legacyKeys.length; i++) {
    var legacy = safeLocalGet(legacyKeys[i]);
    if (legacy && Array.isArray(legacy) && legacy.length > 0) {
      safeLocalSet(STORAGE_KEY_ARTWORKS, legacy);
      return legacy;
    }
  }

  // 3. 兜底：遍历 localStorage 中所有 key，找到可能是作品数据的数组
  for (var j = 0; j < localStorage.length; j++) {
    var k = localStorage.key(j);
    if (!k || k === STORAGE_KEY_ARTWORKS || k.indexOf('_backup_') === 0) continue;
    if (legacyKeys.indexOf(k) !== -1) continue; // 已检查过
    try {
      var v = safeLocalGet(k);
      if (v && Array.isArray(v) && v.length > 0 && v[0] && typeof v[0] === 'object') {
        // 判断条件：第一个元素有 title 且有 content、date、或 category
        var item = v[0];
        if (item.title && (item.content || item.date || item.category)) {
          // 排除博客数据（博客有 excerpt 字段）
          if (item.excerpt !== undefined && item.content === undefined) continue;
          // 排除作品集数据（作品集是对象不是数组）
          safeLocalSet(STORAGE_KEY_ARTWORKS, v);
          return v;
        }
      }
    } catch (e) {}
  }

  return deepClone(defaultArtworks);
}

function saveArtworks(data) {
  return safeLocalSet(STORAGE_KEY_ARTWORKS, data);
}

function resetArtworks() {
  localStorage.removeItem(STORAGE_KEY_ARTWORKS);
  return deepClone(defaultArtworks);
}
