# Công cụ · Biên dịch và xuất tệp   /   export.py
# Mục đích · Xuất các bảng NumPy đã chốt theo đúng kiểu số và thứ tự cho chương trình C++. Bước xuất
# không khớp lại trọng số.
# Đầu vào · Bộ tham số và danh sách trường cần chuyển sang môi trường kế tiếp.
# Đầu ra · Biểu diễn của các hệ số với đúng tên, thứ tự và kích thước.
# Xem các đường dẫn đầu vào, đầu ra trước khi chạy lại vì lệnh ghi tệp có thể thay bản trước.
"""Export the locked NumPy coefficients losslessly, without fitting or running a predictor."""
from pathlib import Path
import hashlib, json, numpy as np
D=Path(__file__).resolve().parent
ROOT=D.parent
# Đọc từng mảng hệ số theo khóa trong tệp NPZ rồi sắp thành cấu trúc đầu ra. Thứ tự và kích thước mảng
# cần khớp chương trình sử dụng.
def tree(p):
    with np.load(p/'weights.npz',allow_pickle=False)as w: r={k:w[k] for k in w.files if w[k].size}
    with np.load(p/'transfer.npz',allow_pickle=False)as tr:r['bridge']=tr['centers']
    for k in ['anchors6_0','anchors6_1']:
        if len(r[k])<7:r[k]=np.concatenate([r[k],np.repeat(r[k][:1],7-len(r[k]),axis=0)])
    if not all(np.isfinite(v).all()for v in r.values()):raise ValueError(p)
    return r
# Ở literal, đầu vào gồm x. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def literal(x):
    if x.ndim==0:
        if np.iscomplexobj(x):return 'C('+repr(float(x.real))+','+repr(float(x.imag))+')'
        return repr(float(x))
    return '{'+(',\n' if x.ndim>=2 else ',').join(literal(v)for v in x)+'}'
# Ở tobin, đầu vào gồm a. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def tobin(a):
    return b''.join(v.astype('<c16'if np.iscomplexobj(v) else'<f8',copy=False).tobytes() for v in a.values())
# Giải mã JSON · tính dấu vết SHA-256.
def run():
    lock=json.loads((ROOT/'LOCK-T18.json').read_text('utf8'))
    for name,digest in lock['source_sha256'].items():
        if name.startswith('T18/')and hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError(name)
    a=tree(ROOT/'T18')
    hdr=['#pragma once','#include <complex>','namespace voltis18 {','using R=double; using C=std::complex<R>;','struct Model {']
    const=['#pragma once','#include "model.hpp"','namespace voltis18 {','static constexpr Model trained={']
    for k,x in a.items():
        hdr.append('  '+('C 'if np.iscomplexobj(x)else 'R ')+k+''.join('['+str(i)+']'for i in x.shape)+';')
        const.append('// '+k+'\n'+literal(x)+',')
    hdr+=['};',f'static_assert(sizeof(Model)=={len(tobin(a))},"model layout");','}']
    const+=['};','}']
    # Ghi nội dung đã chuẩn bị ra tệp văn bản. Xem đường dẫn chỉ định để biết lần chạy có thay bản trước
    # hay không.
    (D/'model.hpp').write_text('\n'.join(hdr)+'\n','ascii')
    (D/'trained.hpp').write_text('\n'.join(const)+'\n','ascii')
    out=ROOT/'check'/'models'
    out.mkdir(parents=True,exist_ok=True)
    for p in [ROOT/'T18',*sorted((ROOT/'samples/folds').glob('*'))]:
        z=tree(p);name='ABCDEFG'if p.name=='T18'else p.name
        if set(z)!=set(a)or any(z[k].shape!=v.shape for k,v in a.items()):raise ValueError(name)
        (out/(name+'.bin')).write_bytes(tobin({k:z[k] for k in a}))
    print('FP64 bytes',len(tobin(a)), 'SHA256',hashlib.sha256(tobin(a)).hexdigest())
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':run()
