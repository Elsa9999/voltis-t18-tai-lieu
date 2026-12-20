// Backend · Máy chủ và MQTT   /   Bản 19/12   /   notify.mjs
// Ghép người nhận Zalo, xét hạn mức và gửi lời nhắc. Chỉ máy chủ cần biết thông tin bot. Điểm gửi phải tránh gửi trùng khi hai luồng nhận cùng một mẫu.
// Máy chủ là nơi kiểm tra quyền và dữ liệu đầu vào. Giao diện chỉ được sử dụng kết quả sau khi thao tác đã được xác nhận.
const enc=new TextEncoder()
const q=(env,sql,...a)=>env.USERS.prepare(sql).bind(...a)
// Dữ liệu ghép người nhận thuộc phía máy chủ. Giao diện chỉ cần trạng thái đã kết nối, không cần được cấp thông tin để tự gọi bot.
async function vault(env,data){
 const root=await crypto.subtle.importKey('raw',enc.encode(env.DRYER_KEY||env.COOKIE_KEY),'HKDF',false,['deriveKey'])
 const key=await crypto.subtle.deriveKey({name:'HKDF',hash:'SHA-256',salt:enc.encode('voltis-r9'),info:enc.encode('private-zalo')},root,{name:'AES-GCM',length:256},false,['encrypt','decrypt'])
 if(typeof data==='string'){
  const b=Uint8Array.from(atob(data),c=>c.charCodeAt(0))
  return JSON.parse(new TextDecoder().decode(await crypto.subtle.decrypt({name:'AES-GCM',iv:b.slice(0,12)},key,b.slice(12))))
 }
 const iv=crypto.getRandomValues(new Uint8Array(12))
 const b=await crypto.subtle.encrypt({name:'AES-GCM',iv},key,enc.encode(JSON.stringify(data)))
 return btoa(String.fromCharCode(...iv,...new Uint8Array(b)))
}
// Gom thao tác gọi dịch vụ Zalo về một đầu mối để xử lý phản hồi thống nhất giữa tin thử và lời nhắc thực.
async function api(token,method,body){
 const r=await fetch('https://bot-api.zaloplatforms.com/bot'+token+'/'+method,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body),redirect:'manual',signal:AbortSignal.timeout(method==='getUpdates'?30000:7500)})
 const j=await r.json().catch(()=>({}))
 if(!r.ok||j.ok!==true)throw Object.assign(Error('channel'),{status:r.status,code:Number(j.error_code)||0})
 return j.result
}
const config=env=>env.USERS.prepare('SELECT * FROM dryer_config WHERE id=1').first()
// Temporary station quotas, UTC+7. Always evaluated by the server, including after redeploys.
const eventStart=Date.parse('2026-12-19T00:00:00+07:00')
const eventEnd=Date.parse('2026-12-26T00:00:00+07:00')
// Tách hạn mức thử và báo động. Nhiều lần bấm thử không nên chiếm toàn bộ số lần nhắc khi đang đo.
function limits(now){
 return now>=eventStart&&now<eventEnd
  ?{trialLimit:200,alarmLimit:100,raisedUntil:eventEnd}
  :{trialLimit:6,alarmLimit:24,raisedUntil:0}
}
// Đọc giới hạn và cách cấu hình nhận tin. Không suy ra hạn mức nhà cung cấp từ ngưỡng nội bộ.
export async function settings(env){
 const c=await config(env)
 const last=await env.USERS.prepare('SELECT at,state,test FROM dryer_sends ORDER BY at DESC LIMIT 1').first()
 const now=Date.now(),cap=limits(now)
 const used=await q(env,'SELECT count(CASE WHEN test=1 THEN 1 END) AS trials,count(CASE WHEN test=0 THEN 1 END) AS alarms FROM dryer_sends WHERE at>?',now-86400000).first()
 return {...cap,trialLeft:Math.max(0,cap.trialLimit-used.trials),alarmLeft:Math.max(0,cap.alarmLimit-used.alarms),
   filmUntil:c.film_until,hook:!!env.ZALO_HOOK,first:c.first_min,linked:!!c.destination,rev:c.rev,last}
}
// Đặt trước một bản ghi theo mã tham chiếu. Nếu luồng trực tiếp và tác vụ nền cùng thấy mốc nhắc, chỉ một bên được phép gửi.
async function send(env,c,ref,text,test=false){
 const now=Date.now(),cap=limits(now)
 const result=await q(env,'INSERT OR IGNORE INTO dryer_sends(ref,at,state,test) SELECT ?,?,?,? WHERE (SELECT rev FROM dryer_config WHERE id=1)=? AND (SELECT count(*) FROM dryer_sends WHERE at>? AND test=?)<? AND (SELECT count(*) FROM dryer_sends WHERE ref LIKE ?) < 6',ref,now,'pending',+test,c.rev,now-86400000,+test,test?cap.trialLimit:cap.alarmLimit,ref.split(':')[0]+':%').run()
 if(!result.meta.changes)return 'limit'
 let state='failed'
 try{
  const [token,chat_id]=await vault(env,c.destination)
  await api(token,'sendMessage',{chat_id,text})
  state='sent'
 }catch(e){
  const err=e.status?'HTTP '+e.status+' / '+e.code:['TypeError','TimeoutError','OperationError','SyntaxError'].includes(e.name)?e.name:'unknown'
  await q(env,"UPDATE dryer_pair SET reason=? WHERE id=1 AND digest IS NULL",'failed '+err).run()
 }
 await q(env,'UPDATE dryer_sends SET state=? WHERE ref=?',state,ref).run()
 return state
}
// Kiểm tra lại điều kiện gửi độc lập với khâu tính mức. Không dựa vào trạng thái của nút trên web để cho phép cảnh báo gió mát.
export async function deliver(env,s,rev){
 // Independent send gate. Only an explicit trial may notify for cool air.
 if(!Number.isInteger(s.mode)||s.mode<1||s.mode>6||s.status!=='on')return
 if(s.filmUntil){
  if(s.ms<45000||s.step!==1||s.filmUntil<=Date.now()||!s.run.startsWith('film-'))return
 }else if(s.quick===true){
  if(s.estimated||s.ms<30000||s.ms>=90000||![2,3].includes(s.step))return
 }else if(s.mode<3)return
 const c=await config(env)
 if(!c.destination||c.rev!==rev||Date.now()-s.t>20000)return
 const mode=['','Gió 1 mát','Gió 2 mát','Gió 1 nhiệt vừa','Gió 2 nhiệt vừa','Gió 1 nhiệt cao nhất','Gió 2 nhiệt cao nhất'][s.mode]
 if(s.filmUntil){
  if(s.filmUntil!==c.film_until||Date.now()>=c.film_until)return
  return send(env,c,s.run+':45','VOLTIS · DEMO · Máy sấy đang chạy\n'+mode+' · Đã ghi nhận ít nhất 45 giây. Hãy kiểm tra và tắt máy nếu không sử dụng.\nNhắc theo thời gian, không đo nhiệt độ.',true)
 }
 if(s.quick){
  const note=s.step===2?'Nhắc kiểm tra máy sấy.':'Kết thúc thử. Hãy tắt máy sấy.'
  return send(env,c,'quick-'+s.run+':'+s.step,'VOLTIS · THỬ CẢNH BÁO · '+Math.floor(s.ms/1000)+' giây\n'+mode+'. '+note+'\nNhắc theo thời gian. Không đo nhiệt độ.',true)
 }
 const msg=s.step===1?'Kiểm tra xem máy có bị bỏ quên.':s.step===2?'Hãy tắt và cho máy nghỉ.':'Kiểm tra ngay và tắt máy nếu không sử dụng.'
 return send(env,c,s.run+':'+s.step,'VOLTIS · Máy sấy dùng nhiệt '+(s.estimated?'ước tính ':'')+Math.floor(s.ms/60000)+' phút\n'+mode+'. '+msg+'\nNhắc theo thời gian. Tủ không đo nhiệt độ và không tự ngắt.')
}
// Các thao tác cấu hình thực hiện sau khi Worker xác minh quyền. Mã ghép chỉ dùng trong khoảng thời gian ngắn.
export async function manage(env,x,tag,ticket){
 const c=await config(env),now=Date.now()
 if(x.rev!==c.rev)return {error:'reload'}
 const code=async at=>'VOLTIS '+(await tag(env,'pair|'+ticket+'|'+at+'|'+c.rev)).slice(0,10).toUpperCase()
 if(env.ZALO_HOOK&&x.action==='code'&&!c.destination){
  const value=await code(now)
  await q(env,'UPDATE dryer_pair SET digest=?,expires=?,rev=?,reason=NULL,last_seen=NULL WHERE id=1',await pairHash(value),now+300000,c.rev).run()
  return {code:value,at:now}
 }
 if(env.ZALO_HOOK&&x.action==='link')return {error:'reload'}
 if(x.action==='code')return {code:await code(now),at:now}
 if(x.action==='filmOn'||x.action==='filmOff'){
  if(x.action==='filmOn'&&!c.destination)return {error:'unpaired'}
  const until=x.action==='filmOn'?now+3600000:0
  // Cấu hình thử có mốc bắt đầu, mốc hết hạn và số phiên bản để hai tab không vô tình kéo dài đợt thử của nhau.
  const r=await q(env,'UPDATE dryer_config SET film_until=?,film_from=?,rev=rev+1 WHERE id=1 AND rev=?',until,until?now:0,c.rev).run()
  return r.meta.changes===1?{ok:true,filmUntil:until}:{error:'reload'}
 }
 if(x.action==='test'&&c.destination){
  const state=await send(env,c,'test'+Math.floor(now/60000)+':0','VOLTIS · Tin thử kết nối. Không có cảnh báo thực tế.',true)
  return {state}
 }
 let dest=c.destination,first=c.first_min
 if(x.action==='link'&&!dest){
  if(!Number.isSafeInteger(x.at)||now-x.at>300000||now<x.at)return {error:'expired'}
  if(typeof x.token!=='string'||!/^[0-9]+:[A-Za-z0-9._~-]{12,400}$/.test(x.token))return {error:'token'}
  try{await api(x.token,'getMe',{})}catch{return {error:'token'}}
  const expected=await code(x.at)
  for(let i=0;i<3&&!dest;i++){
   let r
   try{r=await api(x.token,'getUpdates',{timeout:'24'})}catch{return {error:'poll'}}
   if(!r)break
   for(const event of [].concat(r)){
    const m=event?.message
    if(event?.event_name==='message.text.received'&&m?.chat?.chat_type==='PRIVATE'&&m.from?.is_bot===false&&m.from.id===m.chat.id&&typeof m.chat.id==='string'&&m.chat.id.length>0&&typeof m.text==='string'&&m.text.replace(/[*\s]/g,'').toUpperCase()===expected.replace(' ','')){
     dest=await vault(env,[x.token,m.chat.id]);break
    }
   }
  }
  if(!dest)return {error:'poll'}
  if(Date.now()-x.at>300000)return {error:'expired'}
 }else if(x.action==='unlink')dest=null
 else if(x.action==='first'&&Number.isInteger(x.first)&&x.first>=1&&x.first<=9)first=x.first
 else return {error:'reload'}
 const r=await q(env,'UPDATE dryer_config SET destination=?,first_min=?,film_until=?,film_from=?,rev=rev+1 WHERE id=1 AND rev=?',dest,first,dest?c.film_until:0,dest?c.film_from:0,c.rev).run()
 return r.meta.changes===1?{ok:true}:{error:'reload'}
}

async function pairHash(text){
 const bytes=await crypto.subtle.digest('SHA-256',enc.encode(text.replace(/[*\s]/g,'').toUpperCase()))
 return Array.from(new Uint8Array(bytes),x=>x.toString(16).padStart(2,'0')).join('')
}
// Webhook tiếp nhận tin nhắn để xác nhận người nhận. So với mã ghép còn hạn và chỉ lưu khi phiên bản cấu hình vẫn khớp.
export async function receive(env,event){
 const now=Date.now()
 const m=event?.message
 const row=await env.USERS.prepare('SELECT digest,expires,rev FROM dryer_pair WHERE id=1').first()
 if(!row?.digest||now>row.expires)return
 const mark=reason=>q(env,'UPDATE dryer_pair SET last_seen=?,reason=? WHERE id=1 AND digest=?',now,reason,row.digest).run()
 if(event.event_name!=='message.text.received')return mark('other')
 if(m?.chat?.chat_type!=='PRIVATE'||m.from?.is_bot!==false||typeof m.chat.id!=='string'||!m.chat.id||typeof m.text!=='string')return mark('format')
 if(await pairHash(m.text)!==row.digest)return mark('different')
 const dest=await vault(env,[env.ZALO_BOT,m.chat.id])
 await env.USERS.batch([
  q(env,'UPDATE dryer_config SET destination=?,rev=rev+1 WHERE id=1 AND rev=? AND destination IS NULL AND EXISTS(SELECT 1 FROM dryer_pair WHERE id=1 AND digest=? AND expires>=?)',dest,row.rev,row.digest,now),
  q(env,"UPDATE dryer_pair SET last_seen=?,reason='matched',digest=NULL WHERE id=1 AND digest=?",now,row.digest)
 ])
}
