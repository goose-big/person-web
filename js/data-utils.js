/**
 * 数据存储公共工具
 * - 深拷贝（防止修改返回数据时污染默认值）
 * - localStorage 安全读写
 * - 图片路径自动修正（file:// 协议下转 http://localhost:3000）
 *
 * 被 projects.js / blog.js / artwork.js / blog-profile.js 共用
 */

/* 图片路径修正：兼容 file:// / localhost / GitHub Pages 三种环境 */
function fixImgUrl(url) {
  if (!url || typeof url !== 'string') return url;
  if (url.indexOf('http://') === 0 || url.indexOf('https://') === 0 || url.indexOf('data:image/') === 0) return url;

  // file:// 协议 → 补全为 localhost:3000
  if (window.location.protocol === 'file:') {
    if (url.indexOf('/uploads/') === 0) return 'http://localhost:3000' + url;
    if (url.indexOf('uploads/') === 0) return 'http://localhost:3000/' + url;
    return url;
  }

  // http/https 环境：绝对路径 /uploads/xxx 在子目录下会指向域名根路径
  // 如 GitHub Pages /person-web/ 下 /uploads/x.webp 会错误指向 xxx.github.io/uploads/x.webp
  if (url.indexOf('/uploads/') === 0 && window.location.pathname.split('/').length > 2) {
    return url.substring(1); // 去掉前导 / ，变成相对路径
  }
  return url;
}

function safeLocalSet(key, value) {
  try {
    var json = JSON.stringify(value);
    localStorage.setItem(key, json);
    return true;
  } catch (e) {
    console.warn('[data-utils] 保存失败:', key, e.message);
    // 如果页面有 notify 函数，通知用户
    if (typeof notify === 'function') {
      notify('保存失败：存储空间不足！请打开 repair.html 迁移数据', 'error');
    }
    return false;
  }
}

function safeLocalGet(key) {
  try {
    var raw = localStorage.getItem(key);
    if (raw === null || raw === undefined) return null;
    return JSON.parse(raw);
  } catch (e) {
    return null;
  }
}

function deepClone(data) {
  if (data === null || data === undefined) return data;
  try {
    return JSON.parse(JSON.stringify(data));
  } catch (e) {
    return data;
  }
}
