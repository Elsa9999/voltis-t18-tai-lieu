# Đối chiếu kết quả MATLAB với Python sau khi phát lại đủ ba cấu hình.
# MATLAB · Phân tích tín hiệu   /   compare_mat.py
# Mục đích · Đối chiếu kết quả MATLAB với Python và chấm theo nhãn. Hai chương trình cùng trả một mã sai
# vẫn có thể khớp nhau.
# Đầu vào · Bảng dự đoán của MATLAB và kết quả đối chiếu theo cùng thứ tự mẫu.
# Đầu ra · Các trường khác nhau giữa hai cách tính nếu có. Độ khớp giữa chương trình và tỷ lệ đúng theo
# nhãn là hai phép kiểm riêng.
# Kiểm kích thước ma trận, thứ tự cột và đơn vị trước khi đọc phép biến đổi tín hiệu.
from pathlib import Path
import csv,json,numpy as np
# Dữ liệu tham chiếu ở check, kết quả cần kiểm tra ở check/mat.
C=Path(__file__).resolve().parents[1]/'check'
# Ghép các dòng MATLAB với kết quả chuẩn theo thứ tự bản ghi, kiểm mã quyết định và chênh lệch số ở từng
# đặc trưng.
def calc(t):
    # Ghép hai bảng theo thứ tự phát lại. Cột i cũng được so để phát hiện lệch hàng.
    x=list(csv.DictReader((C/('oracle_'+t+'.csv')).open(encoding='utf-8-sig')))
    y=list(csv.DictReader((C/'mat'/('mat_'+t+'.csv')).open()))
    # Mỗi phép thử cần đủ 8.249 lượt, kể cả lượt ẩn.
    assert len(x)==len(y)==8249
    z={'n':len(x)}
    # Duyệt các cột MATLAB xuất ra. Nhãn y chỉ có trong bảng tham chiếu.
    for k in y[0]:
        # Tính hiệu từng cặp. Không chấp nhận giá trị vô hạn hoặc thiếu dưới dạng NaN.
        r=np.array([float(p[k])-float(q[k]) for p,q in zip(x,y)])
        assert np.isfinite(r).all()
        # Với điểm, tỷ số áp và tần số, lưu sai lệch tuyệt đối lớn nhất.
        if k in ('x','p','pc','lamp','u','f'):z[k+'_max']=float(abs(r).max())
        # Với mã, chỉ số và cờ, đếm số hàng không khớp chính xác.
        else:z[k+'_different']=int(np.count_nonzero(r))
    # So với nhãn đặt để đánh giá đúng sai. Hai bản có thể cùng trả một mã sai.
    z['right']=sum(a['y']==b['t18']for a,b in zip(x,y))
    print(t,z)
    # Ghi JSON để tra lại cả trong trường hợp một kiểm tra bên dưới thất bại.
    (C/'mat'/('mat_'+t+'.json')).write_text(json.dumps(z,indent=2)+'\n','utf8')
    # Mã và cờ phải trùng hoàn toàn. Sai lệch số thực phải nhỏ hơn 1 phần triệu.
    assert all(v==0 for k,v in z.items()if k.endswith('_different'))
    assert all(v<1e-6 for k,v in z.items()if k.endswith('_max'))
# Chỉ vào luồng chính khi chạy trực tiếp tệp. Khi nhập làm thư viện, nơi gọi có thể chọn từng hàm cần
# dùng.
if __name__=='__main__':
    # ref dùng hệ số cố định, site tách nơi đo, session tách đợt.
    for tag in ['ref','site','session']:calc(tag)
