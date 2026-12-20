// Frontend · Giao diện web   /   Bản 19/12   /   panel.js
// Nhận dữ liệu trực tiếp từ /stream, vẽ phụ tải, biểu đồ, trạng thái mạng và cảnh báo. Việc tính mã tải được thực hiện trước khi mẫu tới đây.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
import {by,cell,time,icon,download,label} from '/ui.js'
import {loads,codes,photos,options} from '/library.js'
import {energyUI,powerPlot,duration} from '/energy.js'
const names={'giam-sat':'Giám sát','dien-nang':'Điện năng','phu-tai':'Phụ tải','canh-bao':'Cảnh báo'}
const signalText={waiting:'Đang kết nối dịch vụ giám sát.',broker:'Đã kết nối MQTT. Chờ số đo từ tủ.',status:'Tủ đã nối mạng. Đang chờ số đo đầu tiên.',offline:'Tủ đo đã ngắt kết nối.',auth:'MQTT chưa xác thực được tài khoản đọc.',permission:'Tài khoản MQTT chưa được phép nhận bản tin.',invalid:'Bản tin đo chưa đạt điều kiện kiểm tra.',stale:'Thời gian bản tin không hợp lệ. Kiểm tra đồng hồ của tủ.',mismatch:'Phiên bản thiết bị chưa tương thích.',unavailable:'Mất kết nối MQTT. Trang sẽ tự nối lại.',silent:'Chưa có số đo trong 30 giây. Kiểm tra Wi-Fi và xem tủ có tạm dừng đo không.',old:'Đã quá 15 giây chưa có mẫu mới. Kiểm tra kết nối và trạng thái đo trên tủ.',ok:'Nhận lại được số đo hợp lệ.'}
// Phần giao diện chạy trong trình duyệt. Đọc mã màn hình từ URL và chỉ ghi lại nội dung đã thay đổi để các số đo cập nhật không làm nháy cả trang.
const nav=()=>document.body.dataset.route
const put=(id,text)=>{const node=by(id);if(node.textContent!==text)node.textContent=text}
const closed={waiting:'Chờ kết nối',broker:'Chờ số đo',status:'Chờ số đo',offline:'Mất kết nối',auth:'Lỗi xác thực',permission:'Thiếu quyền',invalid:'Lỗi đo',stale:'Sai thời gian',mismatch:'Khác phiên bản',unavailable:'Đang nối lại',silent:'Không có mẫu',old:'Mẫu đã cũ'}
let ws,retry,stop=false,connected=false,preview=false,signal='waiting',segment=0,last=null,delay=2500
let cfg=null,adminPanel,records=[],recordTime=0,recordError=false,refreshLog,storing=true
const rows=[]
// Dữ liệu xem trước giúp trình diễn khi chưa có tủ. Nhãn mô phỏng đi cùng dữ liệu để người xem không nhầm với số đo trực tiếp.
const simulated=(()=>{
 const values=[0,0,42,44,44,45,46,56,57,57,58,58,112,111,110,109,110,569,572,573,569,571,574,573,573,119,118,117,116,118,117,117,118]
 const end=Date.UTC(2026,11,16,3,5)
 return values.map((p,i)=>{
  const u=229+Math.sin(i),pf=p>200?.96:.82
  const levels=i<2?'0000':i<7?'1000':i<12?'1100':i<17?'1110':i<25?'1113':'2110'
  return {values:[p,u,p? p/u/pf:0,p?pf:null,null],loads:[...levels].map(x=>x!=='0'),levels,t:end-(values.length-1-i)*8500,seq:i+1,boot:'illustration',version:'Mô phỏng'}
 })
})()
// Gom xử lý HTTP tại một chỗ. Nếu phiên đã hết hạn thì giao diện phải yêu cầu đăng nhập lại thay vì tiếp tục trình bày dữ liệu cũ.
async function request(url,options){
 const response=await fetch(url,{cache:'no-store',...options})
 if(response.status===401){expire();throw Error('expired')}
 if(!response.ok)throw Object.assign(new Error('unavailable'),{status:response.status})
 return response.json()
}
const energy=energyUI(request,()=>cfg?.price)
const draw=powerPlot()
// Kiểm tra tuổi mẫu trước khi vẽ. WebSocket còn mở chỉ cho biết kênh truyền tồn tại, chưa chứng minh có số đo mới.
function fresh(){
 if(!connected||!last)return null
 const age=Math.max(0,last.receivedAt-last.t)+Math.max(performance.now()-last.arrival,Date.now()-last.clock)
 return age<=15000?last:null
}
const state=()=>fresh()?'ok':last?'old':signal
function updateConfig(c){
 if(!c||c.rev<(cfg?.rev||0))return
 cfg=c;adminPanel?.(cfg);energy.paint();render()
}
const apparent=m=>m&&Number.isFinite(m.values[1]*m.values[2])?m.values[1]*m.values[2]:null
const mini=[],big=[]
for(const [i,name] of loads.entries()){
 const html=`<img src="/${photos[i]}.webp" width="104" height="104" alt=""><b>${name}</b><span class="status-pill">Chưa rõ</span>`
 const a=document.createElement('div'),b=document.createElement('article')
 a.innerHTML=html;b.innerHTML=html+'<p class="fine"></p>'
 b.className='paper';mini.push(a);big.push(b)
 by('miniLoads').append(a);by('largeLoads').append(b)
}
// Cùng một kết quả T18 được vẽ ở cả thẻ nhỏ và trang phụ tải. Giữ chung thứ tự quạt, đèn, sạc và sấy để nhãn không bị đảo.
function paintLoads(m,large=false){
 const group=large?big:mini
 group.forEach((node,i)=>{
  const val=m?.loads[i],tag=node.querySelector('.status-pill')
  tag.dataset.state=val==null?'unknown':val?'on':'off';tag.textContent=label(m,i)
  if(large){
   const pos=m?.levels?.[i]
   node.querySelector('p').textContent=pos==null?'Chưa có mã '+codes[i]:codes[i]+' = '+pos+' · '+options[i][Number(pos)]
  }
 })
 if(large){
  const code=m?.levels||'----'
  if(by('loadCode').dataset.code!==code){
   by('loadCode').dataset.code=code
   by('loadCode').innerHTML=[...code].map((n,i)=>`<div><span>${codes[i]}</span><strong>${n==='-'?'—':n}</strong></div>`).join('')
  }
  put('loadStamp',m?'Đo lúc '+time(m.t)+' · Mẫu '+m.seq+' · '+m.version:signalText[state()])
 }
}
let prevChart=''
// Công suất W là giá trị của cửa sổ đo. Điện năng Wh lấy từ bộ đếm của bo. Nhân W với thời gian mở tab sẽ bỏ sót khoảng người dùng đóng trình duyệt.
function live(force=false){
 const list=preview?simulated:rows,m=preview?list.at(-1):fresh()
 const msg=preview?'Đang xem số liệu mô phỏng':m?'Mẫu '+m.seq+' · Đang nhận dữ liệu':signalText[state()]
 put('msg',msg);put('model',preview?'Minh họa':m?.version||'T18')
 by('msg').className=preview?'sampled':m?'active-msg':''
 by('demo').setAttribute('aria-pressed',preview)
 by('demo').querySelector('span').textContent=preview?'Về trực tiếp':'Xem minh họa'
 by('demo').querySelector('use').setAttribute('href','/icons.svg#'+(preview?'radio':'play'))
 by('demoInfo').hidden=!preview;by('csv').disabled=preview||!rows.length
 by('detailsLink').textContent=preview?'Xem phụ tải thực tế →':'Chi tiết từng tải →'
 by('stamp').parentElement.classList.toggle('current',!!m&&!preview)
 put('stamp',m?(preview?'Mô phỏng · ':'Cập nhật ')+time(m.t):rows.length?'Mẫu cuối lúc '+time(rows.at(-1).t):'Chờ phép đo')
 const vals=[...(m?.values.slice(0,4)??[null,null,null,null]),apparent(m)]
 ;['watt','volt','amp','pf','va'].forEach((k,i)=>put(k,cell(vals[i],[1,1,3,2,1][i])))
 put('stationFltd',m?.levels||'—');paintLoads(m)
 const e=m?.energy
 // Chỉ hiện Wh khi đã có cặp số đo hợp lệ. Dấu gạch biểu thị chưa đủ dữ liệu, còn 0 Wh là một giá trị có ý nghĩa.
 put('wh',e?.pairs?cell(e.wh,3)+' Wh':'— Wh')
 by('quickWh').hidden=!e?.pairs
 if(e?.pairs){
  put('quickWh',cell(e.wh,3)+' Wh')
  by('quickWh').setAttribute('aria-label','Điện năng từ lúc bật tủ '+cell(e.wh,3)+' Wh. Xem lịch sử.')
 }
 put('energy',preview?'Minh họa không ghi vào lịch sử.':e?.pairs?duration(e.covered_us/1e6)+' đủ mẫu · '+cell(e.gaps)+' lần gián đoạn':e?'Chưa có khoảng đo hợp lệ.':m?'Bản tin chưa có bộ đếm Wh.':'Chờ bộ đếm trên tủ.')
 put('count',cell(list.length)+(preview?' mẫu mô phỏng':' mẫu trong phiên xem'))
 const now=preview?simulated.at(-1).t:last?Math.max(last.t,last.receivedAt+Math.max(Date.now()-last.clock,performance.now()-last.arrival)):Date.now()
 const key=`${list.at(-1)?.t}-${Math.floor(now/3000)}-${by('range').value}`
 if(force||key!==prevChart){prevChart=key;draw(list,now)}
}
const watches=[['voltage',1,'vmax','Điện áp','V','activity'],['current',2,'imax','Dòng điện','A','waves']]
const high=(m,idx,k)=>!!m&&cfg?.[k]!=null&&m.values[idx]>cfg[k]
const num=(x,i)=>cell(x,i===1?1:3)
// Đối chiếu số đo với ngưỡng cấu hình. Phân biệt vượt ngưỡng điện với nhắc kiểm tra máy sấy theo thời gian hoạt động.
function conditions(){
 const m=fresh(),s=state()
 const overs=watches.filter(([,i,key])=>high(m,i,key))
 const alarm=paintDry(m)
 const count=overs.length+Number(!!alarm)+(!['ok','broker','status','waiting'].includes(s)?1:0)
 document.querySelectorAll('.warn-count').forEach(el=>{el.hidden=!count;el.textContent=String(count)})
 by('overLimit').hidden=(!overs.length&&!alarm)||nav()==='canh-bao'
 if(overs.length||alarm)by('overLimit').querySelector('span').textContent=overs.map(([,i,key,k,u])=>`${k} ${num(m.values[i],i)} ${u} vượt ngưỡng ${cfg[key].toLocaleString('vi-VN')} ${u}`).concat(alarm||[]).join(' · ')
 if(nav()!=='canh-bao')return
 put('monitorTime',m?'Số đo lúc '+time(m.t)+' · Mẫu '+m.seq:'Chờ số đo hợp lệ để kiểm tra ngưỡng.')
 const card=(i,n,b,p,c)=>`<article class="paper" data-cond="${c}"><div>${icon(i)} ${n}</div><strong>${b}</strong><p class="fine">${p}</p></article>`
 const desc=m?'Đang nhận dữ liệu từ '+m.version+'.':signalText[s]
 const content=card('radio','Tín hiệu',m?'Đã kết nối':closed[s],desc,m?'ok':count>overs.length?'warning':'')+
  watches.map(([,i,key,n,u,ic])=>{
   const bound=cfg?.[key],warn=high(m,i,key)
   return card(ic,n,m?num(m.values[i],i)+' '+u:'—',!cfg?'Chưa đọc được cài đặt.':bound==null?'Chưa đặt ngưỡng':(warn?'Vượt ngưỡng ':'Ngưỡng trên ')+cell(bound,Math.min(6,String(bound).split('.')[1]?.length||0))+' '+u,warn?'warning':m&&bound!=null?'ok':'')
  }).join('')
 if(content!==conditions.old){conditions.old=content;by('conditions').innerHTML=content}
}
// Danh sách sự kiện dùng để truy lại thời điểm thay đổi. Lọc danh sách trên màn hình không xóa bản ghi ở máy chủ.
function showLog(){
 const filter=by('filterEvent').value
 const selected=records.filter(r=>!filter||r.kind===filter)
 const box=by('logList');box.replaceChildren()
 // Cập nhật nội dung hiển thị.
 const line=text=>{const p=document.createElement('p');p.className='fine';p.textContent=text;box.append(p)}
 if(recordError)line('Chưa thể cập nhật nhật ký. Hãy kiểm tra kết nối và bấm Tải lại.')
 if(!selected.length&&!recordError)line(recordTime?'Chưa ghi nhận sự kiện trong mục này.':'Đang đọc nhật ký…')
 for(const r of selected){
  const watch=watches.find(([k])=>k===r.kind),ok=['ok','cool','trial_end'].includes(r.code)
  let name='Tín hiệu',info=signalText[r.code]||'Thay đổi kết nối'
  if(r.kind==='dryer'){
   name='Máy sấy'
   info=({ok:'Đã tắt',film:'Nhắc khi quay video',cool:'Đã chuyển sang gió mát',trial_end:'Kết thúc thử',gap:'Gián đoạn theo dõi',early:'Nhắc kiểm tra',rest:'Nhắc cho máy nghỉ',urgent:'Cần kiểm tra ngay',repeat:'Nhắc lại'})[r.code]+' · '+(r.rev===3?'demo '+r.value+' giây':r.rev===2?'thử '+r.value+' giây':(r.rev?'ước tính ':'')+Math.floor(r.value/60)+' phút')+(r.bound?' · '+options[3][r.bound]:'')
  }
  if(watch){
   const [,i,,n,u]=watch
   name=n
   info=r.bound==null?'Đã tắt ngưỡng theo dõi.':`${num(r.value,i)} ${u} ${ok?'đã về trong':'vượt'} ngưỡng ${Number(r.bound).toLocaleString('vi-VN')} ${u}.`
  }
  const row=document.createElement('div')
  row.className='log-row '+(ok?'restored':'attention')
  row.innerHTML=icon(ok?'circle-check':'circle-alert')+'<b></b><p></p><time></time>'
  row.querySelector('b').textContent=name;row.querySelector('p').textContent=info
  row.querySelector('time').textContent=new Date(r.t).toLocaleDateString('vi-VN',{timeZone:'Asia/Ho_Chi_Minh'})+' · '+time(r.t)
  box.append(row)
 }
}
// Nạp lại lịch sử sau khi mở trang để người dùng xem được sự kiện xảy ra khi không mở trình duyệt.
async function loadLog(){
 if(nav()!=='canh-bao'||by('refreshEvents').disabled)return
 loadLog.lastTry=Date.now();by('refreshEvents').disabled=true
 try{const data=await request('/api/events');records=data.events;recordTime=Date.now();recordError=false}
 catch{recordError=true}
 finally{showLog();by('refreshEvents').disabled=false}
}
function render(force=false){
 if(!names[nav()]||document.hidden)return
 by('broker').classList.toggle('connected',connected)
 by('broker').querySelector('span').textContent=connected?'MQTT đã nối':signal==='waiting'?'Đang kết nối':'MQTT chưa nối'
 if(nav()==='giam-sat')live(force)
 if(nav()==='phu-tai')paintLoads(fresh(),true)
 conditions()
}
// Xác định độ mới của dữ liệu để tránh coi một bản tin cũ là trạng thái đang diễn ra.
function expire(){
 stop=true;clearTimeout(retry);ws?.close();location.replace('/#dang-nhap')
}
function info(text){
 const el=by('serviceWarning')
 el.hidden=!text;el.textContent=text||''
}
// Trình duyệt kết nối /stream của Worker bằng WebSocket bảo mật. Worker là bên nói chuyện với MQTT, vì vậy trang không cần giữ mật khẩu broker.
function stream(){
 if(stop)return
 ws=new WebSocket('wss://'+location.host+'/stream')
 ws.onmessage=ev=>{
  let m
  try{m=JSON.parse(ev.data)}catch{return}
  if(m.kind==='expired')return expire()
  if(m.kind==='dryer'){
   const changed=m.stage>0&&(!dry?.stage||dry.stage!==m.stage)
   dry=m;filmUntil=m.filmUntil||0;render()
   if(changed&&nav()==='canh-bao'){loadLog();setTimeout(()=>by('drySettings')?.dispatchEvent(new Event('refreshFilm')),500)}
   return
  }
  if(m.kind==='settings')return updateConfig(m.config)
  // Nếu máy chủ không lưu được dữ liệu, vẫn có thể nhận số đo trực tiếp. Phải cảnh báo riêng để người xem biết lịch sử có thể thiếu.
  if(m.kind==='storage'){storing=m.ok;info(storing?'':'Vẫn xem được số đo trực tiếp. Lịch sử điện năng và cảnh báo đang gián đoạn.');return}
  const before=state(),prior=last
  if(m.kind==='broker'){connected=true;delay=2500;signal='broker'}
  else if(m.kind==='sample'){
   if(rows.some(r=>r.boot===m.boot&&r.seq===m.seq))return
   last=m;m.arrival=performance.now();m.clock=Date.now();m.receivedAt??=m.clock
   m.segment=segment;rows.push(m);if(rows.length>5000)rows.shift()
  }else if(m.kind==='status'){if(m.changed){last=null;segment++}signal='status'}
  else if(signalText[m.kind]){last=null;signal=m.kind;segment++}
  else return
  const diff=before!==state()||watches.some(([,i,key])=>high(last,i,key)!==high(prior,i,key))
  if(nav()==='canh-bao'&&diff){clearTimeout(refreshLog);refreshLog=setTimeout(loadLog,1700)}
  render()
 }
 ws.onclose=async()=>{
  if(stop)return
  connected=false;last=null;segment++
  if(!['auth','permission','offline'].includes(signal))signal='unavailable'
  render()
  try{if((await fetch('/session',{cache:'no-store'})).status===401)return expire()}catch{}
  if(!stop){retry=setTimeout(stream,delay);delay=Math.min(delay*2,60000)}
 }
}
// Trên điện thoại, thu menu vào ngăn trượt để phần số liệu không bị ép theo chiều ngang.
function drawer(open,focus=false){
 const mobile=matchMedia('(max-width:940px)').matches
 open=open&&mobile
 by('side').classList.toggle('open',open)
 by('side').inert=mobile&&!open
 by('openSide').setAttribute('aria-expanded',open)
 by('shade').hidden=!open
 document.body.classList.toggle('modal-open',open)
 document.querySelector('.station-body').inert=open;by('compactNav').inert=open
 if(open)by('closeSide').focus()
 else if(focus)by('openSide').focus()
}
// Chọn màn hình từ đường dẫn và cập nhật nội dung liên quan. Đổi màn hình không được khởi tạo thêm một phiên đo trên bo.
function route(){
 drawer(false)
 const view=nav()
 if(view!=='giam-sat')preview=false
 if(!names[view])return
 document.title=names[view]+' | VOLTIS'
 put('where',names[view])
 document.querySelectorAll('.stationNav a').forEach(a=>a.setAttribute('aria-current',a.hash==='#'+view?'page':'false'))
 if(view==='dien-nang')energy.open()
 if(view==='canh-bao'){showLog();loadLog()}
 render(true)
}
by('openSide').onclick=()=>drawer(true)
by('shade').onclick=by('closeSide').onclick=()=>drawer(false,true)
by('side').querySelectorAll('a').forEach(a=>a.addEventListener('click',()=>drawer(false)))
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&!by('shade').hidden&&!by('users')?.open)drawer(false,true)})
matchMedia('(max-width:940px)').addEventListener('change',()=>drawer(false))
by('logout').onclick=async()=>{
 try{
  const r=await fetch('/logout',{method:'POST',headers:{'Content-Type':'application/json'},body:'{}'})
  if(r.ok||r.status===401){stop=true;clearTimeout(retry);ws?.close();location.replace('/');return}
 }catch{}
 drawer(false);info('Chưa thể đăng xuất. Kiểm tra mạng và thử lại.');window.scrollTo(0,0)
}
const launcher=document.querySelector('.takeSamples')
if(launcher){
 const handheld=/iPhone|iPad|Android|iPod/i.test(navigator.userAgent)||navigator.platform==='MacIntel'&&navigator.maxTouchPoints>1
 if(handheld){
  launcher.removeAttribute('href')
  launcher.setAttribute('role','button');launcher.tabIndex=0
  launcher.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();launcher.click()}}
  by('usbHint').querySelector('p').textContent='Điện thoại dùng để theo dõi số đo. Để thu dữ liệu, mở VOLTIS trên laptop Windows đã cài trạm, cắm USB của tủ rồi chọn Thu mẫu.'
  by('usbHint').querySelector('a').remove()
 }
 let timer
 const dismiss=()=>{clearTimeout(timer);by('usbHint').hidden=true}
 launcher.addEventListener('click',()=>{
  clearTimeout(timer);by('usbHint').hidden=false;timer=setTimeout(dismiss,30000);window.scrollTo(0,0)
 })
 by('usbDismiss').onclick=()=>{dismiss();launcher.focus()}
}
by('demo').onclick=()=>{preview=!preview;render(true)}
by('filterEvent').onchange=showLog
by('refreshEvents').onclick=loadLog
by('range').onchange=()=>render(true)
by('csv').onclick=()=>{
 if(preview||!rows.length)return
 const csv=['UTC,sequence,P_W,U_V,I_A,PF,Hz,fan,lamp,laptop,dryer,S_VA,fan_level,dryer_mode,boot_id,segment,estimated_Wh,covered_us,breaks,valid_pairs',...rows.map(m=>[new Date(m.t).toISOString(),m.seq,...m.values,...m.loads,apparent(m)?.toFixed(4),m.levels?.[0],m.levels?.[3],m.boot,m.segment,m.energy?.wh,m.energy?.covered_us,m.energy?.gaps,m.energy?.pairs].join(','))]
 download(csv.join('\r\n'),'VOLTIS-phien-do.csv')
}
if(by('configure')){
 import('/controls.js').then(({controls})=>{adminPanel=controls(request,updateConfig);if(cfg)adminPanel(cfg)})
}
request('/api/settings').then(updateConfig).catch(()=>info('Chưa đọc được cài đặt. Hãy kiểm tra kết nối.'))
window.addEventListener('voltis:route',route)
const resize=new ResizeObserver(()=>{if(nav()==='giam-sat')render(true);if(nav()==='dien-nang')energy.paint()})
resize.observe(by('chart').parentNode);resize.observe(by('barPlot'))
document.addEventListener('visibilitychange',()=>{if(!document.hidden){render(true);energy.refresh();loadLog()}})
let dry=null,demoIndex=0,filmUntil=0
const dryTexts=['Đang tính thời gian dùng nhiệt.','Kiểm tra xem máy có bị bỏ quên.','Hãy tắt và cho máy nghỉ.','Kiểm tra ngay và tắt máy nếu không sử dụng.']
// Tách trạng thái quay video, thử nhanh và dùng thường. Mốc thời gian là lời nhắc kiểm tra, hệ thống không đo nhiệt độ máy sấy.
function paintDry(m){
 const d=m&&dry?.boot===m.boot&&dry.seq===m.seq?dry:null
 const film=filmUntil>Date.now()
 by('filmStatus').hidden=!film
 if(film)put('filmStatus','QUAY VIDEO · Đến '+new Date(filmUntil).toLocaleTimeString('vi-VN',{hour:'2-digit',minute:'2-digit',timeZone:'Asia/Ho_Chi_Minh'})+' · Tất cả 6 chế độ')
 const t=by('filmToggle')
 if(t){
  t.dataset.dry=film?'filmOff':'filmOn'
  put('filmToggle',film?'Tắt quay video':'Bật quay video · 60 phút')
 }
 const cool=d?.status==='cool'
 const on=d?.status==='on',n=on?d.seconds:0,level=on?d.stage:0
 const clock=Math.floor(n/60)+':'+String(n%60).padStart(2,'0')
 if(film){
  const live=on&&d.filmUntil===filmUntil,raised=live&&level
  by('dryer').dataset.level=raised?1:0
  put('dryMode',live?options[3][d.mode]:d?.status==='off'?'Đang tắt':'Chờ số đo từ tủ')
  put('dryTime',live?clock:'—')
  by('dryBar').max=45;by('dryBar').value=live?n:0
  by('dryBar').setAttribute('aria-label','Thời gian chạy đến mốc 45 giây')
  put('dryAdvice',raised?'Máy sấy đã chạy đủ 45 giây. Hãy kiểm tra và tắt khi không sử dụng.':live?'Đang đếm thời gian chạy liên tục.':'Tủ tự đo sau khi cấp nguồn. Không cần bấm Thử 45 giây.')
  put('dryNote','Một tin Zalo mỗi lượt, kể cả gió mát. Web chờ số đo xác nhận sau mốc 45 giây. Tủ không tự ngắt.')
  return raised?'Demo · Máy sấy chạy đủ 45 giây. Hãy kiểm tra.':''
 }
 by('dryBar').setAttribute('aria-label',d?.quick?'Thử 45 giây':'Thời gian dùng nhiệt')
 by('dryer').dataset.level=level
 put('dryTime',on?clock:'—')
 put('dryMode',cool?options[3][d.mode]+' · Không nhắc':on?(d.quick?'THỬ · ':'')+options[3][d.mode]+(d.estimated?' · Ước tính từ bản tin MQTT':' · Bộ đếm trên tủ'):d?.status==='off'?'Đang tắt':'Chưa có dữ liệu xác nhận')
 by('dryBar').max=d?.quick?45:900
 by('dryBar').value=n
 put('dryAdvice',cool?'Gió mát chỉ nhắc khi bật quay video trên web hoặc thử trên tủ.':on?(d.quick&&!level?'Đang thử cảnh báo.':dryTexts[level]):d?.status==='off'?'Bắt đầu tính khi máy sấy dùng nhiệt (chế độ 3–6).':'Đang chờ số đo tự động từ tủ.')
 put('dryNote',d?.quick?'Thử một lượt · Nhắc ở giây 15, 30 và 45. Giữ trang mở để nhận tin Zalo ở hai mốc cuối. Tủ không tự ngắt.':'Khi dùng nhiệt, nhắc ở phút '+(d?.first||dry?.first||5)+', 10, 15 rồi mỗi 3 phút. Đây là mốc nhắc của VOLTIS. Tủ không đo nhiệt độ và không tự ngắt điện.')
 return level?(d?.quick?'Thử · ':'')+'Máy sấy '+clock+' · '+dryTexts[level]:''
}
by('dryDemo').onclick=()=>{
 demoIndex=(demoIndex+1)%4
 put('dryExample',demoIndex?'Mô phỏng · '+[0,dry?.first||5,10,15][demoIndex]+' phút · '+dryTexts[demoIndex]:'')
 put('dryDemo',['Chạy mô phỏng','Đến phút 10','Đến phút 15','Đóng mô phỏng'][demoIndex])
}
if(by('drySettings')){
 let rev,at,hook,watchPair
 const buttons=Array.from(document.querySelectorAll('[data-dry]'))
 const toggle=b=>buttons.forEach(el=>el.disabled=b)
 function paintQuota(cfg){
  const end=cfg.raisedUntil?new Date(cfg.raisedUntil-1).toLocaleDateString('vi-VN',{timeZone:'Asia/Ho_Chi_Minh'}):''
  put('filmQuota','Trong 24 giờ gần nhất, còn '+cfg.trialLeft+'/'+cfg.trialLimit+' lượt thử và quay video, '+cfg.alarmLeft+'/'+cfg.alarmLimit+' lượt cảnh báo.'+(end?' Hạn mức tăng đến hết ngày '+end+' (giờ Việt Nam).':''))
 }
 // Đọc trạng thái ghép bot và hạn mức do máy chủ trả về. Nút bị ẩn ở đây chỉ là cách trình bày, Worker mới quyết định thao tác nào hợp lệ.
 async function refreshDry(){
  toggle(true)
  const cfg=await request('/api/dryer')
  rev=cfg.rev
  filmUntil=cfg.filmUntil||0
  paintQuota(cfg)
  paintDry(fresh())
  hook=cfg.hook
  by('dryToken').closest('label').hidden=hook
  if(hook)put('dryCode','Nhập mật khẩu quản trị rồi bấm Lấy mã ghép. Gửi mã trong chat riêng với Bot Voltis.')
  if(cfg.linked)clearInterval(watchPair)
  by('dryFirst').value=cfg.first
  by('dryPair').hidden=cfg.linked
  for(const el of buttons)el.hidden=hook&&el.dataset.dry==='link'?true:el.dataset.dry==='first'?false:['code','link'].includes(el.dataset.dry)?cfg.linked:!cfg.linked
  by('filmToggle').hidden=!cfg.linked
  const last=cfg.last
  put('dryLink',cfg.linked?'Đã ghép Zalo'+(last?' · '+(last.test?'Tin thử':'Cảnh báo')+' '+new Date(last.at).toLocaleString('vi-VN')+' · '+({sent:'Zalo đã tiếp nhận',pending:'Đang gửi',failed:'Gửi lỗi'})[last.state]:''):'Chưa ghép Zalo')
  toggle(false)
 }
 const quotaPanel=by('drySettings')
 function updateQuota(){
  if(quotaPanel.open&&!document.hidden&&nav()==='canh-bao'&&!stop)quotaPanel.dispatchEvent(new Event('refreshFilm'))
 }
 quotaPanel.addEventListener('toggle',updateQuota)
 document.addEventListener('visibilitychange',updateQuota)
 setInterval(updateQuota,60000)
 // Sau khi đổi chế độ quay cần lấy lại mốc hết hạn từ máy chủ để các tab thấy cùng một cấu hình.
 quotaPanel.addEventListener('refreshFilm',async()=>{
  try{
   const cfg=await request('/api/dryer')
   paintQuota(cfg)
   if(cfg.last&&cfg.linked)put('dryLink','Đã ghép Zalo · '+(cfg.last.test?'Tin thử':'Cảnh báo')+' · '+({sent:'Zalo đã tiếp nhận',pending:'Đang gửi',failed:'Gửi lỗi'})[cfg.last.state]+' · '+new Date(cfg.last.at).toLocaleString('vi-VN'))
  }catch{}
 })
 refreshDry().catch(()=>put('dryLink','Không đọc được cấu hình. Hãy tải lại trang.'))
 for(const b of buttons)b.onclick=async()=>{
  const action=b.dataset.dry
  if(action==='unlink'&&!confirm('Ngừng gửi cảnh báo đến Zalo này?'))return
  if(action==='link'&&!at)return put('dryReply','Hãy lấy mã ghép trước.')
  const current=action==='code'&&!hook?'':by('dryPass').value
  if((hook||action!=='code')&&!current)return put('dryReply','Nhập mật khẩu quản trị VOLTIS.')
  toggle(true)
  const token=action==='link'?by('dryToken').value.trim():undefined
  if(hook||action!=='code')by('dryPass').value=''
  if(token)by('dryToken').value=''
  put('dryReply',action==='link'?'Đang chờ tin nhắn. Gửi ngay mã phía trên vào chat riêng với bot trong 24 giây.':'Đang xử lý…')
  try{
   const r=await request('/api/dryer',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action,rev,current,at,token,first:Number(by('dryFirst').value)})})
   if(r.error)return put('dryReply',({unpaired:'Cần ghép Zalo trước.',token:'Kiểm tra Bot Token.',poll:'Chưa nhận được mã riêng. Gửi lại mã và kiểm tra webhook.',expired:'Mã hết hạn. Lấy mã mới.'})[r.error]||'Tải lại trang và kiểm tra cấu hình.')
   if(r.code){at=r.at;
    if(hook){
     clearInterval(watchPair)
     watchPair=setInterval(async()=>{
      if(Date.now()-at>300000){clearInterval(watchPair);put('dryCode','Mã đã hết hạn. Lấy mã mới.');return}
      try{if((await request('/api/dryer')).linked){clearInterval(watchPair);await refreshDry();put('dryReply','Đã ghép Bot Voltis.')}}catch{}
     },5000)
    }
    put('dryCode','Mã có hiệu lực 5 phút · '+r.code);return put('dryReply','')}
   at=null
   put('dryCode','Nhập token, mật khẩu và bấm Ghép bot trước khi gửi mã.')
   put('dryReply',({sent:'Zalo đã tiếp nhận tin thử.',limit:'Mỗi phút chỉ gửi được một tin thử kết nối. Hãy kiểm tra thêm số lượt còn lại.',failed:'Gửi thất bại. Kiểm tra bot.'})[r.state]||'Đã lưu.')
   await refreshDry()
  }catch(e){put('dryReply',e.status===403?'Kiểm tra mật khẩu quản trị.':'Chưa thực hiện được. Hãy tải lại trang.')}
  finally{toggle(false)}
 }
}

route();stream()
setInterval(()=>{
 if(stop||document.hidden)return
 render();energy.refresh()
 if(nav()==='canh-bao'&&Date.now()-Math.max(recordTime,loadLog.lastTry||0)>30000)loadLog()
},1000)
