// Frontend · Giao diện web   /   Bản 20/12   /   results.js
// Dựng phần kết quả từ bảng chốt và hình báo cáo. Những số liệu đã đánh giá phải được tách khỏi luồng đang đo.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
import {table510,table511,table520} from '/tables.js'
import {icon,picture,thumbs} from '/ui.js?fig=r6-32ab'
const panel=()=>document.getElementById('resultsBody')
const ref='https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-'
// Tách tham chiếu bảng khỏi phần dựng giao diện để khi đổi bảng vẫn giữ được đường dẫn về báo cáo.
function reference(id){
 return `<a class="textlink" target="_blank" rel="noopener" href="${ref+id}">Bảng ${id} ${icon('arrow-up-right')}</a>`
}
const nf=n=>n.toLocaleString('vi-VN')
const pct=n=>(100*n/8249).toLocaleString('vi-VN',{minimumFractionDigits:2,maximumFractionDigits:2})+'%'
const score=(name,n,detail)=>`<div class="result-score"><div>${name}</div><strong>${pct(n)}</strong><p>${nf(n)} / 8.249 lượt · ${detail}</p></div>`
const names=['Công ty','Công ty','Công ty','Nhà ở','Nhà ở','Nơi thứ ba','Nơi thứ ba','Nhà ở']
const splits=[
 ['Tách nơi đo','Lần lượt học từ hai địa điểm và đánh giá tại địa điểm còn lại. Các phép đo dùng chung một bộ tủ, cảm biến và phụ tải.'],
 ['Tách đợt đo','Lần lượt giữ lại trọn một đợt trong tám đợt A–H để đánh giá. Những lượt trong đợt giữ lại không tham gia tính hệ số của lần học đó.'],
 ['Hệ số cố định','Phát lại dữ liệu với bộ hệ số trên nguyên mẫu. Có 7.994 trong 8.249 lượt từng tham gia tính hệ số nên đây là phép phát lại, không phải một đợt kiểm mù.']
]
// Cập nhật nội dung hiển thị.
function select(i){
 const s=splits[i],r=table511[i]
 panel().querySelector('#methodText').textContent=s[1]
 panel().querySelector('#methodGrid').innerHTML=score('Bật/tắt cả bốn tải',r[0],'Mục tiêu chính')+score('Đúng đủ mã FLTD',r[1],'Mục tiêu mở rộng')
 panel().querySelector('#methodNote').textContent=`${r[2]} lượt sai bật/tắt, ${r[3]} lượt sai mã và ${r[4]} lượt bị ẩn. Cả hai tỷ lệ đều tính trên 8.249 lượt.`
}
// Dùng số liệu thí nghiệm đã lưu. Không cộng chúng với các lượt đang chạy trên tủ vì hai nguồn có mục đích khác nhau.
function showResults(sub){
 const node=panel()
 const active=sub==='pzem'?1:sub==='gioi-han'?2:0
 document.querySelectorAll('#resultsTabs a').forEach((a,i)=>a.setAttribute('aria-current',i===active?'page':'false'))
 if(active===0){
  node.innerHTML=`<div class="result-header">
   <div><h2>Độ đúng của T18</h2><p class="copy" id="methodText"></p></div>
   <label class="selectbox">Cách kiểm tra<select id="method">${splits.map((s,i)=>`<option value="${i}">${s[0]}</option>`).join('')}</select></label>
  </div>
  <div class="result-grid" id="methodGrid" aria-live="polite"></div>
  <div class="under"><p class="source" id="methodNote"></p>${reference('5.11')}</div>
  <div class="split-content">
  <section><h2>Kết quả theo từng đợt khi tách nơi đo</h2>
  <div class="over"><table><thead><tr><th>Đợt</th><th>Địa điểm</th><th>Lượt đo</th><th>Đúng bật/tắt</th><th>Đúng đủ mã</th></tr></thead>
  <tbody>${table510.map((r,i)=>`<tr><th>${r[0]}</th><td>${names[i]}</td>${r.slice(1,4).map(n=>`<td>${nf(n)}</td>`).join('')}</tr>`).join('')}</tbody>
  <tfoot><tr><th colspan="2">Tổng</th><td>8.249</td><td>8.244</td><td>8.221</td></tr></tfoot></table></div>
  <div class="under"><p class="source">273 phiên thu từ ngày 12 đến 17/12/2026</p>${reference('5.10')}</div></section>
  <aside class="study-note">${picture('setup')}<h3>Cùng một bộ bốn thiết bị</h3><p>Năm lượt sai hoặc thiếu kết quả bật/tắt đều thuộc đợt E và F. Ngoài ra, 23 lượt đúng bật/tắt vẫn sai nấc quạt.</p><a class="textlink" href="#thuc-nghiem/gioi-han">Xem điều kiện áp dụng ${icon('arrow-right')}</a></aside>
  </div>`
  document.getElementById('method').onchange=ev=>select(Number(ev.target.value))
  select(0)
 }else if(active===1){
  node.innerHTML=`<div class="split-content pzem">
   <section><h2>Đối chiếu trên 21 lượt có tải</h2>
   <p class="copy">Ngày 18/12, nhóm so sánh số đo của tủ sau hiệu chỉnh với PZEM-004T ở bảy trạng thái tải ổn định, mỗi trạng thái ba lượt. Điện áp và dòng điện được đối chiếu bằng trung bình hai lần đọc PZEM ở 1,20 s và 1,70 s.</p>
   <div class="over"><table><caption>Chênh lệch tương đối so với PZEM</caption><thead><tr><th>Đại lượng</th><th>Trung bình</th><th>Lớn nhất</th><th>Dưới 1%</th></tr></thead>
   <tbody>${table520.map(r=>`<tr><th>${r[0].replace(/ \(.*/,'')}</th><td>${r[3]}%</td><td>${r[4]}%</td><td>${r[5]}</td></tr>`).join('')}</tbody></table></div>
   <div class="under">${reference('5.20')}</div>
   <p class="copy">Có ba lượt lệch công suất trên 1%, gồm hai lượt chỉ bật đèn và một lượt quạt nấc 1. Bộ sạc laptop dao động quá mức nên không có trong tập 21 lượt này.</p>
   <p class="note-box">PZEM là thiết bị đối chiếu. Kết quả mô tả các điểm đã thử, chưa đủ để xác định độ chính xác trên toàn dải.</p></section>
   <aside>${picture('pzem')}<p class="source">Hình G.2 · Hai biến dòng cùng đo dây pha cấp cho bốn tải. Cả hai thiết bị lấy điện áp tại X1 sau RCBO.</p></aside></div>
   <div class="more"><h2>Bố trí và kết quả đo</h2><div class="thumbs">${thumbs(['compare','sampling','delta','pzem','fanscore','voltage'])}</div></div>`
 }else{
  node.innerHTML=`<div class="split-content limits"><section>
    <h2>Khi nào kết quả có thể thay đổi?</h2>
    <article><h3>Bộ nhớ trống khi vừa cấp nguồn</h3><p>Nhóm phát lại riêng 24 lượt quạt chạy cùng máy sấy chế độ 6. T18 bỏ sót quạt 23 lượt và nhầm nấc một lượt. Chỉ 1/24 lượt đúng bật/tắt và 0/24 lượt đúng đủ mã trong tình huống này.</p><p class="source">Mục 5.6.2 · Thử nghiệm khởi động với lịch sử trống</p></article>
    <article><h3>Đợt H đã dùng để phân tích lỗi</h3><p>Khi tách theo địa điểm, số lượt đúng đủ mã ở H tăng từ 204 với bộ nhận dạng từng lượt G4C lên 251 với T18. Mức cải thiện tập trung ở đợt này, nơi nhóm đã khảo sát lỗi để xây dựng quy tắc. Cần kiểm chứng trên đợt mới chưa dùng khi phát triển.</p>${reference('5.10')}</article>
    <article><h3>Thay đổi thiết bị hoặc cảm biến</h3><p>Cả ba địa điểm dùng cùng bộ bốn tải và một tủ đo. Chưa thể suy ra độ đúng cho mẫu quạt khác, bo mạch khác hoặc một tải chưa huấn luyện. Độ lợi và pha của kênh đo ảnh hưởng đến kết quả.</p>${reference('5.15')}</article></section>
    <aside class="study-note">${picture('tft')}<h3>Phạm vi của nguyên mẫu</h3><p>VOLTIS báo trạng thái của bốn phụ tải đã khảo sát và đo điện năng của cả nhánh. Việc tách riêng công suất, phát hiện tải lạ và nhận biết bất thường của từng thiết bị vẫn cần nghiên cứu.</p></aside></div>`
 }
}
export {showResults}
