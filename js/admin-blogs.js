/**
 * 后台管理 - 博客编辑器
 * 依赖：admin-common.js, blog.js
 */

(function() {
  'use strict';

  let editingBlogId = null;
  let blogData = [];

  function init() {
    blogData = getBlogs();
    if (!Array.isArray(blogData)) blogData = [];
    renderBlogList();
    bindEvents();
  }

  /* ---------- 博客列表 ---------- */
  window.renderBlogList = function() {
    const list = document.getElementById('blogList');
    if (!list) return;
    blogData = getBlogs();
    if (!Array.isArray(blogData)) blogData = [];

    const searchVal = (document.getElementById('blogSearch') && document.getElementById('blogSearch').value || '').toLowerCase();
    const catFilter = document.getElementById('blogCatFilter') && document.getElementById('blogCatFilter').value || '';

    const filtered = blogData.map(function(b, i) { return { data: b, idx: i }; }).filter(function(item) {
      const b = item.data;
      const matchSearch = !searchVal || (b.title && b.title.toLowerCase().indexOf(searchVal) !== -1) || (b.category && b.category.toLowerCase().indexOf(searchVal) !== -1);
      const matchCat = !catFilter || b.category === catFilter;
      return matchSearch && matchCat;
    });

    const countEl = document.getElementById('blogCount');
    if (countEl) countEl.textContent = '共 ' + filtered.length + ' / ' + blogData.length + ' 篇文章';

    if (filtered.length === 0) {
      list.innerHTML = '<div class="editor-empty">' + (blogData.length === 0 ? '暂无文章，点击"新建文章"' : '无匹配结果') + '</div>';
      return;
    }

    list.innerHTML = filtered.map(function(item) {
      const b = item.data;
      const i = item.idx;
      return '<div class="editor-list-item ' + (editingBlogId === i ? 'active' : '') + '" data-blog-idx="' + i + '">' +
        '<div class="editor-list-info">' +
          '<div class="editor-list-title">' + escapeHtml(b.title || '未命名') + '</div>' +
          '<div class="editor-list-cat">' + escapeHtml(b.date || '') + ' · ' + escapeHtml(b.category || '') + '</div>' +
        '</div>' +
      '</div>';
    }).join('');
  };

  /* ---------- 编辑器表单 ---------- */
  function renderBlogEditor() {
    const form = document.getElementById('blogEditorForm');
    const actions = document.getElementById('blogEditorActions');
    if (!form) return;

    if (editingBlogId === null || !blogData[editingBlogId]) {
      form.innerHTML = '<div class="editor-empty">← 选择一篇文章，或点击"新建文章"</div>';
      actions.style.display = 'none';
      return;
    }

    const b = blogData[editingBlogId];
    actions.style.display = 'flex';
    const tagsStr = (b.tags || []).join(', ');

    form.innerHTML =
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>文章标题</label>' +
          '<input type="text" id="bfTitle" class="editor-input" value="' + escapeAttr(b.title || '') + '">' +
        '</div>' +
        '<div class="editor-field editor-flex">' +
          '<label>文章ID <span class="editor-hint">（URL标识）</span></label>' +
          '<input type="text" id="bfId" class="editor-input" value="' + escapeAttr(b.id || '') + '">' +
        '</div>' +
      '</div>' +
      '<div class="editor-row">' +
        '<div class="editor-field editor-flex">' +
          '<label>发布日期</label>' +
          '<input type="date" id="bfDate" class="editor-input" value="' + escapeAttr(b.date || '') + '">' +
        '</div>' +
        '<div class="editor-field editor-flex">' +
          '<label>分类</label>' +
          '<input type="text" id="bfCategory" class="editor-input" value="' + escapeAttr(b.category || '') + '" placeholder="设计思考">' +
        '</div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>标签 <span class="editor-hint">（逗号分隔）</span></label>' +
        '<input type="text" id="bfTags" class="editor-input" value="' + escapeAttr(tagsStr) + '" placeholder="设计, 极简">' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>封面图片 <span class="editor-hint">（留空则使用图标，点击输入框后 Ctrl+V 可粘贴图片）</span></label>' +
        '<div style="display:flex;gap:8px;">' +
          '<input type="text" id="bfCover" class="editor-input" data-cover="true" value="' + escapeAttr(b.cover || '') + '" placeholder="图片URL 或 直接 Ctrl+V 粘贴" style="flex:1;">' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorUploadCover(this)" title="上传封面图片" style="flex-shrink:0;">📤</button>' +
        '</div>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>摘要</label>' +
        '<textarea id="bfExcerpt" class="editor-textarea" rows="2">' + escapeHtml(b.excerpt || '') + '</textarea>' +
      '</div>' +
      '<div class="editor-field">' +
        '<label>正文内容 ' +
          '<button type="button" class="editor-btn-sm editor-btn-primary" onclick="editorAddContentBlock(\'blogContentBlocks\',\'heading\',\'blog-content\')">📌 +标题</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'blogContentBlocks\',\'text\',\'blog-content\')" style="color:var(--text);">📝 +文本</button> ' +
          '<button type="button" class="editor-btn-sm" onclick="editorAddContentBlock(\'blogContentBlocks\',\'image\',\'blog-content\')" style="color:var(--text);">🖼️ +图片</button>' +
        '</label>' +
        '<div id="blogContentBlocks"></div>' +
      '</div>';

    renderContentBlocks(b.content || [], 'blogContentBlocks', 'blog-content');
  }

  function collectBlogFormData() {
    const tagsRaw = document.getElementById('bfTags').value;
    return {
      id: document.getElementById('bfId').value.trim(),
      title: document.getElementById('bfTitle').value.trim(),
      date: document.getElementById('bfDate').value,
      category: document.getElementById('bfCategory').value.trim(),
      cover: document.getElementById('bfCover').value.trim(),
      excerpt: document.getElementById('bfExcerpt').value.trim(),
      content: collectContentBlocks('blogContentBlocks'),
      tags: tagsRaw ? tagsRaw.split(',').map(function(t) { return t.trim(); }).filter(function(t) { return t; }) : []
    };
  }

  /* ---------- 按钮操作 ---------- */
  window.editorBlogAdd = function() {
    try {
      const newBlog = {
        id: 'blog-' + Date.now(),
        title: '新文章',
        date: new Date().toISOString().split('T')[0],
        category: '',
        cover: '', excerpt: '',
        content: [{ type: 'heading', value: '引言' }, { type: 'text', value: '' }],
        tags: []
      };
      blogData = getBlogs();
      if (!Array.isArray(blogData)) blogData = [];
      blogData.push(newBlog);
      saveBlogs(blogData);
      editingBlogId = blogData.length - 1;
      renderBlogList();
      renderBlogEditor();
      const form = document.getElementById('blogEditorForm');
      if (form) form.scrollIntoView({ behavior: 'smooth' });
    } catch (e) {
      notify('新建文章失败：' + (e.message || '未知错误'), 'error');
    }
  };

  window.editorBlogSave = function() {
    if (editingBlogId === null) return;
    const data = collectBlogFormData();
    if (!data.title) { notify('文章标题不能为空', 'error'); return; }
    if (!data.id) { notify('文章ID不能为空', 'error'); return; }
    blogData = getBlogs();
    blogData[editingBlogId] = data;
    if (saveBlogs(blogData)) {
      notify('文章保存成功', 'success');
      renderBlogList();
      renderBlogEditor();
    }
  };

  window.editorBlogDelete = function() {
    if (editingBlogId === null) return;
    if (!confirm('确定删除 "' + blogData[editingBlogId].title + '" 吗？')) return;
    blogData = getBlogs();
    blogData.splice(editingBlogId, 1);
    editingBlogId = null;
    saveBlogs(blogData);
    renderBlogList();
    renderBlogEditor();
    notify('已删除');
  };

  /* ---------- 事件绑定 ---------- */
  function bindEvents() {
    const list = document.getElementById('blogList');
    if (list) {
      list.addEventListener('click', function(e) {
        const item = e.target.closest('.editor-list-item');
        if (!item) return;
        blogData = getBlogs();
        editingBlogId = parseInt(item.dataset.blogIdx);
        renderBlogList();
        renderBlogEditor();
        document.getElementById('blogEditorForm').scrollIntoView({ behavior: 'smooth' });
      });
    }
  }

  /* ---------- 博客资料保存 ---------- */
  window.editorSaveBlogProfile = function() {
    var data = {
      avatar: document.getElementById('bpAvatar').value.trim(),
      nickname: document.getElementById('bpNickname').value.trim() || '嵌入式工程师',
      level: parseInt(document.getElementById('bpLevel').value) || 99
    };
    if (saveBlogProfile(data)) {
      notify('博客资料保存成功', 'success');
    }
  };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
