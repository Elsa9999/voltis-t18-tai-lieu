// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   film-day-check.mjs
// Kiểm tra thời hạn và việc bật lại chế độ quay. Không để một lần thử trước làm thay đổi cách nhắc của lần sau.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {DatabaseSync} from 'node:sqlite'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {monitor} from './dryer.mjs'
import {manage,receive,settings} from './notify.mjs'
const d=new DatabaseSync(':memory:')
for(const f of ['schema','extension','dryer'])d.exec(readFileSync(f+'.sql','utf8'))
const env={ZALO_HOOK:'mock',ZALO_BOT:'mock',COOKIE_KEY:'mock',USERS:{prepare(sql){const q=d.prepare(sql);return {bind(...a){return{first:()=>q.get(...a),run:()=>({meta:q.run(...a)})}},first:()=>q.get()}},batch:arr=>arr.map(q=>q.run())}}
let sent=[],clock=Date.parse('2026-12-19T14:38:20+07:00')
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
const until=Date.parse('2026-12-20T00:00:00+07:00')
d.prepare('UPDATE dryer_config SET film_until=?,film_from=?,rev=rev+1 WHERE id=1').run(until,clock)
const from=clock
clock-=20000
assert.equal((await check(1,1,0)).status,'cool')
clock=from
for(let mode=1;mode<=6;mode++){
 await check(0,0,0)
 for(let i=0;i<=40;i+=10)assert.equal((await check(mode,mode,mode<=2?0:i)).stage,0)
 assert.equal((await check(mode,mode,44,4)).stage,0)
 assert.equal((await check(mode,mode,45,1)).stage,1)
 assert.equal((await check(mode,mode,55)).stage,1)
 assert.equal(sent.length,mode)
 assert.match(sent.at(-1),/DEMO/)
 clock+=3600000
}
clock=until-65000
await check(0,0,0,1)
for(let i=0;i<=50;i+=10) await check(2,7,0)
assert.equal(sent.length,7)
clock=until-1000
assert.equal((await check(2,7,0,1)).status,'cool')
assert.equal(sent.length,7)
assert.equal((await check(6,8,299)).stage,0)
assert.equal((await check(6,8,300)).stage,1)
assert.equal(sent.length,8)
assert.doesNotMatch(sent.at(-1),/DEMO/)
assert.equal((await cmd('filmOn')).filmUntil,clock+3600000)
assert.equal(d.prepare('SELECT film_from FROM dryer_config').get().film_from,clock)
await cmd('filmOff')
assert.equal(d.prepare('SELECT film_from FROM dryer_config').get().film_from,0)
console.log('PASS 14:38:20 to midnight, six modes, hourly cases, 44/45, one per run, normal at midnight, 5 min heating, manual on/off')
