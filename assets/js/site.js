(function(){
  'use strict';

  /* ---------- 方向筛选 ---------- */
  var chips = Array.prototype.slice.call(document.querySelectorAll('.filters button'));
  var rows = Array.prototype.slice.call(document.querySelectorAll('.rows .row'));
  var countEl = document.getElementById('count');
  function applyFilter(cat){
    var n = 0;
    rows.forEach(function(r){
      var hit = cat === '全部' || r.getAttribute('data-cat') === cat;
      r.style.display = hit ? '' : 'none';
      if(hit) n++;
    });
    if(countEl) countEl.textContent = n;
  }
  chips.forEach(function(c){
    c.addEventListener('click', function(){
      chips.forEach(function(x){ x.setAttribute('aria-pressed', 'false'); });
      c.setAttribute('aria-pressed', 'true');
      applyFilter(c.getAttribute('data-cat'));
    });
  });

  /* ---------- 悬停缩略图 ---------- */
  var pv = document.querySelector('.preview');
  if(pv && window.matchMedia('(hover:hover)').matches){
    var pvImg = pv.querySelector('img');
    var pvCap = pv.querySelector('figcaption');
    var visible = false;
    rows.forEach(function(r){
      var src = r.getAttribute('data-img');
      if(!src) return;
      r.addEventListener('mouseenter', function(){
        pvImg.src = src;
        pvCap.textContent = r.getAttribute('data-cap') || '';
        visible = true;
        pv.classList.add('on');
      });
      r.addEventListener('mouseleave', function(){
        visible = false;
        pv.classList.remove('on');
      });
    });
    document.addEventListener('mousemove', function(e){
      if(!visible) return;
      var w = 250, gap = 22;
      var x = e.clientX + gap;
      if(x + w > window.innerWidth - 16) x = e.clientX - w - gap;
      var y = e.clientY - 80;
      y = Math.max(16, Math.min(y, window.innerHeight - 220));
      pv.style.left = x + 'px';
      pv.style.top = y + 'px';
    });
  }

  /* ---------- 目录高亮 ---------- */
  var tocLinks = Array.prototype.slice.call(document.querySelectorAll('.toc a'));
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
  document.querySelectorAll('.gal figure, .lead').forEach(function(fig){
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
