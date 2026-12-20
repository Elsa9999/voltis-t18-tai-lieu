// Frontend · Giao diện web   /   Bản 19/12   /   energy.js
// Phân khoảng số liệu theo ngày, tháng, tính tiền ước tính và dự báo. Luôn phân biệt Wh đã đo với phần suy rộng cho thời gian thiếu.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
import {by,cell,time,download} from '/ui.js'
const HOUR=3600000,TZ=7*HOUR
const isoDate=t=>new Date(t+TZ).toISOString().slice(0,10)
// Lập ranh giới giờ, ngày, tháng theo múi giờ Việt Nam. Tháng có số ngày khác nhau nên không thể cố định độ dài bằng 30 ngày.
function period(mode,stamp){
 const dt=new Date(stamp+TZ),y=dt.getUTCFullYear(),m=dt.getUTCMonth(),d=dt.getUTCDate()
 let boundary,label,n
 if(mode==='day'){
  n=24;boundary=i=>Date.UTC(y,m,d,i)-TZ;label=i=>String(i).padStart(2,'0')+':00'
 }else if(mode==='month'){
  n=new Date(Date.UTC(y,m+1,0)).getUTCDate();boundary=i=>Date.UTC(y,m,i+1)-TZ;label=i=>String(i+1).padStart(2,'0')+'/'+String(m+1).padStart(2,'0')
 }else{
  n=12;boundary=i=>Date.UTC(y,i,1)-TZ;label=i=>'Tháng '+(i+1)
 }
 const bins=Array.from({length:n},(_,i)=>({start:boundary(i),end:boundary(i+1),label:label(i),seconds:0,wh:null,split:false}))
 return {bins,start:boundary(0),end:boundary(n),mode}
}
// Do not interpolate when the board reboots or no boundary is observed for >90 s.
// Ghép các khoảng có số liệu vào từng cột biểu đồ. Giữ riêng Wh và số giây có dữ liệu để phân biệt tải bằng 0 với thiếu mẫu.
function aggregate(rows,mode,stamp){
 const p=period(mode,stamp),{bins,start,end}=p
 let at=0,before=null
 // Nếu khoảng đo cắt qua ranh giới, chia theo tỷ lệ thời gian giao nhau. Đây là phép phân bổ gần đúng khi không có mẫu đúng tại ranh giới.
 const add=(from,to,wh,sec,split)=>{
  if(!(to>from&&to>start&&from<end&&sec>0&&wh>=0&&Number.isFinite(wh)&&Number.isFinite(sec)))return
  while(at<bins.length&&bins[at].end<=from)at++
  for(let i=at;i<bins.length&&bins[i].start<to;i++){
   const b=bins[i],part=(Math.min(b.end,to)-Math.max(b.start,from))/(to-from)
   if(part>0){b.wh=(b.wh??0)+wh*part;b.seconds+=sec*part;b.split||=split}
  }
 }
 for(const row of rows){
  // Chỉ nối hai giờ kề nhau trong cùng lần khởi động với độ trễ hợp lệ. Khởi động lại có thể khiến bộ đếm về 0.
  if(before&&row.boot===before.boot&&row.hour===before.hour+1&&row.t0>before.t1&&row.t0-before.t1<=90000&&row.n0>before.n1&&row.g0>=before.g1){
   add(before.t1,row.t0,row.e0-before.e1,(row.c0-before.c1)/1e6,true)
  }
  if(row.n1>row.n0)add(row.t0,row.t1,row.e1-row.e0,(row.c1-row.c0)/1e6,false)
  before=row
 }
 const valid=bins.filter(b=>b.wh!==null)
 return {...p,wh:valid.length?valid.reduce((s,b)=>s+b.wh,0):null,seconds:valid.reduce((s,b)=>s+b.seconds,0),split:valid.some(b=>b.split),size:valid.length}
}
// Chọn khoảng thời gian và tổng hợp các phần dữ liệu có ghi nhận. Chú ý các khoảng mất dữ liệu.
function duration(sec){
 if(!Number.isFinite(sec)||sec<=0)return '—'
 if(sec<59.95)return cell(sec,1)+' giây'
 const n=Math.round(sec)
 if(n<3600)return Math.floor(n/60)+' phút'+(n%60?' '+n%60+' giây':'')
 const min=Math.floor(n%3600/60)
 return cell(Math.floor(n/3600))+' giờ'+(min?' '+min+' phút':'')
}
// Tỷ lệ điểm ảnh của màn hình và kích thước CSS có thể khác nhau. Điều chỉnh mặt vẽ trước để đường công suất không nhòe.
function basePlot(canvas,max,minimum=0,unit='W'){
 const w=canvas.clientWidth,h=canvas.clientHeight
 if(!w||!h)return null
 const ratio=Math.min(2.5,window.devicePixelRatio||1)
 const cw=Math.round(w*ratio),ch=Math.round(h*ratio)
 if(canvas.width!==cw)canvas.width=cw
 if(canvas.height!==ch)canvas.height=ch
 const g=canvas.getContext('2d')
 g.setTransform(cw/w,0,0,ch/h,0,0)
 g.clearRect(0,0,w,h)
 const top=24,bottom=h-29,step0=Math.max(0.001,(max-minimum)/4)
 const base=10**Math.floor(Math.log10(step0))
 const step=[1,1.25,1.5,2,2.5,3,4,5,6,8,10].find(n=>n>=step0/base)*base
 const hi=Math.max(step,Math.ceil(max/step)*step),lo=Math.floor(minimum/step)*step
 const digits=Math.max(0,Math.min(4,-Math.floor(Math.log10(step))+2))
 const format=x=>x.toLocaleString('vi-VN',{maximumFractionDigits:digits})
 g.font='600 11px Manrope, Segoe UI, sans-serif';g.fillStyle='#546c78'
 const left=Math.max(33,g.measureText(format(hi)).width+10,g.measureText(format(lo)).width+10),right=w-6
 const y=v=>bottom-(v-lo)*(bottom-top)/(hi-lo)
 g.textAlign='left';g.fillText(unit,0,11)
 for(let n=0;n<=Math.round((hi-lo)/step);n++){
  const v=lo+step*n,a=Math.round(y(v))+.5
  g.strokeStyle=Math.abs(v)<step/1000?'#c1d0d0':'#e4eded'
  g.beginPath();g.moveTo(left,a);g.lineTo(right,a);g.stroke()
  g.fillText(format(Math.abs(v)<step/1000?0:v),0,a+4)
 }
 const xtick=(txt,x)=>{const size=g.measureText(txt).width;g.textAlign='center';g.fillStyle='#556d77';g.fillText(txt,Math.min(w-size/2,Math.max(size/2,x)),h-5)}
 return {w,h,top,bottom,left,right,y,g,xtick}
}
// Cập nhật nội dung hiển thị. Gắn thao tác vào sự kiện giao diện.
function cursor(canvas,tip){
 let series=[],chosen=-1,previous=null
 const clear=()=>{tip.hidden=true;chosen=-1;previous=null}
 // Cập nhật nội dung hiển thị.
 function reveal(i){
  const p=series[i]
  if(!p)return clear()
  chosen=i;previous=p.id
  tip.textContent=p.text;tip.hidden=false
  tip.style.left=Math.max(0,Math.min(canvas.clientWidth-tip.offsetWidth,p.x-tip.offsetWidth/2))+'px'
  tip.style.top=(p.y<50?p.y+13:p.y-44)+'px'
 }
 canvas.addEventListener('pointermove',e=>{
  if(!series.length)return
  const x=e.clientX-canvas.getBoundingClientRect().left
  let best=0
  for(let i=1;i<series.length;i++)if(Math.abs(series[i].x-x)<Math.abs(series[best].x-x))best=i
  reveal(best)
 })
 canvas.addEventListener('pointerdown',e=>{if(e.pointerType!=='mouse')canvas.dispatchEvent(new PointerEvent('pointermove',{clientX:e.clientX}))})
 canvas.addEventListener('pointerleave',e=>{if(e.pointerType!=='touch')clear()})
 canvas.addEventListener('blur',clear)
 canvas.addEventListener('keydown',e=>{
  if(e.key==='Escape')return clear()
  if(!['ArrowLeft','ArrowRight','Home','End'].includes(e.key))return
  e.preventDefault()
  const i=e.key==='Home'?0:e.key==='End'||chosen===-1?series.length-1:chosen+(e.key==='ArrowRight'?1:-1)
  reveal(Math.max(0,Math.min(series.length-1,i)))
 })
 return data=>{series=data;if(chosen>=0)reveal(series.findIndex(p=>p.id===previous))}
}
// Đồ thị công suất dùng các điểm đo trực tiếp. Khi mất kết nối, tránh nối đường qua đoạn trống như thể công suất vẫn giữ nguyên.
function powerPlot(){
 const chart=by('chart'),set=cursor(chart,by('point'))
 return (rows,now)=>{
  const span=Number(by('range').value)*1000,start=now-span
  const list=rows.filter(r=>r.t>=start&&r.t<=now)
  const vals=list.map(r=>r.values[0])
  const plot=basePlot(chart,vals.length?Math.max(0.1,...vals):100,Math.min(0,...vals))
  if(!plot)return
  const {w,g,y,left,right,xtick}=plot,steps=w<390?2:w<600?4:5
  for(let i=0;i<=steps;i++)xtick(time(start+span*i/steps).slice(0,span<=60000?8:5),left+i*(right-left)/steps)
  by('emptyChart').hidden=list.length>0
  by('minPower').textContent='Thấp nhất '+(list.length?cell(Math.min(...vals),1)+' W':'—')
  by('maxPower').textContent='Cao nhất '+(list.length?cell(Math.max(...vals),1)+' W':'—')
  chart.setAttribute('aria-label',list.length?'Công suất · '+by('minPower').textContent+' · '+by('maxPower').textContent+'. Dùng phím trái và phải để đọc từng mẫu.':'Chưa có mẫu trong khoảng hiển thị')
  const points=list.map((row,i)=>({x:left+(row.t-start)*(right-left)/span,y:y(vals[i]),text:time(row.t)+' · '+cell(vals[i],1)+' W',id:row.boot+'-'+row.seq}))
  let begin=0
  for(let i=1;i<=list.length;i++){
   const m=list[i],p=list[i-1]
   if(m&&m.t>p.t&&m.t-p.t<=15000&&m.boot===p.boot&&m.segment===p.segment)continue
   const block=points.slice(begin,i)
   if(block.length>1){
    const gradient=g.createLinearGradient(0,plot.top,0,plot.bottom)
    gradient.addColorStop(0,'rgba(4,166,131,.24)');gradient.addColorStop(1,'rgba(8,165,130,.01)')
    g.beginPath();g.moveTo(block[0].x,block[0].y)
    for(const q of block.slice(1))g.lineTo(q.x,q.y)
    g.lineWidth=2.3;g.lineJoin='round';g.strokeStyle='#00826f';g.stroke()
    g.lineTo(block.at(-1).x,y(0));g.lineTo(block[0].x,y(0));g.closePath();g.fillStyle=gradient;g.fill()
   }
   for(const q of block){
    g.beginPath();g.arc(q.x,q.y,q===points.at(-1)?3.9:points.length>100?1.2:2.6,0,Math.PI*2);g.fillStyle='#00826f';g.fill()
   }
   begin=i
  }
  set(points)
 }
}
// 2892/QĐ-BCT, appendix, section 4. Wh in, VND before VAT out.
// Use separate calls for measured periods, projections and scenarios.
const evn=[{end:100,price:1901},{end:200,price:2289},{end:400,price:2894},{end:700,price:3456},{end:Infinity,price:3844}]
// Tính chi phí trên điện năng của nhánh đang đo. Giá cố định nhân trực tiếp theo kWh, giá bậc thang chỉ tính phần rơi vào từng bậc.
function estimate(bins,mode,tariff,price,priorWh=0){
 const volume=evn.map(()=>0)
 const flat=tariff==='flat'
 let at=priorWh,total=null
 const costs=bins.map(({wh})=>{
  if(mode==='year')at=0
  if(!Number.isFinite(wh)||wh<0||flat&&!(price>0))return null
  let cost=0
  if(flat)cost=wh*price/1000
  else{
   let low=0
   for(const [j,t] of evn.entries()){
    // Số đo lưu theo Wh còn ngưỡng tính bằng kWh. Đổi đơn vị trước khi cắt phần thuộc từng bậc để tránh sai hệ số 1.000.
    const high=t.end*1000
    const part=Math.max(0,Math.min(at+wh,high)-Math.max(low,at))
    volume[j]+=part
    cost+=part*t.price/1000
    low=high
   }
  }
  at+=wh
  total=(total??0)+cost
  return cost
 })
 return {total,costs,volume}
}
// Khi xem một ngày, cộng điện năng đã ghi trước đó trong tháng để đặt đúng bậc xuất phát. Không khởi động lại bậc giá mỗi ngày.
function withPrior(rows,mode,stamp,limited=false){
 const chosen=aggregate(rows,mode,stamp)
 const prefix=mode==='day'?aggregate(rows,'month',stamp).bins.filter(b=>b.end<=chosen.start):[]
 return {...chosen,priorWh:prefix.reduce((s,b)=>s+(b.wh??0),0),limited}
}
const kwh=w=>w>0&&w<0.001?'< 0,000001':(w/1000).toLocaleString('vi-VN',{maximumFractionDigits:6})
const money=v=>v==null?'—':v>0&&v<1?'< 1 đ':cell(v)+' đ'

// Calendar days in UTC+7. Use only completed, well-covered days. The partial
// days and unobserved hours stay separate from measured usage and from CSV.
const DAY=24*HOUR
// Dự báo cuối tháng dùng các ngày đã khép lại. Bỏ hôm nay vì một ngày mới qua vài giờ không đại diện cho cả ngày.
function projection(rows,now,limited=false){
 const month=aggregate(rows,'month',now),today=period('day',now).start
 const elapsed=(now-month.start)/1000,days=month.bins.length
 const base={days,end:month.end,start:month.start,actual:month.wh,seconds:month.seconds,elapsed,limited}
 if(limited||month.seconds>elapsed+120)return {...base,limited:true,history:[]}
 const history=[]
 // Tìm tối đa 7 ngày trong 14 ngày gần nhất. Chỉ nhận ngày đủ ít nhất 95% thời gian để không suy rộng từ một đoạn quá ngắn.
 for(let i=1;i<=14&&history.length<7;i++){
  const d=aggregate(rows,'day',today-i*DAY)
  if(d.seconds>=86400*.95&&d.seconds<=86520&&d.wh!==null)
   history.push({date:d.start,wh:86400*d.wh/d.seconds})
 }
 const missing=Math.max(0,elapsed-month.seconds),remaining=(month.end-now)/1000
 // Công suất trung bình chỉ tính khi đủ 300 giây quan sát. Cần ít nhất 3 ngày và ngày gần nhất không quá cũ mới dự báo.
 const watts=month.seconds>=300&&month.wh!==null?month.wh*3600/month.seconds:null
 const view={...base,history,watts,missing,remaining}
 if(history.length<3||today-history[0].date>3*DAY)return view
 // Tách năng lượng đã đo, ước lượng phần trống đã qua và phần còn lại đến cuối tháng. Tổng là ước tính của nhánh bốn tải.
 const daily=history.reduce((sum,d)=>sum+d.wh,0)/history.length
 const inferred=daily*missing/86400,future=daily*remaining/86400
 const total=(month.wh??0)+inferred+future
 return {...view,daily,inferred,future,total}
}
// Tình huống giả định do người dùng nhập được tính riêng, không ghi vào chuỗi đo thật.
function simulate(watts,hours,days){
 if(![watts,hours,days].every(Number.isFinite)||watts<0||hours<=0||hours>24||days<28||days>31)return null
 return watts*hours*days
}
const displayWh=n=>!Number.isFinite(n)?'—':n===0?'0 kWh':n<0.005?'< 0,01 Wh':n<1000?cell(n,2)+' Wh':cell(n/1000,3)+' kWh'
function paintOutlook(view,tariff,price){
 const cost=wh=>estimate([{wh}],'month',tariff,price).total
 const moneyFor=wh=>tariff==='flat'&&!(price>0)?'Chưa đặt giá':money(cost(wh))
 const x=by('outlook')
 x.hidden=!view
 if(!view)return
 const {days,history,total,actual,daily,limited,watts,seconds}=view
 const count=history.length,ready=Number.isFinite(total)
 const close=isoDate(view.end-1).slice(5).split('-').reverse().join('/')
 by('outlookTitle').textContent='Ước tính đến '+close
 by('outlookState').textContent=limited?'Dữ liệu chưa đầy đủ':ready?'Theo '+count+' ngày đã đo':count<3?count+'/3 ngày đủ mẫu':'Chờ dữ liệu mới'
 by('projectionResults').hidden=!ready
 by('projectionWait').hidden=ready
 by('projectionWait').textContent=limited?'Tạm ẩn ước tính vì dữ liệu truy vấn chưa đầy đủ.':count<3?
  'Dự báo sẽ hiện khi có 3 ngày đã kết thúc, mỗi ngày đo được ít nhất 22 giờ 48 phút.':
  'Chưa có ngày đủ mẫu trong 3 ngày gần nhất. Kiểm tra trạng thái đo và kết nối của tủ.'
 by('monthBase').textContent=limited?'':actual===null?'Chưa có khoảng đo hợp lệ trong tháng này.':
   'Tháng này tủ đã ghi nhận '+displayWh(actual)+' trong '+duration(seconds)+'.'
 by('forecastRate').textContent=tariff==='evn'?'Nhánh bốn tải · EVN 5 bậc, chưa gồm VAT':
   'Nhánh bốn tải · '+(price>0?cell(price,2)+' đ/kWh':'Chưa đặt đơn giá cố định')
 if(ready){
  by('forecastWh').textContent=displayWh(total)
  by('forecastVnd').textContent=moneyFor(total)
  by('forecastDaily').textContent=displayWh(daily)
  by('forecastMissing').textContent=displayWh(view.inferred)
  by('forecastFuture').textContent=displayWh(view.future)
  by('forecastUsed').textContent=displayWh(actual)
  by('forecastBar').hidden=total<=0
  for(const [id,v] of [['barUsed',actual??0],['barMissing',view.inferred],['barFuture',view.future]]){
   by(id).style.width=(total>0?100*v/total:0)+'%'
  }
 }
 by('scenario').hidden=!Number.isFinite(watts)
 by('needPower').hidden=limited||Number.isFinite(watts)
 if(!Number.isFinite(watts))return
 const value=by('hoursPerDay').value.trim().replace(',','.')
 const hours=/^\d{1,2}(?:\.\d{1,2})?$/.test(value)?Number(value):NaN
 const example=simulate(watts,hours,days)
 by('scenarioBase').textContent='Công suất trung bình khi đo là '+cell(watts,1)+' W. Thử giữ mức này mỗi ngày trong '+days+' ngày của tháng và tắt tải ngoài số giờ đã chọn.'
 by('scenarioOutput').textContent=example===null?'Nhập số giờ lớn hơn 0 và không quá 24.':displayWh(example)+'  ·  '+moneyFor(example)
}
// Hiển thị tình trạng bộ ghi để giải thích vì sao có thể thấy tải đang bật nhưng lịch sử tháng vẫn thiếu.
function paintCollector(c,now){
 const el=by('collectorStatus')
 const ok=c&&c.outcome==='ok'&&now-c.tick<180000&&c.last_sample>now-180000
 const stamp=c?.last_sample?isoDate(c.last_sample).slice(5).split('-').reverse().join('/')+' lúc '+time(c.last_sample):''
 el.dataset.ok=ok?'yes':'no'
 el.textContent=ok?'Lưu tự động · '+time(c.last_sample):!c?'Chờ lượt ghi tự động đầu tiên':
   (now-c.tick>=180000?'Chưa có cập nhật từ máy chủ':c.outcome==='unavailable'?'Chưa kết nối được MQTT':'Chưa nhận được số đo mới')+(stamp?' · Lần ghi gần nhất '+stamp:'')
}
// Truy cập dữ liệu lưu ở trình duyệt. Cập nhật nội dung hiển thị.
function energyUI(request,getPrice){
 let outlook=null
 const bars=by('bars'),setTips=cursor(bars,by('bin'))
 let mode='day',stamp=Date.now(),data=null,busy=0,recent=0
 const min=Date.UTC(2026,0,1)-TZ
 const now=()=>Date.now()
 const active=()=>document.body.dataset.route==='dien-nang'
 const dateLabel=()=>isoDate(stamp).slice(0,mode==='day'?10:mode==='month'?7:4)
 const choice=by('tariffChoice'),key='voltis.energy.tariff.v1'
 let selected=null
 try{selected=localStorage.getItem(key)}catch{}
 // Lưu cách xem giá trên trình duyệt. Giá tính theo mô hình không thay thế hóa đơn điện lực của toàn bộ nhà.
 const tariff=()=>['evn','flat'].includes(selected)?selected:(getPrice()>0?'flat':'evn')
 choice.onchange=()=>{
  selected=choice.value
  try{localStorage.setItem(key,selected)}catch{}
  paint()
 }
 by('hoursPerDay').addEventListener('input',()=>paintOutlook(outlook,tariff(),getPrice()))
 const bill=()=>estimate(data?.bins||[],mode,tariff(),getPrice(),data?.priorWh??0)
 // Trình bày tiền điện ước tính cho nhánh đo. Đơn giá và lượng điện dùng quyết định kết quả.
 function showCost(valid){
  const type=tariff(),flat=type==='flat',r=bill()
  choice.value=type
  const blocked=data?.limited===true
  by('periodCost').textContent=valid&&!blocked?money(r.total):'—'
  by('priceText').textContent=blocked?'Thiếu dữ liệu truy vấn':flat?(getPrice()?cell(getPrice(),2)+' đ/kWh':'Chưa đặt đơn giá'):'EVN 5 bậc · Chưa gồm VAT'
  by('tariffDetail').hidden=flat
  by('tariffNote').textContent=flat?(getPrice()?'Nhân kWh đã ghi nhận với giá do quản trị viên đặt.':'Quản trị viên có thể đặt giá ở mục Cài đặt.'):mode==='day'?
   'Tính tiếp từ '+kwh(data?.priorWh??0)+' kWh đã ghi nhận từ đầu tháng đến trước ngày chọn.':
   mode==='year'?'Mỗi tháng tính lại từ bậc 1. Bảng bên dưới cộng theo từng bậc của các tháng.':'Tính lũy tiến từ ngày đầu tháng dương lịch theo giờ Việt Nam.'
  if(!flat){
   const list=by('tariffRows')
   list.replaceChildren()
   for(const [j,t] of evn.entries()){
    const row=document.createElement('tr')
    const range=['0–100','101–200','201–400','401–700','Trên 700'][j]
    const active=valid&&!blocked&&r.volume[j]>0
    if(active)row.className='in-use'
    for(const value of [range,cell(t.price),valid&&!blocked?kwh(r.volume[j]):'—',valid&&!blocked?money(r.volume[j]*t.price/1000):'—']){
     const td=document.createElement('td');td.textContent=value;row.append(td)
    }
    list.append(row)
   }
  }
  return r
 }
 for(let y=2026;y<=+isoDate(now()).slice(0,4);y++)by('energyYear').add(new Option(y,y))
 // Dùng chung dữ liệu cho biểu đồ và bảng bên dưới để hai nơi không làm tròn hoặc cộng kỳ theo hai cách khác nhau.
 function paint(){
  if(!active())return
  const valid=data?.size>0
  by('periodWh').textContent=valid?(data.wh>=1000?cell(data.wh/1000,3)+' kWh':cell(data.wh,3)+' Wh'):'—'
  by('periodKwh').textContent=valid?(data.wh>=1000?cell(data.wh,2)+' Wh':cell(data.wh/1000,6)+' kWh'):'Chưa có khoảng đo hợp lệ'
  by('periodTime').textContent=valid?duration(data.seconds):'—'
  by('periodPart').textContent=valid?data.size+'/'+data.bins.length+' '+({day:'khung giờ',month:'ngày',year:'tháng'})[mode]+' có dữ liệu':'Chỉ cộng khoảng đủ mẫu'
  const result=showCost(valid)
  paintOutlook(outlook,tariff(),getPrice())
  by('energyCSV').disabled=!valid
  by('periodName').textContent=({day:'Theo giờ',month:'Theo ngày',year:'Theo tháng'})[mode]+' · '+dateLabel().split('-').reverse().join('/')
  by('periodRows').replaceChildren()
  const bins=data?.bins||[],peak=Math.max(0.001,...bins.map(b=>b.wh||0))
  const divisor=peak>=1000?1000:1
  const plot=basePlot(bars,valid?peak/divisor:5,0,divisor===1?'Wh':'kWh')
  if(!plot)return
  const {g,w,left,right,y,bottom,xtick}=plot,step=(right-left)/Math.max(1,bins.length),size=step*.68
  const tips=[],ticks=Math.ceil(bins.length/(w>680?13:w>430?9:6))
  for(const [i,b]of bins.entries()){
   const x=left+(i+.5)*step,v=b.wh
   if(i%ticks===0)xtick(mode==='year'?String(i+1):b.label.slice(0,2)+(mode==='day'?'h':''),x)
   const ordinate=v===null?bottom:y(v/divisor)
   if(v!==null){
    g.fillStyle='#00836e';g.beginPath()
    const h=Math.max(2,bottom-ordinate),r=Math.min(5,h*.45,size*.45)
    g.roundRect(x-size/2,bottom-h,size,h,[r,r,0,0]);g.fill()
   }
   tips.push({x,y:ordinate,id:b.start,text:b.label+' · '+(v===null?'Thiếu dữ liệu':cell(v,3)+' Wh')})
   const tr=document.createElement('tr')
   for(const txt of [b.label,v===null?'—':cell(v,3),duration(b.seconds),data.limited?'—':money(result.costs[i])]){
    const td=document.createElement('td');td.textContent=txt;tr.append(td)
   }
   by('periodRows').append(tr)
  }
  setTips(tips)
 }
 // Khi đổi kỳ, lấy lại dữ liệu cho khoảng đang chọn. Phản hồi cũ không nên ghi đè màn hình của kỳ mới.
 async function refresh(clear=false){
  if(!active())return
  const ticket=++busy,{start,end}=period(mode,stamp)
  if(clear){data=null;outlook=null;paint();by('emptyPeriod').hidden=false;by('emptyPeriod').textContent='Đang đọc bộ đếm…';by('periodNotice').textContent=''}
  by('refreshPeriod').disabled=true
  try{
   const today=period('day',now()).start
   const live=mode!=='year'&&start<=now()&&end>now()
   let from=mode==='day'?period('month',stamp).start:start
   if(live)from=Math.max(min,Math.min(from,today-14*DAY))
   const res=await request('/api/energy?from='+from+'&to='+end)
   if(ticket!==busy)return
   data=withPrior(res.rows,mode,stamp,res.limited);recent=now()
   const serverNow=res.now||recent
   outlook=live?projection(res.rows,serverNow,res.limited):null
   paintCollector(res.collector,serverNow)
   by('emptyPeriod').hidden=!!data.size
   by('emptyPeriod').textContent='Chưa đủ hai mốc đo trong kỳ này.'
   by('periodNotice').textContent=(res.limited?'Đã đạt giới hạn truy vấn. Chọn kỳ ngắn hơn. ':'')+(data.split?'Có chia phần điện năng tại ranh giới giờ. ':'')+'Cập nhật '+time(recent)+'. Khoảng thiếu số liệu được để trống.'
  }catch{
   if(ticket!==busy)return
   by('collectorStatus').textContent='Chưa cập nhật được trạng thái lưu tự động'
   by('collectorStatus').dataset.ok='no'
   by('emptyPeriod').hidden=!!data?.size
   by('emptyPeriod').textContent='Chưa đọc được dữ liệu. Bấm Tải lại.'
   by('periodNotice').textContent=data?'Chưa cập nhật được. Đang giữ dữ liệu lúc '+time(recent)+'.':'Kiểm tra kết nối mạng.'
  }finally{if(ticket===busy){by('refreshPeriod').disabled=false;paint()}}
 }
 function change(next,sel=mode){
  if(!Number.isFinite(next))next=now()
  mode=sel;stamp=Math.min(now(),Math.max(min,next))
  const {start,end}=period(mode,stamp)
  const inputs=['energyDay','energyMonth','energyYear']
  by('timePick').hidden=mode==='year'
  by('dateText').textContent=dateLabel().split('-').reverse().join('/')
  ;['day','month','year'].forEach((unit,i)=>{
   const el=by(inputs[i]);el.hidden=unit!==mode
   by('period').children[i].setAttribute('aria-pressed',unit===mode)
   if(unit===mode){
    const n=el.type==='date'?10:dateLabel().length
    el.max=isoDate(now()).slice(0,n)
    el.min='2026-01-01'.slice(0,n);el.value=isoDate(stamp).slice(0,n)
   }
  })
  by('goBack').disabled=start<=min;by('goNext').disabled=end>now()
  refresh(true)
 }
 by('period').querySelectorAll('button').forEach(b=>b.onclick=()=>change(stamp,b.dataset.period))
 if(by('energyMonth').type!=='month')by('energyMonth').type='date'
 for(const el of [by('energyDay'),by('energyMonth')]){
  el.addEventListener('click',()=>{try{el.showPicker?.()}catch{}})
 }
 for(const [id,suffix] of [['energyDay',''],['energyMonth',by('energyMonth').type==='date'?'':'-01'],['energyYear','-01-01']]){
  by(id).onchange=e=>change(Date.parse(e.target.value+suffix+'T00:00:00+07:00'))
 }
 by('goBack').onclick=()=>change(period(mode,stamp).start-1)
 by('goNext').onclick=()=>change(period(mode,stamp).end)
 by('today').onclick=()=>change(now())
 by('refreshPeriod').onclick=()=>refresh()
 by('energyCSV').onclick=()=>{
  if(!data?.size)return
  const r=bill(),flat=tariff()==='flat'
  const rows=data.bins.map((b,i)=>[new Date(b.start).toISOString(),new Date(b.end).toISOString(),b.wh?.toFixed(6)??'',b.wh===null?'':b.seconds.toFixed(3),b.split?1:0,flat?getPrice()??'':'',data.limited?'':r.costs[i]?.toFixed(6)??'',flat?'flat':'EVN_2892_2026_pre_VAT',flat?'':data.priorWh.toFixed(6),data.limited?1:0].join(','))
  download(['from_utc,to_utc,Wh,covered_s,boundary_split,price_VND_per_kWh,estimated_VND,tariff,prior_period_Wh,query_limited',...rows].join('\r\n'),'VOLTIS-dien-nang-'+dateLabel()+'.csv')
 }
 return {open:()=>change(stamp),paint,refresh:()=>{
  if(!active()||by('refreshPeriod').disabled||now()-recent<=25000)return
  if(outlook&&period(mode,stamp).end<=now())change(now())
  else if(period(mode,stamp).end>now()||now()-recent>60000)refresh()
 }}
}
export {projection,simulate,aggregate,period,duration,powerPlot,energyUI,estimate,withPrior}
