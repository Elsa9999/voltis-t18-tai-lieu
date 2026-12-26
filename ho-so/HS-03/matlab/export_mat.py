# MATLAB · Phân tích tín hiệu   /   export_mat.py
# Mục đích · Chuẩn bị dữ liệu và hệ số cho MATLAB, giữ riêng nhãn để không đưa đáp án vào tệp đầu vào.
# Đầu vào · Dữ liệu đo và các bộ hệ số đã xuất từ Python.
# Đầu ra · Tệp và lịch phát lại ở dạng MATLAB đọc được.
# Kiểm kích thước ma trận, thứ tự cột và đơn vị trước khi đọc phép biến đổi tín hiệu.
"""Only convert the frozen numeric tables. No predictions or classes are exported to .mat."""
# Chuẩn bị dữ liệu cho MATLAB. Chỉ chuyển bảng hệ số đã học và lịch nhóm.
# Thực hiện ở bản sao vì lệnh sẽ tạo hoặc ghi lại tệp trong check/mat.
from pathlib import Path
import numpy as np,scipy.io as io,hashlib,json,csv
# Tìm thư mục gốc của bộ mã từ vị trí tệp, độc lập với thư mục chạy lệnh.
R=Path(__file__).resolve().parents[1]
# Chuẩn bị tệp hệ số và danh sách phát lại mà MATLAB đọc. Giữ đúng thứ tự mảng và mốc bắt đầu chuỗi khi
# đổi định dạng.
def run():
    # MATLAB đọc tuần tự signal.bin. Nếu thiếu, lấy mảng adc từ bộ dữ liệu nén.
    a=R/'samples'/'signal.bin'
    # Kiểu <i2 lưu mỗi số trên 2 byte có dấu, byte thấp trước.
    if not a.exists():np.load(a.with_name('ADC-A-H.npz'))['adc'].astype('<i2').tofile(a)
    # So dấu vân tay dữ liệu với hồ sơ T18 trước khi chuyển bộ hệ số.
    lock=json.loads((R/'LOCK-T18.json').read_text('utf-8'))
    assert lock['adc_sha256']==hashlib.sha256(a.read_bytes()).hexdigest()
    # Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
    out=R/'check'/'mat';out.mkdir(exist_ok=True,parents=True)
    # Xử lý bộ hệ số cố định trước, sau đó đến từng bộ dùng cho đánh giá tách nhóm.
    for p in [R/'T18',*sorted((R/'samples/folds').glob('*'))]:
        # bridge chứa các tâm chuyển đổi dùng trong nhánh sấy 4 và 5 của t18_predict.
        w=dict(np.load(p/'weights.npz',allow_pickle=False));w['bridge']=np.load(p/'transfer.npz')['centers']
        # Tên ABCDEFG là tên bộ hệ số cố định trong lịch, tương ứng các đợt A–G.
        name='ABCDEFG'if p.name=='T18'else p.name
        # Ép vectơ một chiều thành hàng để phép nhân ma trận trong MATLAB đúng chiều.
        io.savemat(out/(name+'.mat'),w,oned_as='row',do_compression=True)
        # Đọc lại từng tệp .mat và yêu cầu giá trị số khớp tuyệt đối với bản trước khi chuyển.
        v=io.loadmat(out/(name+'.mat'))
        for k,x in w.items():assert np.array_equal(np.atleast_2d(x),v[k])
    # Group boundaries and weight choices are evaluation metadata, separate from MATLAB input.
    # Tạo ba lịch đánh giá. Chỉ đọc mã đợt và nguồn hệ số, không xuất nhãn tải.
    for t in ['ref','site','session']:
        a=list(csv.DictReader((R/'check'/('oracle_'+t+'.csv')).open(encoding='utf-8-sig')))
        # Giới hạn việc sử dụng tệp trong khối này để đóng tài nguyên kể cả khi có lỗi trong lúc đọc hoặc
        # ghi.
        with (out/(t+'.txt')).open('w',encoding='ascii')as f:
            # Mỗi đợt A–H phải dùng một nguồn hệ số duy nhất. Ghi tên và số lượt
            # để run_t18 biết khi nào cần nạp hệ số và xóa bộ nhớ lịch sử.
            for e in 'ABCDEFGH':
                b=[r['src']for r in a if r['ep']==e];assert len(set(b))==1
                f.write(b[0]+' '+str(len(b))+'\n')
# Chỉ thực thi khi gọi trực tiếp tệp này.
if __name__=='__main__':run()
