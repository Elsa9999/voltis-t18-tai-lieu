// Frontend · Giao diện web   /   Bản 20/12   /   common.js
// Điều hướng phần giới thiệu và tra hình. Dùng mã hình chung để mở đúng chú thích, ảnh và trang của báo cáo.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
import {figures,components,phases,loads,options,codes} from '/library.js?fig=r6-32ab'
import {by,icon,picture,thumbs,figureRef,figureSrc} from '/ui.js?fig=r6-32ab'
import {showResults} from '/results.js?fig=r6-32ab'
const member=document.body.dataset.mode==='member'
const pages=['tong-quan','cau-tao','cong-nghe','thuc-nghiem','tai-lieu']
const titles=['Giám sát điện năng','Cấu tạo thiết bị','Công nghệ T18','Thực nghiệm','Tài liệu']
const appPages=['giam-sat','dien-nang','phu-tai','canh-bao']
let lastRoute,returnHash='#tong-quan'
// Cập nhật trạng thái mục đang xem và lựa chọn trên thiết bị nhỏ từ cùng thông tin điều hướng.
function setNav(state){
 by('mobileNav').setAttribute('aria-expanded',state)
 by('publicNav').classList.toggle('open',state)
 by('mobileNav').innerHTML=icon(state?'x':'menu')
 by('mobileNav').setAttribute('aria-label',state?'Đóng mục lục':'Mở mục lục')
}
by('mobileNav').onclick=()=>setNav(!by('publicNav').classList.contains('open'))
document.addEventListener('keydown',e=>{if(e.key==='Escape')setNav(false)})
document.addEventListener('click',e=>{
 if(!e.target.closest('#mobileNav'))setNav(false)
 const target=e.target.closest('[data-zoom]')
 if(target)openFig(target.dataset.zoom)
})
if(!member){
 const dlg=by('access')
 by('closeLogin').onclick=()=>dlg.close()
 dlg.addEventListener('close',()=>{
  by('login').reset();by('error').textContent=''
  by('pwd').type='password';by('peek').innerHTML=icon('eye');by('peek').setAttribute('aria-label','Hiện mật khẩu')
  if(location.hash==='#dang-nhap'||!location.hash)history.replaceState(null,'','/'+returnHash)
  document.title='VOLTIS | '+titles[Math.max(0,pages.indexOf(returnHash.slice(1).split('/')[0]))]
 })
}
// Cập nhật nội dung hiển thị. Gắn thao tác vào sự kiện giao diện.
function decode(){
 const data=[1,0,1,0]
 by('decoder').innerHTML=`<div class="codes">${codes.map((c,i)=>`<label><span>${c} · ${loads[i]}</span><select aria-label="${loads[i]}" data-place="${i}">${options[i].map((x,k)=>`<option value="${k}" ${k===data[i]?'selected':''}>${k} · ${x}</option>`).join('')}</select></label>`).join('')}</div>
 <div class="readcode"><div><small>Mã FLTD</small><output id="fltd" aria-live="polite"></output></div><button class="quiet" id="resetCode">${icon('rotate-ccw')} Về ví dụ</button></div><p class="source">Bảng 1.2 · Minh họa quy ước mã, độc lập với tủ đo.</p>`
 const controls=[...by('decoder').querySelectorAll('select')]
 // Mỗi hình có vùng phóng và vị trí riêng. Giới hạn thao tác để người dùng không kéo mất toàn bộ hình khỏi màn hình.
 const change=()=>{by('fltd').value=controls.map(s=>s.value).join('')}
 controls.forEach(s=>s.onchange=change)
 by('resetCode').onclick=()=>{controls.forEach((s,i)=>s.value=data[i]);change()}
 change()
}
decode()
const modal=by('lightbox')
let factor=1
// Cập nhật nội dung hiển thị.
function zoomTo(next){
 const wrap=by('zoomWrap'),img=by('zoomImage')
 if(!img.naturalWidth||!wrap.clientWidth)return
 const ratio=img.naturalWidth/img.naturalHeight
 const w=Math.min(wrap.clientWidth-18,(wrap.clientHeight-18)*ratio)
 const position=(s,size,range)=>range>size?(s+size/2)/range:.5
 const x=position(wrap.scrollLeft,wrap.clientWidth,wrap.scrollWidth)
 const y=position(wrap.scrollTop,wrap.clientHeight,wrap.scrollHeight)
 factor=Math.max(1,Math.min(5,next))
 img.style.width=w*factor+'px'
 by('fitZoom').textContent=Math.round(factor*100)+'%'
 by('lessZoom').disabled=factor<=1;by('moreZoom').disabled=factor>=5
 wrap.scrollLeft=x*wrap.scrollWidth-wrap.clientWidth/2
 wrap.scrollTop=y*wrap.scrollHeight-wrap.clientHeight/2
}
// Mở hình theo mã tham chiếu của thư viện. Số hình và số trang lấy cùng nguồn để không trỏ nhầm sang hình có tên gần giống.
function openFig(k){
 const f=figures[k]
 if(!f)return
 const img=by('zoomImage')
 by('zoomTitle').textContent=f[6]||f[1]
 by('zoomSource').textContent=`${figureRef(f)} · ${f[3]}`
 img.alt=f[1];factor=1
 img.onload=()=>zoomTo(1)
 img.src=figureSrc(k)
 by('downloadFig').href=img.src
 by('downloadFig').download='VOLTIS-'+(f[0].startsWith('F.')?'Muc-':'Hinh-')+f[0]+'-'+k+'.webp'
 modal.showModal()
 if(img.complete)zoomTo(1)
 by('closeZoom').focus()
}
by('closeZoom').onclick=()=>modal.close()
by('moreZoom').onclick=()=>zoomTo(factor+.5)
by('lessZoom').onclick=()=>zoomTo(factor-.5)
by('fitZoom').onclick=()=>zoomTo(1)
by('zoomImage').ondblclick=()=>zoomTo(factor>1?1:2)
modal.addEventListener('keydown',e=>{
 if(e.key==='+'||e.key==='=')zoomTo(factor+.5)
 if(e.key==='-')zoomTo(factor-.5)
})
window.addEventListener('resize',()=>{if(modal.open)zoomTo(factor)})
function markTabs(node,index){
 [...node.children].forEach((child,i)=>{
  child.setAttribute('aria-current',i===index?'page':'false')
  if(i===index&&node.scrollWidth>node.clientWidth)node.scrollLeft=child.offsetLeft-node.offsetLeft-12
 })
}
let viewKey=null
// Chọn linh kiện trên sơ đồ rồi hiện mô tả tương ứng. Các vùng chọn giúp liên hệ ảnh tủ thật với ký hiệu trên bản vẽ.
function hardware(sub,index){
 const k=Object.hasOwn(components,sub)?sub:'so-do'
 const names=Object.keys(components)
 const [,img,parts]=components[k],diagram=img==='block',info=figures[img]
 const idx=Number.isInteger(+index)&&parts[+index]?+index:0
 const notFirst=viewKey===k
 if(!notFirst){
  viewKey=k
  by('partsTabs').innerHTML=names.map(t=>`<a href="#cau-tao/${t}">${components[t][0]}</a>`).join('')
  by('partVisual').className=diagram?'diagram':img
  by('partVisual').innerHTML=`<img src="${figureSrc(img)}" alt="${info[1]}">`+parts.map((row,i)=>`<button class="${diagram?'region':'pin'}" aria-label="${row[diagram?4:2]}" data-idx="${i}">${diagram?'':i+1}</button>`).join('')
  by('partSource').textContent='Hình '+info[0]+' · '+info[3]
  by('partZoom').dataset.zoom=img
  by('partIndex').innerHTML=parts.map((row,i)=>`<button data-idx="${i}">${diagram?'':`<b>${i+1}</b>`}${row[diagram?4:2]}</button>`).join('')
  by('partVisual').querySelectorAll('button').forEach((b,i)=>{
   const [x,y,w,h]=parts[i]
   Object.assign(b.style,{left:x+'%',top:y+'%'})
   if(diagram)Object.assign(b.style,{width:w+'%',height:h+'%'})
  })
  document.querySelectorAll('[data-idx]').forEach(b=>b.onclick=()=>{
   const n=+b.dataset.idx
   history.replaceState(null,'','#cau-tao/'+k+'/'+n)
   hardware(k,n)
   if(b.closest('#partVisual')&&matchMedia('(max-width:860px)').matches){
    const box=by('partText').getBoundingClientRect()
    if(box.bottom>innerHeight-25)window.scrollBy({top:Math.min(box.top-80,box.bottom-innerHeight+38),behavior:'smooth'})
   }
  })
 }
 markTabs(by('partsTabs'),names.indexOf(k))
 document.querySelectorAll('[data-idx]').forEach(el=>el.setAttribute('aria-pressed',+el.dataset.idx===idx))
 const [title,tag,txt,other]=parts[idx].slice(diagram?4:2)
 by('partText').innerHTML=`<div class="eyebrow">${icon(diagram?'network':'cpu')} ${tag}</div><h2>${title}</h2><p>${txt}</p><button class="textlink" data-zoom="${other}">${figures[other][1]} ${icon('expand')}</button>`
 if(!notFirst)by('partsExtra').innerHTML=thumbs(({cabinet:['cabplan','wiring','setup'],board:['assembled','schemeadc','schemetft'],block:['zmpt','vmid','spi'],tft:['measure','mqttflow','monitor']})[img])
}
// Dùng danh sách chọn trên màn hình hẹp. Giữ cùng chỉ số giữa thẻ ngang và danh sách để đổi kích thước không làm mất mục.
function mobileTabs(list,picker){
 const s=by(picker),links=by(list).querySelectorAll('a')
 s.innerHTML=[...links].map(a=>'<option value="'+a.hash+'">'+a.textContent+'</option>').join('')
 s.selectedIndex=Math.max(0,[...links].findIndex(a=>a.getAttribute('aria-current')==='page'||a.hash===location.hash))
 s.onchange=()=>location.hash=s.value
}
function technology(sub){
 const ix=Math.max(0,phases.findIndex(row=>row[0]===sub)),r=phases[ix]
 by('flowTabs').innerHTML=phases.map((t,i)=>`<a href="#cong-nghe/${t[0]}">${i+1}. ${t[1]}</a>`).join('')
 markTabs(by('flowTabs'),ix);mobileTabs('flowTabs','flowPicker')
 by('flowVisual').innerHTML=picture(r[2])+`<div class="under"><p class="source">Hình ${figures[r[2]][0]} · ${figures[r[2]][3]}</p><button class="quiet" data-zoom="${r[2]}">${icon('expand')} Phóng to</button></div>`
 by('flowText').innerHTML=`<div class="eyebrow">${r[6]}</div><h2>${r[3]}</h2><p>${r[4]}</p><p>${r[5]}</p><div class="actions">${ix>0?`<a class="iconbtn" aria-label="Bước trước" href="#cong-nghe/${phases[ix-1][0]}">${icon('arrow-left')}</a>`:''}<a class="btn primary" href="${ix===4?'#thuc-nghiem':'#cong-nghe/'+phases[ix+1][0]}">${ix===4?'Xem kết quả':phases[ix+1][1]} ${icon('arrow-right')}</a></div>`
 by('flowExtra').innerHTML=thumbs(['spectrum','harmonic','offset','training','history'].filter(k=>k!==r[2]).slice(0,3))
}
let category='Tất cả'
const reportKeys=Object.keys(figures).filter(k=>figures[k][5])
// Lọc hình theo tên và nhóm, chuẩn hóa chuỗi tìm kiếm để người gõ không dấu vẫn tra được tên tiếng Việt.
function figFilter(){
 const simplify=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replaceAll('đ','d')
 const q=simplify(by('figureQuery').value.trim())
 const pageOnly=q.match(/^(?:tr(?:ang)?\.?)\s*(\d+)$/)
 // Truy vấn số hình cũ 3.2 mở cả hai kênh. Hậu tố a hoặc b chỉ chọn một sơ đồ.
 const terms=q.split(/\s+/).filter(Boolean)
 const keys=reportKeys.filter(k=>{
  const f=figures[k]
  if(category!=='Tất cả'&&f[2]!==category)return false
  if(pageOnly)return +pageOnly[1]===f[5]
  const text=simplify([figureRef(f),...f.slice(1,5),f[6],'trang '+f[5]].join(' '))
  return terms.every(t=>{
   const number=f[0].toLowerCase()
   if(t==='3.2')return number==='3.2a'||number==='3.2b'
   return /^[2-5fg]\.\d+[a-z]?$/.test(t)?number===t:text.includes(t)
  })
 })
 by('figureCount').textContent=category==='Tất cả'&&!q?'33 hình và 2 sơ đồ ở Phụ lục F · Số trang in trong cả hai bản báo cáo':keys.length+' kết quả'
 by('figureGrid').innerHTML=keys.length?thumbs(keys):'<p class="empty">Không tìm thấy hình. Thử số hình, tên linh kiện hoặc số trang.</p>'
 by('clearFigures').hidden=category==='Tất cả'&&!q
}
function browse(sub){
 const tabs=['Tất cả',...new Set(reportKeys.map(k=>figures[k][2]))]
 const target=reportKeys.find(k=>figures[k][0].toLowerCase()===sub?.toLowerCase())
 const field=by('figureQuery')
 category='Tất cả';field.value=target?figures[target][0]:sub==='3.2'?'3.2':''
 by('figureFilters').innerHTML=tabs.map(t=>'<button aria-pressed="false">'+t+'</button>').join('')
 const buttons=by('figureFilters').querySelectorAll('button')
 function pick(type){
  category=type
  for(const c of buttons)c.setAttribute('aria-pressed',String(c.textContent===type))
  figFilter()
 }
 buttons.forEach(b=>b.onclick=()=>pick(b.textContent))
 field.oninput=figFilter
 by('clearFigures').onclick=()=>{field.value='';pick('Tất cả');field.focus()}
 pick('Tất cả')
 if(target)openFig(target)
}
// Tách đường dẫn điều hướng khỏi nội dung. Khi dùng nút quay lại, đọc trạng thái từ URL để mở đúng hình hoặc chủ đề trước.
function route(){
 const path=location.hash.slice(1).split('/'),sub=path[1]
 let section=path[0]||(member?'giam-sat':location.pathname==='/login'||location.pathname==='/dang-nhap'?'dang-nhap':'tong-quan')
 if(section==='noi-dung'){by(member&&by('public').hidden?'stationMain':'noi-dung').focus();return}
 const login=!member&&(section==='dang-nhap'||appPages.includes(section))
 if(login)section=lastRoute||'tong-quan'
 if(!pages.includes(section)&&!(member&&appPages.includes(section)))section=member?'giam-sat':'tong-quan'
 if(!member&&!login&&by('access').open)by('access').close()
 const workspace=member&&appPages.includes(section)
 by('public').hidden=workspace
 if(member)by('workspace').hidden=!workspace
 document.querySelectorAll('[data-page]').forEach(el=>el.hidden=el.dataset.page!==section)
 if(!workspace){
  document.title='VOLTIS | '+titles[pages.indexOf(section)]
  document.querySelectorAll('#publicNav a').forEach(a=>a.setAttribute('aria-current',a.hash==='#'+section?'page':'false'))
  if(section==='cau-tao'&&!login)hardware(sub,path[2])
  if(section==='cong-nghe'&&!login)technology(sub)
  if(section==='thuc-nghiem'&&!login){showResults(sub);mobileTabs('resultsTabs','resultPicker')}
  if(section==='tai-lieu'&&!login)browse(sub)
  if(!login)returnHash=location.hash||'#tong-quan'
 }
 if(lastRoute!==section||(!login&&['cong-nghe','thuc-nghiem'].includes(section)))window.scrollTo(0,0)
 lastRoute=section;setNav(false)
 if(login&&!by('access').open){
  by('access').showModal();by('user').focus()
  document.title='Đăng nhập | VOLTIS'
 }
 document.body.dataset.route=section
 window.dispatchEvent(new CustomEvent('voltis:route',{detail:section}))
}
window.addEventListener('hashchange',route)
window.addEventListener('pageshow',e=>{if(e.persisted)location.reload()})
route()
