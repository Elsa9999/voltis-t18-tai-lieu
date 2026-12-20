// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   quota-check.mjs
// Tách lượt gửi thử khỏi tin nhắc. Các giới hạn phải được kiểm tra phía máy chủ dù có nhiều người cùng mở trang.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {DatabaseSync} from 'node:sqlite'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {monitor} from './dryer.mjs'
import {manage,receive,settings,deliver} from './notify.mjs'
const d=new DatabaseSync(':memory:')
for(const f of ['schema','extension','dryer'])d.exec(readFileSync(f+'.sql','utf8'))
const env={ZALO_HOOK:'mock',ZALO_BOT:'mock',COOKIE_KEY:'mock',USERS:{prepare(sql){const q=d.prepare(sql);return {bind(...a){return{first:()=>q.get(...a),run:()=>({meta:q.run(...a)})}},first:()=>q.get()}},batch:arr=>arr.map(q=>q.run())}}
let sent=[],clock=Date.parse('2026-12-25T22:00:00+07:00')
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
const cfg=await settings(env)
assert.equal(cfg.trialLimit,200)
assert.equal(cfg.alarmLimit,100)
assert.equal(cfg.raisedUntil,Date.parse('2026-12-25T17:00:00Z'))
const attempt=(n,test)=>deliver(env,{mode:test?1:6,status:'on',step:1,t:clock,ms:test?50000:300000,filmUntil:test?start.filmUntil:0,run:(test?'film-test-':'actual-')+n},cfg.rev)
const atLimit=async(test,n,base)=>{
 for(let i=1;i<n;i++)assert.equal(await attempt(i,test),'sent')
 assert.equal(await attempt(1,test),'limit')
 const pair=await Promise.all([attempt(n,test),attempt(n+1,test)])
 assert.deepEqual(pair.sort(),['limit','sent'])
 assert.equal(sent.length,n+base)
 assert.equal(await attempt(n+2,test),'limit')
}
await atLimit(true,200,0)
assert.equal((await settings(env)).trialLeft,0)
assert.equal((await settings(env)).alarmLeft,100)
await cmd('filmOff')
const actual=await settings(env)
cfg.rev=actual.rev
await atLimit(false,100,200)
assert.equal((await settings(env)).alarmLeft,0)
clock=cfg.raisedUntil-1
assert.equal((await settings(env)).trialLimit,200)
clock++
const end=await settings(env)
assert.deepEqual([end.trialLimit,end.alarmLimit,end.raisedUntil,end.trialLeft,end.alarmLeft],[6,24,0,0,0])
clock+=86400000
assert.equal((await settings(env)).trialLeft,6)
assert.equal((await settings(env)).alarmLeft,24)
assert.equal((await cmd('test')).state,'sent')
assert.equal((await cmd('test')).state,'limit')
assert.equal(sent.length,301)
console.log('PASS 200 trial, 100 normal, duplicate, concurrent, midnight UTC+7, 24h rollover, button throttle')
