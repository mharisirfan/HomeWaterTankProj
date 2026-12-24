#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Control">
<meta name="theme-color" content="#eef4f6">
<title>Control</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#eef4f6;color:#103349;font:16px -apple-system,system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{max-width:470px;padding:calc(22px + env(safe-area-inset-top)) 16px 22px;margin:auto}
header,section{display:flex;justify-content:space-between;align-items:center;gap:9px}
h1,h2,p{margin:0}h1{font-size:28px;letter-spacing:-1px}h2{font-size:19px}
article{background:white;border-radius:23px;padding:20px;margin:16px 0;box-shadow:0 5px 16px #18384b08}
small,footer,p{font-size:14px;color:#52697a;line-height:1.45}
#link,#mode,.unconfigured{font-weight:600;font-size:13px;color:#863f03;background:#fff1ce;border-radius:14px;padding:6px 10px}
#link.live{color:#006c52;background:#dcf8ee}
#mode.real{color:#224763;background:#eef4f6}
#hero{background:#103349;color:white}
#hero small{color:#c2dbe6}
#tank{overflow:hidden;position:relative;border:2px solid #b0ddee;background:#1f4f68;border-radius:16px;width:98px;height:140px;display:grid;place-items:center}
#fill{position:absolute;bottom:0;width:100%;height:0;background:linear-gradient(#10aaa9,#03718a);transition:height .45s}
#level{position:relative;font-size:24px;text-shadow:0 1px 4px #003348}
#depth{display:block;margin-top:3px;font-size:20px}
#distance{display:block;font-size:clamp(28px,9vw,40px);letter-spacing:-1px;margin:3px 0 18px}
#age{border-top:1px solid #ffffff38;padding-top:12px;margin-top:14px;color:#d4e8f1;font-size:13px}
#run,.relay-run{padding:18px 0 12px}b{display:block;margin-top:4px;font-size:20px}
#state{font-size:24px}#notice{min-height:24px}
button{flex:1;border:0;color:white;font:bold 16px system-ui;border-radius:13px;background:#007456;padding:17px 3px;touch-action:manipulation}
button:disabled{opacity:.35}#off,#gOff{background:#ba293b}
#buttons,.relay-buttons{margin:16px 0}#switch2{margin-top:14px;background:#52697a}#hint{font-size:13px}footer{text-align:center;font-size:13px}
</style></head>
<body><main>
<header><h1>Control</h1><span role="status" id="link">Connecting</span></header>
<article id="hero"><section>
<div><small>Distance to water</small><strong id="distance">—</strong>
<small>Water depth</small><strong id="depth">—</strong></div>
<div id="tank"><div id="fill"></div><strong id="level">—</strong></div>
</section><p id="age">Waiting for tank sensor</p></article>
<article><header><h2>Motor</h2><span id="mode">Checking</span></header>
<section id="run"><div><small>Reported relay</small><b id="state">Unknown</b></div>
<div><small>Request time / limit</small><b id="time">—</b></div></section>
<p id="notice" role="status">Checking controller…</p>
<section id="buttons"><button id="on" disabled>Turn ON</button><button id="off">Turn OFF</button></section>
<p id="hint">Manual control only</p></article>
<article aria-labelledby="switch2-title">
<header><h2 id="switch2-title">Geyser</h2><span id="gMode" class="unconfigured">Not configured</span></header>
<section class="relay-run"><div><small>Reported relay</small><b id="gState">Unknown</b></div>
<div><small>Request time / limit</small><b id="gTime">—</b></div></section>
<p id="gNotice" role="status">Available when configured.</p>
<section class="relay-buttons"><button id="gOn" disabled>Turn ON</button><button id="gOff" disabled>Turn OFF</button></section>
</article>
<footer id="updated">Home Wi-Fi</footer>
</main>
<script>

const el=id=>document.getElementById(id);
const clock=s=>String(Math.floor(s/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0');
let token='',gToken='',generation=0,polling=false,pending=false,last=0;
function showGeyser(g){
  const configured=g?.configured===true;
  el('gMode').textContent=configured?'Tuya · LAN':'Not configured';
  el('gState').textContent=!configured||g.relay===null?'Unknown':g.relay?'ON':'OFF';
  el('gTime').textContent=configured?clock(g.seconds)+' / '+clock(g.limit):'—';
  el('gNotice').textContent=!configured?'Available when configured.':g.pending?'Command pending · '+(g.block||'awaiting switch feedback'):g.relay===null?'State unknown · '+g.block:g.block||'Last stop · '+g.lastStop;
  gToken=configured&&g.relay===false&&!g.pending&&!g.block?g.token:'';
  el('gOn').disabled=!gToken;
  el('gOff').disabled=!configured;
}
function show(d){
  const stale=d.age>=13;
  const live=d.sensor==='Live'&&!stale;
  el('age').textContent=(live||stale)?'Sensor reading · '+d.age+'s ago':'No valid reading';
  el('link').textContent=stale?'Stale':d.sensor;
  el('link').className=live?'live':'';
  el('level').textContent=live?d.level+'%':'—';
  el('fill').style.height=live?d.level+'%':'0%';
  for(const k of ['distance','depth'])el(k).textContent=live?d[k].toFixed(1)+' cm':'—';
  el('state').textContent=d.relay===null?'Unknown':d.relay?'ON':'OFF';
  el('mode').textContent=d.simulation?'Simulation':'Tuya 3.5 · LAN';
  el('mode').className=d.simulation?'':'real';
  el('time').textContent=clock(d.seconds)+' / '+clock(d.limit);
  el('notice').textContent=d.pending?'Command pending · '+(d.block||'awaiting switch feedback'):
    d.relay===null?'State unknown · '+d.block:
    d.relay?'Time remaining (requested) · '+clock(Math.max(0,d.limit-d.seconds)):
    d.block?'Start blocked · '+d.block:'Last stop · '+d.lastStop;
  el('hint').textContent=d.simulation?'Simulation only. No commands reach the NIN.':'Unloaded bench only. Network loss can prevent OFF; sensor is display-only.';
  el('updated').textContent='Controller checked '+new Date().toLocaleTimeString();
  token=(d.relay===false&&!d.pending&&!d.block)?d.token:'';
  last=Date.now();
  el('on').disabled=!token;
  showGeyser(d.geyser);
}
function unknown(message){
  token=''; gToken='';
  el('on').disabled=true;
  el('gOn').disabled=el('gOff').disabled=true;
  el('gState').textContent='Unknown';el('gTime').textContent='—';el('gNotice').textContent=message;
  el('age').textContent='No live reading';
  el('link').textContent='Offline';
  el('link').className='';
  el('state').textContent='Unknown';
  el('notice').textContent=message;
  el('fill').style.height='0%';
  for(const k of ['distance','depth','level','time']) el(k).textContent='—';
}
async function request(action,target='motor'){
  const start=action==='on',command=!!action;
  const forGeyser=target==='geyser',chosen=forGeyser?gToken:token;
  if(start&&(!chosen||pending||Date.now()-last>3500))return;
  if(command&&forGeyser&&el('gOff').disabled)return;
  if(!command&&(polling||pending||document.hidden))return;
  const seq=++generation;
  const headers={};
  if(command){
    pending=true;
    headers['X-Tank-Control']='manual';
    if(start)headers['X-Start-Token']=chosen;
    if(forGeyser)gToken='';else token='';
    el(forGeyser?'gOn':'on').disabled=true;
    el(forGeyser?'gNotice':'notice').textContent='Switching…';
  }else polling=true;
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),3000);
  try{
    const res=await fetch(command?'/api/'+target+'/'+action:'/api/status',{
      method:command?'POST':'GET',cache:'no-store',headers,signal:controller.signal
    });
    if(!res.ok&&res.status!==409)throw Error();
    const d=await res.json();
    if((d.relay!==null&&typeof d.relay!=='boolean')||typeof d.pending!=='boolean'||typeof d.age!=='number')throw Error();
    if(seq===generation){
      show(d);
      if(res.status===409)el(forGeyser?'gNotice':'notice').textContent='Request rejected. Check the current state.';
    }
  }catch(e){
    if(seq===generation)unknown('State unknown. OFF is not confirmed. Use the independent physical cutoff.');
  }finally{
    clearTimeout(timer);
    if(!command)polling=false;
    if(seq===generation)pending=false;
  }
}
el('on').onclick=()=>request('on');
el('off').onclick=()=>request('off');
el('gOn').onclick=()=>request('on','geyser');
el('gOff').onclick=()=>request('off','geyser');
document.addEventListener('visibilitychange',()=>{
  if(!document.hidden){unknown('Checking controller…');request()}
});
request();
setInterval(()=>request(),1000);
</script></body></html>)HTML";

