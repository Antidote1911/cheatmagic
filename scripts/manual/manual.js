(function(){var d=document.documentElement,s=function(k){try{return localStorage.getItem(k)}catch(e){return null}};
var q=new URLSearchParams(location.search);
var l=q.get('lang')||s('cm-lang')||((navigator.language||'fr').toLowerCase().indexOf('fr')===0?'fr':'en');
var t=q.get('theme')||s('cm-theme')||(window.matchMedia&&matchMedia('(prefers-color-scheme: light)').matches?'light':'dark');
d.dataset.lang=l==='en'?'en':'fr';d.lang=d.dataset.lang;d.dataset.theme=t==='light'?'light':'dark';})();
//--split--
(function(){var d=document.documentElement,save=function(k,v){try{localStorage.setItem(k,v)}catch(e){}};
var themeBtn=document.getElementById('theme');
function paint(){
  document.querySelectorAll('[data-set-lang]').forEach(function(b){b.classList.toggle('on',b.dataset.setLang===d.dataset.lang)});
  var light=d.dataset.theme==='light',fr=d.dataset.lang==='fr';
  themeBtn.textContent=light?(fr?'☾ Sombre':'☾ Dark'):(fr?'☀ Clair':'☀ Light');
  document.title=fr?'CheatMagic — Notice d\'utilisation':'CheatMagic — User manual';
}
document.querySelectorAll('[data-set-lang]').forEach(function(b){b.addEventListener('click',function(){
  // Garde la même section à l'écran après le changement de langue.
  var cur=document.querySelector('nav a.cur'),id=cur&&cur.getAttribute('href');
  d.dataset.lang=b.dataset.setLang;d.lang=d.dataset.lang;save('cm-lang',d.dataset.lang);paint();
  if(id){var el=document.querySelector(id);if(el)el.scrollIntoView({behavior:'instant',block:'start'})}
})});
themeBtn.addEventListener('click',function(){d.dataset.theme=d.dataset.theme==='light'?'dark':'light';save('cm-theme',d.dataset.theme);paint()});
document.getElementById('menu').addEventListener('click',function(){document.body.classList.toggle('open')});
var links=[].slice.call(document.querySelectorAll('nav a'));
links.forEach(function(a){a.addEventListener('click',function(){document.body.classList.remove('open')})});
var targets=links.map(function(a){return document.querySelector(a.getAttribute('href'))});
function spy(){var y=scrollY+90,best=0;for(var i=0;i<targets.length;i++){if(targets[i]&&targets[i].getBoundingClientRect().top+scrollY<=y)best=i}
  links.forEach(function(a,i){a.classList.toggle('cur',i===best)});
  var c=links[best];if(c&&innerWidth>900){var n=document.getElementById('nav'),r=c.offsetTop;if(r<n.scrollTop||r>n.scrollTop+n.clientHeight-40)n.scrollTop=r-n.clientHeight/2}}
addEventListener('scroll',spy,{passive:true});paint();spy();})();
