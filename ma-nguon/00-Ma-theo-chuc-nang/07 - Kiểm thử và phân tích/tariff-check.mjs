// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   tariff-check.mjs
// Thử giá cố định và các mốc bậc. Cần kiểm tra riêng trường hợp vượt ranh giới vì chỉ phần điện năng vượt mới chịu giá tiếp theo.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
const s=readFileSync('ui/energy.js','utf8').replace(/import [^\n]+/,'')
const {estimate,withPrior,period}=await import('data:text/javascript;base64,'+Buffer.from(s).toString('base64'))
const cost=(values,mode='month',prior=0)=>estimate(values.map(k=>({wh:k==null?null:k*1000})),mode,'evn',null,prior*1000)
for (const [k,v] of [[0,0],[1,1901],[100,190100],[101,192389],[200,419000],[201,421894],[400,997800],[401,1001256],[700,2034600],[701,2038444]]){
 assert.equal(cost([k]).total,v)
 assert.equal(cost([k/2,null,k/2]).total,v)
}
// So toàn bộ cấu trúc để phát hiện trường bị thiếu ngay cả khi một giá trị đơn lẻ vẫn đúng.
assert.deepEqual(cost([200,100,401]).volume,[100000,100000,200000,300000,1000])
assert.equal(cost([null]).total,null)
assert.equal(cost([100,100],'year').total,380200)
assert.equal(cost([2],'day',99).total,4190)
assert.equal(cost([0.5],'day',700).total,1922)
assert.equal(estimate([{wh:1200}],'day','flat',3500,100000).total,4200)
assert.equal(estimate([{wh:1200}],'day','flat',null,100000).total,null)
const date=Date.parse('2026-12-18T03:00:00+07:00')
const hour=3600000,{start}=period('day',date)
const sample=(t,wh)=>({hour:t/hour,t0:t,t1:t+10000,boot:'a',e0:0,e1:wh,n0:0,n1:2,c0:0,c1:10000000,g0:0,g1:0})
const rows=[sample(start-800*hour,4000),sample(start-96*hour,99000),sample(start,2000),sample(start+24*hour,20000)]
const day=withPrior(rows,'day',date)
assert.equal(day.priorWh,99000);assert.equal(day.wh,2000)
assert.equal(estimate(day.bins,'day','evn',null,day.priorWh).total,4190)
console.log('Tariff boundaries, carry-over, partial kWh, year reset, flat price and missing data OK')
