var STORAGE_KEY_BLOGS = 'portfolio_blogs';

var defaultBlogs = [
  {
    id: 'my-first-design',
    title: '我的第一篇文章',
    date: '2026-03-10',
    category: '设计思考',
    cover: '', excerpt: '记录我在设计路上的一些心得体会。',
    content: [
      { type: 'heading', value: '引言' },
      { type: 'text', value: '一直想记录一下自己在学习和探索过程中的一些想法，今天终于开始了。' },
      { type: 'heading', value: '核心思考' },
      { type: 'text', value: '无论是嵌入式、算法还是绘画，它们之间有很多共通之处：都需要耐心、注重细节，并且保持对美的追求。' }
    ],
    tags: ['设计', '思考']
  }
];

function getBlogs() {
  // 1. 优先读当前 key
  var stored = safeLocalGet(STORAGE_KEY_BLOGS);
  if (stored && Array.isArray(stored) && stored.length > 0) {
    return stored;
  }

  // 2. 尝试所有已知的旧 key
  var legacyKeys = [
    'blogs', 'blog_data', 'portfolio_blog', 'blog', 'portfolio_blog_data',
    'blogList', 'blog_list', 'blog_posts', 'posts', 'blogItems'
  ];
  for (var i = 0; i < legacyKeys.length; i++) {
    var legacy = safeLocalGet(legacyKeys[i]);
    if (legacy && Array.isArray(legacy) && legacy.length > 0 && legacy[0].title) {
      safeLocalSet(STORAGE_KEY_BLOGS, legacy);
      return legacy;
    }
  }

  // 3. 兜底：遍历所有 key
  for (var j = 0; j < localStorage.length; j++) {
    var k = localStorage.key(j);
    if (!k || k === STORAGE_KEY_BLOGS || k.indexOf('_backup_') === 0) continue;
    if (legacyKeys.indexOf(k) !== -1) continue;
    try {
      var v = safeLocalGet(k);
      if (v && Array.isArray(v) && v.length > 0 && v[0] && typeof v[0] === 'object') {
        var item = v[0];
        // 博客特征：有 title + excerpt 或有 title + tags
        if (item.title && (item.excerpt || (item.tags && item.content === undefined))) {
          safeLocalSet(STORAGE_KEY_BLOGS, v);
          return v;
        }
      }
    } catch (e) {}
  }

  return deepClone(defaultBlogs);
}

function saveBlogs(data) {
  return safeLocalSet(STORAGE_KEY_BLOGS, data);
}

function resetBlogs() {
  localStorage.removeItem(STORAGE_KEY_BLOGS);
  return deepClone(defaultBlogs);
}
