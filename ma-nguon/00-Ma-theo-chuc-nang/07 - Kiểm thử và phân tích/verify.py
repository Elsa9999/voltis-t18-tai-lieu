# Kiểm thử · Dữ liệu và đánh giá   /   Bộ T18   /   verify.py
# So quyết định từ chương trình C++ trên máy tính với bảng tham chiếu. Tách việc chấm nhãn khỏi chương trình nhận dạng để không lộ kết quả mong đợi.
# Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
"""The host executable never reads labels or exported Python decisions.
Modes differ only by the static coefficients supplied at the session boundary.
"""
from build import B,D,run
from pathlib import Path
import csv,json,sys,hashlib,numpy as np
C=B.parent
def verify(tag,execute=True):
    y=list(csv.DictReader((C/f'oracle_{tag}.csv').open(encoding='utf-8-sig')))
    src=C.parent/'samples'/'signal.bin'
    if not src.exists():
        adc=np.load(src.with_name('ADC-A-H.npz'))['adc']
        adc.astype('<i2').tofile(src)
    lock=json.loads((D.parent/'LOCK-T18.json').read_text('utf-8'))
    if hashlib.sha256(src.read_bytes()).hexdigest()!=lock['adc_sha256']:raise ValueError('wrong ADC bytes')
    assert [int(i['i'])for i in y]==list(range(8249))
    name='host_'+tag
    if execute:
        calls=[]
        for ep in 'ABCDEFGH':
            r=[i['src']for i in y if i['ep']==ep]
            assert len(set(r))==1
            path='-'if r[0]=='ABCDEFG'else '../models/'+r[0]+'.bin'
            calls.append(f'{path} {len(r)}')
        (B/(name+'.txt')).write_text('\n'.join(calls)+'\n','ascii')
        print(tag,run([B/'host.exe',src,name+'.csv',name+'.txt']),flush=True)
    rows=list(csv.DictReader((B/(name+'.csv')).open()))
    assert len(rows)==len(y)
    r=dict(n=len(y))
    for k in ['i','reason','d','g4c','n17','t18','forced','neg','pos','extra','f','u','x','lamp','pc','p']:
        a=np.array([float(t[k])for t in rows]);b=np.array([float(t[k])for t in y])
        er=np.abs(a-b)
        if not np.isfinite(er).all():raise ArithmeticError(k)
        if k in ('f','u','x','lamp','pc','p'):
            r[k+'_max']=float(er.max())
            if er.max()>1.e-6:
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
