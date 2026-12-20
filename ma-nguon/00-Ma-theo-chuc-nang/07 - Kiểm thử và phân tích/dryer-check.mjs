// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   dryer-check.mjs
// Thay đổi chế độ máy sấy, mất gói hoặc tắt máy có thể làm ngắt quãng thời gian. Kiểm tra đúng lúc phát sinh lời nhắc.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {DatabaseSync} from 'node:sqlite'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {monitor,advance} from './dryer.mjs'
import {manage,receive,settings,deliver} from './notify.mjs'
const d=new DatabaseSync(':memory:')
for(const f of ['schema','extension','dryer'])d.exec(readFileSync(f+'.sql','utf8'))
const env={COOKIE_KEY:'mock',USERS:{prepare(sql){const q=d.prepare(sql);return {bind(...a){return{first:()=>q.get(...a),run:()=>({meta:q.run(...a)})}},first:()=>q.get()}},batch:arr=>arr.map(q=>q.run())}}
let sent=0
globalThis.fetch=async url=>{
 const m=url.split('/').pop()
 if(m==='sendMessage')sent++
 return Response.json({ok:true,result:m==='getUpdates'?{event_name:'message.text.received',message:{chat:{chat_type:'PRIVATE',id:'5'},from:{is_bot:false,id:'5'},text:'VOLTIS ABCDEF1234'}}:{}})
}
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.ok((await manage(env,{action:'link',rev:1,at:Date.now(),token:'10:abcdefghijkl'},async()=>'abcdef1234','test')).ok)
const base=Date.now()
let clock=base
Date.now=()=>clock
let prev={}
for(let i=0;i<=200;i++){
 clock=base+i*10000
 const m={kind:'sample',version:'T18',boot:'1234567890abcdef',seq:1+5*i,t:clock,energy:{covered_us:i*1e7,gaps:0,pairs:i*5},loads:[false,false,false,true],levels:'0006'}
 prev=advance(prev,m,5).next
 assert.equal(prev.ms,10000*i)
 m.dryRun=[1,10*i]
 const [a,b]=await Promise.all([monitor(env,m),monitor(env,m)])
 assert.equal(a.seconds,10*i);assert.equal(b.seconds,10*i)
 if(i===30)assert.equal(sent,1)
 if(i===90)assert.equal(sent,3)
 if(i===200){
  clock+=10000;m.seq+=5;m.t=clock;m.levels='0000';m.dryRun=[0,0];m.loads[3]=false
  assert.equal((await monitor(env,m)).status,'off')
 }
}
assert.equal(sent,6)
assert.equal(d.prepare("SELECT count(*) AS n FROM station_events WHERE kind='dryer' AND code='ok'").get().n,1)
for(let i=0;i<=60;i+=2){
 clock+=2000
 const m={kind:'sample',version:'T18',boot:'1234567890abcdee',seq:i+1,t:clock,energy:{covered_us:i*1e6,gaps:0,pairs:i/2},loads:[false,false,false,true],levels:'0002',dryRun:[2,i],dryTest:true}
 const [a,b]=await Promise.all([monitor(env,m),monitor(env,m)])
 assert.equal(a.quick,true);assert.equal(a.stage,Math.min(3,Math.floor(i/15)))
 assert.equal(sent,i<30?6:i<45?7:8)
}
// Both current and older firmware must stay silent in normal cool modes.
let seq=500
const live=(mode,run,seconds,trial=false)=>({kind:'sample',version:'T18',boot:'abababababababab',seq:++seq,t:clock+=2000,energy:{covered_us:seq*2e6,gaps:0,pairs:seq-1},loads:[false,false,false,true],levels:'000'+mode,dryRun:[run,seconds],dryTest:trial})
for(const mode of [1,2]){
 const sample=live(mode,1,1300)
 const normal=await monitor(env,sample)
 assert.equal(normal.status,'cool')
 assert.equal(normal.seconds,0)
 assert.equal(normal.stage,0)
 assert.equal(normal.mode,mode)
 delete sample.dryRun
 assert.equal(advance({},sample,5).next.status,'cool')
 await deliver(env,{status:'on',mode,step:2,ms:620000,t:clock,run:'bad'+mode},2)
}
assert.equal(sent,8)
for(const mode of [3,4,5,6]){
 const normal=await monitor(env,live(mode,mode,0))
 assert.equal(normal.seconds,0)
 assert.equal(normal.stage,0)
 assert.equal(normal.status,'on')
 clock+=300000
 const alarm=await monitor(env,live(mode,mode,300))
 assert.equal(alarm.stage,1)
 const cooled=await monitor(env,live(1,mode,0))
 assert.equal(cooled.stage,0)
 assert.equal(cooled.status,'cool')
}
assert.equal(sent,12)
assert.equal(d.prepare("SELECT count(*) AS n FROM station_events WHERE kind='dryer' AND code='cool'").get().n,4)
assert.equal((await monitor(env,live(1,9,30,true))).stage,2)
assert.equal(sent,13)
assert.equal((await monitor(env,live(1,9,90,true))).status,'cool')
assert.equal(sent,13)
console.log('OK')

env.ZALO_HOOK='mock'
env.ZALO_BOT='mock'
const tag=async()=> 'cafebabef0'
await manage(env,{action:'unlink',rev:2},tag,'demo')
const x=await manage(env,{action:'code',rev:3},tag,'demo')
const evt={event_name:'message.text.received',message:{chat:{chat_type:'PRIVATE',id:'mock'},from:{is_bot:false},text:'wrong'}}
await receive(env,evt)
assert.equal((await settings(env)).linked,false)
evt.message.text=x.code
evt.message.chat.chat_type='GROUP'
await receive(env,evt)
assert.equal((await settings(env)).linked,false)
evt.message.chat.chat_type='PRIVATE'
await receive(env,evt)
assert.equal((await settings(env)).linked,true)
await manage(env,{action:'unlink',rev:4},tag,'demo')
await receive(env,evt)
assert.equal((await settings(env)).linked,false)
await manage(env,{action:'code',rev:5},tag,'demo')
clock+=301000
await receive(env,evt)
assert.equal((await settings(env)).linked,false)
console.log('webhook OK')
