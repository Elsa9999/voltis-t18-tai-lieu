// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   gate-check.mjs
// Kiểm tra cổng nhận bản tin bằng dữ liệu giả lập. Gói lỗi, cũ hoặc không khớp phiên không được biến thành số đo mới.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
// Offline fixtures only. Never publish these messages.
import assert from 'node:assert/strict'
import {gate} from './mqtt.mjs'
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
// Mốc nhận diện cấu hình đang kiểm tra. Dữ liệu dựng trong tệp chỉ dành cho mô phỏng ngoại tuyến.
const profile='59c09bb9d4640320bcd758e340d9b0827c317d045ed2e17f547fbcf8eb76c598'
const digest=createHash('sha256').update(readFileSync(new URL('../LOCK-T18.json',import.meta.url))).digest('hex')
// Tạo chủ đề thử cùng cấu trúc với bản tin đo để kiểm tra điều kiện nhận gói.
const base='nilm/v1/demo-meter/', topic=base+'telemetry'
const now=Date.now(), common={device_id:'demo-meter',boot_id:'a123456789012345',firmware:'voltis-t18-live-s3',model_sha256:digest,profile_sha256:profile}
// Phân biệt gói báo trực tuyến với gói số đo. Gói trạng thái không cấp dữ liệu công suất mới.
const status={...common,schema:'nilm-status-v1',online:true}
// Tạo trường hợp đầu vào cơ sở trước khi thay từng điều kiện để kiểm tra bộ lọc.
const p={...common,schema:'nilm-direct-v1',source:'LIVE',clock:'SNTP',timestamp_utc_ms:now,sequence:1,
 quality:{valid:true,captured:4000,valid_slots:4000,skipped:0,warmup_errors:0,clipped:0},
 electrical:{P_W:17,U_V:223,I_A:0.15,PF:0.51,Hz:50},timing:{start_monotonic_us:0,end_monotonic_us:2000000,sent_monotonic_us:3300000,inference_ms:1210}}
const r3=createHash('sha256').update(readFileSync(new URL('../live-r3-pzem/profile.json',import.meta.url))).digest('hex')
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.equal(gate()(base+'status',{...status,firmware:'voltis-v4-s3-v1',model_sha256:'e46881ac8d85e187cf48deb23d40b246b81c2ac1e0b3455575f41998d577092b',profile_sha256:r3},now).kind,'mismatch')
let n=0
for(let f=0;f<=2;f++)for(let l=0;l<=1;l++)for(let t=0;t<=1;t++)for(let d=0;d<=6;d++){
 const g=gate()
 assert.equal(g(base+'status',status,now).version,'T18')
 const fltd=''+f+l+t+d, appliances={FAN:!!f,LAMP:!!l,LAPTOP:!!t,HAIRDRYER:!!d},v={...p,appliances,pilot_fltd:fltd}
 assert.equal(g(topic,{...v,model_sha256:'0'.repeat(64)},now).kind,'mismatch')
 assert.equal(g(topic,{...v,profile_sha256:'0'.repeat(64)},now).kind,'mismatch')
 assert.equal(g(topic,{...v,timestamp_utc_ms:now-16000},now).kind,'stale')
 assert.equal(g(topic,{...v,quality:{...p.quality,valid_slots:3999}},now).kind,'invalid')
 assert.equal(g(topic,{...v,appliances:{...appliances,FAN:!f}},now),undefined)
 assert.equal(g(topic,{...v,source:'TEST'},now),undefined)
 const g3=gate()
 assert.equal(g3(base+'status',{...status,profile_sha256:r3},now).version,'T18')
 const z3=g3(topic,{...v,profile_sha256:r3},now)
 assert.equal(z3.kind,'sample')
 assert.equal(z3.levels,fltd)
 const z=g(topic,v,now)
 assert.equal(z.kind,'sample')
 assert.equal(z.version,'T18')
 assert.deepEqual(z.loads,Object.values(appliances))
 assert.equal(z.levels,fltd)
 assert.equal(z.values[4],null)
 assert.equal(gate()(topic,{...v,pilot_fltd:Number(fltd)},now),undefined)
 assert.equal(gate()(topic,{...v,pilot_fltd:null},now).levels,null)
 assert.equal(gate()(topic,{...v,pilot_fltd:null,appliances:{FAN:null,LAMP:null,LAPTOP:null,HAIRDRYER:null},electrical:{...p.electrical,Hz:0}},now).values[4],null)
 assert.equal(g(topic,v,now),undefined)
 ++n
}
for(const [firmware,model_sha256,version] of [['voltis-v4-s3-v1','e46881ac8d85e187cf48deb23d40b246b81c2ac1e0b3455575f41998d577092b','V4'],['voltis-focus-s3-v1','13cc955791e91b4ff33b468590b8c559fe2be012a21806e8bfe801d45d49b46a','Focus']]){
 assert.equal(gate()(base+'status',{...status,firmware,model_sha256},now).version,version)
}
console.log(JSON.stringify({offline:true,t18:n,legacy:2,negativeChecksPerClass:7,additionalLevelAndQuantityAssertionsPerClass:5}))
