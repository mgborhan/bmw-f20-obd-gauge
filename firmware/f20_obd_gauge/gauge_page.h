#pragma once
// Gösterge sayfası (ana sayfa). Arduino ön işlemcisi .h dosyalarına dokunmaz.
const char INDEX_GAUGE[] PROGMEM = R"rawliteral(
<!doctype html><html lang="tr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black">
<title>F20 Gösterge</title>
<link href="https://fonts.googleapis.com/css2?family=Hanken+Grotesk:wght@500;600&display=swap" rel="stylesheet">
<style>
html,body{margin:0;height:100%;background:#000;overflow:hidden;-webkit-user-select:none;user-select:none}
body{display:flex;align-items:center;justify-content:center}
 #wrap{transition:transform 20s linear;width:min(92vw,92vh);height:min(92vw,92vh)}   /* kaymada kenara taşmasın */
svg{width:100%;height:100%;display:block}
@keyframes fl{0%{opacity:1}50%{opacity:.12}}
.fl{animation:fl .4s steps(1,end) infinite}
 #hint{position:fixed;left:0;right:0;bottom:calc(18px + env(safe-area-inset-bottom));text-align:center;font:500 14px 'Hanken Grotesk',-apple-system,sans-serif;color:#6b7078;display:none}
 #cfg{position:fixed;right:14px;bottom:calc(10px + env(safe-area-inset-bottom));font:500 20px -apple-system,sans-serif;color:#2c2f35;text-decoration:none}
</style></head><body>
<div id="wrap">
<svg viewBox="40 50 300 300" role="img"><title>Su ve yağ sıcaklığı göstergesi</title>
<circle cx="190" cy="200" r="150" fill="#2a2d33"/><circle cx="190" cy="200" r="140" fill="#000"/>
<path d="M76.02 169.46 A118 118 0 0 1 303.98 169.46" fill="none" stroke="#23272e" stroke-width="12" stroke-linecap="round"/>
<path id="wf" d="" fill="none" stroke="#3bb273" stroke-width="12" stroke-linecap="round"/>
<path d="M76.02 230.54 A118 118 0 0 0 303.98 230.54" fill="none" stroke="#23272e" stroke-width="12" stroke-linecap="round"/>
<path id="of" d="" fill="none" stroke="#3bb273" stroke-width="12" stroke-linecap="round"/>
<line x1="62" y1="200" x2="157" y2="200" stroke="#3a3f47" stroke-width="1"/><line x1="223" y1="200" x2="318" y2="200" stroke="#3a3f47" stroke-width="1"/>
<text id="vn" x="190" y="208" text-anchor="middle" style="font-family:'Hanken Grotesk',-apple-system,system-ui,sans-serif;font-size:22px;font-weight:500;fill:#f2f2f2">--</text>
<text id="wl" x="84" y="189" text-anchor="middle" style="font-family:'Hanken Grotesk',-apple-system,system-ui,sans-serif;font-size:14px;font-weight:500;fill:#6b7078;letter-spacing:1px">SU</text>
<text id="wn" x="190" y="178" text-anchor="middle" style="font-family:'Hanken Grotesk',-apple-system,system-ui,sans-serif;font-size:72px;font-weight:600;fill:#6b7078">--</text>
<text id="on" x="190" y="272" text-anchor="middle" style="font-family:'Hanken Grotesk',-apple-system,system-ui,sans-serif;font-size:72px;font-weight:600;fill:#6b7078">--</text>
<text id="ol" x="84" y="217" text-anchor="middle" style="font-family:'Hanken Grotesk',-apple-system,system-ui,sans-serif;font-size:14px;font-weight:500;fill:#6b7078;letter-spacing:1px">YAĞ</text>
</svg>
</div>
<div id="hint" onclick="startAuto()">okumayı başlat</div>
<a id="cfg" href="/test">&#9881;</a>
<script>
const $=id=>document.getElementById(id);
const G='#3bb273',R='#e5484d',B='#4a90e2',GR='#6b7078',W='#f2f2f2',LIM={w:118,o:120},COLD=60,H=2;
const S={w:{over:false,cold:false,init:false},o:{over:false,cold:false,init:false}};
function pt(r,d){const a=d*Math.PI/180;return[190+r*Math.cos(a),200+r*Math.sin(a)]}
function arc(r,a0,a1,sw){const p=pt(r,a0),q=pt(r,a1);const l=Math.abs(a1-a0)>180?1:0;return'M'+p[0].toFixed(2)+' '+p[1].toFixed(2)+' A'+r+' '+r+' 0 '+l+' '+sw+' '+q[0].toFixed(2)+' '+q[1].toFixed(2)}
// Kurallar: 60 altı mavi, 60-limit yeşil, limitte bütün yay kırmızı ve hızlı yanıp söner; limitin 2 derece altına inince yeşile döner.
function setNum(num,txt,deg){                 // sayı ekranın dikey eksenine ortalanır; derece işareti sayıya dahil edilmez
  if(!deg){num.setAttribute('text-anchor','middle');num.setAttribute('x',190);num.textContent=txt;return;}
  num.setAttribute('text-anchor','start');num.textContent=txt;
  const w=num.getComputedTextLength();num.setAttribute('x',190-w/2);
  const t=document.createElementNS('http://www.w3.org/2000/svg','tspan');t.textContent='\u00B0';t.setAttribute('style','font-size:46px');t.setAttribute('dy','-17');num.appendChild(t);   // küçük derece işareti, rakamların üst hizasında
}
function upd(k,v,min,max,a0,a1,sw){
  const s=S[k],path=$(k+'f'),num=$(k+'n'),lab=$(k+'l');
  if(v===null||v===undefined){            // veri yok / eski: eski değer gösterilmez
    s.over=false;s.init=false;
    path.setAttribute('d','');setNum(num,'--',false);num.style.fill=GR;lab.style.fill=GR;
    [path,num,lab].forEach(e=>e.classList.remove('fl'));return;
  }
  if(!s.init){s.cold=v<COLD;s.init=true;}
  if(v>=LIM[k])s.over=true;else if(v<LIM[k]-H)s.over=false;
  if(v<COLD-H)s.cold=true;else if(v>=COLD)s.cold=false;
  const col=s.over?R:(s.cold?B:G);
  const f=Math.max(0.001,Math.min(1,(v-min)/(max-min)));
  const end=s.over?a1:a0+(a1-a0)*f;
  path.setAttribute('d',arc(118,a0,end,sw));path.setAttribute('stroke',col);
  setNum(num,String(Math.round(v)),true);num.style.fill=s.over?R:W;lab.style.fill=col;
  [path,num,lab].forEach(e=>e.classList.toggle('fl',s.over));
}
function draw(c,o){upd('w',c,40,130,195,345,1);upd('o',o,40,130,165,15,0);}
async function tick(){
  const ac=new AbortController(),to=setTimeout(()=>ac.abort(),4000);
  try{
    const t=await (await fetch('/api/gauge',{cache:'no-store',signal:ac.signal})).json();
    draw(t.c,t.o);
    $('vn').textContent=(typeof t.v==='number')?t.v.toFixed(1)+' V':'--';   // akü voltajı: sabit beyaz, eşik rengi yok
    const h=$('hint');h.textContent='okumayı başlat';h.style.display=t.auto?'none':'block';
  }catch(e){
    draw(null,null);$('vn').textContent='--';const h=$('hint');h.textContent='bağlantı yok';h.style.display='block';
  }
  clearTimeout(to);
}
function startAuto(){fetch('/api/auto?on=1',{cache:'no-store'}).catch(()=>{});}
setInterval(tick,1500);tick();

// OLED koruması: bütün gösterge yavaşça ±10 px kayar (içerik hep görünür kalır)
function shift(){
  const dx=Math.round((Math.random()*2-1)*10),dy=Math.round((Math.random()*2-1)*10);
  $('wrap').style.transform='translate('+dx+'px,'+dy+'px)';
}
setInterval(shift,20000);shift();

// Ekran kapanmasın: Wake Lock (https ister) yoksa gizli sessiz video (iOS ilk dokunuşu bekler)
const WAKE_SRC='data:video/mp4;base64,AAAAIGZ0eXBpc29tAAACAGlzb21pc28yYXZjMW1wNDEAAAMubW9vdgAAAGxtdmhkAAAAAAAAAAAAAAAAAAAD6AAAB9AAAQAAAQAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAgAAAlh0cmFrAAAAXHRraGQAAAADAAAAAAAAAAAAAAABAAAAAAAAB9AAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAAEAAAABAAAAAAAAkZWR0cwAAABxlbHN0AAAAAAAAAAEAAAfQAAAAAAABAAAAAAHQbWRpYQAAACBtZGhkAAAAAAAAAAAAAAAAAABAAAAAgABVxAAAAAAALWhkbHIAAAAAAAAAAHZpZGUAAAAAAAAAAAAAAABWaWRlb0hhbmRsZXIAAAABe21pbmYAAAAUdm1oZAAAAAEAAAAAAAAAAAAAACRkaW5mAAAAHGRyZWYAAAAAAAAAAQAAAAx1cmwgAAAAAQAAATtzdGJsAAAAu3N0c2QAAAAAAAAAAQAAAKthdmMxAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAEAAQABIAAAASAAAAAAAAAABFUxhdmM2MC4zMS4xMDIgbGlieDI2NAAAAAAAAAAAAAAAGP//AAAAMWF2Y0MBQsAe/+EAGGdCwB6mERCbARAAAAMAEAAAAwAg8WLhGAEABmjIQgOSyAAAABBwYXNwAAAAAQAAAAEAAAAUYnRydAAAAAAAAApoAAAKaAAAABhzdHRzAAAAAAAAAAEAAAACAABAAAAAABRzdHNzAAAAAAAAAAEAAAABAAAAHHN0c2MAAAAAAAAAAQAAAAEAAAACAAAAAQAAABxzdHN6AAAAAAAAAAAAAAACAAACkAAAAAoAAAAUc3RjbwAAAAAAAAABAAADXgAAAGJ1ZHRhAAAAWm1ldGEAAAAAAAAAIWhkbHIAAAAAAAAAAG1kaXJhcHBsAAAAAAAAAAAAAAAALWlsc3QAAAAlqXRvbwAAAB1kYXRhAAAAAQAAAABMYXZmNjAuMTYuMTAwAAAACGZyZWUAAAKibWRhdAAAAnIGBf//btxF6b3m2Ui3lizYINkj7u94MjY0IC0gY29yZSAxNjQgcjMxMDggMzFlMTlmOSAtIEguMjY0L01QRUctNCBBVkMgY29kZWMgLSBDb3B5bGVmdCAyMDAzLTIwMjMgLSBodHRwOi8vd3d3LnZpZGVvbGFuLm9yZy94MjY0Lmh0bWwgLSBvcHRpb25zOiBjYWJhYz0wIHJlZj0xNiBkZWJsb2NrPTE6MDowIGFuYWx5c2U9MHgxOjB4MTMxIG1lPXVtaCBzdWJtZT0xMCBwc3k9MSBwc3lfcmQ9MS4wMDowLjAwIG1peGVkX3JlZj0xIG1lX3JhbmdlPTI0IGNocm9tYV9tZT0xIHRyZWxsaXM9MiA4eDhkY3Q9MCBjcW09MCBkZWFkem9uZT0yMSwxMSBmYXN0X3Bza2lwPTEgY2hyb21hX3FwX29mZnNldD0tMiB0aHJlYWRzPTIgbG9va2FoZWFkX3RocmVhZHM9MSBzbGljZWRfdGhyZWFkcz0wIG5yPTAgZGVjaW1hdGU9MSBpbnRlcmxhY2VkPTAgYmx1cmF5X2NvbXBhdD0wIGNvbnN0cmFpbmVkX2ludHJhPTAgYmZyYW1lcz0wIHdlaWdodHA9MCBrZXlpbnQ9MjUwIGtleWludF9taW49MSBzY2VuZWN1dD00MCBpbnRyYV9yZWZyZXNoPTAgcmNfbG9va2FoZWFkPTYwIHJjPWNyZiBtYnRyZWU9MSBjcmY9NDAuMCBxY29tcD0wLjYwIHFwbWluPTAgcXBtYXg9NjkgcXBzdGVwPTQgaXBfcmF0aW89MS40MCBhcT0xOjEuMDAAgAAAABZliIIC3kxQABKrvvvrrrrrrrrrrrrwAAAABkGaHAV8Iw==';
let wl=null,wv=null;
function wakeActive(){return !!wl||(wv&&!wv.paused);}
async function wakeOn(){
  try{if('wakeLock' in navigator){wl=await navigator.wakeLock.request('screen');wl.addEventListener('release',()=>{wl=null;});return;}}catch(e){}
  try{
    if(!wv){wv=document.createElement('video');wv.setAttribute('playsinline','');wv.setAttribute('muted','');wv.muted=true;wv.loop=true;wv.src=WAKE_SRC;
      wv.style.cssText='position:fixed;left:0;top:0;width:2px;height:2px;opacity:0.01;pointer-events:none';document.body.appendChild(wv);}
    await wv.play();
  }catch(e){}
}
['touchend','click'].forEach(ev=>document.addEventListener(ev,()=>{if(!wakeActive())wakeOn();},{passive:true}));
document.addEventListener('visibilitychange',()=>{if(document.visibilityState==='visible')wakeOn();});
wakeOn();
</script></body></html>
)rawliteral";
