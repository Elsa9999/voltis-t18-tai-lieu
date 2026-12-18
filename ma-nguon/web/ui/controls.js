import {by} from '/ui.js'
function controls(request,onSaved){
 const f=by('configure'),fields=['vmax','imax','price']
 let modified=false,rev=null,working=false
 const msg=(text,error=false)=>{by('cfgMsg').textContent=text;by('cfgMsg').classList.toggle('danger',error)}
 const display=(cfg,force=false)=>{
  if(!cfg||working)return
  if(modified&&!force){
   if(rev!==cfg.rev)msg('Cài đặt đã đổi ở phiên khác. Chọn Đọc lại cài đặt trước khi sửa.',true)
   return
  }
  rev=cfg.rev;modified=false
  for(const field of fields)by(field).value=cfg[field]==null?'':String(cfg[field]).replace('.',',')
  by('confirmSettings').value='';by('saveConfig').disabled=false
 }
 f.addEventListener('input',()=>{modified=true;msg('')})
 f.closest('details').addEventListener('toggle',e=>{if(!e.target.open)by('confirmSettings').value=''})
 by('resetConfig').onclick=async()=>{
  if(working)return
  try{const c=await request('/api/settings');display(c,true);onSaved(c);msg('Đã đọc cài đặt mới nhất.')}
  catch{msg('Chưa thể đọc cài đặt. Thử lại khi có mạng.',true)}
 }
 f.onsubmit=async ev=>{
  ev.preventDefault()
  if(!rev||working)return
  const data={rev}
  for(const key of fields){
   const raw=by(key).value.trim().replace(',','.')
   const max=key==='price'?10000000:1000
   if(raw&&(!/^\d+(\.\d{1,6})?$/.test(raw)||Number(raw)<=0||Number(raw)>max)){
    by(key).focus();return msg('Nhập số dương tối đa '+max.toLocaleString('vi-VN')+' hoặc để trống. Không dùng dấu tách hàng nghìn.',true)
   }
   data[key]=raw?Number(raw):null
  }
  working=true;by('saveConfig').disabled=true;by('resetConfig').disabled=true
  try{
   const r=await request('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({...data,current:by('confirmSettings').value})})
   working=false;display(r,true);onSaved(r);msg('Đã lưu. Cảnh báo áp dụng cho các mẫu nhận tiếp theo.')
  }catch(err){
   msg(({403:'Kiểm tra mật khẩu quản trị.',409:'Cài đặt đã đổi ở phiên khác. Hãy đọc lại rồi thử lại.',429:'Vui lòng chờ một phút rồi thử lại.'})[err.status]||'Không lưu được. Hãy đọc lại cài đặt.',true)
  }finally{
   by('confirmSettings').value='';working=false;by('saveConfig').disabled=false;by('resetConfig').disabled=false
  }
 }
 return display
}
export {controls}
