# Kiểm thử · Đối chiếu   /   doi_chieu_ho_so.py
# Mục đích · Đọc nhật ký đã lưu, tính lại các đại lượng và kiểm tính nhất quán của hồ sơ đối chiếu. Có
# thể lần từ số liệu tổng hợp về từng lần ghi.
# Đầu vào · Các số đọc, nhật ký gốc và hệ số của đúng phiên thử.
# Đầu ra · Giá trị tính lại và chênh lệch so với số lưu trong hồ sơ. Tra đúng mốc đo và đơn vị trước khi
# so.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Đối chiếu dữ liệu lưu. Không giao tiếp với bo. Xem Huong-dan.md."""
import csv, json, io, zipfile, datetime
from collections import Counter
from statistics import median
from pathlib import Path
import numpy as np
from kiem_tra import rd, digest, parse, keys, abcd, val, vec
p=Path(__file__).resolve().parent
c=p/'Cau-hinh'
if not __debug__: raise RuntimeError("Không dùng tùy chọn -O.")
cfg=rd(c/'profile.json')
init=rd(c/'Ung-vien-PC.json')
flash=rd(c/'flash-verified.json')
build=rd(c/'verified-build.json')
verify=rd(c/'Kiem-tra-lai.json')
# Kiểm tra ràng buộc trên flash, init, build, verify. Nếu sai, kết quả phía sau không còn đủ điều kiện
# đối chiếu.
assert flash['model_sha256']==init['model']==build['lock']==verify['model']
# Kiểm tra ràng buộc trên flash. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert flash['write_verified'] and flash['readback_md5_matches']
# Kiểm tra ràng buộc trên flash, build, verify. Nếu sai, kết quả phía sau không còn đủ điều kiện đối
# chiếu.
assert flash['sha256']==build['hash']==verify['app']
# Kiểm tra ràng buộc trên flash, digest, verify. Nếu sai, kết quả phía sau không còn đủ điều kiện đối
# chiếu.
assert flash['profile_sha256']==digest((c/'profile.json').read_bytes())==verify['profile']
# Kiểm tra ràng buộc trên cfg, digest. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert cfg['source_sha256']==digest((c/'Ung-vien-PC.json').read_bytes())
# Kiểm tra ràng buộc trên cfg, init. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert cfg['previous']==init['source_profile']
# Kiểm tra ràng buộc trên vec, cfg, init. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert vec(cfg)==vec(init['proposal'])
t0=datetime.datetime.strptime(flash['timestamp'],'%Y-%m-%d %H:%M:%S %z')
count=Counter()
deltas=[]
states=Counter()
unique=set()
valid=0
for fn in (p/'Nhat-ky').glob('*/buoc-*.json'):
    row=rd(fn)
    loc='L' if fn.parent.name=='Lap' else row['stage']
    post=loc in ('C','D')
    # Các phiên trước khi nạp ghi dấu nhận dạng trong Phien.json.
    session=rd(fn.parent/'Phien.json')
    assert session['model']==build['lock']
    # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy
    # lại đầu vào.
    assert session['profile']==(flash['profile_sha256'] if post else init['source_profile'])
    if post:assert (row['model'],row['profile'])==(session['model'],session['profile'])
    assert (datetime.datetime.fromisoformat(row['created'])>t0)==post
    group=[q for q in [row.get('before'),*row.get('during',[]),row.get('after')] if q is not None]
    # Ghép các mảng có cùng kích thước trên một trục mới, giữ thứ tự đối tượng theo đầu vào.
    reads=np.stack([parse(q) for q in group])
    count[loc]+=len(group)
    if not row['ok']:continue
    valid+=1
    assert len(group)==5 and all(1000<=q['start_ms']<q['end_ms']<=2000 for q in group[2:4])
    raw=fn.with_suffix('.bin').read_bytes()
    h=digest(raw)
    assert h not in unique and h==row['raw_sha256']
    unique.add(h)
    # Diễn giải vùng byte dưới dạng mảng số. Thứ tự byte và số bit phải khớp phía ghi dữ liệu.
    adc=np.frombuffer(raw,dtype=[('header','V7'),('adc','<i2',8)])['adc'][:,:2]
    fingerprint=digest(adc.tobytes())
    assert fingerprint==row['signal_sha256']
    assert (fingerprint in init['A_signals'])==(loc=='A')
    if not post:continue
    ref=(reads[2]+reads[3])/2
    measured=np.array([row['meter']['actual'][k] for k in keys])
    assert np.max(abs(val(abcd(raw),vec(cfg))-measured))<.001
    states[row['code']]+=1
    if row['code']!='0000':deltas.append(100*abs(measured-ref)/ref)
# Kiểm tra ràng buộc trên valid, count, verify. Nếu sai, kết quả phía sau không còn đủ điều kiện đối
# chiếu.
assert valid==60 and dict(count)==verify['modbus'] and sum(count.values())==338
# Kiểm tra ràng buộc trên states, set, deltas. Nếu sai, kết quả phía sau không còn đủ điều kiện đối
# chiếu.
assert len(states)==8 and set(states.values())=={3} and len(deltas)==21
# Kiểm tra ràng buộc trên deltas. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert np.all(np.sum(np.array(deltas)<1,axis=0)==[21,21,18])
print('Cặp hợp lệ',valid,'| Số bản tin phản hồi hợp lệ',sum(count.values()))
print('Sau khi nạp',sorted(states.items()))
print('Độ lệch tương đối lớn nhất theo U, I, P (%)',np.max(deltas,axis=0))
for s in verify['speed']:
    f=p/'Thu-giao-tiep'/s['phien']/'Lich-su.csv'
    # Giới hạn việc sử dụng tệp trong khối này để đóng tài nguyên kể cả khi có lỗi trong lúc đọc hoặc
    # ghi.
    with f.open(encoding='utf-8-sig') as handle:records=list(csv.DictReader(handle))
    for q in records:
        for k in keys:q[k]=float(q[k])
        parse(q)
    assert len(records)==s['n'] and median(float(u['roundtrip_ms'])for u in records)==s['median_ms']
    print('Phiên kiểm tra giao tiếp',s['phien'],len(records),'lần, trung vị',s['median_ms'],'ms')
app=p/'Ma-nguon/Bo-R3/VoltisTFT'
diff=rd(c/'Thay-doi-ma-nguon.json')
for nm,ch in diff.items():assert digest((app/nm).read_bytes())==ch['18/12']==build['sketch'][nm]
# Bản dành cho hồ sơ GitHub. So đúng bốn tệp đã thay đổi,
# sau đó lấy kết quả phát lại từ HS-03 ở cùng cấp với HS-04.
# Không cần nạp chương trình lên tủ hoặc dùng cấu hình kết nối riêng.
for name, versions in diff.items():
    assert digest((p/'Ma-nguon/Truoc-doi-chieu'/name).read_bytes()) == versions['17/12']
ref_file=p.parents[1]/'HS-03'/'check'/'oracle_ref.csv'
if not ref_file.is_file():
    raise SystemExit('Đặt HS-03 và HS-04 vào cùng một thư mục hoặc tải gói đầy đủ.')
with ref_file.open(encoding='utf-8-sig')as fp:ref=list(csv.DictReader(fp))
with (c/'board-replay.csv').open(encoding='utf-8-sig')as fp:target=list(csv.DictReader(fp))
assert len(ref)==len(target)==8249
for x,y in zip(ref,target):
    assert all(int(x[k])==int(y[k])for k in verify['compare_fields'])
print('Đã đối chiếu bốn tệp thay đổi và 8.249 lượt phát lại trên máy tính.')
