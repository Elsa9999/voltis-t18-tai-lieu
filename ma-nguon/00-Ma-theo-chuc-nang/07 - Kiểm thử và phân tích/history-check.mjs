// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   history-check.mjs
// Kiểm tra lưu mốc và truy vấn theo khoảng thời gian. Hai bản tin lặp không được làm tăng điện năng.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
// Test data are kept exclusively in RAM. This program does not use MQTT or Cloudflare.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {DatabaseSync} from 'node:sqlite'
import {recorder,archive,configure,events,readConfig} from './archive.mjs'
// Đọc và chuẩn bị bản ghi cho nơi gọi.
const read=filename=>readFileSync(new URL(filename,import.meta.url),'utf8')
const energy=read('ui/energy.js').replace(/import [^\n]+/,'const cell=(x,n)=>x.toFixed(n)')
const {period,aggregate}=await import('data:text/javascript;base64,'+Buffer.from(energy).toString('base64'))
const db=new DatabaseSync(':memory:')
for(let i=0;i<2;i++)db.exec(read('extension.sql'))
const env={USERS:{
 prepare(sql){
  const q=db.prepare(sql)
  return {bind(...a){
   if(sql.includes('?1'))a=[Object.fromEntries(a.map((v,i)=>['?'+(i+1),v]))]
   return {run:()=>({meta:q.run(...a)}),first:()=>q.get(...a),all:()=>({results:q.all(...a)})}
  },first:()=>q.get(),all:()=>({results:q.all()})}
 },batch:async ops=>ops.map(x=>x.run())
}}
const H=3600000,day=24*H,offset=7*H,pristine=Date.now
const d=period('day',pristine()-day).start,X=d+2*H
let clock=X-30000
Date.now=()=>clock
const close=(x,y)=>assert(Math.abs(x-y)<0.000001, x+' != '+y)
const query=(from,to)=>archive(env,new URL('https://test.invalid/?from='+from+'&to='+to))
const sample=(t,seq,e,c,u=230,i=.5,boot='1111111111111111')=>({kind:'sample',boot,seq,t,values:[120,u,i,.98,null],energy:{wh:e,covered_us:c*1e6,gaps:0,pairs:seq-1}})
const a=recorder(env),b=recorder(env)
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.equal((await readConfig(env)).vmax,null)
assert.equal(await configure(env,{rev:1,vmax:240,imax:1,price:1800}),200)
assert.equal(await configure(env,{rev:1,vmax:240,imax:1,price:1800}),409)
assert.deepEqual((await events(env)).events,[])
async function emit(m){
 clock=m.t||clock+500
 await a(m);clock+=20;await b(m)
}
await emit(sample(X-18000,711,101,360))
await emit(sample(X-6000,714,102,372,245,1.1))
await emit(sample(X+6000,717,103,384,246,1.2))
await emit(sample(X+19000,721,104,397))
await emit({kind:'offline'})
await emit({kind:'offline'})
await emit(sample(X+30000,724,105,408))
let list=(await events(env)).events
for(const k of ['signal','current','voltage'])assert.deepEqual(list.filter(r=>r.kind===k).map(r=>r.code),['ok',k==='signal'?'offline':'high'])
let result=await query(d,d+day)
assert.equal(result.rows.length,2)
const trial=aggregate(result.rows,'day',d)
assert.equal(trial.size,2)
close(trial.wh,4);close(trial.seconds,48)
close(trial.bins[1].wh,1.5);close(trial.bins[2].wh,2.5)
assert.equal(trial.bins[0].wh,null)
assert.equal(trial.split,true)
await emit(sample(X+H+20000,999,509,3500))
await emit(sample(X+H+32000,1002,509,3512))
result=await query(d,d+day)
const skip=aggregate(result.rows,'day',d)
assert.equal(skip.size,3);close(skip.wh,4);close(skip.seconds,60);assert.equal(skip.bins[3].wh,0)
await emit(sample(X+H+50000,2,0,3,230,.5,'2222222222222222'))
await emit(sample(X+H+62000,5,.55,15,230,.5,'2222222222222222'))
result=await query(d,d+day)
const restart=aggregate(result.rows,'day',d)
close(restart.wh,4.55);close(restart.seconds,72)
assert.equal(restart.bins.length,24)
close(aggregate(result.rows,'month',d).wh,4.55)
close(aggregate(result.rows,'year',d).seconds,72)
assert.equal(period('month',Date.UTC(2028,1,11)).bins.length,29)
assert.equal(period('day',Date.UTC(2026,11,18,18)).start,Date.UTC(2026,11,18,17))
const first=period('year',Date.UTC(2026,11,18)).start
assert.equal(first,Date.UTC(2026,0,1)-offset)
assert((await query(first,first+365*day))!==null)
assert.equal(await query(first,first+370*day),null)
assert.equal(await query(0,d+day),null)
const boundaryRows=[-1,1].map(z=>({hour:Math.floor((d+z*5000)/H),t0:d+z*5000,t1:d+z*5000,boot:'A',n0:4+z,n1:4+z,e0:5+z,e1:5+z,c0:(20+5*z)*1e6,c1:(20+5*z)*1e6,g0:0,g1:0}))
for(const start of [d-day,d]){
 const r=aggregate(boundaryRows,'day',start)
 close(r.wh,1);close(r.seconds,5)
}
Date.now=pristine
db.close()
console.log('OK · 711/714/717/721, shared sessions, midnight UTC+7, hour/day/month/year, zero vs missing, long gap and restart, threshold and signal transitions')
