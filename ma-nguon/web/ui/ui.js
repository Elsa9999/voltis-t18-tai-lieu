import {figures} from '/library.js'
const by=id=>document.getElementById(id)
const icon=k=>`<svg class="ico" aria-hidden="true"><use href="/icons.svg#${k}"/></svg>`
function picture(key){
 const f=figures[key]
 return `<button type="button" class="picture" data-zoom="${key}" aria-label="Phóng to ${f[1]}"><img src="/${key}.webp" alt="${f[1]}" loading="lazy"><span>${icon('expand')}</span></button>`
}
function thumbs(keys){
 return keys.map(k=>{
  const f=figures[k]
  return `<button type="button" class="thumb" data-zoom="${k}"><span class="thumb-img"><img loading="lazy" src="/${k}.webp" alt="">${icon('expand')}</span><span class="source">Hình ${f[0]} · ${f[2]}</span><strong>${f[1]}</strong></button>`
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
export {by,icon,picture,thumbs,label,cell,time,download}
