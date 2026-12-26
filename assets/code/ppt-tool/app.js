/* ===================================================================
 * PPT 生成工具 · 离线版
 * 依赖：vendor/pptxgen.bundle.js（本地 PptxGenJS，已内置打包）
 * 全部逻辑在本机浏览器执行，不联网、不上传任何内容
 * =================================================================== */
(function () {
  'use strict';

  var FONT = '微软雅黑';
  var LS_KEY = 'ppt-tool-state-v1';
  var DB_NAME = 'ppt-tool-db';
  var DB_STORE = 'kv';

  /* ---------------------------------------------------------------
   * 主题配色
   * ------------------------------------------------------------- */
  var THEMES = [
    {
      key: 'business', name: '商务蓝',
      coverBg: '1F3864', coverTitle: 'FFFFFF', coverSub: 'C9DAF0',
      slideBg: 'FFFFFF', slideTitle: '1F3864', slideText: '333333',
      slideSub: '5A6675', accent: '2E75B6', footer: '9AA7B4', line: 'DCE3EF'
    },
    {
      key: 'minimal', name: '简约白',
      coverBg: 'FFFFFF', coverTitle: '14181F', coverSub: '6B7280',
      slideBg: 'FFFFFF', slideTitle: '14181F', slideText: '374151',
      slideSub: '6B7280', accent: '14181F', footer: 'B0B7C3', line: 'E5E7EB'
    },
    {
      key: 'tech', name: '科技深色',
      coverBg: '0B1120', coverTitle: 'FFFFFF', coverSub: '93A3B8',
      slideBg: '111827', slideTitle: 'FFFFFF', slideText: 'D6DCE5',
      slideSub: '9BA9BC', accent: '22D3EE', footer: '64748B', line: '1F2A3C',
      dark: true
    },
    {
      key: 'red', name: '党政红',
      coverBg: '9E1B1B', coverTitle: 'FFFFFF', coverSub: 'F0D3D3',
      slideBg: 'FFFFFF', slideTitle: '9E1B1B', slideText: '332B2B',
      slideSub: '6B5B5B', accent: 'C8A253', footer: 'B9A184', line: 'EFDEDE'
    },
    {
      key: 'green', name: '清新绿',
      coverBg: '14603C', coverTitle: 'FFFFFF', coverSub: 'C6E6D6',
      slideBg: 'FFFFFF', slideTitle: '14603C', slideText: '33413A',
      slideSub: '5D6E65', accent: '22A06B', footer: 'A2B5AB', line: 'DDEAE3'
    }
  ];

  var SAMPLE = [
    '# 智慧课堂解决方案',
    '面向中小学的数字化教学新体验',
    '',
    '# 项目背景',
    '- 课堂互动不足，学生参与度偏低',
    '- 教学资源分散，备课平均耗时 6 小时/周',
    '- 学情数据缺失，难以实现精准教学',
    '> 备注：这一页回答“为什么现在要做这件事”',
    '',
    '# 核心功能',
    '- 互动答题：一键发起，实时统计',
    '  - 支持选择题、判断题、抢答题',
    '  - 结果自动生成班级报表',
    '- 资源中心：10 万+ 课件模板，一键调用',
    '- 学情画像：自动记录每位学生的知识掌握度',
    '',
    '# 实施路径',
    '- 第一步 · 试点：选择 3 所学校、12 个班级',
    '- 第二步 · 推广：覆盖全区 60% 学校',
    '- 第三步 · 常态化：形成区域数字教研体系',
    '',
    '# 成效预期',
    '- 课堂互动率提升 45%',
    '- 教师备课时长下降 50%',
    '- 学生成绩 A 级占比提升 12 个百分点',
    '',
    '# 谢谢聆听',
    '欢迎交流指正'
  ].join('\n');

  /* ---------------------------------------------------------------
   * 小工具
   * ------------------------------------------------------------- */
  function $(id) { return document.getElementById(id); }

  var state = {
    images: {},          // { img1: {name, data, ratio} }
    theme: 'business',
    slides: [],
    dirHandle: null,
    busy: false
  };

  function toast(msg, kind) {
    var el = $('toast');
    el.textContent = msg;
    el.className = 'toast show' + (kind ? ' ' + kind : '');
    clearTimeout(toast._t);
    toast._t = setTimeout(function () { el.className = 'toast'; }, kind === 'err' ? 6000 : 3600);
  }

  function debounce(fn, wait) {
    var t;
    return function () {
      var args = arguments, self = this;
      clearTimeout(t);
      t = setTimeout(function () { fn.apply(self, args); }, wait);
    };
  }

  function esc(s) {
    return String(s == null ? '' : s)
      .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function todayStr() {
    var d = new Date();
    var p = function (n) { return (n < 10 ? '0' : '') + n; };
    return d.getFullYear() + '-' + p(d.getMonth() + 1) + '-' + p(d.getDate());
  }

  function themeOf(key) {
    for (var i = 0; i < THEMES.length; i++) if (THEMES[i].key === key) return THEMES[i];
    return THEMES[0];
  }

  function hex(c) { return '#' + c; }

  /* ---------------------------------------------------------------
   * IndexedDB（存放文件夹句柄）
   * ------------------------------------------------------------- */
  function idbOpen() {
    return new Promise(function (resolve, reject) {
      var req = indexedDB.open(DB_NAME, 1);
      req.onupgradeneeded = function () {
        if (!req.result.objectStoreNames.contains(DB_STORE)) req.result.createObjectStore(DB_STORE);
      };
      req.onsuccess = function () { resolve(req.result); };
      req.onerror = function () { reject(req.error); };
    });
  }

  function idbSet(key, val) {
    return idbOpen().then(function (db) {
      return new Promise(function (resolve, reject) {
        var tx = db.transaction(DB_STORE, 'readwrite');
        tx.objectStore(DB_STORE).put(val, key);
        tx.oncomplete = function () { resolve(); };
        tx.onerror = function () { reject(tx.error); };
      });
    });
  }

  function idbGet(key) {
    return idbOpen().then(function (db) {
      return new Promise(function (resolve, reject) {
        var tx = db.transaction(DB_STORE, 'readonly');
        var r = tx.objectStore(DB_STORE).get(key);
        r.onsuccess = function () { resolve(r.result); };
        r.onerror = function () { reject(r.error); };
      });
    });
  }

  function idbDel(key) {
    return idbOpen().then(function (db) {
      return new Promise(function (resolve, reject) {
        var tx = db.transaction(DB_STORE, 'readwrite');
        tx.objectStore(DB_STORE).delete(key);
        tx.oncomplete = function () { resolve(); };
        tx.onerror = function () { reject(tx.error); };
      });
    });
  }

  /* ---------------------------------------------------------------
   * 大纲解析
   *   # 标题        -> 新的一页
   *   - 要点        -> 一级要点（行首 0~1 个空格）
   *     - 子要点     -> 二级要点（行首 2 个以上空格）
   *   > 备注        -> 演讲者备注
   *   [img1]        -> 图片占位
   *   其他文字       -> 该页副标题/正文段落
   * ------------------------------------------------------------- */
  function parseOutline(text) {
    var lines = String(text || '').replace(/\r/g, '').split('\n');
    var slides = [];
    var cur = null;

    function flush() {
      if (cur && (cur.title || cur.bullets.length || cur.paragraphs.length)) slides.push(cur);
      cur = null;
    }
    function blank() {
      return { title: '', subtitle: '', bullets: [], paragraphs: [], note: '', image: null };
    }

    lines.forEach(function (raw) {
      var line = raw.replace(/\s+$/, '');
      if (!line.trim()) return;

      if (/^-{3,}$/.test(line.trim())) { flush(); return; }

      var h = line.match(/^\s*#{1,6}\s+(.*)$/);
      if (h) {
        flush();
        cur = blank();
        cur.title = h[1].trim();
        return;
      }
      if (!cur) cur = blank();

      var t = line.trim();

      var img = t.match(/^\[(img\d+)\]$/i) || t.match(/^@(img\d+)$/i);
      if (img) { cur.image = img[1].toLowerCase(); return; }

      if (/^>\s?/.test(t)) {
        var noteTxt = t.replace(/^>\s?/, '');
        cur.note += (cur.note ? '\n' : '') + noteTxt;
        return;
      }

      var b = raw.match(/^(\s*)[-*•·]\s+(.*)$/);
      if (b) {
        cur.bullets.push({ level: b[1].replace(/\t/g, '  ').length >= 2 ? 1 : 0, text: b[2].trim() });
        return;
      }

      // 其它文本：标题缺就补标题，否则当副标题/段落
      if (!cur.title) { cur.title = t; return; }
      if (!cur.subtitle && !cur.bullets.length && !cur.paragraphs.length) { cur.subtitle = t; return; }
      cur.paragraphs.push(t);
    });

    flush();
    return slides;
  }

  /* ---------------------------------------------------------------
   * 版式几何（英寸为单位，1 英寸 = 72 磅/像素）
   * 预览与真正生成的 pptx 共用这一套坐标，保证所见即所得
   * ------------------------------------------------------------- */
  function bodyFontSize(bullets) {
    var weight = 0;
    bullets.forEach(function (b) { weight += b.level ? 0.78 : 1; });
    var fs = 19;
    if (weight > 5.5) fs = 19 - (weight - 5.5) * 1.15;
    if (weight > 11) fs = 19 - (5.5 * 1.15) - (weight - 11) * 0.75;
    return Math.max(12, Math.round(fs * 10) / 10);
  }

  function geom(slide, ctx) {
    var W = ctx.W, H = ctx.H, T = ctx.theme, kind = ctx.kind;
    var k = W / 13.333;
    var g = { kind: kind, W: W, H: H, rects: [], texts: [], bullets: null, images: [], nums: null };

    if (kind === 'cover' || kind === 'end') {
      g.rects.push({ x: 0, y: 0, w: W, h: H, fill: T.coverBg });
      g.rects.push({ x: 0, y: H - 0.26, w: W, h: 0.26, fill: T.accent });

      if (kind === 'cover') {
        g.rects.push({ x: 0.95, y: 2.06, w: 1.05, h: 0.07, fill: T.accent });
        g.texts.push({
          x: 0.95, y: 2.34, w: W - 1.9, h: 1.85, text: slide.title || '（未填写标题）',
          fontSize: 40 * k, color: T.coverTitle, bold: true, align: 'left', valign: 'top'
        });
        if (slide.subtitle) {
          g.texts.push({
            x: 0.95, y: 4.42, w: W - 1.9, h: 0.8, text: slide.subtitle,
            fontSize: 18 * k, color: T.coverSub, align: 'left', valign: 'top'
          });
        }
        if (ctx.coverMeta) {
          g.texts.push({
            x: 0.95, y: H - 1.16, w: W - 1.9, h: 0.45, text: ctx.coverMeta,
            fontSize: 12.5 * k, color: T.coverSub, align: 'left', valign: 'top'
          });
        }
      } else {
        g.rects.push({ x: W / 2 - 0.85, y: H / 2 - 0.9, w: 1.7, h: 0.06, fill: T.accent });
        g.texts.push({
          x: 0.95, y: H / 2 - 0.72, w: W - 1.9, h: 1.35, text: slide.title,
          fontSize: 38 * k, color: T.coverTitle, bold: true, align: 'center', valign: 'middle'
        });
        if (slide.subtitle) {
          g.texts.push({
            x: 0.95, y: H / 2 + 0.72, w: W - 1.9, h: 0.7, text: slide.subtitle,
            fontSize: 16 * k, color: T.coverSub, align: 'center', valign: 'top'
          });
        }
      }
      return g;
    }

    // 内容页 / 章节页
    g.rects.push({ x: 0, y: 0, w: W, h: H, fill: T.slideBg });
    g.rects.push({ x: 0, y: 0, w: W, h: 0.12, fill: T.accent });

    if (kind === 'section') {
      g.rects.push({ x: W / 2 - 0.8, y: H / 2 - 0.75, w: 1.6, h: 0.06, fill: T.accent });
      g.texts.push({
        x: 1.0, y: H / 2 - 0.55, w: W - 2.0, h: 1.3, text: slide.title,
        fontSize: 34 * k, color: T.slideTitle, bold: true, align: 'center', valign: 'middle'
      });
      if (slide.subtitle) {
        g.texts.push({
          x: 1.0, y: H / 2 + 0.8, w: W - 2.0, h: 0.6, text: slide.subtitle,
          fontSize: 15 * k, color: T.slideSub, align: 'center', valign: 'top'
        });
      }
    } else {
      g.texts.push({
        x: 0.85, y: 0.46, w: W - 1.7, h: 0.86, text: slide.title,
        fontSize: 26 * k, color: T.slideTitle, bold: true, align: 'left', valign: 'middle'
      });
      g.rects.push({ x: 0.9, y: 1.4, w: 1.1, h: 0.055, fill: T.accent });

      var hasImg = !!(slide.image && state.images[slide.image]);
      var textW = hasImg ? (W * 0.60 - 0.95 - 0.15) : (W - 1.85);

      if (slide.image && !hasImg) {
        g.missingImage = { id: slide.image, x: W * 0.60 + 0.12, y: 1.72, w: W * 0.34, h: H - 2.6 };
      }

      if (slide.bullets.length) {
        g.bullets = {
          x: 0.9, y: 1.72, w: textW, h: H - 2.42,
          fontSize: bodyFontSize(slide.bullets),
          items: slide.bullets,
          color: T.slideText, subColor: T.slideSub,
          marker: T.accent
        };
      }
      if (slide.paragraphs.length) {
        g.texts.push({
          x: 0.9, y: slide.bullets.length ? H - 1.35 : 1.85, w: textW,
          h: slide.bullets.length ? 0.75 : 3.6,
          text: slide.paragraphs.join('\n'),
          fontSize: (slide.bullets.length ? 13 : 16) * k,
          color: T.slideSub, align: 'left', valign: 'top'
        });
      }

      if (hasImg) {
        var img = state.images[slide.image];
        var box = { x: W * 0.60 + 0.12, y: 1.72, w: W * 0.34, h: H - 2.6 };
        var fitted = fitBox(img.ratio || 1.6, box);
        g.images.push({ x: fitted.x, y: fitted.y, w: fitted.w, h: fitted.h, data: img.data, label: slide.image });
      }
    }

    // 页脚 & 页码
    g.rects.push({ x: 0.9, y: H - 0.72, w: W - 1.8, h: 0.008, fill: T.line });
    if (ctx.footer) {
      g.texts.push({
        x: 0.9, y: H - 0.62, w: W - 2.6, h: 0.34, text: ctx.footer,
        fontSize: 10 * k, color: T.footer, align: 'left', valign: 'middle'
      });
    }
    if (ctx.showPageNum) {
      g.texts.push({
        x: W - 1.45, y: H - 0.62, w: 0.6, h: 0.34, text: String(ctx.index),
        fontSize: 10.5 * k, color: T.footer, align: 'right', valign: 'middle'
      });
    }
    return g;
  }

  function fitBox(ratio, box) {
    var w = box.w, h = w / ratio;
    if (h > box.h) { h = box.h; w = h * ratio; }
    return { x: box.x + (box.w - w) / 2, y: box.y, w: w, h: h };
  }

  /* ---------------------------------------------------------------
   * 页面类型判断
   * ------------------------------------------------------------- */
  function slideKind(slide, i, total) {
    if (i === 0) return 'cover';
    if (i === total - 1 && /谢谢|感谢|致谢|thank|q\s*&\s*a/i.test(slide.title || '')) return 'end';
    if (slide.bullets.length) return 'content';
    return 'section';
  }

  /* ---------------------------------------------------------------
   * 表单读取
   * ------------------------------------------------------------- */
  function readForm() {
    var author = $('fAuthor').value.trim();
    var date = $('fDate').value.trim();
    var metaBits = [];
    if (author) metaBits.push(author);
    if (date) metaBits.push(date);

    return {
      title: $('fTitle').value.trim(),
      subtitle: $('fSubtitle').value.trim(),
      author: author,
      date: date,
      ratio: $('fRatio').value,
      theme: state.theme,
      footer: $('fFooter').value.trim(),
      pageNum: $('fPageNum').checked,
      fileName: $('fName').value.trim(),
      coverMeta: metaBits.join('        ')
    };
  }

  // 修改“主标题”时，同步改写大纲里第一页的 # 标题，避免两处不一致
  function syncCoverTitle(title) {
    var ta = $('outline');
    var lines = ta.value.split('\n');
    for (var i = 0; i < lines.length; i++) {
      if (!lines[i].trim()) continue;
      if (/^#\s+/.test(lines[i])) {
        lines[i] = '# ' + title;
        ta.value = lines.join('\n');
      }
      return;
    }
  }

  /* ---------------------------------------------------------------
   * 预览渲染
   * ------------------------------------------------------------- */
  function buildModel() {
    var meta = readForm();
    var raw = parseOutline($('outline').value);
    var slides = raw.slice();

    // 第一页用表单里的封面标题覆盖（若大纲第一页没有标题）
    if (!slides.length) {
      slides.push({ title: meta.title || '未命名演示文稿', subtitle: meta.subtitle, bullets: [], paragraphs: [], note: '', image: null });
    }
    if (!slides[0].title && meta.title) {
      slides[0] = Object.assign({}, slides[0], { title: meta.title });
    }
    if (!slides[0].title) {
      slides[0] = Object.assign({}, slides[0], { title: '未命名演示文稿' });
    }
    if (meta.subtitle && !slides[0].subtitle) {
      slides[0] = Object.assign({}, slides[0], { subtitle: meta.subtitle });
    }

    var W = meta.ratio === '4:3' ? 10 : 13.333;
    var H = 7.5;
    var T = themeOf(meta.theme);

    return slides.map(function (s, i) {
      var kind = slideKind(s, i, slides.length);
      var ctx = {
        kind: kind, W: W, H: H, theme: T,
        coverMeta: meta.coverMeta, footer: meta.footer,
        showPageNum: meta.pageNum, index: i + 1, total: slides.length
      };
      return { slide: s, g: geom(s, ctx), index: i + 1, kind: kind, total: slides.length };
    });
  }

  function renderPreview() {
    var model = buildModel();
    state.slides = model.map(function (m) { return m.slide; });
    var box = $('preview');
    box.innerHTML = '';

    if (!model.length) {
      box.innerHTML = '<p class="muted" style="padding:20px 4px">还没有内容，在左边第 2 步写下 <code># 标题</code> 就能看到预览。</p>';
      $('pageInfo').textContent = '';
      return;
    }

    model.forEach(function (m) {
      var g = m.g;
      var px = 72; // 1 英寸 = 72px
      var wrap = document.createElement('div');
      wrap.className = 'thumb-wrap';

      var thumb = document.createElement('div');
      thumb.className = 'thumb' + (g.W < 12 ? ' r43' : '');
      var canvas = document.createElement('div');
      canvas.className = 'canvas';
      canvas.style.width = (g.W * px) + 'px';
      canvas.style.height = (g.H * px) + 'px';
      canvas.style.background = hex(themeOf(readForm().theme).slideBg);

      g.rects.forEach(function (r) {
        var d = document.createElement('div');
        d.style.cssText = 'position:absolute;left:' + r.x * px + 'px;top:' + r.y * px +
          'px;width:' + r.w * px + 'px;height:' + Math.max(1, r.h * px) + 'px;background:' + hex(r.fill) + ';';
        canvas.appendChild(d);
      });

      g.texts.forEach(function (t) {
        var d = document.createElement('div');
        drawTextBlock(d, t, px, FONT);
        canvas.appendChild(d);
      });

      if (g.bullets) {
        var b = g.bullets;
        var holder = document.createElement('div');
        holder.className = 'fitbox';
        holder.style.cssText = 'position:absolute;left:' + b.x * px + 'px;top:' + b.y * px +
          'px;width:' + b.w * px + 'px;height:' + b.h * px + 'px;overflow:hidden;display:flex;flex-direction:column;justify-content:flex-start;';
        var inner = document.createElement('div');
        inner.style.cssText = 'width:100%;font-family:' + FONT + ';line-height:1.55;';
        b.items.forEach(function (it) {
          var row = document.createElement('div');
          row.style.cssText = 'position:relative;line-height:1.55;color:' + hex(it.level ? b.subColor : b.color) + ';' +
            'padding-left:' + (it.level ? 34 : 18) + 'px;margin-bottom:' + (it.level ? 4 : 7) + 'px;' +
            'font-size:' + b.fontSize + 'px;white-space:pre-wrap;word-break:break-word;';
          var mk = document.createElement('span');
          mk.textContent = it.level ? '◦' : '●';
          mk.style.cssText = 'position:absolute;left:' + (it.level ? 16 : 2) + 'px;top:0;color:' +
            hex(b.marker) + ';font-size:' + (b.fontSize * (it.level ? 0.95 : 0.62)) + 'px;line-height:1.55;';
          row.appendChild(mk);
          row.appendChild(document.createTextNode(it.text));
          inner.appendChild(row);
        });
        holder.appendChild(inner);
        canvas.appendChild(holder);
      }

      g.images.forEach(function (im) {
        var img = document.createElement('img');
        img.src = im.data;
        img.style.cssText = 'position:absolute;left:' + im.x * px + 'px;top:' + im.y * px +
          'px;width:' + im.w * px + 'px;height:' + im.h * px + 'px;object-fit:contain;';
        canvas.appendChild(img);
      });

      if (g.missingImage) {
        var mi = g.missingImage;
        var T2 = themeOf(readForm().theme);
        var ph = document.createElement('div');
        ph.style.cssText = 'position:absolute;left:' + mi.x * px + 'px;top:' + mi.y * px +
          'px;width:' + mi.w * px + 'px;height:' + mi.h * px + 'px;border:2px dashed ' + hex(T2.footer) +
          ';border-radius:6px;display:flex;align-items:center;justify-content:center;text-align:center;' +
          'padding:10px;color:' + hex(T2.footer) + ';font-size:12px;line-height:1.6;white-space:pre-line;';
        ph.textContent = '[' + mi.id + '] 图片不在库中\n重新粘贴或选择图片';
        canvas.appendChild(ph);
      }

      thumb.appendChild(canvas);
      wrap.appendChild(thumb);

      var label = document.createElement('div');
      label.className = 'pg-label';
      var kindName = m.kind === 'cover' ? '封面' : m.kind === 'end' ? '结尾' : m.kind === 'section' ? '章节页' : '内容页';
      label.textContent = '第 ' + m.index + ' / ' + m.total + ' 页 · ' + kindName + (m.slide.note ? ' · 含演讲备注' : '');
      wrap.appendChild(label);

      box.appendChild(wrap);
    });

    var meta = readForm();
    $('pageInfo').textContent = model.length + ' 页 · ' + (meta.ratio === '4:3' ? '4:3' : '16:9') + ' · ' + themeOf(meta.theme).name;
    fitTexts(box);
    fitThumbs();
  }

  function drawTextBlock(d, t, px, font) {
    d.className = 'fitbox';
    d.style.cssText =
      'position:absolute;left:' + t.x * px + 'px;top:' + t.y * px + 'px;' +
      'width:' + t.w * px + 'px;height:' + t.h * px + 'px;' +
      'display:flex;flex-direction:column;overflow:hidden;justify-content:' +
      (t.valign === 'middle' ? 'center' : t.valign === 'bottom' ? 'flex-end' : 'flex-start') + ';';
    var inner = document.createElement('div');
    inner.style.cssText =
      'width:100%;font-family:' + font + ';font-size:' + t.fontSize + 'px;line-height:1.32;' +
      'color:' + hex(t.color) + ';text-align:' + (t.align || 'left') + ';' +
      'font-weight:' + (t.bold ? '700' : '400') + ';white-space:pre-wrap;word-break:break-word;';
    inner.textContent = t.text;
    d.appendChild(inner);
  }

  // 内容超出文本框时等比缩小，模拟 PowerPoint 的“溢出时缩排文字”
  function fitTexts(scope) {
    var boxes = scope.querySelectorAll('.fitbox');
    for (var i = 0; i < boxes.length; i++) {
      var outer = boxes[i];
      var inner = outer.firstElementChild;
      if (!inner) continue;
      inner.style.transform = 'none';
      inner.style.width = '100%';
      var oh = outer.clientHeight;
      var ih = inner.scrollHeight;
      if (oh > 0 && ih > oh + 1) {
        var s = oh / ih;
        inner.style.transformOrigin = 'top left';
        inner.style.transform = 'scale(' + s + ')';
        inner.style.width = (100 / s) + '%';
      }
    }
  }

  function fitThumbs() {
    var thumbs = document.querySelectorAll('.thumb');
    for (var i = 0; i < thumbs.length; i++) {
      var t = thumbs[i];
      var c = t.querySelector('.canvas');
      if (!c) continue;
      var w = parseFloat(c.style.width);
      if (!w) continue;
      var s = t.clientWidth / w;
      c.style.transform = 'scale(' + s + ')';
    }
  }

  /* ---------------------------------------------------------------
   * 生成 pptx
   * ------------------------------------------------------------- */
  function buildPptx() {
    var meta = readForm();
    var model = buildModel();
    if (!model.length) throw new Error('内容为空，请先在“内容大纲”里写点东西');

    if (typeof PptxGenJS === 'undefined') {
      throw new Error('本地库 vendor/pptxgen.bundle.js 没能加载，请确认文件是否完整');
    }

    var W = meta.ratio === '4:3' ? 10 : 13.333;
    var H = 7.5;
    var pptx = new PptxGenJS();
    pptx.defineLayout({ name: 'CUSTOM', width: W, height: H });
    pptx.layout = 'CUSTOM';
    pptx.author = meta.author || '';
    pptx.title = meta.title || (model[0].slide.title || '演示文稿');
    pptx.subject = meta.subtitle || '';

    model.forEach(function (m, i) {
      var g = m.g;
      var s = pptx.addSlide();

      if (g.rects.length) {
        s.background = { color: g.rects[0].fill };
      }

      g.rects.forEach(function (r, ri) {
        if (ri === 0 && r.w >= W - 0.001 && r.h >= H - 0.001) return; // 整页底色已由 background 处理
        s.addShape(pptx.ShapeType.rect, {
          x: r.x, y: r.y, w: r.w, h: Math.max(0.008, r.h),
          fill: { color: r.fill },
          line: { color: r.fill, width: 0 }
        });
      });

      g.texts.forEach(function (t) {
        var opts = {
          x: t.x, y: t.y, w: t.w, h: t.h,
          fontFace: FONT,
          fontSize: t.fontSize,
          color: t.color,
          bold: !!t.bold,
          align: t.align || 'left',
          valign: t.valign === 'middle' ? 'middle' : (t.valign === 'bottom' ? 'bottom' : 'top'),
          lineSpacingMultiple: 1.32,
          isTextBox: true,
          fit: 'shrink',
          margin: 0
        };
        s.addText(t.text, opts);
      });

      if (g.bullets) {
        var b = g.bullets;
        var runs = b.items.map(function (it) {
          return {
            text: it.text,
            options: {
              bullet: { characterCode: it.level ? '25E6' : '25CF' },
              indentLevel: it.level,
              color: it.level ? b.subColor : b.color,
              fontSize: b.fontSize,
              breakLine: true,
              paraSpaceAfter: it.level ? 4 : 9
            }
          };
        });
        s.addText(runs, {
          x: b.x, y: b.y, w: b.w, h: b.h,
          fontFace: FONT,
          valign: 'top',
          lineSpacingMultiple: 1.35,
          isTextBox: true,
          fit: 'shrink',
          margin: 0
        });
      }

      g.images.forEach(function (im) {
        s.addImage({
          data: im.data.replace(/^data:/, ''),
          x: im.x, y: im.y, w: im.w, h: im.h
        });
      });

      if (m.slide.note) s.addNotes(m.slide.note);
    });

    return pptx.write({ outputType: 'blob' });
  }

  /* ---------------------------------------------------------------
   * 保存
   * ------------------------------------------------------------- */
  function safeName(n) {
    n = String(n || '').trim().replace(/[\\/:*?"<>|\r\n]/g, '_');
    if (!n) n = '演示文稿';
    if (!/\.pptx$/i.test(n)) n += '.pptx';
    return n;
  }

  async function ensurePermission(handle) {
    if (!handle || !handle.queryPermission) return false;
    var opts = { mode: 'readwrite' };
    try {
      if (await handle.queryPermission(opts) === 'granted') return true;
      if (await handle.requestPermission(opts) === 'granted') return true;
    } catch (e) { /* 忽略，走上层回退 */ }
    return false;
  }

  async function writeInto(handle, blob, name) {
    var fh = await handle.getFileHandle(name, { create: true });
    var w = await fh.createWritable();
    await w.write(blob);
    await w.close();
  }

  async function onGenerate() {
    if (state.busy) return;
    var btn = $('btnGenerate');
    state.busy = true;
    btn.disabled = true;
    btn.textContent = '生成中…';

    try {
      var blob = await buildPptx();
      var m = readForm();
      var parsed = parseOutline($('outline').value);
      var autoName = (parsed[0] && parsed[0].title) || '';
      var name = safeName(m.fileName || m.title || autoName || '演示文稿');
      var where = '';

      // ① 优先写入已选文件夹
      if (state.dirHandle) {
        try {
          if (await ensurePermission(state.dirHandle)) {
            await writeInto(state.dirHandle, blob, name);
            where = '文件夹「' + state.dirHandle.name + '」中的 ' + name;
          }
        } catch (e) {
          console.warn('[写文件夹失败]', e);
        }
      }

      // ② 没有文件夹，尝试系统另存为对话框
      if (!where && typeof window.showSaveFilePicker === 'function') {
        try {
          var fh = await window.showSaveFilePicker({
            suggestedName: name,
            types: [{
              description: 'PowerPoint 演示文稿',
              accept: { 'application/vnd.openxmlformats-officedocument.presentationml.presentation': ['.pptx'] }
            }]
          });
          var w = await fh.createWritable();
          await w.write(blob);
          await w.close();
          where = '你选择的文件 ' + fh.name;
        } catch (e) {
          if (e && (e.name === 'AbortError' || e.code === 20)) {
            toast('已取消保存');
            return;
          }
          console.warn('[另存为失败]', e);
        }
      }

      // ③ 兜底：普通下载
      if (!where) {
        var a = document.createElement('a');
        var url = URL.createObjectURL(blob);
        a.href = url;
        a.download = name;
        document.body.appendChild(a);
        a.click();
        a.remove();
        setTimeout(function () { URL.revokeObjectURL(url); }, 8000);
        where = '浏览器默认下载目录（文件 ' + name + '）';
      }

      toast('已生成：' + where, 'ok');
    } catch (err) {
      console.error(err);
      toast('生成失败：' + ((err && err.message) || err), 'err');
    } finally {
      state.busy = false;
      btn.disabled = false;
      btn.textContent = '生成 PPT';
    }
  }

  /* ---------------------------------------------------------------
   * 文件夹选择
   * ------------------------------------------------------------- */
  async function pickDir() {
    if (typeof window.showDirectoryPicker !== 'function') {
      toast('当前浏览器不支持直接写入文件夹，生成时会改为普通下载（推荐用 Chrome 或 Edge 打开）', 'err');
      return;
    }
    try {
      var handle = await window.showDirectoryPicker({ mode: 'readwrite', id: 'ppt-out', startIn: 'desktop' });
      state.dirHandle = handle;
      try { await idbSet('outDir', handle); } catch (e) { console.warn(e); }
      renderDir();
      toast('已记住输出文件夹「' + handle.name + '」，之后生成会直接写入这里');
    } catch (e) {
      if (e && e.name === 'AbortError') return;
      console.warn(e);
      toast('无法选择文件夹：' + ((e && e.message) || e), 'err');
    }
  }

  function renderDir() {
    var el = $('dirText');
    if (state.dirHandle) {
      el.className = 'dirtext ok';
      el.textContent = '已设置：文件夹「' + state.dirHandle.name + '」 —— 生成后直接写入该文件夹';
    } else {
      el.className = 'dirtext';
      el.textContent = '未设置 —— 生成时会弹出「另存为」让你选位置';
    }
  }

  async function resetDir() {
    state.dirHandle = null;
    try { await idbDel('outDir'); } catch (e) { console.warn(e); }
    renderDir();
    toast('已清除保存位置，下次生成会重新询问');
  }

  /* ---------------------------------------------------------------
   * 图片库
   * ------------------------------------------------------------- */
  var persistImages = debounce(function () {
    try {
      idbSet('images', state.images).catch(function () { });
    } catch (e) { /* 忽略：存不下也不影响本次使用 */ }
  }, 800);

  function renderImages() {
    var box = $('imgList');
    box.innerHTML = '';
    Object.keys(state.images).forEach(function (id) {
      var img = state.images[id];
      var chip = document.createElement('div');
      chip.className = 'img-chip';
      chip.title = img.name + ' —— 在正文中单独一行写 [' + id + ']';
      var im = document.createElement('img');
      im.src = img.data;
      var tag = document.createElement('span');
      tag.className = 'tag';
      tag.textContent = id;
      var del = document.createElement('button');
      del.className = 'del';
      del.type = 'button';
      del.textContent = '×';
      del.onclick = function () {
        delete state.images[id];
        renderImages();
        renderPreview();
        persistImages();
      };
      chip.appendChild(im);
      chip.appendChild(tag);
      chip.appendChild(del);
      box.appendChild(chip);
    });
  }

  function nextImageId() {
    var idx = 1;
    Object.keys(state.images).forEach(function (k) {
      var n = parseInt(k.replace('img', ''), 10);
      if (n >= idx) idx = n + 1;
    });
    return 'img' + idx;
  }

  function addOneImage(file) {
    return new Promise(function (resolve) {
      var reader = new FileReader();
      reader.onload = function () {
        var data = String(reader.result);
        var probe = new Image();
        function finish(ratio) {
          var id = nextImageId();
          state.images[id] = {
            name: file.name || ('粘贴的图片-' + id),
            data: data,
            ratio: ratio
          };
          resolve(id);
        }
        probe.onload = function () {
          var r = probe.width && probe.height ? probe.width / probe.height : 1.6;
          finish(r > 0.05 && r < 20 ? r : 1.6);
        };
        probe.onerror = function () { finish(1.6); };
        probe.src = data;
      };
      reader.onerror = function () { resolve(null); };
      reader.readAsDataURL(file);
    });
  }

  // 在光标处插入 [imgN]，并保证单独成行
  function insertPlaceholder(id) {
    var ta = $('outline');
    if (document.activeElement !== ta) return false;
    var val = ta.value;
    var pos = ta.selectionStart;
    var before = val.slice(0, pos);
    var after = val.slice(pos);
    var pre = (before && !/\n$/.test(before)) ? '\n' : '';
    var post = (after && !/^\n/.test(after)) ? '\n' : '';
    ta.setRangeText(pre + '[' + id + ']' + post, pos, pos, 'end');
    return true;
  }

  function addImages(files, autoInsert) {
    var list = Array.prototype.slice.call(files || []).filter(function (f) {
      return f && /^image\//.test(f.type || '');
    });
    if (!list.length) return;

    var ids = [];
    var inserted = 0;
    var chain = Promise.resolve();
    list.forEach(function (file) {
      chain = chain.then(function () {
        return addOneImage(file).then(function (id) {
          if (!id) return;
          ids.push(id);
          if (autoInsert && insertPlaceholder(id)) inserted++;
        });
      });
    });

    chain.then(function () {
      renderImages();
      renderPreview();
      persist();
      persistImages();
      if (!ids.length) { toast('这几张图片没能加入，换一张试试', 'err'); return; }
      if (inserted) {
        toast('已加入 ' + inserted + ' 张图片（' + ids.join('、') + '），并插入到光标所在处');
      } else {
        toast('已加入图片库：' + ids.join('、') + ' —— 在正文里单独一行写 [' + ids[0] + '] 即可插入');
      }
    });
  }

  // 剪贴板粘贴图片（Ctrl+V）
  function imagesFromClipboard(e) {
    var out = [];
    var dt = e.clipboardData || window.clipboardData;
    if (!dt) return out;
    if (dt.items) {
      for (var i = 0; i < dt.items.length; i++) {
        var it = dt.items[i];
        if (it.kind === 'file' && /^image\//.test(it.type)) {
          var f = it.getAsFile();
          if (f) out.push(f);
        }
      }
    }
    if (!out.length && dt.files) {
      for (var j = 0; j < dt.files.length; j++) {
        if (/^image\//.test(dt.files[j].type)) out.push(dt.files[j]);
      }
    }
    return out;
  }

  /* ---------------------------------------------------------------
   * 主题卡片
   * ------------------------------------------------------------- */
  function renderThemes() {
    var box = $('themeList');
    box.innerHTML = '';
    THEMES.forEach(function (t) {
      var b = document.createElement('button');
      b.type = 'button';
      b.className = 'theme-card' + (t.key === state.theme ? ' on' : '');
      b.title = t.name;
      var prev = document.createElement('div');
      prev.className = 'theme-prev';
      prev.style.background = hex(t.coverBg);
      var l1 = document.createElement('div');
      l1.className = 'l1';
      l1.style.background = hex(t.coverTitle);
      var l2 = document.createElement('div');
      l2.className = 'l2';
      l2.style.background = hex(t.accent);
      prev.appendChild(l1);
      prev.appendChild(l2);
      var nm = document.createElement('div');
      nm.className = 'theme-name';
      nm.textContent = t.name;
      b.appendChild(prev);
      b.appendChild(nm);
      b.onclick = function () {
        state.theme = t.key;
        renderThemes();
        renderPreview();
        persist();
      };
      box.appendChild(b);
    });
  }

  /* ---------------------------------------------------------------
   * 草稿持久化
   * ------------------------------------------------------------- */
  var persist = debounce(function () {
    try {
      var meta = readForm();
      localStorage.setItem(LS_KEY, JSON.stringify({
        outline: $('outline').value,
        title: meta.title, subtitle: meta.subtitle, author: meta.author, date: meta.date,
        ratio: meta.ratio, theme: meta.theme, footer: meta.footer,
        pageNum: meta.pageNum, fileName: meta.fileName
      }));
    } catch (e) { /* 隐私模式下可能不可用，忽略 */ }
  }, 500);

  function restore() {
    var raw = null;
    try { raw = localStorage.getItem(LS_KEY); } catch (e) { }
    var d = null;
    if (raw) { try { d = JSON.parse(raw); } catch (e) { d = null; } }

    if (!d) {
      $('outline').value = SAMPLE;
      $('fTitle').value = '智慧课堂解决方案';
      $('fSubtitle').value = '面向中小学的数字化教学新体验';
      $('fAuthor').value = '教学研发部';
      $('fDate').value = todayStr();
      $('fName').value = '';
      $('fFooter').value = '内部资料';
      return;
    }
    $('outline').value = d.outline || SAMPLE;
    $('fTitle').value = d.title || '';
    $('fSubtitle').value = d.subtitle || '';
    $('fAuthor').value = d.author || '';
    $('fDate').value = d.date || '';
    $('fRatio').value = d.ratio || '16:9';
    $('fFooter').value = d.footer || '';
    $('fName').value = d.fileName || '';
    $('fPageNum').checked = d.pageNum !== false;
    state.theme = d.theme || 'business';
  }

  /* ---------------------------------------------------------------
   * 初始化
   * ------------------------------------------------------------- */
  function init() {
    restore();
    renderThemes();
    renderImages();
    renderDir();
    renderPreview();

    var rerender = debounce(renderPreview, 220);
    var rerenderAndSave = debounce(function () { renderPreview(); persist(); }, 260);

    $('outline').addEventListener('input', rerenderAndSave);
    $('fTitle').addEventListener('input', function () {
      syncCoverTitle(this.value);
      rerenderAndSave();
    });
    ['fSubtitle', 'fAuthor', 'fDate', 'fFooter', 'fName'].forEach(function (id) {
      $(id).addEventListener('input', rerenderAndSave);
    });
    $('fRatio').addEventListener('change', function () { renderPreview(); persist(); });
    $('fPageNum').addEventListener('change', function () { renderPreview(); persist(); });

    $('imgInput').addEventListener('change', function (e) {
      addImages(e.target.files, true);
      e.target.value = '';
    });

    // 直接粘贴截图（Ctrl+V）：加入图片库，并在光标处插入 [imgN]
    document.addEventListener('paste', function (e) {
      var imgs = imagesFromClipboard(e);
      if (!imgs.length) return;
      e.preventDefault();
      addImages(imgs, true);
    });

    // 拖拽图片进页面
    document.addEventListener('dragover', function (e) {
      if (e.dataTransfer && e.dataTransfer.types &&
        (e.dataTransfer.types.indexOf('Files') > -1 || e.dataTransfer.types.indexOf('application/x-moz-file') > -1)) {
        e.preventDefault();
      }
    });
    document.addEventListener('drop', function (e) {
      if (!e.dataTransfer || !e.dataTransfer.files || !e.dataTransfer.files.length) return;
      var imgs = Array.prototype.filter.call(e.dataTransfer.files, function (f) {
        return /^image\//.test(f.type || '');
      });
      if (!imgs.length) return;
      e.preventDefault();
      addImages(imgs, true);
    });

    $('btnGenerate').addEventListener('click', onGenerate);
    $('btnPickDir').addEventListener('click', pickDir);
    $('btnResetDir').addEventListener('click', resetDir);

    $('btnSample').addEventListener('click', function () {
      $('outline').value = SAMPLE;
      $('fTitle').value = '智慧课堂解决方案';
      $('fSubtitle').value = '面向中小学的数字化教学新体验';
      $('fAuthor').value = '教学研发部';
      $('fDate').value = todayStr();
      $('fName').value = '';
      renderPreview(); persist();
      toast('示例已载入，可直接点右上角「生成 PPT」看效果');
    });

    $('btnClear').addEventListener('click', function () {
      var hasImg = Object.keys(state.images).length;
      var msg = hasImg
        ? '确定清空大纲、封面信息和图片库（' + hasImg + ' 张图片）吗？此操作不可撤销。'
        : '确定清空大纲和封面信息吗？此操作不可撤销。';
      if (!confirm(msg)) return;
      $('outline').value = '';
      $('fTitle').value = '';
      $('fSubtitle').value = '';
      $('fAuthor').value = '';
      $('fDate').value = '';
      $('fName').value = '';
      $('fFooter').value = '';
      state.images = {};
      renderImages();
      persistImages();
      renderPreview(); persist();
    });

    document.addEventListener('keydown', function (e) {
      if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') { e.preventDefault(); onGenerate(); }
    });

    // 预览卡片自适应缩放
    if (window.ResizeObserver) {
      new ResizeObserver(function () { fitThumbs(); }).observe($('preview'));
    }
    window.addEventListener('resize', debounce(fitThumbs, 120));

    // 供调试/二次开发使用
    window.__pptTool = {
      buildModel: buildModel,
      buildPptx: buildPptx,
      parseOutline: parseOutline,
      state: state
    };

    // 恢复上次的文件夹句柄
    idbGet('outDir').then(function (h) {
      if (h && h.name) {
        state.dirHandle = h;
        renderDir();
      }
    }).catch(function (e) { console.warn('读取上次的文件夹失败', e); });

    // 恢复上次的图片库
    idbGet('images').then(function (imgs) {
      if (!imgs || typeof imgs !== 'object') return;
      if (!Object.keys(imgs).length) return;
      state.images = imgs;
      renderImages();
      renderPreview();
    }).catch(function (e) { console.warn('读取图片库失败', e); });
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
