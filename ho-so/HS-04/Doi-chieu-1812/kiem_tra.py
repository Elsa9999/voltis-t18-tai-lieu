# Kiểm thử · Đối chiếu   /   kiem_tra.py
# Mục đích · Đọc lại phiên PZEM ngày 18/12, kiểm từng khung, các giá trị số và điều kiện chọn cặp. Dùng
# để chứng minh vì sao một lượt được giữ hay loại.
# Đầu vào · Các số đọc, nhật ký gốc và hệ số của đúng phiên thử.
# Đầu ra · Giá trị tính lại và chênh lệch so với số lưu trong hồ sơ. Tra đúng mốc đo và đơn vị trước khi
# so.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Phát lại nhật ký ngày 18/12. Python 3.10+ và NumPy. Chỉ đọc tệp, không mở cổng USB."""
import datetime as dt, json, math, hashlib, struct, csv
from pathlib import Path
from statistics import median
from collections import Counter,defaultdict
import numpy as np
p=Path(__file__).resolve().parent
# Hàm rd đọc hoặc tách đầu vào thành thành phần cần dùng. Chú ý trường hợp dữ liệu thiếu, sai kiểu hoặc
# sai cấu trúc.
def rd(fn):return json.loads(fn.read_text(encoding="utf-8-sig"))
# Tạo dấu vết nội dung để kiểm tra cùng một tệp giữa hai lần xử lý. Tính dấu vết SHA-256.
def digest(data):return hashlib.sha256(data).hexdigest()
# Tính mã kiểm tra khung dữ liệu để nhận biết lỗi truyền. Khung đúng vẫn cần được kiểm tra đơn vị và phạm
# vi số đo.
def crc(dat):
    x=65535
    for b in dat:
        x^=b
        for _ in range(8):
            x=(x>>1)^(0xA001 if x&1 else 0)
    return x
keys=['U_V','I_A','P_W']
# Ở arr, đầu vào gồm d. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def arr(d):return np.array([d[k] for k in keys])
# Đưa mẫu đầu vào về đúng kiểu và chiều của mảng. Kiểm thứ tự kênh trước khi thực hiện phép tính tiếp
# theo.
def parse(s):
    tx,rx=(bytes.fromhex(s[k]) for k in ('tx','rx'))
    assert tx[:6]==bytes.fromhex('01040000000a') and crc(tx)==0
    assert len(rx)==25 and rx[:3]==bytes.fromhex('010414') and crc(rx)==0
    q=struct.unpack('>10H',rx[3:-2])
    y=np.array([q[0]/10,(q[1]+65536*q[2])/1000,(q[3]+65536*q[4])/10])
    assert np.max(np.abs(arr(s)-y))<1e-8
    return y
# Đọc bộ đệm theo kiểu số đã chọn · lấy sai phân phần tử liên tiếp · tìm giá trị lớn nhất.
def abcd(buf):
    # Đọc bộ đệm theo kiểu số đã chọn và lưu kết quả vào d.
    d=np.frombuffer(buf,dtype=[('id','<u2'),('us','<u4'),('status','u1'),('adc','<i2',8)])
    assert len(d)==4000 and (d['id']==np.arange(4000)).all() and not d['status'].any()
    dtus=np.diff(d['us'])
    assert dtus.min()>=450 and dtus.max()<=550
    # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy
    # lại đầu vào.
    assert np.max(np.abs(d['adc'][:,:2].astype('i4')))<32760
    y=d['adc'][-2000:,:2].astype('f8')*5/32768
    t=np.column_stack([np.ones(2000),np.arange(2000)-999.5])
    u,i=(y-t@np.linalg.lstsq(t,y,rcond=None)[0]).T
    i=-i
    # Đưa tín hiệu sang miền tần số và lưu kết quả vào a.
    a=np.fft.fft(i)
    a[1:1000]*=2
    a[1001:]=0
    h=np.imag(np.fft.ifft(a))
    return np.array([np.sqrt(u@u/2000),np.sqrt(i@i/2000),u@i/2000,u@h/2000])
# Ở val, đầu vào gồm s, x. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def val(s,x):
    u,i,deg=x
    a,b,c,d=s
    ph=math.radians(deg)
    return np.array([u*a,i*b,u*i*(c*math.cos(ph)-d*math.sin(ph))])
# Ở vec, đầu vào gồm pr. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def vec(pr):return [pr[k] for k in ['KV','KI','phase']]
# Ở vi, đầu vào gồm s. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def vi(s):return dt.datetime.fromisoformat(s).astimezone(dt.timezone(dt.timedelta(hours=7))).strftime('%H:%M:%S.%f')[:-3]
# Hàm summarize gom các phần có chung điều kiện. Xem khóa nhóm để tránh cộng lẫn hai lần đo hoặc hai cách
# chấm.
def summarize(physical,ref):
    dif=physical-ref
    v=dict(n=len(physical),meas=physical.mean(axis=0),ref=ref.mean(axis=0),minRef=ref.min(axis=0),maxRef=ref.max(axis=0),bias=dif.mean(axis=0),mae=abs(dif).mean(axis=0),max=abs(dif).max(axis=0))
    if (ref>0).all():
        rel=100*abs(dif)/ref
        v.update(mape=rel.mean(axis=0),peak=rel.max(axis=0),lt1=(rel<1).sum(axis=0),sd=dif.std(axis=0,ddof=1))
    return v
# Tách dữ liệu thành từng hàng và trường, giữ chỉ số hoặc nhãn dùng để tra lại cùng quan sát ở các tệp
# khác.
def read_logs():
    seen=set()
    rows=[]
    for loc in ['AB','C','D','Lap']:
      # Xử lý lần lượt fn theo sorted, loc.
      for fn in sorted((p/'Nhat-ky'/loc).glob('buoc-*.json')):
        a=rd(fn)
        stage='L' if loc=='Lap' else a['stage']
        assert stage in loc
        assert (a['t18_com'],a['pzem_com'],a['mode'])==('COM12','COM9','dual')
        b=dict(file=fn.relative_to(p).as_posix(),stage=stage,time=vi(a['created']),code=a['code'],ok=a['ok'],error=a.get('error',''))
        rows.append(b)
        if 'raw_sha256' not in a:
            assert not a['ok'] and not fn.with_suffix('.bin').exists()
            continue
        data=fn.with_suffix('.bin').read_bytes()
        assert digest(data)==a['raw_sha256'] and digest(data) not in seen
        seen.add(digest(data))
        assert len(a['during'])==3
        group=[a['before'],*a['during'],a['after']]
        reads=np.stack([parse(q) for q in group])
        ref=reads[2:4].mean(axis=0)
        assert np.max(abs(ref-arr(a['ref'])))<1e-9
        limit=np.array([1,max(.005,.03*ref[1]),max(2,.03*ref[2])])
        stable=(np.ptp(reads,axis=0)<=limit+1e-10)
        assert np.all(stable==arr(a['stable'])) and bool(stable.all())==a['ok']
        signal=abcd(data)
        board=arr(a['meter']['actual'])
        assert np.max(abs(val(signal,old if stage in 'ABL' else cur)-arr(a['meter'])))<1e-7
        eligible=stable&(np.minimum(np.minimum(reads[0],reads[-1]),arr(a['meter']))>=[80,.1,10])
        assert np.all(eligible==arr(a['eligible']))
        off=sum(q[k] for q in group[2:4] for k in ('start_ms','end_ms'))/4-1500
        assert abs(off-a['read_center_offset_ms'])<.51
        if stage in 'CD':
            assert a['profile']==digest((p/'Cau-hinh/profile.json').read_bytes()) and a['model']==locks['model']
        b.update(sha=digest(data),offset=a['read_center_offset_ms'],equal=group[2]['rx']==group[3]['rx'],signal=signal,reads=reads,
          eligible=eligible,ref=ref,actual=board,old=val(signal,old),new=val(signal,cur),only=val(signal,[*cur[:2],old[2]]))
    rows.sort(key=lambda rec:rec['time'])
    assert len(seen)==67 and len(rows)==68
    return rows
# Lấy trung vị · tìm giá trị lớn nhất.
def estimate(rows):
    fit=defaultdict(list)
    for row in rows:
        if row['stage']=='A' and row['ok'] and row['code']!='0000':
            assert all(row['eligible'])
            fit[row['code']].append(row)
    assert len(fit)==4 and all(len(ss)==3 for ss in fit.values())
    # Chọn mốc giữa của dãy đã sắp để giảm ảnh hưởng của vài giá trị khác thường.
    gains={c:np.median([z['ref'][:2]/z['old'][:2] for z in ss],axis=0) for c,ss in fit.items()}
    k=np.median(list(gains.values()),axis=0)*old[:2]
    # Hàm score tính điểm hoặc kiểm điều kiện quyết định. Đối chiếu ý nghĩa điểm, dấu và ngưỡng trước khi
    # giải thích kết quả.
    def score(angle):
        s={c:median([abs(val(z['signal'],[*k,angle])[2]-z['ref'][2])/max(z['ref'][2],20) for z in ss]) for c,ss in fit.items()}
        return [angle,*s.values(),median(s.values())]
    points=[score(old[2]+i*.05) for i in range(-100,101)]
    hit=min(points,key=lambda pt:(pt[-1],abs(pt[0]-old[2])))
    assert abs(hit[0]-old[2])<5 and np.max(abs(np.array([*k,hit[0]])-cur))<1e-8
    return dict(groups=gains,angle=hit[0],score=hit[-1],coeffs=k,points=points)
# Tính lần lượt từng nhóm thử. Khi một nhóm tổng hợp chứa lại các lượt của nhóm con, đọc riêng để tránh
# đếm lặp.
def stats(rows):
    results={}
    for stage in ['B','C','D','CD']:
        r=[z for z in rows if z['stage'] in stage and z['ok']]
        res={}
        for code in ['all',*dict.fromkeys(z['code'] for z in r)]:
            s=[z for z in r if (z['code']!='0000' if code=='all' else z['code']==code)]
            res[code]={field:summarize(np.stack([z[field] for z in s]),np.stack([z['ref'] for z in s])) for field in ['old','new','actual','only']}
        results[stage]=res
    return results
# Ở encode, đầu vào gồm obj. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def encode(obj):
    if isinstance(obj,np.ndarray):return obj.tolist()
    if isinstance(obj,np.generic):return obj.item()
    raise TypeError(str(type(obj)))
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    assert __debug__, 'Bật kiểm tra assert.'
    locks=rd(p/'Cau-hinh/Ung-vien-PC.json')
    old=vec(locks['original'])
    cur=vec(rd(p/'Cau-hinh/profile.json'))
    assert cur==vec(locks['proposal'])
    rows=read_logs()
    cnt=Counter((r['stage'],r['ok']) for r in rows)
    print(sorted(cnt.items()))
    assert cnt=={('A',True):15,('B',True):21,('B',False):1,('C',True):21,('C',False):4,('D',True):3,('L',False):3}
    fit=estimate(rows)
    totals=stats(rows)
    live=[b for b in rows if b['stage'] in 'CD' and b['ok']]
    off=[abs(b['offset']) for b in live]
    # Ghép các mảng có cùng kích thước trên một trục mới, giữ thứ tự đối tượng theo đầu vào.
    dif=np.stack([abs(b['new']-b['actual']) for b in live])
    assert (dif.max(axis=0)<[.00001,.00001,.001]).all()
    quality=dict(valid=len(live),crc_ok=len(live)*5,equal=sum(b['equal'] for b in live),offset_mid=median(off),offset_max=max(off),pc_vs_s3=dif.max(axis=0))
    assert list(totals['CD']['all']['actual']['lt1'])==[21,21,18]
    out=dict(old=old,cur=cur,fit=fit,quality=quality,stats=totals,rows=rows)
    # Giới hạn việc sử dụng tệp trong khối này để đóng tài nguyên kể cả khi có lỗi trong lúc đọc hoặc
    # ghi.
    with (p/'ket-qua.json').open('w',encoding='utf8') as fp:json.dump(out,fp,ensure_ascii=False,indent=1,default=encode)
    print(quality)
    print('KV, KI, phi',*fit['coeffs'],fit['angle'])
    for step,field in [('B','new'),('C','actual'),('D','actual'),('CD','actual')]:
        z=totals[step]['all'][field]
        print(step,z['n'],'MAE',z['mae'],'MAPE (%)',z['mape'],'MAX (%)',z['peak'])
