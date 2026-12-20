// Kiểm thử · Dữ liệu và đánh giá   /   Bản 19/12   /   roles-check.mjs
// So quyền của từng vai trò khi đọc và khi thay đổi dữ liệu. Việc không nhìn thấy nút quản trị chưa chứng minh API đã chặn thao tác.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
import {DatabaseSync} from 'node:sqlite'
import {pbkdf2Sync,timingSafeEqual,createHash,randomBytes} from 'node:crypto'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {createInterface} from 'node:readline'
crypto.subtle.timingSafeEqual=timingSafeEqual
// Đọc và chuẩn bị bản ghi cho nơi gọi.
const read=n=>readFileSync(new URL(n,import.meta.url),'utf8')
const source=read('worker.mjs').replace("import {connect} from 'cloudflare:sockets'","const connect=()=>{throw Error()}")
 .replace("'./mqtt.mjs'",JSON.stringify(new URL('mqtt.mjs',import.meta.url).href))
 .replace("'./archive.mjs'",JSON.stringify(new URL('archive.mjs',import.meta.url).href))
 .replace("'./assets.mjs'" ,JSON.stringify(new URL('assets.mjs',import.meta.url).href))
 .replace(/'\.\/(dryer|notify)\.mjs'/g,(_,n)=>JSON.stringify(new URL(n+'.mjs',import.meta.url).href))
const worker=(await import('data:text/javascript;base64,'+Buffer.from(source).toString('base64'))).default
const d=new DatabaseSync(':memory:')
d.exec(read('schema.sql'));d.exec(read('extension.sql'));d.exec(read('dryer.sql'))
const USERS={prepare(sql){const q=d.prepare(sql);return {bind(...a){return{all:()=>({results:q.all(...a)}),first:()=>q.get(...a),run:()=>({meta:q.run(...a)})}},all:()=>({results:q.all()}),first:()=>q.get()}},batch:arr=>arr.map(q=>q.run())}
const rand=()=>randomBytes(20).toString('hex')
const owner='demoadmin',current=rand(),viewer=rand(),salt=rand()
const env={USERS,LOGIN_SALT:salt,VERIFIER:createHash('sha256').update(salt+'|demoviewer|'+viewer).digest('hex'),ADMIN_HASH:salt+'.'+pbkdf2Sync(current,salt,100000,32,'sha256').toString('hex'),COOKIE_KEY:rand()}
const origin='https://demo.invalid'
// Gọi dịch vụ qua HTTP. Chuyển dữ liệu thành chuỗi JSON.
async function call(path,cookie='',body,from=origin){
 const headers={cookie,origin:from}
 const data=body?JSON.stringify(body):null
 if(data)Object.assign(headers,{'Content-Type':'application/json','Content-Length':String(Buffer.byteLength(data))})
 return worker.fetch(new Request(origin+path,{method:data?'POST':'GET',body:data,headers}),env,{})
}
async function check(status,...args){const r=await call(...args);assert.equal(r.status,status,args[0]+' '+r.status);return r}
async function login(user,password){return(await check(200,'/login','',{user,password})).headers.get('set-cookie').split(';')[0]}
if(process.argv.includes('ui')){
 if(process.env.FAKE_PAIRED==='yes'){
  d.exec("UPDATE dryer_config SET destination='dummy' WHERE id=1")
  env.ZALO_HOOK='stub';env.ZALO_BOT='stub'
 }
 console.log(JSON.stringify({current}))
 for await(const line of createInterface({input:process.stdin})){
  const {path,cookie,body}=JSON.parse(line)
  const res=await call(path,cookie,body)
  console.log(JSON.stringify({status:res.status,headers:Object.fromEntries(res.headers),raw:Buffer.from(await res.arrayBuffer()).toString('base64')}))
 }
}else{
 const a=await login(owner,current),v=await login('demoviewer',viewer)
 const x={user:'test.opt',password:rand(),current,role:'collector',enabled:true,create:true}
 for(const path of ['/api/energy','/api/events','/api/settings','/api/users','/panel.js','/energy.js','/stream','/thu'])await check(401,path)
 await check(401,'/api/dryer')
 await check(403,'/api/dryer',v)
 await check(200,'/api/dryer',a)
 await check(200,'/api/dryer',a,{action:'code',rev:1})
 await check(403,'/api/settings',v,{current})
 await check(403,'/controls.js',v)
 await check(400,'/api/energy',v)
 await check(200,'/api/events',v)
 await check(200,'/api/settings',v)
 await check(400,'/api/settings',a,{current,vmax:-5,imax:1,price:null,rev:1})
 await check(200,'/api/settings',a,{current,vmax:245,imax:1,price:null,rev:1})
 await check(409,'/api/settings',a,{current,vmax:245,imax:1,price:null,rev:1})
 assert(!(await (await check(200,'/',v)).text()).includes('voltis-usb:'))
 assert((await (await check(200,'/',a)).text()).includes('voltis-usb:'))
 await check(403,'/api/users',v)
 await check(403,'/api/users',v,x)
 await check(403,'/manage.js',v)
 await check(403,'/thu',v)
 await check(302,'/thu',a)
 const data=await(await check(200,'/api/users',a)).json()
 assert.deepEqual(Object.keys(data.users[0]).sort(),['enabled','rev','role','user'])
 // Ghi kết quả bằng cấu trúc trường mà các bước sau sẽ đọc.
 const save=(status,t)=>check(status,'/api/users',a,{...x,...t})
 await save(403,{current:rand()})
 await check(403,'/api/users',a,x,'https://else.invalid')
 await save(400,{role:'admin'})
 await save(422,{password:rand().slice(0,5)})
 await save(400,{role:'admin',user:owner,enabled:false,create:false,rev:1})
 await save(200,{})
 await save(409,{})
 const c=await login(x.user,x.password)
 await check(302,'/thu',c)
 await check(403,'/api/users',c)
 await check(403,'/api/users',c,x)
 const edit={password:'',create:false,rev:1,role:'viewer'}
 await save(200,edit)
 await check(401,'/session',c)
 await save(409,edit)
 const replaced=await login(x.user,x.password)
 await check(403,'/thu',replaced)
 await save(200,{...edit,rev:2,enabled:false})
 await check(401,'/session',replaced)
 await check(401,'/login','',{user:x.user,password:x.password})
 const next=rand()
 await save(200,{create:false,rev:1,role:'admin',user:owner,password:next})
 await check(401,'/session',a)
 await check(401,'/login','',{user:owner,password:current})
 const renewed=await login(owner,next)
 await check(200,'/api/users',renewed)
 await check(200,'/logout',renewed,{})
 await check(401,'/session',renewed)
 d.exec('UPDATE tickets SET expires=0')
 await check(401,'/session',v)
 console.log('OK: admin, collector, viewer, cross-origin, role guard, revision, lock, logout, passwords, expiry')
}
