// Frontend · Giao diện web   /   Bản 20/12   /   ui.js
// Tiện ích chọn phần tử, hiển thị số, đơn vị và ảnh dùng chung. Tập trung định dạng để cùng một số đo không bị diễn giải khác nhau ở hai trang.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
import {figures} from '/library.js?fig=r6-32ab'
// Các hàm dùng chung giúp trang giới thiệu và màn hình sau đăng nhập dùng cùng tên hình, cách hiện đơn vị và biểu tượng.
const by=id=>document.getElementById(id)
const icon=k=>`<svg class="ico" aria-hidden="true"><use href="/icons.svg#${k}"/></svg>`
const figureRef=f=>(f[0].startsWith('F.')?'Mục ':'Hình ')+f[0]
const figureSrc=k=>'/'+k+'.webp?v='+figures[k][7]
function picture(key){
 const f=figures[key]
 return `<button type="button" class="picture" data-zoom="${key}" aria-label="Phóng to ${f[1]}"><img src="${figureSrc(key)}" alt="${f[1]}" loading="lazy"><span>${icon('expand')}</span></button>`
}
function thumbs(keys){
 return keys.map(k=>{
  const f=figures[k]
  return `<button type="button" class="thumb" data-zoom="${k}"><span class="thumb-img"><img loading="lazy" src="${figureSrc(k)}" alt="">${icon('expand')}</span><span class="source">${figureRef(f)} · tr. ${f[5]||f[3].split('tr. ')[1]}</span><strong>${f[1]}</strong></button>`
 }).join('')
}
function label(m,i){
 const value=m?.loads?.[i]
 if(value==null)return 'Chưa rõ'
 if(!value)return 'Tắt'
 if(m.levels&&i===0)return 'Nấc '+m.levels[0]
 if(m.levels&&i===3)return 'Chế độ '+m.levels[3]
 return 'Bật'
}
const cell=(value,places=0)=>typeof value!=='number'||!Number.isFinite(value)?'—':value.toLocaleString('vi-VN',{minimumFractionDigits:places,maximumFractionDigits:places})
const time=t=>new Date(t).toLocaleTimeString('vi-VN',{timeZone:'Asia/Ho_Chi_Minh',hour12:false})
function download(data,name){
 const link=document.createElement('a')
 const url=URL.createObjectURL(new Blob(['\uFEFF',data],{type:'text/csv;charset=utf-8'}))
 link.href=url;link.download=name;link.click()
 setTimeout(()=>URL.revokeObjectURL(url),1500)
}
export {figureRef,figureSrc,by,icon,picture,thumbs,label,cell,time,download}
