// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   projection-check.mjs
// Thử ngày thiếu dữ liệu, khoảng đã qua và thời gian còn lại. Phải ẩn dự báo nếu số ngày đủ điều kiện quá ít.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
const mod=readFileSync('ui/energy.js','utf8').replace(/import [^\n]+/,'const cell=(x,n)=>x.toFixed(n)')
const {projection,simulate,estimate,period}=await import('data:text/javascript;base64,'+Buffer.from(mod).toString('base64'))
const h=3600000,day=24*h,start=Date.UTC(2028,1,1)-7*h
const close=(a,b)=>assert(Math.abs(a-b)<1e-5,[a,b].join(' != '))
function rows(at,count,power=100,sec=3600){
 return Array.from({length:count},(_,i)=>{
  const t0=at+i*h
  return {boot:'b',hour:t0/h,t0,t1:t0+sec*1000,e0:0,e1:power*sec/3600,c0:0,c1:sec*1e6,n0:0,n1:40,g0:0,g1:0}
 })
}
const ref=rows(start-3*day,72)
const now=start+12*h
let p=projection(ref.concat(rows(start,12,200)),now)
// Kiểm tra kết quả của tình huống vừa tạo trước khi chuyển sang trường hợp tiếp theo. Tham số đầu là giá trị thực thu được.
assert.equal(p.days,29)
close(p.actual,2400);close(p.daily,2400);close(p.inferred,0);close(p.total,70800)
close(estimate([{wh:p.total}],'month','evn').total,70.8*1901)
close(estimate([{wh:p.total}],'month','flat',3200).total,70.8*3200)
assert.equal(estimate([{wh:p.total}],'month','flat',null).total,null)
p=projection(ref.concat(rows(start,6,200)),now)
close(p.missing,21600);close(p.inferred,600);close(p.watts,200)
close(p.total,1200+600+28.5*2400)
assert.equal(projection(rows(start,71),start+71*h).total,undefined)
assert.equal(projection(rows(start,72,100,3400),start+3*day).total,undefined)
close(projection(rows(start,72,100,3420),start+3*day).total,29*2400)
assert.equal(projection(ref,now,true).total,undefined)
assert.equal(projection(ref,now+4*day).total,undefined)
assert.equal(projection([],now).actual,null)
assert.equal(projection(rows(start,1,20,299),now).watts,null)
assert.equal(projection(rows(start,1,20,300),now).watts,20)
assert.equal(projection(rows(start,72,0),start+3*day).total,0)
assert.equal(projection(rows(start,240),start+10*day).history.length,7)
assert.equal(simulate(0,24,30),0)
for(const v of [0,-1,24.1,NaN,null,Infinity])assert.equal(simulate(30,v,30),null)
close(simulate(200,1.5,31),9300)
const t=projection(rows(start,72,300),start+3*day)
close(estimate([{wh:t.total}],'month','evn').total,190100+228900+8.8*2894)
console.log('OK: 3-day gate, 95%, 7 of 14, stale, cross-month, leap day, missing vs zero, tariff reuse, usage scenario')
