/**
 * 后台管理 - 绘画作品编辑器
 * 依赖：admin-common.js, artwork.js
 */

(function() {
  'use strict';

  let editingArtworkId = null;
  let artworkData = [];

  function init() {
    artworkData = getArtworks();
    if (!Array.isArray(artworkData)) artworkData = [];
    renderArtworkList();
    bindEvents();
  }

  /* ---------- 作品列表 ---------- */
  window.renderArtworkList = function() {
    const list = document.getElementById('artworkList');
    if (!list) return;
    artworkData = getArtworks();
    if (!Array.isArray(artworkData)) artworkData = [];

    const searchVal = (document.getElementById('artworkSearch') && document.getElementById('artworkSearch').value || '').toLowerCase();
    const catFilter = document.getElementById('artworkCatFilter') && document.getElementById('artworkCatFilter').value || '';

    const filtered = artworkData.map(function(a, i) { return { data: a, idx: i }; }).filter(function(item) {
      const a = item.data;
      const matchSearch = !searchVal || (a.title && a.title.toLowerCase().indexOf(searchVal) !== -1) || (a.category && a.category.toLowerCase().indexOf(searchVal) !== -1);
      const matchCat = !catFilter || a.category === catFilter;
      return matchSearch && matchCat;
    });

    const countEl = document.getElementById('artworkCount');
    if (countEl) countEl.textContent = '共 ' + filtered.length + ' / ' + artworkData.length + ' 件作品';

    if (filtered.length === 0) {
      list.innerHTML = '<div class="editor-empty">' + (artworkData.length === 0 ? '暂无作品，点击"新增作品"' : '无匹配结果') + '</div>';
      return;
    }

    list.innerHTML = filtered.map(function(item) {
      const a = item.data;
      const i = item.idx;
      return '<div class="editor-list-item ' + (editingArtworkId === i ? 'active' : '') + '" data-artwork-idx="' + i + '">' +
        '<div class="editor-list-info">' +
          '<div class="editor-list-title">' + escapeHtml(a.title || '未命名') + '</div>' +
          '<div class="editor-list-cat">' + escapeHtml(a.date || '') + ' · ' + escapeHtml(a.category || '') + '</div>' +
        '</div>' +
      '</div>';
    }).join('');
  };

  /* ---------- 编辑器表单 ---------- */
  function renderArtworkEditor() {
    const form = document.getElementById('artworkEditorForm');
    const actions = document.getElementById('artworkEditorActions');
    if (!form) return;

    if (editingArtworkId === null || !artworkData[editingArtworkId]) {
      form.innerHTML = '<div class="editor-empty">← 选择一件作品，或点击"新增作品"</div>';
      actions.style.display = 'none';
      return;
    }

    const a = artworkData[editingArtworkId];
    actions.style.display = 'flex';
    const tagsStr = (a.tags || []).join(', ');

    form.innerHTML =
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>作品标题</label>' +
          '<input type="text" id="afTitle" class="editor-input" value="' + escapeAttr(a.title || '') + '">' +
        '</div>' +
        '<div class="editor-field editor-flex">' +
          '<label>作品ID <span class="editor-hint">（URL标识）</span></label>' +
          '<input type="text" id="afId" class="editor-input" value="' + escapeAttr(a.id || '') + '">' +
        '</div>' +
      '</div>' +
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>创作日期</label>' +
          '<input type="date" id="afDate" class="editor-input" value="' + escapeAttr(a.date || '') + '">' +
        '</div>' +
        '<div class="editor-field editor-flex">' +
          '<label>分类</label>' +
          '<input type="text" id="afCategory" class="editor-input" value="' + escapeAttr(a.category || '') + '" placeholder="素描">' +
        '</div>' +
      '</div>' +
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>标签 <span class="editor-hint">（逗号分隔）</span></label>' +
          '<input type="text" id="afTags" class="editor-input" value="' + escapeAttr(tagsStr) + '" placeholder="素描, 风景">' +
        '</div>' +
        '<div class="editor-field editor-flex" style="visibility:hidden;"></div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>封面图片 <span class="editor-hint">（留空则使用图标，点击输入框后 Ctrl+V 可粘贴图片）</span></label>' +
        '<div style="display:flex;gap:8px;">' +
          '<input type="text" id="afCover" class="editor-input" data-cover="true" value="' + escapeAttr(a.cover || '') + '" placeholder="图片URL 或 直接 Ctrl+V 粘贴" style="flex:1;">' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadCover(this)" title="上传封面图片" style="flex-shrink:0;">📤</button>' +
        '</div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>作品简介</label>' +
        '<textarea id="afDesc" class="editor-textarea" rows="2">' + escapeHtml(a.description || '') + '</textarea>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>详情内容 ' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorAddContentBlock(\'artworkContentBlocks\',\'heading\',\'artwork-content\')">📌 +标题</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'artworkContentBlocks\',\'text\',\'artwork-content\')" style="color:var(--text);">📝 +文本</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'artworkContentBlocks\',\'image\',\'artwork-content\')" style="color:var(--text);">🖼️ +图片</button>' +
        '</label>' +
        '<div id="artworkContentBlocks"></div>' +
      '</div>';

    renderContentBlocks(a.content || [], 'artworkContentBlocks', 'artwork-content');
  }

  function collectArtworkFormData() {
    const tagsRaw = document.getElementById('afTags').value;
    return {
      id: document.getElementById('afId').value.trim(),
      title: document.getElementById('afTitle').value.trim(),
      date: document.getElementById('afDate').value,
      category: document.getElementById('afCategory').value.trim(),
      cover: document.getElementById('afCover').value.trim(),
      description: document.getElementById('afDesc').value.trim(),
      content: collectContentBlocks('artworkContentBlocks'),
      tags: tagsRaw ? tagsRaw.split(',').map(function(t) { return t.trim(); }).filter(function(t) { return t; }) : []
    };
  }

  /* ---------- 按钮操作 ---------- */
  window.editorArtworkAdd = function() {
    try {
      const newArtwork = {
        id: 'artwork-' + Date.now(),
        title: '新作品',
        date: new Date().toISOString().split('T')[0],
        category: '其他',
        cover: '', description: '',
        content: [{ type: 'heading', value: '创作背景' }, { type: 'text', value: '' }],
        tags: []
      };
      artworkData = getArtworks();
      if (!Array.isArray(artworkData)) artworkData = [];
      artworkData.push(newArtwork);
      saveArtworks(artworkData);
      editingArtworkId = artworkData.length - 1;
      renderArtworkList();
      renderArtworkEditor();
      const form = document.getElementById('artworkEditorForm');
      if (form) form.scrollIntoView({ behavior: 'smooth' });
    } catch (e) {
      notify('新建作品失败：' + (e.message || '未知错误'), 'error');
    }
  };

  window.editorArtworkSave = function() {
    if (editingArtworkId === null) return;
    const data = collectArtworkFormData();
    if (!data.title) { notify('作品标题不能为空', 'error'); return; }
    if (!data.id) { notify('作品ID不能为空', 'error'); return; }
    artworkData = getArtworks();
    artworkData[editingArtworkId] = data;
    if (saveArtworks(artworkData)) {
      notify('作品保存成功', 'success');
      renderArtworkList();
      renderArtworkEditor();
    }
  };

  window.editorArtworkDelete = function() {
    if (editingArtworkId === null) return;
    if (!confirm('确定删除 "' + artworkData[editingArtworkId].title + '" 吗？')) return;
    artworkData = getArtworks();
    artworkData.splice(editingArtworkId, 1);
    editingArtworkId = null;
    saveArtworks(artworkData);
    renderArtworkList();
    renderArtworkEditor();
    notify('已删除');
  };

  /* ---------- 事件绑定 ---------- */
  function bindEvents() {
    const list = document.getElementById('artworkList');
    if (list) {
      list.addEventListener('click', function(e) {
        const item = e.target.closest('.editor-list-item');
        if (!item) return;
        artworkData = getArtworks();
        editingArtworkId = parseInt(item.dataset.artworkIdx);
        renderArtworkList();
        renderArtworkEditor();
        document.getElementById('artworkEditorForm').scrollIntoView({ behavior: 'smooth' });
      });
    }
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
