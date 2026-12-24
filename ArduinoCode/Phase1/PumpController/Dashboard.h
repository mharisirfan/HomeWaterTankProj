#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Tank">
<meta name="theme-color" content="#edf4f7">
<title>Water tank</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#edf4f7;color:#102e42;font:16px system-ui;font-variant-numeric:tabular-nums}
main{max-width:470px;margin:auto;padding:20px 16px 32px}
header,section{display:flex;align-items:center;justify-content:space-between;gap:10px}
h1,h2,p{margin:0}h1{font-size:27px;letter-spacing:-1px}h2{font-size:18px}
article{background:white;padding:18px;border-radius:22px;margin-top:16px;box-shadow:0 4px 12px #14394b08}
#tank{position:relative;overflow:hidden;border-radius:15px;background:#e6f4fb;height:clamp(120px,22vh,220px);display:grid;place-items:center}
#fill{position:absolute;bottom:0;width:100%;height:0;background:linear-gradient(#74dfeb,#38b3ef);transition:height .45s}
#level{position:relative;font-size:54px;letter-spacing:-3px}
#link,#mode{font-size:13px;font-weight:650;background:#fff0d0;color:#804711;border-radius:10px;padding:6px 10px}
#link.live,#mode.real{background:#d9f5e9;color:#006844}
section{padding-top:14px}small,p,footer{color:#52697a;font-size:14px;line-height:1.45}
b{display:block;font-size:19px;margin-top:3px}
button{flex:1;border:0;padding:16px 4px;border-radius:14px;font:700 17px system-ui;color:white;background:#00694f;touch-action:manipulation}
#off{background:#b62a34}button:disabled{opacity:.4}
#notice{min-height:22px;margin-top:12px;font-weight:550}#state{font-size:24px}
footer{text-align:center;margin-top:15px}#hint{margin-top:10px}
</style></head>
<body><main>
<header><h1>Water tank</h1><span id="link" role="status">Connecting</span></header>
<article><div id="tank"><div id="fill"></div><strong id="level">—</strong></div>
<section><div><small>Distance to water</small><b id="distance">—</b></div>
<div><small>Water depth</small><b id="depth">—</b></div></section></article>
<article><header><h2>Manual control</h2><span id="mode">Checking</span></header>
<section><div><small>Relay command</small><b id="state">Unknown</b></div>
<div><small>Run time / limit</small><b id="time">—</b></div></section>
<p id="notice" role="status">Checking controller…</p>
<section><button id="on" disabled>Turn ON</button><button id="off">Turn OFF</button></section>
<p id="hint">Relay commands do not confirm pump operation.</p></article>
<footer id="updated">Home Wi-Fi</footer>
</main>
<script>
const el=id=>document.getElementById(id);
const clock=s=>String(Math.floor(s/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0');
let token='',generation=0,polling=false,pending=false,last=0;
function show(d){
  const live=d.sensor==='Live';
  el('link').textContent=d.sensor;
  el('link').className=live?'live':'';
  el('level').textContent=live?d.level+'%':'—';
  el('fill').style.height=live?d.level+'%':'0%';
  for(const k of ['distance','depth'])el(k).textContent=live?d[k].toFixed(1)+' cm':'—';
  el('state').textContent=d.relay?'ON':'OFF';
  el('mode').textContent=d.simulation?'Simulation':'Relay enabled';
  el('mode').className=d.simulation?'':'real';
  el('time').textContent=clock(d.seconds)+' / '+clock(d.limit);
  el('notice').textContent=d.block?'Start blocked · '+d.block:
    d.relay?'Time remaining · '+clock(Math.max(0,d.limit-d.seconds)):'Last stop · '+d.lastStop;
  el('hint').textContent=d.simulation?'Simulation only. The GPIO stays disabled.':'Relay command only. Pump operation is unverified.';
  el('updated').textContent='Controller checked '+new Date().toLocaleTimeString();
  token=(!d.relay&&!d.block)?d.token:'';
  last=Date.now();
  el('on').disabled=!token;
}
function unknown(message){
  token='';
  el('on').disabled=true;
  el('link').textContent='Offline';
  el('link').className='';
  el('state').textContent='Unknown';
  el('notice').textContent=message;
  el('fill').style.height='0%';
  for(const k of ['distance','depth','level','time']) el(k).textContent='—';
}
async function request(action){
  const start=action==='on',command=!!action;
  if(start&&(!token||pending||Date.now()-last>3500))return;
  if(!command&&(polling||pending||document.hidden))return;
  const seq=++generation;
  const headers={};
  if(command){
    pending=true;
    headers['X-Tank-Control']='manual';
    if(start)headers['X-Start-Token']=token;
    token='';
    el('on').disabled=true;
    el('notice').textContent='Awaiting confirmation…';
  }else polling=true;
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),3000);
  try{
    const res=await fetch(command?'/api/motor/'+action:'/api/status',{
      method:command?'POST':'GET',cache:'no-store',headers,signal:controller.signal
    });
    if(!res.ok&&res.status!==409)throw Error();
    const d=await res.json();
    if(seq===generation){
      show(d);
      if(res.status===409&&!d.block&&!d.relay)el('notice').textContent='Start rejected. Check the current state.';
    }
  }catch(e){
    if(seq===generation)unknown('State unknown. Use the local stop if needed.');
  }finally{
    clearTimeout(timer);
    if(!command)polling=false;
    if(seq===generation)pending=false;
  }
}
el('on').onclick=()=>request('on');
el('off').onclick=()=>request('off');
document.addEventListener('visibilitychange',()=>{
  if(!document.hidden){unknown('Checking controller…');request()}
});
request();
setInterval(()=>request(),1000);
</script></body></html>)HTML";
