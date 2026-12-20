// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   film-check.mjs
// Kiểm tra mốc quay thử 45 giây. Mẫu trước ngưỡng chưa đủ điều kiện và gói sau ngưỡng không được gửi trùng.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {DatabaseSync} from 'node:sqlite'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {monitor} from './dryer.mjs'
import {manage,receive,settings} from './notify.mjs'
const d=new DatabaseSync(':memory:')
for(const f of ['schema','extension','dryer'])d.exec(readFileSync(f+'.sql','utf8'))
const env={ZALO_HOOK:'mock',ZALO_BOT:'mock',COOKIE_KEY:'mock',USERS:{prepare(sql){const q=d.prepare(sql);return {bind(...a){return{first:()=>q.get(...a),run:()=>({meta:q.run(...a)})}},first:()=>q.get()}},batch:arr=>arr.map(q=>q.run())}}
let sent=[],clock=Date.parse('2026-12-26T01:00:00+07:00')
Date.now=()=>clock
globalThis.fetch=async(url,opt)=>{
 assert.ok(url.endsWith('/sendMessage'))
 const {text}=JSON.parse(opt.body)
 sent.push(text)
 return Response.json({ok:true,result:{}})
}
const tag=async()=> 'abcdef1234'
const x=await manage(env,{action:'code',rev:1},tag,'demo')
await receive(env,{event_name:'message.text.received',message:{chat:{chat_type:'PRIVATE',id:'5'},from:{is_bot:false,id:'5'},text:x.code}})
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.equal((await settings(env)).linked,true)
const cmd=async action=>manage(env,{action,rev:(await settings(env)).rev},tag,'demo')
const start=await cmd('filmOn')
assert.equal(start.filmUntil,clock+3600000)
let seq=0,gap=0
async function check(mode,id,elapsed,dt=10){
 clock+=dt*1000;seq+=5
 const m={kind:'sample',version:'T18',boot:'1234567890abcdef',seq,t:clock,energy:{covered_us:clock*1000,gaps:gap,pairs:seq-1},loads:[false,false,false,!!mode],levels:'000'+mode,dryRun:[id,elapsed]}
 const [a,b]=await Promise.all([monitor(env,m),monitor(env,m)])
 assert.deepEqual(a,b)
 return a
}
for(let mode=1;mode<=6;mode++){
 const active=i=>check(mode,mode,mode<=2?0:i)
 for(let i=0;i<=40;i+=10){
  const a=await active(i)
  assert.equal(a.stage,0);assert.equal(a.seconds,i);assert.equal(sent.length,mode-1)
 }
 for(let i=50;i<=120;i+=10){
  const a=await active(i)
  assert.equal(a.stage,1);assert.equal(sent.length,mode);assert.match(sent.at(-1),/DEMO/)
 }
 await check(0,0,0)
}
assert.equal((await settings(env)).trialLeft,0)
for(let i=0;i<4;i++)await check(2,8,0)
gap++
assert.equal((await check(2,8,0)).seconds,0)
assert.equal((await check(2,8,0,40)).seconds,0)
assert.equal((await check(2,9,0)).seconds,0)
assert.equal((await check(2,9,0)).seconds,10)
// Same appliance, all modes. Measure a boundary without sending more than the trial limit.
await check(0,0,0)
await check(1,40,0)
await check(1,40,0,15)
await check(1,40,0,15)
assert.equal((await check(1,40,0,14)).stage,0)
assert.equal((await check(1,40,0,1)).stage,1)
assert.equal((await check(6,41,0,4)).stage,1)
assert.equal(sent.length,6)
clock=start.filmUntil+1
assert.equal((await check(1,10,0)).status,'cool')
assert.equal((await check(3,11,300)).stage,1)
assert.equal(sent.length,7)
assert.doesNotMatch(sent.at(-1),/DEMO/)
await cmd('filmOn')
await cmd('filmOff')
assert.equal((await check(1,12,0)).status,'cool')
console.log('PASS · 6 modes, duplicate readers, cap, gap, expiry, manual stop, normal heat')
