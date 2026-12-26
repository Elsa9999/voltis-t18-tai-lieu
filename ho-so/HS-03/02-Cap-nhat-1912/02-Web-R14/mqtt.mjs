// MQTT 3.1.1 read-only client for V4, Focus and T18.
// The password remains in the worker. No browser data can reach the writer.
const enc=new TextEncoder(), dec=new TextDecoder('utf-8',{fatal:true});
const base='nilm/v1/demo-meter/', topics=['status','telemetry'].map(k=>base+k)
const profile='59c09bb9d4640320bcd758e340d9b0827c317d045ed2e17f547fbcf8eb76c598'
const pzemProfile='b7cd1c924eff501e5e4f860b0444496a0582835083368f193de54b0f4654c872'
const versions=new Map([['voltis-v4-s3-v1',['e46881ac8d85e187cf48deb23d40b246b81c2ac1e0b3455575f41998d577092b','V4']],
 ['voltis-focus-s3-v1',['13cc955791e91b4ff33b468590b8c559fe2be012a21806e8bfe801d45d49b46a','Focus']],
 ['voltis-t18-live-s3',['ed5e2d580d263ccf42402980fe416f98a89d84abb070cd0b165f451d1966e150','T18']]])
const pair=x=>[x>>8,x&255]
function str(v){const b=enc.encode(v);return [...pair(b.length),...b]}
export function packet(type,body=[]){
 const bytes=[type];let n=body.length
 do {const d=n%128;n=Math.floor(n/128);bytes.push(d+(n?128:0))}while(n)
 return Uint8Array.from([...bytes,...body])
}
export function unpack(next){
 let b=new Uint8Array()
 return async chunk=>{
  if(chunk.length>65536)throw Error('size')
  const x=new Uint8Array(chunk.length+b.length);x.set(b);x.set(chunk,b.length);b=x
  while(b.length>1){
   let j=1,n=0,flag
   do {if(j>4)throw Error('size');if(j===b.length)return
    flag=b[j];n+=(flag&127)*128**(j-1);++j
   }while(flag&128)
   if(n>4096)throw Error('size')
   if(b.length<n+j)return
   await next(b[0],b.slice(j,j+n));b=b.slice(j+n)
  }
 }
}
const uint=x=>Number.isSafeInteger(x)&&x>=0
export function gate(){
 let boot=null,seq=0,ts=0,dead=new Set(),total=null,awaitStatus=false
 return function check(topic,p,now=Date.now()){
  if(!p||typeof p.boot_id!=='string'||!/^[a-f0-9]{16}$/.test(p.boot_id))return
  const id=p.boot_id
  if(topic===topics[0]&&p.online===false){
    if(id!==boot)return
    awaitStatus=true;return {kind:'offline'}
  }
  const version=versions.get(p.firmware)
  if(!version||version[0]!==p.model_sha256||(p.profile_sha256!==profile&&!(version[1]==='T18'&&p.profile_sha256===pzemProfile)))return {kind:'mismatch'}
  if(dead.has(id))return
  if(topic===topics[0]){
    if(p.schema!=='nilm-status-v1'||p.online!==true||(p.device_id&&p.device_id!=='demo-meter'))return
    const changed=!!boot&&boot!==id
    if(changed){dead.add(boot);seq=0;ts=0;total=null}
    awaitStatus=false
    boot=id;return {kind:'status',changed,version:version[1]}
  }
  if(awaitStatus||topic!==topics[1]||p.device_id!=='demo-meter'||p.schema!=='nilm-direct-v1'||p.source!=='LIVE'||(boot&&id!==boot))return
  const t=p.timestamp_utc_ms
  if(p.clock!=='SNTP'||!uint(t)||now-t>15000||t-now>3000)return {kind:'stale'}
  if(!uint(p.sequence)||!p.sequence||p.sequence<=seq||t<=ts)return
  const q=p.quality,v=p.electrical,a=p.appliances,z=p.timing
  if(!q||!v||!a||!z||!['start_monotonic_us','end_monotonic_us','sent_monotonic_us','inference_ms'].every(k=>uint(z[k]))||z.end_monotonic_us<z.start_monotonic_us||z.sent_monotonic_us<z.end_monotonic_us||z.sent_monotonic_us-z.end_monotonic_us>15000000)return
  if(!['captured','valid_slots','skipped','warmup_errors','clipped'].every(k=>uint(q[k]))||q.valid!==true||q.captured!==4000||q.valid_slots!==4000||q.skipped||q.warmup_errors||q.clipped)return {kind:'invalid'}
  const loads=['FAN','LAMP','LAPTOP','HAIRDRYER'].map(k=>a[k])
  if(Object.keys(a).length!==4||!loads.every(x=>x===true||x===false||x===null))return
  const values=[v.P_W,v.U_V,v.I_A,v.PF,v.Hz]
  if(!values.slice(0,3).every(Number.isFinite)||!values.slice(3).every(x=>x===null||Number.isFinite(x))||Math.abs(v.PF)>1.001||v.U_V<0||v.I_A<0)return
  const hasLevels=version[1]==='Focus'||version[1]==='T18'
  if(hasLevels&&p.pilot_fltd!=null&&(typeof p.pilot_fltd!=='string'||!/^[012][01][01][0-6]$/.test(p.pilot_fltd)||!loads.every((on,i)=>on===(p.pilot_fltd[i]!=='0'))))return
  // The T18 frame has a default zero in the frequency field. Never report that as a measurement.
  if(version[1]==='T18'||!(v.Hz>0))values[4]=null
  const levels=hasLevels&&p.pilot_fltd!=null?p.pilot_fltd:null
  let energy=null
  if(p.energy!==undefined){
    const e=p.energy
    if(version[1]!=='T18'||p.profile_sha256!==pzemProfile||!e||!Number.isFinite(e.wh)||e.wh<0||
       !uint(e.covered_us)||!uint(e.gaps)||!uint(e.pairs)||e.covered_us>z.end_monotonic_us||
       e.pairs>=p.sequence||e.gaps>=p.sequence||e.covered_us<e.pairs||e.covered_us>e.pairs*15000000||
       (e.pairs===0&&e.wh!==0))return {kind:'invalid'}
    if(total&&(e.wh<total.wh||e.covered_us<total.covered_us||e.gaps<total.gaps||e.pairs<total.pairs||
       e.pairs-total.pairs>p.sequence-seq||e.gaps-total.gaps>p.sequence-seq||
       (e.pairs===total.pairs&&(e.wh!==total.wh||e.covered_us!==total.covered_us))||
       (e.pairs>total.pairs&&e.covered_us===total.covered_us)))return {kind:'invalid'}
    energy=total={wh:e.wh,covered_us:e.covered_us,gaps:e.gaps,pairs:e.pairs}
  }else if(total){return {kind:'invalid'}}
  let dryRun
  if(Object.hasOwn(p,'dryer_run')){
    const d=p.dryer_run
    dryRun=Array.isArray(d)&&d.length===2&&d.every(uint)&&levels&&
      (levels[3]==='0'?d[0]===0&&d[1]===0:d[0]>0&&d[1]<=4294967)?d:null
  }
  boot=id;seq=p.sequence;ts=t
  return {kind:'sample',t,seq,boot:id,version:version[1],values,loads,levels,energy,...(dryRun===undefined?{}:{dryRun}),...(p.dryer_test===true&&dryRun?.[0]>0&&dryRun[1]<90?{dryTest:true}:{})}
 }
}
export async function bridge(socket,ui,pwd,expires,active,observe){
 const writer=socket.writable.getWriter()
 const reader=socket.readable.getReader()
 let last=Date.now(),state='waiting',done=false,timer
 const send=obj=>{if(!done)ui.send(JSON.stringify(obj))}
 let lastFrame=Date.now(),silent=false,lost=false,revision=0
 const track=async val=>{
   if(!observe)return
   try{
     const config=await observe(val)
     if(config&&val.kind==='sample'&&(config.rev!==revision||lost)){
       send({kind:'settings',config});revision=config.rev
     }
     if(lost)send({kind:'storage',ok:true})
     lost=false
   }catch{
     if(!lost)send({kind:'storage',ok:false})
     lost=true
   }
 }
 const end=(reason)=>{
  if(done)return
  try{send({kind:reason})}catch{}
  done=true;clearInterval(timer)
  try{ui.close(1000,reason)}catch{}
  socket.close().catch(()=>{})
 }
 ui.addEventListener('close',()=>end('closed'))
 ui.addEventListener('error',()=>end('closed'))
 ui.addEventListener('message',()=>end('closed'))
 const check=gate()
 const feed=unpack(async (type,b)=>{
   last=Date.now()
   if(type===32&&state==='waiting'){
    if(b.length!==2||b[1]!==0)return end('auth')
    state='connecting'
    return writer.write(packet(130,[0,1,...topics.flatMap(x=>[...str(x),1])]))
   }
   if(type===144&&state==='connecting'){
    if(b.length!==4||b[0]!==0||b[1]!==1||b[2]>1||b[3]>1)return end('permission')
    state='ready';send({kind:'broker'});return
   }
   if((type>>4)!==3)return
   const n=b[0]*256+b[1], qos=(type>>1)&3
   if(n+2>b.length||qos>1)throw Error('format')
   if(qos===1)await writer.write(packet(64,[b[n+2],b[n+3]]))
   if((type&1)||state!=='ready')return
   try{
    const topic=dec.decode(b.slice(2,n+2))
    if(!topics.includes(topic))return
    const payload=JSON.parse(dec.decode(b.slice(n+2+qos*2)))
    const val=check(topic,payload)
    if(val){
     lastFrame=Date.now();silent=false
     send(val.kind==='sample'?{...val,receivedAt:Date.now()}:val)
     await track(val)
    }
   }catch{}
 })
 socket.closed.catch(()=>end('unavailable'))
 try{
   timer=setInterval(()=>{
    if(active) active().then(ok=>{if(!ok)end('expired')}).catch(()=>end('unavailable'))
    if(Date.now()>=expires)return end('expired')
    if(Date.now()-last>(state==='ready'?45000:16000))return end('unavailable')
    if(state==='ready'&&!silent&&Date.now()-lastFrame>30000){
      silent=true;send({kind:'silent'});track({kind:'silent'}).catch(()=>{})
    }
    if(state==='ready')writer.write(packet(192)).catch(()=>end('unavailable'))
   },15000)
   await socket.opened
   await writer.write(packet(16,[...str('MQTT'),4,194,0,45,...str('web-'+crypto.randomUUID().slice(0,16)),...str('demo-reader'),...str(pwd)]))
   while(!done){
     const {done:stopped,value}=await reader.read()
     if(stopped)break
     await feed(value)
   }
 }finally{end('unavailable')}
}

// Outside demo mode, stop after a single checkpoint. While the admin explicitly
// requests a 45s demo keep listening across the next cron boundary.
// Accept only a live counter from the authenticated T18 telemetry topic.
export async function readCounter(socket,pwd,timeoutMs=23000,observe=null,spanMs=68000){
 const w=socket.writable.getWriter(), r=socket.readable.getReader(),check=gate()
 let phase=0,found=null,timer,done=false,finish
 const begin=Date.now()
 const deadline=new Promise(resolve=>{finish=()=>{done=true;resolve(found)}})
 const parse=unpack(async (type,b)=>{
  if(done)return
  if(type===32&&phase===0){
   if(b.length!==2||b[1]!==0)throw Error('connect')
   phase=1
   await w.write(packet(130,[0,1,...str(topics[1]),1]))
   return
  }
  if(type===144&&phase===1){
   if(b.length!==3||b[0]!==0||b[1]!==1||b[2]>1)throw Error('subscribe')
   phase=2;return
  }
  if(phase!==2||(type>>4)!==3||b.length<3)return
  const n=b[0]*256+b[1],qos=(type>>1)&3
  if(qos>1||!n||n+2+2*qos>=b.length)return
  if(qos)await w.write(packet(64,[b[2+n],b[3+n]]))
  if(type&1)return
  let m
  try{
   if(dec.decode(b.slice(2,n+2))!==topics[1])return
   m=check(topics[1],JSON.parse(dec.decode(b.slice(2+n+2*qos))))
  }catch{return}
  if(m?.kind!=='sample'||m.version!=='T18'||!m.energy||done)return
  const first=!found
  if(first){
   found=m
   clearTimeout(timer)
   if(observe)timer=setTimeout(finish,Math.max(0,spanMs-(Date.now()-begin)))
  }
  if(!observe||!await observe(m,first))done=true
 })
 const take=async()=>{
  await socket.opened
  await w.write(packet(16,[...str('MQTT'),4,194,0,90,...str('vts-'+crypto.randomUUID().slice(0,16)),...str('demo-reader'),...str(pwd)]))
  while(!done){
   const p=await r.read()
   if(p.done)throw Error('disconnected')
   await parse(p.value)
  }
  return found
 }
 socket.closed.catch(()=>{})
 try{
  timer=setTimeout(finish,timeoutMs)
  return await Promise.race([take(),deadline])
 }finally{
  clearTimeout(timer)
  socket.close().catch(()=>{})
 }
}
