// Backend · Máy chủ và MQTT   /   Bản 19/12   /   worker.mjs
// Điểm vào của Cloudflare Worker. Nhận yêu cầu HTTP, kiểm tra phiên và quyền rồi định tuyến sang API, WebSocket hoặc nội dung trang. Xem scheduled để biết ai ghi dữ liệu khi không mở web.
// Máy chủ là nơi kiểm tra quyền và dữ liệu đầu vào. Giao diện chỉ được sử dụng kết quả sau khi thao tác đã được xác nhận.
import {monitor} from './dryer.mjs'
import {manage,settings,receive} from './notify.mjs'
import {saveTick,recorder,archive,events,readConfig,configure} from './archive.mjs'
import {connect} from 'cloudflare:sockets'
import {bridge,readCounter} from './mqtt.mjs'
import {files} from './assets.mjs'
const enc=new TextEncoder()
// Trình duyệt chỉ giữ mã phiên. Máy chủ dùng khóa trong môi trường để ký dữ liệu cần kiểm tra, vì dữ liệu xuất phát từ trình duyệt có thể bị sửa.
const hex=b=>Array.from(new Uint8Array(b),v=>v.toString(16).padStart(2,'0')).join('')
const tag=async (env,str)=>{
 const k=await crypto.subtle.importKey('raw',enc.encode(env.COOKIE_KEY),{name:'HMAC',hash:'SHA-256'},false,['sign'])
 return hex(await crypto.subtle.sign('HMAC',k,enc.encode(str)))
}
const eq=(x,y)=>x.length===y.length&&crypto.subtle.timingSafeEqual(enc.encode(x),enc.encode(y))
// Các trang chứa số đo và tài khoản không được lưu chung trong bộ nhớ đệm. Điều này cũng tránh hiện lại thông tin của người trước trên máy dùng chung.
const baseHeaders={'Cache-Control':'no-store, private','Referrer-Policy':'no-referrer','X-Content-Type-Options':'nosniff','X-Frame-Options':'DENY','Permissions-Policy':'camera=(), microphone=(), geolocation=()','Strict-Transport-Security':'max-age=31536000','Content-Security-Policy':"default-src 'none'; style-src 'self'; font-src 'self'; img-src 'self'; script-src 'self'; connect-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'"}
const reply=(status,data='',type='text/plain; charset=UTF-8',extra={})=>new Response(data,{status,headers:{...baseHeaders,'Content-Type':type,...extra}})
const age=4*3600
const cookie=(v,ttl)=>({'Set-Cookie':'__Host-vts='+v+'; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age='+ttl})
const attempts=new Map()
// Chuyển dữ liệu thành chuỗi JSON.
const json=(status,obj,extra)=>reply(status,JSON.stringify(obj),'application/json; charset=utf-8',extra)
const rand=()=>hex(crypto.getRandomValues(new Uint8Array(32)))
// Tạo dấu vết nội dung để kiểm tra cùng một tệp giữa hai lần xử lý.
const digest=async str=>hex(await crypto.subtle.digest('SHA-256',enc.encode(str)))
const roles={admin:'Quản trị',collector:'Thu mẫu',viewer:'Chỉ xem'}
const admin='demoadmin'
// Kiểm tra tên và vai trò tại máy chủ kể cả khi giao diện đã giới hạn lựa chọn. Một yêu cầu HTTP có thể không đi qua biểu mẫu.
const nameOk=s=>typeof s==='string'&&/^[a-z0-9][a-z0-9._-]{2,31}$/.test(s)
const canSet=s=>s==='viewer'||s==='collector'
const isPassword=s=>typeof s==='string'&&s.length<=96&&s.length>0
const db=(env,sql,...args)=>env.USERS.prepare(sql).bind(...args)
const lookup=(env,name)=>db(env,'SELECT user,role,pass,enabled,rev FROM accounts WHERE user=?',name).first()
const ticket=async req=>{
 const m=(req.headers.get('Cookie')||'').match(/(?:^|; *)__Host-vts=([a-f0-9]{64})(?:;|$)/)
 return m?digest(m[1]):null
}
// Xác thực lại phiên cho từng yêu cầu để thay đổi quyền ở máy chủ có hiệu lực với cả tab đang mở.
async function session(req,env){
 const id=await ticket(req)
 if(!id)return null
 return db(env,'SELECT a.user,a.role,a.rev,t.expires AS expiry FROM tickets t JOIN accounts a ON t.user=a.user WHERE t.id=? AND t.expires>? AND a.enabled=1 AND a.rev=t.rev',id,Date.now()).first()
}
// Xử lý mật khẩu tại máy chủ. Tách việc kiểm tra mật khẩu khỏi việc kiểm tra quyền của phiên sau khi đăng nhập.
async function pb(pwd,salt){
 const k=await crypto.subtle.importKey('raw',enc.encode(pwd),'PBKDF2',false,['deriveBits'])
 return hex(await crypto.subtle.deriveBits({name:'PBKDF2',hash:'SHA-256',salt:enc.encode(salt),iterations:100000},k,256))
}
async function seal(pwd,salt,env){
 return tag(env,'vts-account-v1|'+salt+'|'+await pb(pwd,salt))
}
// Kiểm tra thông tin xác thực ở máy chủ trước khi cấp quyền cho yêu cầu.
async function verify(row,pwd,env){
 if(!isPassword(pwd))return false
 if(row?.pass){
  const [salt,expected]=row.pass.split('.')
  return eq(await seal(pwd,salt,env),expected)
 }
 if(row?.user==='demoviewer'){
  const value=await digest(env.LOGIN_SALT+'|demoviewer|'+pwd)
  return eq(value,env.VERIFIER)
 }
 const [salt,expected]=env.ADMIN_HASH.split('.')
 return eq(await pb(pwd,salt),expected)&&row?.user===admin
}
// Giới hạn số lần thử trong một khoảng thời gian để thao tác đăng nhập lặp lại không chiếm hết tài nguyên.
function throttle(ip){
 const now=Date.now()
 if(attempts.size>2048)for(const [id,v]of attempts)if(v.until<=now)attempts.delete(id)
 let a=attempts.get(ip)
 if(!a||now>=a.until){a={count:0,until:now+60000};attempts.set(ip,a)}
 return ++a.count>8
}
// Phân nhánh theo chức năng ghi. Chỉ nhận đường dẫn và kiểu dữ liệu được hỗ trợ trước khi sửa tài khoản hay cấu hình.
async function post(req,env,path){
 if(req.headers.get('Origin')!==new URL(req.url).origin||req.headers.get('Content-Type')!=='application/json')return reply(403)
 if(path==='/logout'){
  const id=await ticket(req)
  if(id)await db(env,'DELETE FROM tickets WHERE id=?',id).run()
  return reply(200,'','text/plain',cookie('',0))
 }
 if(!['/login','/api/users','/api/settings','/api/dryer'].includes(path))return reply(404)
 if(!req.headers.get('Content-Length')||Number(req.headers.get('Content-Length'))>2400)return reply(400)
 let x
 try{x=await req.json()}catch{return reply(400)}
 if(!x||typeof x!=='object'||(path!=='/api/settings'&&path!=='/api/dryer'&&!nameOk(x.user)))return reply(400)
 const ip=req.headers.get('CF-Connecting-IP')||'other'
 if(path==='/login'){
  if(throttle(ip))return reply(429)
  // Lấy tài khoản từ kho lưu trữ. Khi cấp phiên, ghi trạng thái liên quan cùng đợt để hạn chế tình trạng cập nhật dở dang.
  const a=await lookup(env,x.user)
  if(!await verify(a,x.password,env)||!a.enabled)return reply(401)
  const raw=rand()
  await env.USERS.batch([
   db(env,'DELETE FROM tickets WHERE expires<=?',Date.now()),
   db(env,'INSERT INTO tickets(id,user,rev,expires) VALUES(?,?,?,?)',await digest(raw),a.user,a.rev,Date.now()+age*1000)
  ])
  attempts.delete(ip)
  return reply(200,'','text/plain',cookie(raw,age))
 }
 const auth=await session(req,env)
 if(!auth)return reply(401)
 // Xác nhận người quản trị trước thao tác thay đổi dữ liệu dùng chung. Ẩn nút trên màn hình chỉ giúp người dùng tránh bấm nhầm.
 if(auth.role!=='admin'||auth.user!==admin)return reply(403)
 if(path==='/api/dryer'&&x.action==='code'&&!env.ZALO_HOOK)return json(200,await manage(env,x,tag,await ticket(req)))
 if(throttle('manage:'+ip))return reply(429)
 const owner=await lookup(env,admin)
 if(owner.rev!==auth.rev||!await verify(owner,x.current,env))return reply(403)
 attempts.delete('manage:'+ip)
 if(path==='/api/dryer')return json(200,await manage(env,x,tag,await ticket(req)))
 if(path==='/api/settings'){
  const status=await configure(env,x)
  return status===200?json(200,await readConfig(env)):reply(status)
 }
 const self=x.user===admin
 // Giữ khả năng quản trị khi sửa chính tài khoản đang đăng nhập. Phải xử lý riêng trường hợp này để tránh tự khóa mình.
 if(self&&(x.create!==false||x.enabled!==true||x.role!=='admin'||!x.password))return reply(400)
 if(!self&&!canSet(x.role))return reply(400)
 if(typeof x.create!=='boolean'||typeof x.enabled!=='boolean'||typeof x.password!=='string')return reply(400)
 if(x.create&&!x.password)return reply(400)
 if(x.password&&(!isPassword(x.password)||Array.from(x.password.trim()).length<15||x.password===x.current))return reply(422)
 const target=await lookup(env,x.user)
 // rev nhận diện lần chỉnh sửa mà biểu mẫu đã đọc. Nếu hai tab cùng sửa, yêu cầu đến sau với rev cũ nhận 409 để tải lại thay vì ghi đè.
 if(x.create?!!target:(!target||x.rev!==target.rev))return reply(409)
 const salt=rand()
 const secret=x.password?salt+'.'+await seal(x.password,salt,env):target.pass
 const rootGuard="EXISTS (SELECT 1 FROM accounts WHERE user='demoadmin' AND rev=?)"
 const result=x.create?
   await db(env,"INSERT OR IGNORE INTO accounts(user,role,pass,enabled) SELECT ?,?,?,? WHERE "+rootGuard+" AND (SELECT COUNT(*) FROM accounts)<50",x.user,x.role,secret,+x.enabled,auth.rev).run():
   await db(env,'UPDATE accounts SET role=?,pass=?,enabled=?,rev=rev+1 WHERE user=? AND rev=? AND '+rootGuard,x.role,secret,+x.enabled,x.user,x.rev,auth.rev).run()
 if(result.meta.changes!==1)return reply(409)
 return json(200,{reauth:self},self?cookie('',0):{})
}
// Cổng vào HTTP. Sau khi tách đường dẫn, mỗi nhánh xác định cách xác thực, dữ liệu được đọc và kiểu phản hồi.
async function serve(req,env,ctx){
 const url=new URL(req.url),path=url.pathname,origin=req.headers.get('Origin')
 if(url.protocol!=='https:')return reply(400)
 // Zalo gọi webhook từ máy chủ của họ, không có phiên trình duyệt. Kiểm tra khóa webhook trước khi xử lý tin nhắn ghép người nhận.
 if(path==='/api/zalo-hook'&&req.method==='POST'){
  const secret=req.headers.get('X-Bot-Api-Secret-Token')||''
  if(!env.ZALO_HOOK||!env.ZALO_BOT||!/^[0-9a-f]{64}$/.test(secret)||!eq(secret,env.ZALO_HOOK))return reply(403)
  if(Number(req.headers.get('Content-Length'))>131072)return reply(413)
  let e
  try{e=await req.json()}catch{return reply(400)}
  if(e?.message)await receive(env,e)
  return json(200,{ok:true})
 }
 if(req.method==='POST')return post(req,env,path)
 if(req.method!=='GET')return reply(405)
 const asset=Object.hasOwn(files,path)&&!path.endsWith('.html')
 if(asset&&!['/manage.js','/panel.js','/energy.js','/controls.js','/panel.css'].includes(path))return file(path,true)
 const auth=await session(req,env)
 // /api/energy đọc số liệu theo giờ, /api/events đọc nhật ký, /api/settings đọc cấu hình. Các API này đọc thông tin đã lưu, không ra lệnh đo mới.
 if(['/api/energy','/api/events','/api/settings'].includes(path)){
  if(!auth)return reply(401)
  const data=path==='/api/energy'?await archive(env,url):path==='/api/events'?await events(env):await readConfig(env)
  return data?json(200,data):reply(400)
 }
 if(path==='/api/dryer'){
  if(!auth)return reply(401)
  if(auth.role!=='admin'||auth.user!==admin)return reply(403)
  return json(200,await settings(env))
 }
 if(path==='/api/users'){
  if(!auth)return reply(401)
  if(auth.role!=='admin')return reply(403)
  const list=await env.USERS.prepare("SELECT user,role,enabled,rev FROM accounts ORDER BY role='admin' DESC,user ASC").all()
  return json(200,{users:list.results})
 }
 if(path==='/stream'){
  // Chỉ nâng cấp kết nối cùng nguồn lên WebSocket. Worker giữ kết nối MQTT, trình duyệt chỉ nhận dữ liệu đã được kiểm tra.
  if(!auth)return reply(401)
  if(origin!==url.origin||req.headers.get('Upgrade')?.toLowerCase()!=='websocket')return reply(403)
  const [client,server]=Object.values(new WebSocketPair())
  server.accept()
  try{
   const tcp=connect({hostname:env.HOST,port:8883},{secureTransport:'on'})
   const record=recorder(env)
   // Mỗi bản tin hợp lệ có thể cập nhật lịch sử và bộ theo dõi máy sấy. Khâu lưu trữ và khâu hiển thị báo lỗi riêng để tránh nhầm mất lịch sử với mất số đo.
   const observe=async val=>{
    const cfg=await record(val)
    if(val.kind==='sample'){
     const d=await monitor(env,val)
     if(d)server.send(JSON.stringify(d))
    }
    return cfg
   }
   bridge(tcp,server,env.READER_PASSWORD,auth.expiry,async()=>!!await session(req,env),observe).catch(()=>{try{server.close(1011)}catch{}})
  }catch{server.close(1011)}
  return new Response(null,{status:101,webSocket:client})
 }
 // Nút thu mẫu chuyển tới trạm cục bộ ở cổng 8795 trên máy người mở trang. Nếu trạm Python chưa chạy, trang thu sẽ không kết nối dù web vẫn nhận MQTT.
 if(path==='/thu'){
  if(!auth)return reply(401)
  if(auth.role==='viewer')return reply(403)
  return reply(302,'','text/plain',{'Location':'http://127.0.0.1:8795/#record'})
 }
 if(path==='/session')return reply(auth?200:401)
 // Ghép nội dung theo vai trò đã xác minh. Người xem chỉ cần theo dõi, người thu mẫu có thêm đường dẫn trạm, quản trị viên có công cụ cấu hình.
 if(['/','/dashboard','/login','/dang-nhap'].includes(path)){
  if(path==='/dashboard'&&!auth)return reply(401)
  const elevated=auth?.role==='admin'&&auth?.user===admin
  const canCapture=!!auth&&auth.role!=='viewer'
  const render=(source,fields)=>source.replace(/<!--([a-z]+)-->/g,(_,key)=>fields[key]||'')
  const panel=auth?render(files['/panel.html'],{
    role:roles[auth.role],user:auth.user,
    capture:canCapture?files['/capture.html']:'',
    manage:elevated?files['/manage.html']:'',
    settings:elevated?files['/settings.html']:'',
    account:elevated?files['/account.html']:'',
    usb:canCapture?files['/usb.html']:''
  }):files['/login.html']
  const shell=render(files['/index.html'],{
    mode:auth?'member':'guest',panel,
    action:auth?'Mở giám sát':'Đăng nhập',
    link:auth?'#giam-sat':'#dang-nhap',
    private:auth?'<link href="/panel.css" rel="stylesheet"><script type="module" src="/panel.js"></script>':'<script src="/login.js" defer></script>',
    repo:elevated?files['/repo.html']:''
  })
  return reply(200,shell,'text/html; charset=UTF-8')
 }
 if(!asset)return reply(404)
 if(!auth)return reply(401)
 if(['/manage.js','/controls.js'].includes(path)&&auth.role!=='admin')return reply(403)
 return file(path,false)
}
// Tài nguyên nhị phân và văn bản cần kiểu nội dung phù hợp. Khi sửa giao diện hãy chỉnh trong ui rồi đóng gói lại bằng bundle.py.
function file(path,isPublic){
 const t=path.split('.').pop(),raw=files[path]
 const bytes=['webp','png','woff2'].includes(t)
 const type=({webp:'image/webp',png:'image/png',woff2:'font/woff2',css:'text/css',js:'text/javascript',svg:'image/svg+xml',txt:'text/plain'})[t]
 if(!type)return reply(404)
 const cache=isPublic?{'Cache-Control':bytes?'public, max-age=604800':'public, max-age=300'}:{}
 return reply(200,bytes?(Uint8Array.fromBase64?Uint8Array.fromBase64(raw):Uint8Array.from(atob(raw),c=>c.charCodeAt(0))):raw,type+(bytes?'':'; charset=UTF-8'),cache)
}
export default {
 // Tác vụ định kỳ của Cloudflare chạy ngay cả khi không ai mở trang. Mỗi lần chạy đọc bộ đếm của bo qua MQTT bảo mật.
 async scheduled(event,env,ctx){
  let saved=false,outcome='timeout'
  try{
   const tcp=connect({hostname:env.HOST,port:8883},{secureTransport:'on'})
   await readCounter(tcp,env.READER_PASSWORD,23000,async (m,first)=>{
    // Ghi mốc đầu tiên của đợt đọc để tránh cộng nhiều lần. Khi đang quay thử, tiếp tục quan sát mốc nhắc trong khoảng thời gian được cấu hình.
    if(first){
     await saveTick(env,event.scheduledTime,m,'ok')
     saved=true
    }
    const d=await monitor(env,m)
    return d?.filmUntil>Date.now()
   })
  }catch{outcome='unavailable'}
  // Hết thời gian chờ hoặc không liên lạc được thì ghi trạng thái thu thập. Gán 0 Wh ở đây sẽ khiến mất kết nối trông giống như tắt tải.
  if(!saved)await saveTick(env,event.scheduledTime,null,outcome)
 },
 async fetch(req,env,ctx){
 try{return await serve(req,env,ctx)}catch{
  console.error(JSON.stringify({event:'request_failure',method:req.method}))
  return reply(503,'Dịch vụ tạm thời chưa sẵn sàng.')
 }
}}
