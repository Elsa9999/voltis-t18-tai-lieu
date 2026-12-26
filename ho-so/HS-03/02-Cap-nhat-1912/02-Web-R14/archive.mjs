// New data come exclusively from the MQTT gate. A browser can never submit telemetry.
const hour=3600000
const readConfig=env=>env.USERS.prepare('SELECT vmax,imax,price,rev FROM monitor_config WHERE id=1').first()
export {readConfig}
export async function configure(env,body){
 const ok=(x,max)=>x===null||typeof x==='number'&&Number.isFinite(x)&&x>0&&x<=max
 if(!ok(body.vmax,1000)||!ok(body.imax,1000)||!ok(body.price,10000000)||!Number.isSafeInteger(body.rev))return 400
 const result=await env.USERS.prepare('UPDATE monitor_config SET vmax=?,imax=?,price=?,rev=rev+1 WHERE id=1 AND rev=?')
  .bind(body.vmax,body.imax,body.price,body.rev).run()
 return result.meta.changes===1?200:409
}
export async function archive(env,url){
 const start=Number(url.searchParams.get('from')),end=Number(url.searchParams.get('to'))
 if(![start,end].every(Number.isSafeInteger)||start<Date.UTC(2026,0,1)-7*hour||end<=start||end-start>367*24*hour||end>Date.now()+368*24*hour)return null
 const result=await env.USERS.prepare('SELECT hour,boot,t0,t1,e0,e1,c0,c1,g0,g1,n0,n1 FROM meter_hours WHERE hour>=? AND hour<=? ORDER BY hour,t0 LIMIT 12001')
   .bind(Math.floor(start/hour)-1,Math.floor(end/hour)).all()
 const collector=await env.USERS.prepare('SELECT tick,last_sample,outcome FROM meter_collector WHERE id=1').first()
 return {rows:result.results.slice(0,12000),limited:result.results.length>12000,collector,now:Date.now()}
}
export async function events(env){
 const result=await env.USERS.prepare('SELECT kind,code,t,value,bound,rev FROM station_events ORDER BY t DESC,id DESC LIMIT 200').all()
 return {events:result.results}
}
// Use absolute energy counters, never inferred power attribution or sequence differences.
function bucket(env,m){
 const {wh,covered_us,gaps,pairs}=m.energy
 return env.USERS.prepare(`INSERT INTO meter_hours(hour,boot,t0,t1,e0,e1,c0,c1,g0,g1,n0,n1)
 VALUES (?1,?2,?3,?3,?4,?4,?5,?5,?6,?6,?7,?7)
 ON CONFLICT(hour,boot) DO UPDATE SET
 t1=excluded.t1,e1=excluded.e1,c1=excluded.c1,g1=excluded.g1,n1=excluded.n1
 WHERE excluded.t1>meter_hours.t1 AND excluded.e1>=meter_hours.e1 AND excluded.c1>=meter_hours.c1
 AND excluded.n1>=meter_hours.n1 AND excluded.g1>=meter_hours.g1`)
 .bind(Math.floor(m.t/hour),m.boot,m.t,wh,covered_us,gaps,pairs)
}
// Single atomic conditional insert, also when several viewers see the same publication.
function event(env,t,kind,code,value=null,bound=null,rev=0){
 return env.USERS.prepare(`INSERT INTO station_events(kind,code,t,value,bound,rev)
 SELECT ?1,?2,?3,?4,?5,?6 WHERE
 NOT EXISTS (SELECT 1 FROM station_events WHERE kind=?1 AND t>=?3)
 AND (?2<>'ok' OR COALESCE((SELECT code FROM station_events WHERE kind=?1 ORDER BY t DESC LIMIT 1),'ok')<>'ok')
 AND NOT EXISTS (SELECT 1 FROM (SELECT code,rev FROM station_events WHERE kind=?1 ORDER BY t DESC LIMIT 1)
 WHERE code=?2 AND rev=?6)`)
 .bind(kind,code,t,value,bound,rev)
}
export function recorder(env){
 let config,checked=0,states={},pruned=false
 return async m=>{
  const now=Date.now(),ops=[],updates={}
  const change=(type,key,code,x=null,limit=null,rev=0)=>{
   if(states[type]===key)return
   ops.push(event(env,now,type,code,x,limit,rev))
   updates[type]=key
  }
  if(m.kind==='sample'){
   if(!config||now-checked>15000){config=await readConfig(env);checked=now}
   if(m.energy)ops.push(bucket(env,m))
   change('signal','ok','ok')
   for(const [type,index,field] of [['voltage',1,'vmax'],['current',2,'imax']]){
    const bound=config[field],x=m.values[index]
    const code=bound!==null&&x>bound?'high':'ok'
    change(type,code+':'+config.rev,code,x,bound,config.rev)
   }
   if(!pruned){
    ops.push(env.USERS.prepare('DELETE FROM meter_hours WHERE hour<?').bind(Math.floor(now/hour)-24*400))
    ops.push(env.USERS.prepare('DELETE FROM station_events WHERE t<?').bind(now-90*24*hour))
   }
  }else if(['offline','invalid','stale','mismatch','unavailable','silent','auth','permission'].includes(m.kind)){
   change('signal',m.kind,m.kind)
  }
  if(ops.length){
   await env.USERS.batch(ops)
   Object.assign(states,updates)
   if(m.kind==='sample')pruned=true
  }
  return config
 }
}

// One checkpoint per hour/boot, independent of viewer count. A concurrent
// browser may already have persisted this counter; never sum duplicate samples.
export async function saveTick(env,tick,m,outcome){
 const ops=[]
 if(m)ops.push(bucket(env,m))
 ops.push(env.USERS.prepare(`INSERT INTO meter_collector(id,tick,last_sample,outcome,samples)
  VALUES(1,?,?,?,?)
  ON CONFLICT(id) DO UPDATE SET tick=excluded.tick,
   last_sample=CASE WHEN excluded.last_sample IS NULL THEN last_sample ELSE max(coalesce(last_sample,0),excluded.last_sample) END,
   outcome=excluded.outcome,samples=samples+excluded.samples
  WHERE excluded.tick>meter_collector.tick`).bind(tick,m?.t??null,outcome,m?1:0))
 if(new Date(tick).getUTCMinutes()===0)
  ops.push(env.USERS.prepare('DELETE FROM meter_hours WHERE hour<?').bind(Math.floor(tick/hour)-24*400))
 await env.USERS.batch(ops)
}
