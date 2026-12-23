const fs=require('fs'),vm=require('vm'),assert=require('node:assert/strict');
const page=fs.readFileSync(__dirname+'/../Dashboard.h','utf8');
const source=page.split('<script>')[1].split('</script>')[0];
assert.match(page,/<button id="switch2" type="button" disabled aria-describedby="switch2-hint">/);
assert.match(page,/Not configured/);
assert.doesNotMatch(source,/switch2/);
const nodes={}, calls=[];
const ctx={document:{hidden:true,getElementById:id=>nodes[id]??={style:{}},addEventListener(){}},
  setInterval(){},setTimeout,clearTimeout,AbortController,fetch:(url,opts)=>new Promise(resolve=>calls.push({url,opts,resolve}))};
vm.createContext(ctx);
vm.runInContext(source,ctx);
const data={age:1,sensor:'Live',distance:90,depth:60,level:50,block:'',lastStop:'Power-up',token:'t1',simulation:true,relay:false,pending:false,seconds:0,limit:60};
const respond=(i,d)=>calls[i].resolve({ok:true,json:async()=>d});
(async()=>{
  ctx.show(data);
  assert.equal(nodes.level.textContent,'50%');
  assert.equal(nodes.mode.textContent,'Simulation');
  const start=nodes.on.onclick();
  assert.equal(calls[0].url,'/api/motor/on');
  assert.equal(calls[0].opts.method,'POST');
  assert.equal(calls[0].opts.headers['X-Start-Token'],'t1');
  assert.equal(nodes.state.textContent,'OFF');
  await nodes.on.onclick();
  assert.equal(calls.length,1);
  const stop=nodes.off.onclick();
  assert.equal(calls[1].url,'/api/motor/off');
  respond(1,{...data,token:'t2'});
  await stop;
  respond(0,{...data,relay:true});
  await start;
  assert.equal(nodes.state.textContent,'OFF');
  ctx.show({...data,relay:true,seconds:8});
  assert.equal(nodes.time.textContent,'00:08 / 01:00');
  assert.equal(nodes.on.disabled,true);
  for (const status of [{sensor:'Waiting'}, {sensor:'Sensor error'}, {sensor:'Sensor offline'}, {age:7}, {age:13}, {level:100}]) {
    ctx.show({...data,...status});
    assert.equal(nodes.on.disabled,false);
  }
  ctx.show({...data,age:13,relay:true});
  assert.equal(nodes.distance.textContent,'—');
  assert.match(nodes.notice.textContent,/Time remaining/);
  ctx.show({...data,relay:null,pending:true});
  assert.equal(nodes.state.textContent,'Unknown');
  assert.equal(nodes.on.disabled,true);
  assert.match(nodes.notice.textContent,/Command pending/);
  ctx.show({...data,relay:false,pending:true});
  assert.equal(nodes.on.disabled,true);
  ctx.show({...data,block:'Waiting for confirmed OFF'});
  assert.equal(nodes.on.disabled,true);
  ctx.show({...data,simulation:false});
  assert.equal(nodes.distance.textContent,'90.0 cm');
  assert.equal(nodes.on.disabled,false);
  ctx.unknown('Offline');
  assert.equal(nodes.state.textContent,'Unknown');
  assert.equal(nodes.on.disabled,true);
  console.log('Phone control states passed');
})().catch(e=>{console.error(e);process.exitCode=1});

