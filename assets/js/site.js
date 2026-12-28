(function(){
  'use strict';

  /* ---------- 方向筛选（卡片 + 行式索引同时生效） ---------- */
  var chips = Array.prototype.slice.call(document.querySelectorAll('.filters button'));
  var items = Array.prototype.slice.call(document.querySelectorAll('.feat .fcard, .wrows .wrow'));
  var rows = Array.prototype.slice.call(document.querySelectorAll('.wrows .wrow'));
  var featWrap = document.getElementById('feat');
  var countEl = document.getElementById('count');
  function applyFilter(cat){
    var n = 0, cards = 0;
    items.forEach(function(el){
      var hit = cat === '全部' || el.getAttribute('data-cat') === cat;
      el.style.display = hit ? '' : 'none';
      if(hit){ n++; if(el.classList.contains('fcard')) cards++; }
    });
    if(featWrap) featWrap.style.display = cards ? '' : 'none';
    if(countEl) countEl.textContent = rows.filter(function(r){ return r.style.display !== 'none'; }).length;
  }
  chips.forEach(function(c){
    c.addEventListener('click', function(){
      chips.forEach(function(x){ x.setAttribute('aria-pressed', 'false'); });
      c.setAttribute('aria-pressed', 'true');
      applyFilter(c.getAttribute('data-cat'));
    });
  });

  /* ---------- 目录高亮 ---------- */
  var tocLinks = Array.prototype.slice.call(document.querySelectorAll('.bar__nav a')).filter(function(a){
    return (a.getAttribute('href') || '').charAt(0) === '#';
  });
  if(tocLinks.length && 'IntersectionObserver' in window){
    var secs = tocLinks.map(function(a){ return document.querySelector(a.getAttribute('href')); }).filter(Boolean);
    var io2 = new IntersectionObserver(function(es){
      es.forEach(function(en){
        if(!en.isIntersecting) return;
        var id = '#' + en.target.id;
        tocLinks.forEach(function(a){ a.classList.toggle('on', a.getAttribute('href') === id); });
      });
    }, {rootMargin:'-20% 0px -60% 0px'});
    secs.forEach(function(s){ io2.observe(s); });
  }

  /* ---------- 代码复制 ---------- */
  document.querySelectorAll('.file__copy').forEach(function(btn){
    btn.addEventListener('click', function(e){
      e.preventDefault(); e.stopPropagation();
      var pre = btn.closest('.file').querySelector('pre');
      if(!pre) return;
      var txt = pre.innerText;
      var done = function(){ var o = btn.textContent; btn.textContent = '已复制'; setTimeout(function(){ btn.textContent = o; }, 1400); };
      if(navigator.clipboard && navigator.clipboard.writeText){
        navigator.clipboard.writeText(txt).then(done, function(){ fallback(txt, done); });
      } else { fallback(txt, done); }
    });
  });
  function fallback(txt, done){
    var ta = document.createElement('textarea');
    ta.value = txt; ta.style.position = 'fixed'; ta.style.opacity = '0';
    document.body.appendChild(ta); ta.select();
    try{ document.execCommand('copy'); done(); }catch(err){}
    document.body.removeChild(ta);
  }

  /* ---------- 灯箱 ---------- */
  var lb = document.createElement('div');
  lb.className = 'lb';
  lb.innerHTML = '<figure style="margin:0"><img alt=""><figcaption></figcaption></figure>';
  document.body.appendChild(lb);
  var lbImg = lb.querySelector('img'), lbCap = lb.querySelector('figcaption');
  document.querySelectorAll('.gal figure, .lead, figure.inln').forEach(function(fig){
    var img = fig.querySelector('img');
    if(!img) return;
    fig.addEventListener('click', function(){
      lbImg.src = img.src; lbCap.textContent = img.alt || '';
      lb.classList.add('on');
    });
  });
  lb.addEventListener('click', function(){ lb.classList.remove('on'); });
  document.addEventListener('keydown', function(e){ if(e.key === 'Escape') lb.classList.remove('on'); });

  /* ---------- 出现动画 + 兜底 ---------- */
  if('IntersectionObserver' in window){
    var io = new IntersectionObserver(function(es){
      es.forEach(function(en){ if(en.isIntersecting){ en.target.classList.add('in'); io.unobserve(en.target); } });
    }, {rootMargin:'0px 0px -6% 0px'});
    document.querySelectorAll('.rv').forEach(function(el){ io.observe(el); });
  }
  setTimeout(function(){ document.querySelectorAll('.rv:not(.in)').forEach(function(el){ el.classList.add('in'); }); }, 1200);
})();
