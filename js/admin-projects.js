/**
 * 后台管理 - 作品集编辑器
 * 依赖：admin-common.js, projects.js
 */

(function() {
  'use strict';

  let editingId = null;
  let currentData = {};

  function init() {
    currentData = getProjects();
    renderProjectList();
    renderEditor();
    renderCategoryManager();
    bindEvents();
  }

  function generateId(title) {
    const base = title.toLowerCase().replace(/[^a-z0-9\u4e00-\u9fa5]+/g, '-').replace(/^-|-$/g, '');
    return base || 'project-' + Date.now();
  }

  /* ---------- 项目列表 ---------- */
  window.renderProjectList = function() {
    const list = document.getElementById('projectList');
    if (!list) return;
    const ids = Object.keys(currentData);

    const searchVal = (document.getElementById('projectSearch') && document.getElementById('projectSearch').value || '').toLowerCase();
    const catFilter = document.getElementById('projectCatFilter') && document.getElementById('projectCatFilter').value || '';

    const filteredIds = ids.filter(function(id) {
      const p = currentData[id];
      const matchSearch = !searchVal || (p.title && p.title.toLowerCase().indexOf(searchVal) !== -1) || (p.category && p.category.toLowerCase().indexOf(searchVal) !== -1);
      const matchCat = !catFilter || p.category === catFilter;
      return matchSearch && matchCat;
    });

    const countEl = document.getElementById('projectCount');
    if (countEl) countEl.textContent = '共 ' + filteredIds.length + ' / ' + ids.length + ' 个作品';

    if (filteredIds.length === 0) {
      list.innerHTML = '<div class="editor-empty">' + (ids.length === 0 ? '暂无作品，点击"新增作品"' : '无匹配结果') + '</div>';
      return;
    }

    list.innerHTML = filteredIds.map(function(id) {
      const p = currentData[id];
      return '<div class="editor-list-item ' + (editingId === id ? 'active' : '') + '" data-id="' + id + '">' +
        '<div class="editor-list-info">' +
          '<div class="editor-list-title">' + escapeHtml(p.title || '未命名') + '</div>' +
          '<div class="editor-list-cat">' + escapeHtml(p.category || '未分类') + '</div>' +
        '</div>' +
      '</div>';
    }).join('');
  };

  /* ---------- 编辑器表单 ---------- */
  function renderEditor() {
    const editor = document.getElementById('editorForm');
    if (!editor) return;

    if (!editingId || !currentData[editingId]) {
      editor.innerHTML = '<div class="editor-empty">← 从左侧选择一个作品，或点击"新增作品"</div>';
      document.getElementById('editorTitle').textContent = '编辑作品';
      document.getElementById('editorActions').style.display = 'none';
      return;
    }

    const p = currentData[editingId];
    document.getElementById('editorTitle').textContent = '编辑：' + p.title;
    document.getElementById('editorActions').style.display = 'flex';

    const catOptions = getCategories().map(function(c) {
      return '<option value="' + c.name + '"' + (p.category === c.name ? ' selected' : '') + '>' + c.name + '</option>';
    }).join('');

    const tagsStr = (p.tags || []).join(', ');

    editor.innerHTML =
      '<div class="editor-field">' +
        '<label>作品ID <span class="editor-hint">（唯一标识，用于URL）</span></label>' +
        '<input type="text" id="efId" class="editor-input" value="' + escapeAttr(editingId) + '" readonly style="opacity:0.6;">' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>作品标题</label>' +
        '<input type="text" id="efTitle" class="editor-input" value="' + escapeAttr(p.title || '') + '">' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>分类</label>' +
        '<select id="efCategory" class="editor-input">' + catOptions + '</select>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>封面图片 <span class="editor-hint">（留空则不显示，点击输入框后 Ctrl+V 可粘贴图片）</span></label>' +
        '<div style="display:flex;gap:8px;">' +
          '<input type="text" id="efCover" class="editor-input" data-cover="true" value="' + escapeAttr(p.cover || '') + '" placeholder="图片URL 或 直接 Ctrl+V 粘贴" style="flex:1;">' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadCover(this)" title="上传封面图片" style="flex-shrink:0;">📤</button>' +
        '</div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>作品简介</label>' +
        '<textarea id="efDesc" class="editor-textarea" rows="2">' + escapeHtml(p.description || '') + '</textarea>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>详情内容 ' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorAddContentBlock(\'contentBlocks\',\'heading\',\'content\')">📌 +标题</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'contentBlocks\',\'text\',\'content\')" style="color:var(--text);">📝 +文本</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'contentBlocks\',\'image\',\'content\')" style="color:var(--text);">🖼️ +图片</button>' +
        '</label>' +
        '<div id="contentBlocks"></div>' +
      '</div>' +
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>下载链接</label>' +
          '<input type="text" id="efDownloadUrl" class="editor-input" value="' + escapeAttr(p.downloadUrl || '') + '" placeholder="https://... 或 assets/files/xxx.pdf">' +
        '</div>' +
        '<div class="editor-field editor-flex">' +
          '<label>下载按钮文字</label>' +
          '<input type="text" id="efDownloadLabel" class="editor-input" value="' + escapeAttr(p.downloadLabel || '') + '" placeholder="下载文件">' +
        '</div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>标签 <span class="editor-hint">（逗号分隔）</span></label>' +
        '<input type="text" id="efTags" class="editor-input" value="' + escapeAttr(tagsStr) + '" placeholder="品牌设计, Logo">' +
      '</div>';

    renderContentBlocks(p.content || [], 'contentBlocks', 'content');
  }

  function collectFormData() {
    const tagsRaw = document.getElementById('efTags').value;
    return {
      title: document.getElementById('efTitle').value.trim(),
      category: document.getElementById('efCategory').value,
      cover: document.getElementById('efCover').value.trim(),
      description: document.getElementById('efDesc').value.trim(),
      content: collectContentBlocks('contentBlocks'),
      downloadUrl: document.getElementById('efDownloadUrl').value.trim(),
      downloadLabel: document.getElementById('efDownloadLabel').value.trim(),
      tags: tagsRaw ? tagsRaw.split(',').map(function(t) { return t.trim(); }).filter(function(t) { return t; }) : []
    };
  }

  /* ---------- 按钮操作 ---------- */
  window.editorSave = function() {
    if (!editingId) return;
    const data = collectFormData();
    if (!data.title) { notify('作品标题不能为空', 'error'); return; }
    currentData[editingId] = data;
    if (saveProjects(currentData)) {
      notify('保存成功', 'success');
      renderProjectList();
      renderEditor();
    }
  };

  window.editorAdd = function() {
    const title = prompt('请输入新作品标题：', '新作品');
    if (!title) return;
    const id = generateId(title);
    if (currentData[id]) { notify('ID已存在，请修改标题', 'error'); return; }
    currentData[id] = {
      title: title, category: '其他', cover: '', description: '',
      content: [{ type: 'heading', value: '项目背景' }, { type: 'text', value: '' }],
      downloadUrl: '', downloadLabel: '下载文件', tags: []
    };
    editingId = id;
    renderProjectList();
    renderEditor();
    document.getElementById('editorForm').scrollIntoView({ behavior: 'smooth' });
  };

  window.editorDelete = function() {
    if (!editingId) return;
    if (!confirm('确定删除 "' + currentData[editingId].title + '" 吗？')) return;
    delete currentData[editingId];
    editingId = null;
    saveProjects(currentData);
    renderProjectList();
    renderEditor();
    notify('已删除');
  };

  window.editorReset = function() {
    if (!confirm('确定重置所有作品数据为默认值吗？此操作不可撤销。')) return;
    currentData = resetProjects();
    editingId = null;
    renderProjectList();
    renderEditor();
    notify('已重置');
  };

  window.editorExport = function() {
    const json = JSON.stringify(currentData, null, 2);
    const blob = new Blob([json], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url; a.download = 'projects-backup.json'; a.click();
    URL.revokeObjectURL(url);
  };

  window.editorImport = function() {
    const input = document.createElement('input');
    input.type = 'file'; input.accept = '.json';
    input.onchange = function() {
      const file = this.files[0];
      if (!file) return;
      const reader = new FileReader();
      reader.onload = function(e) {
        try {
          const data = JSON.parse(e.target.result);
          if (typeof data !== 'object') throw new Error('格式错误');
          currentData = data;
          saveProjects(currentData);
          editingId = null;
          renderProjectList();
          renderEditor();
          notify('导入成功！共 ' + Object.keys(data).length + ' 件作品', 'success');
        } catch (err) { notify('导入失败：格式不正确', 'error'); }
      };
      reader.readAsText(file);
    };
    input.click();
  };

  /* ---------- 分类管理 ---------- */
  function renderCategoryManager() {
    const container = document.getElementById('categoryManager');
    if (!container) return;
    const cats = getCategories();
    let html = '';
    cats.forEach(function(cat, i) {
      html += '<div class="editor-content-block" style="display:flex;gap:10px;align-items:center;">' +
        '<input type="text" class="editor-input" style="width:60px;text-align:center;" value="' + escapeAttr(cat.icon) + '" data-cat-idx="' + i + '" data-cat-field="icon" placeholder="图标">' +
        '<input type="text" class="editor-input" style="flex:1;" value="' + escapeAttr(cat.name) + '" data-cat-idx="' + i + '" data-cat-field="name" placeholder="分类名称">' +
        '<button type="button" class="editor-btn-sm editor-btn-danger" onclick="editorRemoveCategory(' + i + ')">✕</button>' +
      '</div>';
    });
    container.innerHTML = html;
  }

  window.editorAddCategory = function() {
    const cats = getCategories();
    cats.push({ name: '新分类', icon: '📦' });
    saveCategories(cats);
    renderCategoryManager();
    if (editingId) renderEditor();
    renderProjectList();
  };

  window.editorRemoveCategory = function(idx) {
    const cats = getCategories();
    const name = cats[idx].name;
    let used = false;
    for (const k in currentData) {
      if (currentData[k].category === name) { used = true; break; }
    }
    if (used) { notify('该分类下还有作品，请先修改作品分类', 'error'); return; }
    cats.splice(idx, 1);
    saveCategories(cats);
    renderCategoryManager();
    if (editingId) renderEditor();
    renderProjectList();
  };

  window.editorSaveCategories = function() {
    const blocks = document.querySelectorAll('#categoryManager .editor-content-block');
    const cats = [];
    blocks.forEach(function(block) {
      const nameInput = block.querySelector('[data-cat-field="name"]');
      const iconInput = block.querySelector('[data-cat-field="icon"]');
      cats.push({
        name: nameInput ? nameInput.value.trim() : '未命名',
        icon: iconInput ? iconInput.value.trim() : '📦'
      });
    });
    if (saveCategories(cats)) {
      notify('分类保存成功', 'success');
      renderCategoryManager();
      if (editingId) renderEditor();
      renderProjectList();
    }
  };

  /* ---------- 事件绑定 ---------- */
  function bindEvents() {
    const list = document.getElementById('projectList');
    if (list) {
      list.addEventListener('click', function(e) {
        const item = e.target.closest('.editor-list-item');
        if (!item) return;
        editingId = item.dataset.id;
        renderProjectList();
        renderEditor();
        document.getElementById('editorForm').scrollIntoView({ behavior: 'smooth' });
      });
    }
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
