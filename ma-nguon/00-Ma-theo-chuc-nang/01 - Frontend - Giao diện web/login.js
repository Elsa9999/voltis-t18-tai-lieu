// Frontend · Giao diện web   /   Bản 19/12   /   login.js
// Điều khiển biểu mẫu đăng nhập. Trình duyệt gửi yêu cầu, còn kết luận phiên có hợp lệ hay không do Worker trả về.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
const $=id=>document.getElementById(id)
// Nút mắt chỉ thay đổi cách hiển thị ký tự. Việc xác minh tài khoản do máy chủ thực hiện.
$('peek').onclick=()=>{
 const h=$('pwd').type==='password'
 $('pwd').type=h?'text':'password'
 $('peek').querySelector('use').setAttribute('href','/icons.svg#'+(h?'eye-off':'eye'))
 $('peek').setAttribute('aria-label',h?'Ẩn mật khẩu':'Hiện mật khẩu')
}
// Gửi biểu mẫu một lần và chờ phản hồi. Chỉ chuyển về trang chính sau khi máy chủ đã cấp phiên thành công.
$('login').onsubmit=async ev=>{
 ev.preventDefault()
 $('error').textContent='';$('submit').disabled=true
 try{
  const r=await fetch('/login',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({user:$('user').value.trim(),password:$('pwd').value})})
  // Khi xác thực thành công, xóa giá trị trên biểu mẫu rồi chuyển về trang chính. Khi thất bại, phân biệt giới hạn tần suất và sai thông tin.
  if(r.ok){$('login').reset();location.replace('/');return}
  $('error').textContent=r.status===429?'Vui lòng thử lại sau một phút.':r.status===401?'Tài khoản hoặc mật khẩu chưa đúng.':'Chưa thể đăng nhập. Hãy tải lại trang.'
 }catch{$('error').textContent='Kiểm tra kết nối Internet và thử lại.'}
 $('submit').disabled=false
}
