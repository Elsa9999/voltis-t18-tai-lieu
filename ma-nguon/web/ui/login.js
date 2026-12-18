const $=id=>document.getElementById(id)
$('peek').onclick=()=>{
 const h=$('pwd').type==='password'
 $('pwd').type=h?'text':'password'
 $('peek').querySelector('use').setAttribute('href','/icons.svg#'+(h?'eye-off':'eye'))
 $('peek').setAttribute('aria-label',h?'Ẩn mật khẩu':'Hiện mật khẩu')
}
$('login').onsubmit=async ev=>{
 ev.preventDefault()
 $('error').textContent='';$('submit').disabled=true
 try{
  const r=await fetch('/login',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({user:$('user').value.trim(),password:$('pwd').value})})
  if(r.ok){$('login').reset();location.replace('/');return}
  $('error').textContent=r.status===429?'Vui lòng thử lại sau một phút.':r.status===401?'Tài khoản hoặc mật khẩu chưa đúng.':'Chưa thể đăng nhập. Hãy tải lại trang.'
 }catch{$('error').textContent='Kiểm tra kết nối Internet và thử lại.'}
 $('submit').disabled=false
}
