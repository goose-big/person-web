/**
 * 后台管理 - 共享工具函数
 * 供 admin-projects.js / admin-blogs.js / admin-artworks.js 共用
 */

// 固定指向本地服务器，避免 file:// 协议下 window.location.origin 导致 fetch 失败
var UPLOAD_API = 'http://localhost:3000/api/upload';

/* 页面内短暂通知（替代 alert） */
function notify(msg, type) {
  type = type || 'info';
  var el = document.getElementById('__admin_notify');
  if (!el) {
    el = document.createElement('div');
    el.id = '__admin_notify';
    el.style.cssText = 'position:fixed;top:16px;left:50%;transform:translateX(-50%);z-index:99999;padding:10px 24px;border-radius:10px;font-size:0.85rem;font-weight:600;pointer-events:none;transition:opacity 0.3s;opacity:0;';
    document.body.appendChild(el);
  }
  var colors = { info: '#ffe8b0', success: '#cceae6', error: '#ffd4d4' };
  var textColors = { info: '#3a322a', success: '#1a4a3a', error: '#7a2020' };
  el.style.background = colors[type] || colors.info;
  el.style.color = textColors[type] || textColors.info;
  el.textContent = msg;
  el.style.opacity = '1';
  clearTimeout(el._timer);
  el._timer = setTimeout(function() { el.style.opacity = '0'; }, 2500);
}

/* ---------- 安全转义 ---------- */
function escapeHtml(str) {
  const div = document.createElement('div');
  div.textContent = str || '';
  return div.innerHTML;
}

function escapeAttr(str) {
  return (str || '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/'/g, '&#39;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
}

/* ---------- 内容块渲染 ---------- */
function renderContentBlocks(blocks, containerId, prefix) {
  let html = '';
  (blocks || []).forEach(function(block, i) {
    const type = block.type || 'heading';
    if (type === 'heading') {
      html += '<div class="editor-content-block" data-block-type="heading">' +
        '<div class="editor-content-row">' +
          '<span style="font-size:0.75rem;color:var(--primary);">📌 标题</span>' +
          '<input type="text" class="editor-input" value="' + escapeAttr(block.value || '') + '" placeholder="输入标题" data-' + prefix + '-idx="' + i + '" data-field="value">' +
          '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
        '</div>' +
      '</div>';
    } else if (type === 'text') {
      html += '<div class="editor-content-block" data-block-type="text">' +
        '<div class="editor-content-row">' +
          '<span style="font-size:0.75rem;color:var(--text-muted);">📝 文本</span>' +
          '<div style="flex:1;"></div>' +
          '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
        '</div>' +
        '<textarea class="editor-textarea" rows="3" placeholder="输入文本内容" data-' + prefix + '-idx="' + i + '" data-field="value">' + escapeHtml(block.value || '') + '</textarea>' +
      '</div>';
    } else if (type === 'image') {
      html += '<div class="editor-content-block" data-block-type="image">' +
        '<div class="editor-content-row">' +
          '<span style="font-size:0.75rem;color:var(--text-muted);">🖼️ 图片</span>' +
          '<input type="text" class="editor-input" style="flex:1;" value="' + escapeAttr(block.value || '') + '" placeholder="图片URL 或 上传" data-' + prefix + '-idx="' + i + '" data-field="value">' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadImage(this)" title="上传图片">📤</button>' +
          '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
        '</div>' +
        (block.value ? '<div style="margin-top:8px;"><img src="' + escapeAttr(block.value) + '" style="max-width:200px;max-height:150px;border-radius:8px;border:1px solid var(--border);" onerror="this.style.display=\'none\'"></div>' : '') +
      '</div>';
    }
  });
  const container = document.getElementById(containerId);
  if (container) container.innerHTML = html;
}

/* ---------- 收集内容块数据 ---------- */
function collectContentBlocks(containerId) {
  const blocks = document.querySelectorAll('#' + containerId + ' .editor-content-block');
  const content = [];
  blocks.forEach(function(block) {
    const type = block.dataset.blockType || 'heading';
    const valueEl = block.querySelector('[data-field="value"]');
    content.push({
      type: type,
      value: valueEl ? valueEl.value.trim() : ''
    });
  });
  return content;
}

/* ---------- 添加内容块 ---------- */
function addContentBlock(containerId, type, prefix) {
  const container = document.getElementById(containerId);
  if (!container) return;
  const idx = container.children.length;
  const block = document.createElement('div');
  block.className = 'editor-content-block';
  block.dataset.blockType = type;

  if (type === 'heading') {
    block.innerHTML = '<div class="editor-content-row">' +
      '<span style="font-size:0.75rem;color:var(--primary);">📌 标题</span>' +
      '<input type="text" class="editor-input" placeholder="输入标题" data-' + prefix + '-idx="' + idx + '" data-field="value">' +
      '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
    '</div>';
  } else if (type === 'text') {
    block.innerHTML = '<div class="editor-content-row">' +
      '<span style="font-size:0.75rem;color:var(--text-muted);">📝 文本</span>' +
      '<div style="flex:1;"></div>' +
      '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
    '</div>' +
    '<textarea class="editor-textarea" rows="3" placeholder="输入文本内容" data-' + prefix + '-idx="' + idx + '" data-field="value"></textarea>';
  } else if (type === 'image') {
    block.innerHTML = '<div class="editor-content-row">' +
      '<span style="font-size:0.75rem;color:var(--text-muted);">🖼️ 图片</span>' +
      '<input type="text" class="editor-input" style="flex:1;" placeholder="图片URL 或 上传" data-' + prefix + '-idx="' + idx + '" data-field="value">' +
      '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadImage(this)" title="上传图片">📤</button>' +
      '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
    '</div>';
  }
  container.appendChild(block);
  // 隐藏粘贴提示
  const indicator = document.getElementById('pasteIndicator');
  if (indicator) indicator.style.display = 'none';
}

/* ---------- 封面图片上传 ---------- */
window.editorUploadCover = function(btn) {
  const input = document.createElement('input');
  input.type = 'file';
  input.accept = 'image/*';
  input.onchange = function() {
    const file = this.files[0];
    if (!file) return;

    const formData = new FormData();
    formData.append('file', file);

    const coverInput = btn.parentElement.querySelector('[data-cover]');

    fetch(UPLOAD_API, { method: 'POST', body: formData })
      .then(function(r) { return r.json(); })
      .then(function(data) {
        if (data.url) {
          if (coverInput) coverInput.value = data.url;
          notify('封面上传成功', 'success');
        } else {
          notify('上传失败：' + (data.error || '未知错误'), 'error');
        }
      })
      .catch(function() {
        notify('上传失败：无法连接服务器', 'error');
      });
  };
  input.click();
};

/* ---------- 内容块图片上传 ---------- */
window.editorUploadImage = function(btn) {
  const input = document.createElement('input');
  input.type = 'file';
  input.accept = 'image/*';
  input.onchange = function() {
    const file = this.files[0];
    if (!file) return;

    const formData = new FormData();
    formData.append('file', file);

    const imgInput = btn.parentElement.querySelector('[data-field="value"]');

    fetch(UPLOAD_API, { method: 'POST', body: formData })
      .then(function(r) { return r.json(); })
      .then(function(data) {
        if (data.url) {
          if (imgInput) {
            imgInput.value = data.url;
            // 动态插入预览缩略图，避免整体重建导致卡顿
            var parent = imgInput.closest('.editor-content-block');
            var existing = parent.querySelector('img');
            if (existing) {
              existing.src = data.url;
              existing.style.display = '';
            } else {
              var wrap = document.createElement('div');
              wrap.style.cssText = 'margin-top:8px;';
              wrap.innerHTML = '<img src="' + data.url + '" style="max-width:200px;max-height:150px;border-radius:8px;border:1px solid var(--border);" onerror="this.style.display=\'none\'">';
              parent.appendChild(wrap);
            }
          }
        } else {
          notify('上传失败：' + (data.error || '未知错误'), 'error');
        }
      })
      .catch(function() {
        notify('上传失败：无法连接服务器', 'error');
      });
  };
  input.click();
};

/* ---------- 剪贴板粘贴图片 ---------- */
function uploadClipboardImage(file, callback) {
  const formData = new FormData();
  formData.append('file', file);

  fetch(UPLOAD_API, { method: 'POST', body: formData })
    .then(function(r) { return r.json(); })
    .then(function(data) {
      if (data.url) {
        callback(data.url);
      } else {
        fallbackBase64(file, callback);
      }
    })
    .catch(function() {
      fallbackBase64(file, callback);
    });
}

function fallbackBase64(file, callback) {
  var reader = new FileReader();
  reader.onload = function(e) {
    callback(e.target.result);
  };
  reader.readAsDataURL(file);
}

function getActiveContentBlocksInfo() {
  // 按优先级查找当前可见的内容块容器
  const containers = [
    { id: 'contentBlocks', prefix: 'content' },
    { id: 'blogContentBlocks', prefix: 'blog-content' },
    { id: 'artworkContentBlocks', prefix: 'artwork-content' }
  ];
  for (let i = 0; i < containers.length; i++) {
    const el = document.getElementById(containers[i].id);
    if (el && el.offsetParent !== null) {
      return containers[i];
    }
  }
  return null;
}

function insertPastedImage(url) {
  const info = getActiveContentBlocksInfo();
  if (!info) {
    notify('请先在编辑器中打开一个作品，再粘贴图片', 'info');
    return;
  }
  const container = document.getElementById(info.id);
  const idx = container.children.length;
  const block = document.createElement('div');
  block.className = 'editor-content-block';
  block.dataset.blockType = 'image';

  block.innerHTML = '<div class="editor-content-row">' +
    '<span style="font-size:0.75rem;color:var(--text-muted);">🖼️ 图片</span>' +
    '<input type="text" class="editor-input" style="flex:1;" value="' + escapeAttr(url) + '" placeholder="图片URL" data-' + info.prefix + '-idx="' + idx + '" data-field="value">' +
    '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadImage(this)" title="重新上传">📤</button>' +
    '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="this.closest(\'.editor-content-block\').remove()">✕</button>' +
  '</div>' +
  '<div style="margin-top:8px;"><img src="' + escapeAttr(url) + '" style="max-width:200px;max-height:150px;border-radius:8px;border:1px solid var(--border);" onerror="this.style.display=\'none\'"></div>';

  container.appendChild(block);
  block.scrollIntoView({ behavior: 'smooth', block: 'center' });

  const indicator = document.getElementById('pasteIndicator');
  if (indicator) indicator.style.display = 'none';
}

document.addEventListener('paste', function(e) {
  const items = e.clipboardData && e.clipboardData.items;
  if (!items) return;

  for (let i = 0; i < items.length; i++) {
    if (items[i].type.indexOf('image') !== -1) {
      e.preventDefault();
      const file = items[i].getAsFile();
      if (!file) continue;

      // 如果当前焦点在封面输入框上，直接上传并填充
      const activeEl = document.activeElement;
      if (activeEl && activeEl.hasAttribute('data-cover')) {
        const coverInput = activeEl;
        coverInput.placeholder = '⏳ 上传中...';

        uploadClipboardImage(file, function(url) {
          coverInput.value = url;
          coverInput.placeholder = '图片URL 或 直接 Ctrl+V 粘贴';
        });
        return;
      }

      // 否则插入内容块
      const info = getActiveContentBlocksInfo();
      if (!info) {
        notify('请先在编辑器中打开一个作品进行编辑，再粘贴图片。\n提示：如果要在封面字段粘贴图片，请先点击封面输入框再 Ctrl+V。', 'info');
        return;
      }

      const indicator = document.getElementById('pasteIndicator');
      if (indicator) {
        indicator.textContent = '⏳ 正在上传图片...';
        indicator.style.display = 'block';
      }

      uploadClipboardImage(file, function(url) {
        if (indicator) indicator.style.display = 'none';
        insertPastedImage(url);
      });
      return;
    }
  }
});

/* ---------- 粘贴提示 ---------- */
function showPasteHint(containerId) {
  const container = document.getElementById(containerId);
  if (!container) return;
  const existing = document.getElementById('pasteIndicator');
  if (existing) existing.remove();
  if (container.children.length === 0) {
    const hint = document.createElement('div');
    hint.id = 'pasteIndicator';
    hint.style.cssText = 'text-align:center;padding:20px;color:var(--text-muted);font-size:0.85rem;border:2px dashed var(--border);border-radius:10px;margin-top:8px;';
    hint.textContent = '📋 Ctrl+V 粘贴图片，自动上传并插入';
    container.appendChild(hint);
  }
}

/* 包装 renderContentBlocks，自动显示粘贴提示 */
const _origRenderContentBlocks = renderContentBlocks;
renderContentBlocks = function(blocks, containerId, prefix) {
  _origRenderContentBlocks(blocks, containerId, prefix);
  setTimeout(function() { showPasteHint(containerId); }, 100);
};

/* 导出添加内容块的全局函数 */
window.editorAddContentBlock = function(containerId, type, prefix) {
  addContentBlock(containerId, type, prefix);
};
