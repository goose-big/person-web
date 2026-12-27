
(function(){
  /* filters */
  var chips=document.querySelectorAll('.chip'),cards=document.querySelectorAll('.card');
  chips.forEach(function(c){
    c.addEventListener('click',function(){
      chips.forEach(function(x){x.setAttribute('aria-pressed','false')});
      c.setAttribute('aria-pressed','true');
      var f=c.getAttribute('data-cat');
      cards.forEach(function(card){
        var ok = f==='全部' || card.getAttribute('data-cat')===f;
        card.classList.toggle('hidden',!ok);
      });
      var cnt=document.querySelectorAll('.card:not(.hidden)').length;
      var el=document.getElementById('count'); if(el) el.textContent=cnt;
    });
  });
  /* copy */
  document.querySelectorAll('.file__copy').forEach(function(b){
    b.addEventListener('click',function(ev){
      ev.preventDefault();ev.stopPropagation();
      var pre=b.closest('.file').querySelector('pre');
      var t=pre?pre.innerText:'';
      var done=function(){var o=b.textContent;b.textContent='已复制';setTimeout(function(){b.textContent=o},1400)};
      if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(t).then(done,done)}
      else{var r=document.createRange();r.selectNodeContents(pre);var s=getSelection();s.removeAllRanges();s.addRange(r);try{document.execCommand('copy');done()}catch(e){}}
    });
  });
  /* lightbox */
  var figs=document.querySelectorAll('.gal figure');
  if(figs.length){
    var lb=document.createElement('div');lb.className='lb';
    lb.innerHTML='<figure style="margin:0"><img alt=""><figcaption></figcaption></figure>';
    document.body.appendChild(lb);
    figs.forEach(function(f){
      f.addEventListener('click',function(){
        var img=f.querySelector('img'),cap=f.querySelector('figcaption');
        lb.querySelector('img').src=img.src;
        lb.querySelector('img').alt=img.alt||'';
        lb.querySelector('figcaption').textContent=cap?cap.textContent:'';
        lb.classList.add('on');
      });
    });
    lb.addEventListener('click',function(){lb.classList.remove('on')});
    document.addEventListener('keydown',function(e){if(e.key==='Escape')lb.classList.remove('on')});
  }
  /* reveal */
  var io=new IntersectionObserver(function(es){
    es.forEach(function(e){if(e.isIntersecting){e.target.classList.add('in');io.unobserve(e.target)}});
  },{rootMargin:'0px 0px -8% 0px'});
  document.querySelectorAll('.rv').forEach(function(el){io.observe(el)});
  /* 兜底：1.2s 内还没露出的直接显示，绝不把内容藏在动画里 */
  setTimeout(function(){document.querySelectorAll('.rv:not(.in)').forEach(function(el){el.classList.add('in')})},1200);
})();
