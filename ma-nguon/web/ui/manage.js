(()=>{
'use strict'
const q=id=>document.getElementById(id)
const dlg=q('users'),form=q('account-edit'),msg=q('account-info'),list=q('account-list')
const labels={viewer:'Chỉ xem',collector:'Thu mẫu',admin:'Quản trị'}
let current=null,busy=false
function notice(text,err=false){msg.textContent=text;msg.classList.toggle('danger',err)}
function reset(){
 form.reset()
 for(const id of ['next-pass','repeat-pass','admin-confirm'])q(id).value=''
 form.hidden=true;list.hidden=false;current=null;notice('')
}
function edit(row){
 reset()
 current=row
 const own=row?.role==='admin'
 form.hidden=false;list.hidden=true
 q('editing').textContent=own?'Đổi mật khẩu quản trị. Sau khi lưu, bạn cần đăng nhập lại.':row?'Lưu thay đổi sẽ kết thúc các phiên của tài khoản này.':'Tạo tài khoản cho một người sử dụng trạm.'
 q('account-name').value=row?.user||''
 q('account-name').readOnly=!!row
 q('name-tip').hidden=!!row
 q('assign').hidden=own
 q('allow').checked=!row||!!row.enabled
 q('access-level').value=row?.role||'viewer'
 q('pass-tip').textContent='Tối thiểu 15 ký tự.'+(own||!row?'':' Để trống nếu giữ mật khẩu cũ.')
 q('next-pass').required=q('repeat-pass').required=own||!row
 q('save-member').textContent=own?'Đổi mật khẩu':row?'Lưu thay đổi':'Tạo tài khoản'
 dlg.scrollTop=0
 q(own?'next-pass':row?'access-level':'account-name').focus()
}
async function populate(text=''){
 reset()
 notice('Đang tải danh sách…')
 q('members').replaceChildren()
 try{
  const r=await fetch('/api/users')
  if(r.status===401)return location.replace('/')
  if(!r.ok)throw new Error()
  const data=await r.json()
  for(const u of data.users){
   const row=document.createElement('div'),info=document.createElement('div'),name=document.createElement('b'),role=document.createElement('span'),action=document.createElement('button')
   name.textContent=u.user
   role.textContent=labels[u.role]+(u.enabled?'':' · Đã khóa')
   role.className=u.enabled?'':'danger'
   info.append(name,role)
   action.type='button';action.textContent=u.role==='admin'?'Đổi mật khẩu':'Chỉnh sửa'
   action.setAttribute('aria-label',action.textContent+' · '+u.user)
   action.onclick=()=>edit(u)
   row.append(info,action);q('members').append(row)
  }
  notice(text)
 }catch{notice('Chưa tải được danh sách. Hãy mở lại mục Tài khoản.',true)}
}
q('manage').onclick=()=>{dlg.showModal();populate()}
q('exit-users').onclick=()=>{if(!busy)dlg.close()}
dlg.oncancel=e=>{if(busy)e.preventDefault()}
dlg.onclose=reset
q('cancel-member').onclick=()=>{if(!busy)reset()}
q('add-member').onclick=()=>edit(null)
form.onsubmit=async ev=>{
 ev.preventDefault()
 if(busy)return
 const own=current?.role==='admin'
 const body={user:q('account-name').value,role:own?'admin':q('access-level').value,enabled:own||q('allow').checked,password:q('next-pass').value,current:q('admin-confirm').value,create:!current,rev:current?.rev}
 if(body.password!==q('repeat-pass').value)return notice('Hai lần nhập mật khẩu mới chưa khớp.',true)
 if(body.password&&body.current===body.password)return notice('Chọn mật khẩu khác mật khẩu quản trị hiện tại.',true)
 busy=true;q('save-member').disabled=true;notice('Đang lưu…')
 try{
  const r=await fetch('/api/users',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)})
  q('admin-confirm').value=''
  if(r.status===401)return location.replace('/')
  if(!r.ok){
   const errors={400:'Kiểm tra tên và quyền truy cập.',403:'Mật khẩu quản trị chưa đúng hoặc phiên không còn quyền.',409:'Tên đã tồn tại, thông tin vừa thay đổi hoặc danh sách đã đủ 50 tài khoản. Mở lại danh sách để kiểm tra.',422:'Chọn mật khẩu mới có ít nhất 15 ký tự.',429:'Vui lòng thử lại sau một phút.'}
   return notice(errors[r.status]||'Chưa xác nhận được thay đổi. Mở lại danh sách để kiểm tra.',true)
  }
  if((await r.json()).reauth){reset();location.replace('/');return}
  await populate((body.create?'Đã tạo ':'Đã cập nhật ')+body.user+'.')
 }catch{notice('Không nhận được phản hồi. Mở lại danh sách để kiểm tra.',true)}
 finally{busy=false;q('save-member').disabled=false}
}
})()
