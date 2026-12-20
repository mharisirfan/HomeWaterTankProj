#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Tank">
<title>Water Tank</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#eff5f8;color:#123248;font:16px system-ui;font-variant-numeric:tabular-nums}
main{max-width:450px;margin:auto;padding:32px 20px}
header,section{display:flex;justify-content:space-between;align-items:center}
h1{font-size:28px;letter-spacing:-1px}
#state{font-size:13px;font-weight:600;color:#915421}
#state.live{color:#017356}
article{background:white;border-radius:28px;padding:24px;box-shadow:0 8px 25px #183c5809}
#tank{position:relative;overflow:hidden;border-radius:20px;background:#eff7ff;height:clamp(190px,34vh,320px);display:grid;place-items:center}
#fill{position:absolute;bottom:0;width:100%;height:0;background:linear-gradient(#77e3ec,#33aceb);transition:height .6s}
#level{position:relative;font-size:64px;letter-spacing:-3px}
section{padding:22px 0 0;color:#436174}
b{color:#0c344e;font-size:19px}
footer{font-size:14px;text-align:center;color:#52697a;margin:20px 0}
</style></head>
<body><main><header><h1>Water tank</h1><span id="state" role="status">Connecting</span></header>
<article><div id="tank"><div id="fill"></div><strong id="level">—</strong></div>
<section>Distance to water<b id="dist">—</b></section>
<section>Water depth<b id="depth">—</b></section></article>
<footer id="note">Waiting for the first reading</footer></main>
<script>
const el=id=>document.getElementById(id);
function show(data){
  const live=data.state==='Live';
  el('state').textContent=data.state;
  el('state').className=live?'live':'';
  el('level').textContent=live?data.level+'%':'—';
  el('fill').style.height=live?data.level+'%':'0%';
  el('dist').textContent=live?data.distance.toFixed(1)+' cm':'—';
  el('depth').textContent=live?data.depth.toFixed(1)+' cm':'—';
  el('note').textContent=live?'Updated '+new Date().toLocaleTimeString():
    data.state==='Offline'?'Check home Wi-Fi and tank power':'Waiting for a valid reading';
}
let busy=false;
async function refresh(){
  if(busy||document.hidden)return;
  busy=true;
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),3500);
  try{
    const res=await fetch('/reading',{cache:'no-store',signal:controller.signal});
    if(!res.ok)throw Error();
    show(await res.json());
  }catch(e){show({state:'Offline'})}
  finally{clearTimeout(timer);busy=false}
}
document.addEventListener('visibilitychange',()=>{if(!document.hidden){show({state:'Connecting'});refresh()}});
refresh();
setInterval(refresh,2000);
</script></body></html>)HTML";

