// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   collect-check.mjs
// Bộ ghi chạy khi không có người xem. Phải phân biệt một lần đọc thất bại với khoảng có năng lượng bằng 0.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {readCounter,packet} from './mqtt.mjs'
import {saveTick,recorder} from './archive.mjs'
import assert from 'node:assert/strict'
import {DatabaseSync} from 'node:sqlite'
import {readFileSync} from 'node:fs'
const db=new DatabaseSync(':memory:')
db.exec(readFileSync('extension.sql','utf8'))
const env={USERS:{prepare(sql){
 const q=db.prepare(sql)
 return {bind(...arr){
  if(sql.includes('?1'))arr=[Object.fromEntries(arr.map((v,i)=>['?'+(i+1),v]))]
  return {run:()=>q.run(...arr)}
 }}
},batch:async ops=>ops.map(x=>x.run())}}
const topic=Buffer.from('nilm/v1/demo-meter/telemetry')
const now=Date.now(),model='ed5e2d580d263ccf42402980fe416f98a89d84abb070cd0b165f451d1966e150'
const profile=readFileSync('mqtt.mjs','utf8').match(/pzemProfile='([a-f0-9]+)'/)[1]
const p={device_id:'demo-meter',boot_id:'a123456789012345',firmware:'voltis-t18-live-s3',model_sha256:model,profile_sha256:profile,schema:'nilm-direct-v1',source:'LIVE',clock:'SNTP',timestamp_utc_ms:now,sequence:100,
 quality:{valid:true,captured:4000,valid_slots:4000,skipped:0,warmup_errors:0,clipped:0},
 appliances:{FAN:true,LAMP:false,LAPTOP:true,HAIRDRYER:false},energy:{wh:5,covered_us:180000000,gaps:1,pairs:90},
 electrical:{P_W:17,U_V:223,I_A:0.15,PF:0.51,Hz:50},timing:{start_monotonic_us:190000000,end_monotonic_us:192000000,sent_monotonic_us:193300000,inference_ms:1210}}
// Chuyển dữ liệu thành chuỗi JSON.
const publish=(v,flag=50)=>packet(flag,[0,topic.length,...topic,0,3,...Buffer.from(JSON.stringify(v))])
function fake(feed){
 const sent=[],frames=[packet(32,[0,0]),packet(144,[0,1,1]),...feed]
 let closed=false
 return {sent,opened:Promise.resolve(),closed:Promise.resolve(),get ended(){return closed},
 writable:{getWriter:()=>({write:async x=>sent.push(x[0])})},
 readable:{getReader:()=>({read:()=>frames.length?Promise.resolve({value:frames.shift()}):new Promise(()=>{})})},
 close(){closed=true;return Promise.resolve()}}
}
const good=publish(p)
const wire=fake([publish({...p,sequence:101},51),publish({...p,source:'TEST'}),publish({...p,timestamp_utc_ms:0}),good.slice(0,5),good.slice(5)])
const m=await readCounter(wire,'unused',200)
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.equal(m.seq,100);assert.equal(wire.ended,true)
assert.deepEqual(wire.sent,[16,130,64,64,64,64])
const dead=fake([]);assert.equal(await readCounter(dead,'unused',5),null);assert.equal(dead.ended,true)
const stamp=3600000*Math.floor(now/3600000)
m.t=stamp+200
await saveTick(env,1,m,'ok')
const next={...m,t:m.t+60000,energy:{wh:9,covered_us:240000000,gaps:1,pairs:120}}
await saveTick(env,2,next,'ok')
await saveTick(env,2,next,'ok')
await saveTick(env,1,m,'ok')
await saveTick(env,3,null,'timeout')
const a=db.prepare('SELECT * FROM meter_collector').get()
assert.equal(a.samples,2);assert.equal(a.last_sample,next.t);assert.equal(a.outcome,'timeout')
const b=db.prepare('SELECT count(*) n,sum(e1-e0) wh FROM meter_hours').get()
assert.equal(b.n,1);assert.equal(b.wh,4)
console.log('OK: cron MQTT QoS1, retained, fragmented, stale, offline, repeated/late tick, SQLite and Wh deduplication')

// A short demonstration entirely within one cron invocation. No browser.
const frames=[0,6,10,30,44,46,50].map((secs,i)=>publish({...p,sequence:120+i,
 pilot_fltd:i?'1011':'1010',appliances:{...p.appliances,HAIRDRYER:i>0},
 dryer_run:i?[1,secs]:[0,0],timestamp_utc_ms:Date.now()-500+i*25}))
const seen=[]
const testStream=fake(frames)
await readCounter(testStream,'unused',150,(s,first)=>seen.push([!!s.dryRun,s.dryRun[1],first]),100)
assert.equal(seen.length,7)
assert.equal(seen.filter(x=>x[2]).length,1)
assert.deepEqual(seen[5],[true,46,false])
assert.equal(testStream.ended,true)
const normal=fake([good,...frames])
let ticks=0
await readCounter(normal,'unused',200,()=>ticks++,180)
assert.equal(ticks,1)
console.log('Demo stream + single checkpoint OK')
