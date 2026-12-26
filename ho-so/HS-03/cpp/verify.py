# Kiểm thử · Đối chiếu   /   verify.py
# Mục đích · So quyết định từ chương trình C++ trên máy tính với bảng tham chiếu. Tách việc chấm nhãn
# khỏi chương trình nhận dạng để không lộ kết quả mong đợi.
# Đầu vào · Danh sách tệp, dấu kiểm và bảng kết quả đã xuất.
# Đầu ra · Thông tin khớp hoặc vị trí không khớp của tệp và kết quả được kiểm.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""The host executable never reads labels or exported Python decisions.
Modes differ only by the static coefficients supplied at the session boundary.
"""
from build import B,D,run
from pathlib import Path
import csv,json,sys,hashlib,numpy as np
C=B.parent
# Kiểm điều kiện mà bước tiếp theo giả định đã đúng. Xem đường trả lỗi hoặc dừng sớm khi có dữ liệu không
# đạt.
def verify(tag,execute=True):
    y=list(csv.DictReader((C/f'oracle_{tag}.csv').open(encoding='utf-8-sig')))
    src=C.parent/'samples'/'signal.bin'
    if not src.exists():
        adc=np.load(src.with_name('ADC-A-H.npz'))['adc']
        adc.astype('<i2').tofile(src)
    # Tách chuỗi JSON thành giá trị mà chương trình có thể truy cập theo trường. Vẫn cần xem dữ liệu có
    # đủ trường cần thiết hay không.
    lock=json.loads((D.parent/'LOCK-T18.json').read_text('utf-8'))
    if hashlib.sha256(src.read_bytes()).hexdigest()!=lock['adc_sha256']:raise ValueError('wrong ADC bytes')
    assert [int(i['i'])for i in y]==list(range(8249))
    name='host_'+tag
    if execute:
        calls=[]
        for ep in 'ABCDEFGH':
            r=[i['src']for i in y if i['ep']==ep]
            # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để
            # truy lại đầu vào.
            assert len(set(r))==1
            path='-'if r[0]=='ABCDEFG'else '../models/'+r[0]+'.bin'
            calls.append(f'{path} {len(r)}')
        (B/(name+'.txt')).write_text('\n'.join(calls)+'\n','ascii')
        # Tiến trình C++ chạy từ check/cpp. Đường dẫn tương đối giúp fopen
        # đọc được signal.bin khi thư mục giải nén có dấu tiếng Việt trên Windows.
        rel_adc=Path('..')/'..'/'samples'/'signal.bin'
        assert (B/rel_adc).resolve()==src.resolve()
        print(tag,run([B/'host.exe',rel_adc,name+'.csv',name+'.txt']),flush=True)
    # Gắn mỗi ô với tên cột ở dòng đầu để các phép tính bên dưới đọc đúng trường, kể cả khi vị trí cột
    # thay đổi.
    rows=list(csv.DictReader((B/(name+'.csv')).open()))
    assert len(rows)==len(y)
    r=dict(n=len(y))
    for k in ['i','reason','d','g4c','n17','t18','forced','neg','pos','extra','f','u','x','lamp','pc','p']:
        a=np.array([float(t[k])for t in rows]);b=np.array([float(t[k])for t in y])
        er=np.abs(a-b)
        # Kiểm giá trị vô hạn hoặc không xác định trước khi dùng chúng để so điểm hay đưa vào thống kê.
        if not np.isfinite(er).all():raise ArithmeticError(k)
        if k in ('f','u','x','lamp','pc','p'):
            r[k+'_max']=float(er.max())
            if er.max()>1.e-6:
                # Lấy vị trí của giá trị lớn nhất. Chỉ số trả về cần được đọc theo bảng thứ tự ứng viên.
                j=int(np.argmax(er));print(k,er.max(),j,a[j],b[j])
        else:
            j=np.flatnonzero(er>0)
            if len(j):print(k,len(j),[(int(i),a[i],b[i])for i in j[:3]])
            r[k+'_different']=len(j)
    r['right']=sum(t['t18']==s['y'] for t,s in zip(rows,y))
    print(tag,'right',r['right'],'max |score difference|',max(v for k,v in r.items()if k.endswith('_max')),flush=True)
    (B/(name+'.json')).write_text(json.dumps(r,indent=2)+'\n','utf8')
    return r
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    z=[verify(t)for t in sys.argv[1:]or ('ref','site','session')]
    if any(v!=0 for r in z for k,v in r.items()if k.endswith('_different')):sys.exit(1)
