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
#hero.cached #fill{opacity:.55}#hero.cached #distance,#hero.cached #depth{color:#c2dbe6}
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

.timer-panel{border-top:1px solid #dfebee;margin-top:16px;padding-top:16px;display:grid;gap:10px}
.timer-panel h3{font-size:16px;margin:0;color:#103349}
.timer-modes{display:grid;grid-template-columns:repeat(3,1fr);gap:4px;padding:4px;border-radius:12px;background:#edf3f5}
.timer-modes button{color:#476375;background:transparent;padding:10px 4px;font-size:14px}
.timer-modes button[aria-pressed=true]{color:#103349;background:white;box-shadow:0 1px 5px #15394b14}
.timer-panel label{display:block;font-size:13px;font-weight:600;color:#52697a;margin:0 0 5px}
.timer-panel input,.timer-panel select{min-width:0;width:100%;padding:11px 9px;border:1px solid #c9dce2;border-radius:10px;color:#103349;background:white;font:16px system-ui}
.timer-fields{display:grid;gap:9px}
.timer-date-row{display:grid;grid-template-columns:minmax(0,1.25fr) minmax(0,1fr);gap:8px}
.timer-unit{display:flex;align-items:center;gap:8px}
.timer-unit span{color:#52697a;font-size:13px}
.timer-actions{display:grid;grid-template-columns:1fr auto;gap:8px}
.timer-actions button{font-size:14px;padding:12px 10px;background:#103349}
.timer-actions .timer-cancel{background:#eaf1f3;color:#103349}
.timer-status{background:#edf5f6;border-radius:11px;padding:11px}
.timer-status strong{display:block;font-size:14px;color:#103349}
.timer-status small{display:block;overflow-wrap:anywhere}
.timer-panel [hidden]{display:none!important}
.weekly-days{display:grid;grid-template-columns:repeat(7,minmax(0,1fr));gap:4px;margin:6px 0 10px}
.weekly-days button{background:#edf3f5;color:#476375;border-radius:10px;font-size:12px;padding:12px 1px}
.weekly-days button[aria-pressed=true]{background:#006c52;color:white}
.weekly-list{display:grid;gap:8px}
.weekly-entry{padding:12px;border:1px solid #dfebee;border-radius:12px;background:#f8fbfc}
.weekly-entry strong{display:block;font-size:16px}
.weekly-entry small{display:block;margin-top:4px}
.weekly-tools{display:flex;gap:6px;margin-top:9px;flex-wrap:wrap}
.weekly-tools button{background:#eaf1f3;color:#103349;padding:8px 10px;font-size:13px}
.weekly-tools button[data-op=delete]{color:#a82234}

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
<p id="hint">Manual control only</p><div class="timer-panel" aria-label="Custom timer">
<h3>Custom timer</h3>
<div class="timer-modes"><button id="mtDelay" type="button" aria-pressed="true">In X minutes</button><button id="mtAt" type="button" aria-pressed="false">At a time</button><button id="mtRepeat" type="button" aria-pressed="false">Repeat</button></div>
<div class="timer-fields">
<div><label for="mtAction">Action</label><select id="mtAction"><option value="off" selected>Turn OFF</option><option value="on" id="mtOnOpt" disabled>Turn ON (locked)</option></select></div>
<div id="mtCount"><label for="mtMinutes">After</label><div class="timer-unit"><input id="mtMinutes" type="number" min="1" max="1440" value="10" inputmode="numeric"><span>minutes</span></div></div>
<div id="mtClock" hidden><div class="timer-date-row"><div><label for="mtDate">Date (PKT)</label><input id="mtDate" type="date"></div><div><label for="mtTime">Time</label><input id="mtTime" type="time"></div></div></div>
<div id="mtWeeklyFields" hidden><label>Repeat on</label><div class="weekly-days" aria-label="Days of week"><button id="mtDay0" type="button" aria-pressed="true">Mon</button><button id="mtDay1" type="button" aria-pressed="true">Tue</button><button id="mtDay2" type="button" aria-pressed="true">Wed</button><button id="mtDay3" type="button" aria-pressed="true">Thu</button><button id="mtDay4" type="button" aria-pressed="true">Fri</button><button id="mtDay5" type="button" aria-pressed="false">Sat</button><button id="mtDay6" type="button" aria-pressed="false">Sun</button></div><label for="mtWeeklyTime">Time (PKT)</label><input type="time" id="mtWeeklyTime"></div><div id="mtRunBox" hidden><label for="mtRun">Maximum ON duration</label><div class="timer-unit"><input id="mtRun" type="number" min="1" max="100" value="1" inputmode="numeric"><span>minutes</span></div></div>
</div>
<p id="mtLock">Scheduled ON is locked until independent safety protection is verified.</p><small>Timers never extend the configured relay run limit.</small>
<div class="timer-actions"><button id="mtSet" type="button" disabled>Set timer</button><button id="mtCancel" class="timer-cancel" type="button" disabled>Cancel</button></div>
<div class="timer-status" role="status"><strong id="mtSummary">Checking timer…</strong><small id="mtDetail">One-time timer</small></div><div id="mtWeeklyPanel" hidden><div class="weekly-tools"><button id="mtNewWeekly" type="button">New schedule</button></div><p id="mtWeeklyNotice" role="status">Checking recurring schedules…</p><div id="mtWeeklyList" class="weekly-list"></div></div>
</div></article>
<article aria-labelledby="switch2-title">
<header><h2 id="switch2-title">Geyser</h2><span id="gMode" class="unconfigured">Not configured</span></header>
<section class="relay-run"><div><small>Reported relay</small><b id="gState">Unknown</b></div>
<div><small>Request time / limit</small><b id="gTime">—</b></div></section>
<p id="gNotice" role="status">Available when configured.</p>
<section class="relay-buttons"><button id="gOn" disabled>Turn ON</button><button id="gOff" disabled>Turn OFF</button></section>
<div class="timer-panel" aria-label="Custom timer">
<h3>Custom timer</h3>
<div class="timer-modes"><button id="gtDelay" type="button" aria-pressed="true">In X minutes</button><button id="gtAt" type="button" aria-pressed="false">At a time</button><button id="gtRepeat" type="button" aria-pressed="false">Repeat</button></div>
<div class="timer-fields">
<div><label for="gtAction">Action</label><select id="gtAction"><option value="off" selected>Turn OFF</option><option value="on" id="gtOnOpt" disabled>Turn ON (locked)</option></select></div>
<div id="gtCount"><label for="gtMinutes">After</label><div class="timer-unit"><input id="gtMinutes" type="number" min="1" max="1440" value="10" inputmode="numeric"><span>minutes</span></div></div>
<div id="gtClock" hidden><div class="timer-date-row"><div><label for="gtDate">Date (PKT)</label><input id="gtDate" type="date"></div><div><label for="gtTime">Time</label><input id="gtTime" type="time"></div></div></div>
<div id="gtWeeklyFields" hidden><label>Repeat on</label><div class="weekly-days" aria-label="Days of week"><button id="gtDay0" type="button" aria-pressed="true">Mon</button><button id="gtDay1" type="button" aria-pressed="true">Tue</button><button id="gtDay2" type="button" aria-pressed="true">Wed</button><button id="gtDay3" type="button" aria-pressed="true">Thu</button><button id="gtDay4" type="button" aria-pressed="true">Fri</button><button id="gtDay5" type="button" aria-pressed="false">Sat</button><button id="gtDay6" type="button" aria-pressed="false">Sun</button></div><label for="gtWeeklyTime">Time (PKT)</label><input type="time" id="gtWeeklyTime"></div><div id="gtRunBox" hidden><label for="gtRun">Maximum ON duration</label><div class="timer-unit"><input id="gtRun" type="number" min="1" max="100" value="1" inputmode="numeric"><span>minutes</span></div></div>
</div>
<p id="gtLock">Scheduled ON is locked until independent safety protection is verified.</p><small>Timers never extend the configured relay run limit.</small>
<div class="timer-actions"><button id="gtSet" type="button" disabled>Set timer</button><button id="gtCancel" class="timer-cancel" type="button" disabled>Cancel</button></div>
<div class="timer-status" role="status"><strong id="gtSummary">Checking timer…</strong><small id="gtDetail">One-time timer</small></div><div id="gtWeeklyPanel" hidden><div class="weekly-tools"><button id="gtNewWeekly" type="button">New schedule</button></div><p id="gtWeeklyNotice" role="status">Checking recurring schedules…</p><div id="gtWeeklyList" class="weekly-list"></div></div>
</div></article>
<footer id="updated">Home Wi-Fi</footer>
</main>
<script>

const el=id=>document.getElementById(id);

const timerStates={motor:null,geyser:null}, timerModes={motor:'delay',geyser:'delay'};
const tp=t=>t==='geyser'?'gt':'mt';

const weeklyCmd=a=>typeof a==='string'&&a.startsWith('weekly:');
const oneShotCmd=a=>a==='cancel'||(typeof a==='string'&&a.startsWith('timer:'));
const weeklyEdits={motor:-1,geyser:-1},weeklyDays={motor:31,geyser:31},weeklyRender={motor:'',geyser:''};
const dayNames=['Mon','Tue','Wed','Thu','Fri','Sat','Sun'];
function updateDays(target){
 const p=tp(target);
 for(let i=0;i<7;i++)el(p+'Day'+i).setAttribute?.('aria-pressed',String(!!(weeklyDays[target]&(1<<i))));
}
function showWeekly(target){
 const p=tp(target),v=timerStates[target],w=v?.state.weekly,ready=w?.supported===true&&w.ready;
 const busy=!!v?.cmd&&['queued','delivered'].includes(v.cmd.stage);
 const editing=weeklyEdits[target],onAllowed=!!v?.t.allowOn&&v.state.limit>=60;
 const entries=w?.entries||[],notice=el(p+'WeeklyNotice');
 el(p+'WeeklyPanel').hidden=timerModes[target]!=='repeat';
 if(notice){
   notice.textContent=!w?'Update ESP32 firmware for recurring schedules.':!ready?'Schedule storage unavailable.':busy&&weeklyCmd(v.cmd.action)?'Waiting for ESP32 acknowledgement…':v.cmd&&weeklyCmd(v.cmd.action)&&['expired','rejected'].includes(v.cmd.stage)?'Schedule request '+v.cmd.stage+'. Retry if needed.':!w.clock?'Waiting for clock sync. Saved schedules remain stored.':entries.length+' / 10 saved · '+(editing<0?'New schedule':('Editing schedule '+(editing+1)))+' · '+w.last;
 }
 el(p+'Set').textContent=timerModes[target]==='repeat'?(editing<0?'Add schedule':'Save changes & enable'):'Set timer';
 if(timerModes[target]==='repeat')el(p+'Set').disabled=!ready||busy||(editing<0&&entries.length>=10);
 const key=JSON.stringify([entries,ready,busy,onAllowed]);
 if(key!==weeklyRender[target]){
   weeklyRender[target]=key;
   el(p+'WeeklyList').innerHTML=entries.map(e=>{
     const days=dayNames.filter((_,i)=>e.days&(1<<i)).join(', ');
     const time=String(Math.floor(e.minute/60)).padStart(2,'0')+':'+String(e.minute%60).padStart(2,'0');
     const next=e.next?new Intl.DateTimeFormat('en-GB',{timeZone:'Asia/Karachi',weekday:'short',day:'numeric',month:'short',hour:'2-digit',minute:'2-digit',hourCycle:'h23'}).format(new Date(e.next*1000))+' PKT':'—';
     const disabled=!ready||busy?' disabled':'';
     const enableDisabled=disabled||(!e.enabled&&e.on&&(!onAllowed||e.run>v.state.limit))?' disabled':'';
     return '<div class="weekly-entry"><strong>'+time+' · '+(e.on?'Turn ON':'Turn OFF')+'</strong><small>'+days+(e.on?' · '+e.run/60+' min':'')+' · '+(e.enabled?'Enabled':'Paused')+'</small><small>Next: '+next+'</small><div class="weekly-tools"><button type="button" data-op="edit" data-slot="'+e.slot+'"'+disabled+'>Edit</button><button type="button" data-op="enable" data-slot="'+e.slot+'"'+enableDisabled+'>'+(e.enabled?'Pause':'Enable')+'</button><button type="button" data-op="delete" data-slot="'+e.slot+'"'+disabled+'>Delete</button></div></div>';
   }).join('');
 }
}
function initWeekly(target,send,next){
 const p=tp(target);
 el(p+'WeeklyTime').value=next.slice(11,16);
 el(p+'Repeat').onclick=()=>{timerModes[target]='repeat';timerFields(target);};
 for(let i=0;i<7;i++)el(p+'Day'+i).onclick=()=>{weeklyDays[target]^=1<<i;updateDays(target);};
 el(p+'NewWeekly').onclick=()=>{weeklyEdits[target]=-1;weeklyDays[target]=31;el(p+'Action').value='off';updateDays(target);timerFields(target);};
 el(p+'WeeklyList').onclick=e=>{
   const b=e.target.closest?.('button[data-op]'),v=timerStates[target];if(!b||b.disabled||!v?.state.weekly?.ready)return;
   const slot=Number(b.dataset.slot),entry=v.state.weekly.entries.find(x=>x.slot===slot);if(!entry)return;
   if(b.dataset.op==='edit'){
     weeklyEdits[target]=slot;weeklyDays[target]=entry.days;
     el(p+'WeeklyTime').value=String(Math.floor(entry.minute/60)).padStart(2,'0')+':'+String(entry.minute%60).padStart(2,'0');
     el(p+'Action').value=entry.on&&v.t.allowOn?'on':'off';if(entry.on)el(p+'Run').value=String(entry.run/60);
     updateDays(target);timerFields(target);
   }else if(b.dataset.op==='enable')send('weekly:enable:'+slot+':'+(entry.enabled?0:1),target);
   else if(b.dataset.op==='delete'){
     if(weeklyEdits[target]===slot)weeklyEdits[target]=-1;
     send('weekly:delete:'+slot,target);
   }
 };
}
function saveWeekly(target,send,v,action,run){
 const p=tp(target),w=v.state.weekly;
 const m=/^([01][0-9]|2[0-3]):([0-5][0-9])$/.exec(el(p+'WeeklyTime').value);
 if(!w?.ready||!m||!weeklyDays[target]||!['on','off'].includes(action)||
   (action==='on'&&(!v.t.allowOn||!Number.isInteger(run)||run<60||run>v.state.limit))){
   el(p+'WeeklyNotice').textContent='Select at least one day, a valid time and an allowed ON duration.';return;
 }
 // Only an explicit Edit click selects an existing slot. An Add must remain
 // in add mode after submission so the next save finds a different free slot.
 const editing=weeklyEdits[target];
 if(editing>=0&&!w.entries.some(e=>e.slot===editing)){
   el(p+'WeeklyNotice').textContent='This schedule no longer exists. Select New schedule to add another.';return;
 }
 const slot=editing>=0?editing:Array.from({length:10},(_,i)=>i).find(i=>!w.entries.some(e=>e.slot===i));
 if(slot===undefined){el(p+'WeeklyNotice').textContent='Ten schedules saved. Delete one before adding another.';return;}
 return send('weekly:set:'+slot+':'+weeklyDays[target]+':'+(Number(m[1])*60+Number(m[2]))+':'+run+':'+action,target);
}

const timerCmd=a=>oneShotCmd(a)||weeklyCmd(a);
const fmtTimer=n=>{n=Math.max(0,Math.ceil(n));return (n>=3600?Math.floor(n/3600)+':':'')+String(Math.floor(n%3600/60)).padStart(2,'0')+':'+String(n%60).padStart(2,'0');};
function timerFields(target){
 const p=tp(target),at=timerModes[target]==='at',repeat=timerModes[target]==='repeat',on=el(p+'Action').value==='on';
 el(p+'Delay').setAttribute?.('aria-pressed',String(!at&&!repeat));el(p+'At').setAttribute?.('aria-pressed',String(at));el(p+'Repeat').setAttribute?.('aria-pressed',String(repeat));
 el(p+'Count').hidden=at||repeat;el(p+'Clock').hidden=!at;el(p+'WeeklyFields').hidden=!repeat;el(p+'RunBox').hidden=!on;
 const v=timerStates[target];el(p+'Set').disabled=!v||v.t.automatic||!!(v.cmd&&['queued','delivered'].includes(v.cmd.stage));showWeekly(target);
}
function showTimer(target,state,available,cmd=null){
 const p=tp(target),t=state?.timer,supported=t?.supported===true,usable=supported&&available;
 timerStates[target]=usable?{state,t,seen:Date.now(),cmd}:null;
 const active=supported&&t.action!=='none',remoteBusy=!!cmd&&['queued','delivered'].includes(cmd.stage);
 const onAllowed=usable&&t.allowOn&&state.limit>=60;
 el(p+'OnOpt').disabled=!onAllowed;
 el(p+'OnOpt').textContent=onAllowed?'Turn ON':'Turn ON (locked)';
 if(!onAllowed&&el(p+'Action').value==='on')el(p+'Action').value='off';
 const max=Math.floor((state?.limit||60)/60);
 el(p+'Run').max=String(Math.max(1,max));
 if(Number(el(p+'Run').value)>max)el(p+'Run').value=String(Math.max(1,max));
 el(p+'Lock').textContent=onAllowed?'Scheduled ON stops automatically at the chosen duration.':'Scheduled ON is locked until independent safety protection is verified.';
 el(p+'At').disabled=!usable||!t.clock;
 if(usable&&!t.clock&&timerModes[target]==='at')timerModes[target]='delay';
 el(p+'Set').disabled=!usable||t.automatic||remoteBusy;
 el(p+'Cancel').disabled=!usable||(!active&&!(remoteBusy&&oneShotCmd(cmd.action)));
 el(p+'Cancel').textContent=t?.automatic?'Cancel & stop':'Cancel';
 if(!usable){
   el(p+'Summary').textContent=supported?'Timer status unavailable':state?'Update controller for timers':'Timer unavailable';
   el(p+'Detail').textContent='No live timer feedback';
 }else if(remoteBusy&&oneShotCmd(cmd.action)){
   el(p+'Summary').textContent='Sending timer request…';el(p+'Detail').textContent='Waiting for ESP32 acknowledgement';
 }else if(!active){
   el(p+'Summary').textContent='No active timer';
   el(p+'Detail').textContent=cmd&&oneShotCmd(cmd.action)&&['expired','rejected'].includes(cmd.stage)?'Timer request '+cmd.stage+' · retry if needed':t.last;
 }else{
   drawTimer(target);
 }
 timerFields(target);
}
function drawTimer(target){
 const p=tp(target),v=timerStates[target];if(!v||v.t.action==='none'||(v.cmd&&oneShotCmd(v.cmd.action)&&['queued','delivered'].includes(v.cmd.stage)))return;
 const t=v.t,n=Math.max(0,t.remaining-Math.floor((Date.now()-v.seen)/1000));
 el(p+'Summary').textContent=t.action.toUpperCase()+(n>0?' in '+fmtTimer(n):' deadline reached');
 const absolute=t.mode==='at'&&t.due?new Intl.DateTimeFormat('en-GB',{timeZone:'Asia/Karachi',day:'numeric',month:'short',hour:'2-digit',minute:'2-digit',hourCycle:'h23'}).format(new Date(t.due*1000))+' PKT · ':'';
 el(p+'Detail').textContent=absolute+(t.automatic?'Automatic OFF · ':'')+(t.action==='on'?'Auto OFF after '+t.run/60+' min · ':'')+(n>0?t.last:'Awaiting controller feedback');
}
function initTimers(send){
 for(const target of ['motor','geyser']){
  const p=tp(target);
  const next=new Date(Date.now()+5*3600000+5*60000).toISOString();
  el(p+'Date').value=next.slice(0,10);el(p+'Time').value=next.slice(11,16);initWeekly(target,send,next);
  el(p+'Delay').onclick=()=>{timerModes[target]='delay';timerFields(target)};
  el(p+'At').onclick=()=>{timerModes[target]='at';timerFields(target)};
  el(p+'Action').onchange=()=>timerFields(target);
  el(p+'Set').onclick=()=>{
    const v=timerStates[target];if(!v||el(p+'Set').disabled)return;
    const action=el(p+'Action').value,mode=timerModes[target];
    const val=mode==='delay'?Number(el(p+'Minutes').value)*60:Date.parse(el(p+'Date').value+'T'+el(p+'Time').value+':00+05:00')/1000;
    const run=action==='on'?Number(el(p+'Run').value)*60:0;
    if(mode==='repeat')return saveWeekly(target,send,v,action,run);
    const now=Math.floor(Date.now()/1000);
    if(!['off','on'].includes(action)||!Number.isInteger(val)||(mode==='delay'?(val<60||val>86400):(val<=now||val-now>604800))||
       (action==='on'&&(!v.t.allowOn||!Number.isInteger(run)||run<60||run>v.state.limit))){
       el(p+'Detail').textContent='Enter valid minutes/date and a duration within the configured limit.';return;
    }
    return send('timer:'+action+':'+mode+':'+val+':'+run,target);
  };
  el(p+'Cancel').onclick=()=>{if(!el(p+'Cancel').disabled)return send('cancel',target)};
  timerFields(target);
 }
 setInterval(()=>{drawTimer('motor');drawTimer('geyser')},1000);
}

const clock=s=>String(Math.floor(s/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0');
const SENSOR_DISPLAY_MS=10000, SENSOR_STALE_MS=13000;
let token='',gToken='',generation=0,polling=false,pending=false,last=0;
let water=null,lastWaterUpdate=0,sensorHealth='Waiting',latestGoodAt=null,controllerOnline=false;
const lastRelay={motor:null,geyser:null};
function confirmedText(target){
  const r=lastRelay[target];
  return r?' · Last confirmed '+(r.on?'ON':'OFF')+' '+Math.max(0,Math.floor((Date.now()-r.at)/1000))+'s ago':'';
}
function recordRelay(target,state){
  if(typeof state==='boolean')lastRelay[target]={on:state,at:Date.now()};
}
function renderWater(){
  const now=Date.now();
  if(!water){
    el('age').textContent=controllerOnline?'Waiting for a valid sensor reading':'Reconnecting · no saved water reading';
    el('hero').className='cached';return;
  }
  const age=Math.max(0,Math.floor((now-water.at)/1000));
  const old=latestGoodAt===null||now-latestGoodAt>=SENSOR_STALE_MS;
  // Transient rejected batches do not flash the card; the age is always visible.
  const checking=sensorHealth==='Sensor error'&&latestGoodAt!==null&&now-latestGoodAt>=5000;
  const cached=!controllerOnline||old;
  el('hero').className=cached?'cached':'';
  el('age').textContent='Last valid water reading · '+age+'s ago'+
    (!controllerOnline?' · reconnecting':old?' · sensor unavailable':checking?' · checking sensor':' · updates every 10s');
}
function showWater(d){
  const now=Date.now();
  sensorHealth=d.sensor;
  const valid=d.sensor!=='Waiting'&&Number.isFinite(d.distance)&&d.distance>=25&&Number.isFinite(d.depth)&&
    Number.isInteger(d.level)&&d.level>=0&&d.level<=100&&Number.isFinite(d.age)&&d.age>=0;
  if(valid){
    latestGoodAt=now-d.age*1000;
    // Snapshot the display independently; relay checks are never delayed.
    if(!water||now-lastWaterUpdate>=SENSOR_DISPLAY_MS){
      water={at:latestGoodAt,distance:d.distance,depth:d.depth,level:d.level};
      lastWaterUpdate=now;
      el('level').textContent=water.level+'%';
      el('fill').style.height=water.level+'%';
      el('distance').textContent=water.distance.toFixed(1)+' cm';
      el('depth').textContent=water.depth.toFixed(1)+' cm';
    }
  }
  renderWater();
}

function showGeyser(g){
  const configured=g?.configured===true;
  el('gMode').textContent=configured?'Tuya · LAN':'Not configured';
  if(configured)recordRelay('geyser',g.relay);
  el('gState').textContent=!configured||g.relay===null?'Unknown':g.relay?'ON':'OFF';
  el('gTime').textContent=configured?clock(g.seconds)+' / '+clock(g.limit):'—';
  el('gNotice').textContent=!configured?'Available when configured.':g.pending?'Command pending · '+(g.block||'awaiting switch feedback'):g.relay===null?'State unknown · '+g.block+confirmedText('geyser'):g.block||'Last stop · '+g.lastStop;
  gToken=configured&&g.relay===false&&!g.pending&&!g.block?g.token:'';
  el('gOn').disabled=!gToken;
  el('gOff').disabled=!configured;
  showTimer('geyser',g,configured);
}
function show(d){
  controllerOnline=true;
  el('link').textContent='Connected';
  el('link').className='live';
  showWater(d);
  recordRelay('motor',d.relay);
  el('state').textContent=d.relay===null?'Unknown':d.relay?'ON':'OFF';
  el('mode').textContent=d.simulation?'Simulation':'Tuya 3.5 · LAN';
  el('mode').className=d.simulation?'':'real';
  el('time').textContent=clock(d.seconds)+' / '+clock(d.limit);
  el('notice').textContent=d.pending?'Command pending · '+(d.block||'awaiting switch feedback'):
    d.relay===null?'State unknown · '+d.block+confirmedText('motor'):
    d.relay?'Time remaining (requested) · '+clock(Math.max(0,d.limit-d.seconds)):
    d.block?'Start blocked · '+d.block:'Last stop · '+d.lastStop;
  el('hint').textContent=d.simulation?'Simulation only. No commands reach the NIN.':'Unloaded bench only. Network loss can prevent OFF; sensor is display-only.';
  el('updated').textContent='Controller checked '+new Date().toLocaleTimeString();
  token=(d.relay===false&&!d.pending&&!d.block)?d.token:'';
  last=Date.now();
  el('on').disabled=!token;
  showTimer('motor',d,true);
  showGeyser(d.geyser);
}
function unknown(message,checking=false){
  token=''; gToken='';last=0;controllerOnline=false;
  showTimer('motor',null,false);showTimer('geyser',null,false);
  el('on').disabled=true;
  el('gOn').disabled=el('gOff').disabled=true;
  el('gState').textContent='Unknown';el('gTime').textContent='—';el('gNotice').textContent=message+confirmedText('geyser');
  el('link').textContent=checking?'Checking':'Reconnecting';
  el('link').className='';
  el('state').textContent='Unknown';
  el('notice').textContent=message+confirmedText('motor');
  el('time').textContent='—';
  el('updated').textContent='Waiting for confirmed controller feedback';
  renderWater();
}
async function request(action,target='motor'){
  const start=action==='on',command=!!action,isTimer=timerCmd(action);
  const forGeyser=target==='geyser',chosen=isTimer?timerStates[target]?.state.token:forGeyser?gToken:token;
  if(isTimer&&(!chosen||pending||Date.now()-last>3500))return;
  if(start&&(!chosen||pending||Date.now()-last>3500))return;
  if(command&&forGeyser&&el('gOff').disabled)return;
  if(!command&&(polling||pending||document.hidden))return;
  const seq=++generation;
  const headers={};
  if(command){
    pending=true;
    headers['X-Tank-Control']='manual';
    if(start||isTimer)headers['X-Start-Token']=chosen;
    if(forGeyser)gToken='';else token='';
    el(forGeyser?'gOn':'on').disabled=true;
    if(isTimer){el(tp(target)+(weeklyCmd(action)?'WeeklyNotice':'Summary')).textContent='Sending '+(weeklyCmd(action)?'schedule':'timer')+' request…';el(tp(target)+'Set').disabled=true;}
    else el(forGeyser?'gNotice':'notice').textContent='Switching…';
  }else polling=true;
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),3000);
  try{
    const res=await fetch(command?'/api/'+target+'/'+(isTimer?'timer?spec='+encodeURIComponent(action):action):'/api/status',{
      method:command?'POST':'GET',cache:'no-store',headers,signal:controller.signal
    });
    if(!res.ok&&res.status!==409)throw Error();
    const d=await res.json();
    if((d.relay!==null&&typeof d.relay!=='boolean')||typeof d.pending!=='boolean'||typeof d.age!=='number')throw Error();
    if(seq===generation){
      show(d);
      if(res.status===409){if(isTimer)el(tp(target)+(weeklyCmd(action)?'WeeklyNotice':'Detail')).textContent='Request rejected. Check the controller state and try again.';else el(forGeyser?'gNotice':'notice').textContent='Request rejected. Check the current state.';}
    }
  }catch(e){
    if(seq===generation)unknown('State unknown. OFF is not confirmed. Use the independent physical cutoff.');
  }finally{
    clearTimeout(timer);
    if(!command)polling=false;
    if(seq===generation)pending=false;
  }
}
initTimers(request);
el('on').onclick=()=>request('on');
el('off').onclick=()=>request('off');
el('gOn').onclick=()=>request('on','geyser');
el('gOff').onclick=()=>request('off','geyser');
document.addEventListener('visibilitychange',()=>{
  if(!document.hidden){
    if(Date.now()-last>3500)unknown('Checking controller…',true);
    request();
  }
});
request();
setInterval(()=>{renderWater();request()},1000);
</script></body></html>)HTML";



