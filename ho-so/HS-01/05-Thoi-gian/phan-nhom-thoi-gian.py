# Kiểm thử · Đối chiếu   /   phan-nhom-thoi-gian.py
# Mục đích · Phân nhóm thời gian xử lý của các lượt. Xem mức điển hình và tình huống chậm của từng nhóm
# trước khi đánh giá nhịp cập nhật.
# Đầu vào · Các mốc thời gian của những lượt xử lý đã ghi.
# Đầu ra · Phân bố thời gian theo nhóm để đọc cả mức điển hình và trường hợp lâu hơn.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Đọc nhật ký gốc 17/12 theo mã xuất ra, không sử dụng mã này như nhãn đúng."""
from pathlib import Path
import re,csv,statistics
# Tạo root từ các thành phần Path.
root=Path(__file__).resolve().parents[2]
# Tạo out từ các thành phần root.
out=root/'08-Thu-nghiem-rieng/05-Thoi-gian'
p=next((root/'05-Ma-nguon-T18/live/timing/after').glob('*.txt'))
raw=p.read_text('utf8',errors='ignore').splitlines()
values=[]
# Định dạng giá trị để người đọc xem đúng số lẻ, nhãn hoặc đơn vị. Xem đầu vào trước bước này khi cần lại
# độ chính xác ban đầu.
def fmt(n):
 return 'an' if n==-1 else f'{n//28}{n//14%2}{n//7%2}{n%7}'
# Mỗi vòng cập nhật (k, line) theo thứ tự của tập đầu vào.
for k,line in enumerate(raw,1):
 m=re.search(r'VOLTIS_CORE .*?shown_id=(-?\d+).*?core_us=(\d+)',line)
 if m:
  i,t=map(int,m.groups());values.append([k,fmt(i),i,t])
# Kiểm tra ràng buộc trên values. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert len(values)==74
with (out/'Thoi-gian-tung-luot.csv').open('w',encoding='utf-8-sig',newline='')as f:
 w=csv.writer(f);w.writerow(['dong_nhat_ky','ma_xuat','id_xuat','core_us']);w.writerows(values)
with (out/'Thoi-gian-theo-ma.csv').open('w',encoding='utf-8-sig',newline='')as f:
 # Ghi một hàng theo cấu trúc đã chọn. Đối chiếu các vị trí với tiêu đề để tìm đơn vị và vai trò của từng
 # trường.
 w=csv.writer(f);w.writerow(['ma_xuat','so_luot','nho_nhat_us','trung_vi_us','lon_nhat_us'])
 for i in sorted({v[2]for v in values},key=lambda x:x if x>=0 else 100):
  a=[v[3] for v in values if v[2]==i];row=[fmt(i),len(a),min(a),int(statistics.median(a)),max(a)]
  w.writerow(row);print(*row)
