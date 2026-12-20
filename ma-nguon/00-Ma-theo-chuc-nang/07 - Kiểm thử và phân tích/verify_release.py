# Kiểm thử · Dữ liệu và đánh giá   /   Bộ T18   /   verify_release.py
# Đối chiếu tệp, bảng khóa T18, dấu vết nạp và số liệu đã lưu. Lệnh này không kết nối USB và không tự tính lại 8.249 lượt.
# Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
"""Verify the supplied version before making a working copy.
Offline, Python 3.12, standard library. Never opens a device.
"""
from pathlib import Path
import csv, hashlib, json, sys
ROOT=Path(__file__).resolve().parent
# Tạo dấu vết nội dung để kiểm tra cùng một tệp giữa hai lần xử lý. Tính dấu vết SHA-256.
def digest(f):
    h=hashlib.sha256()
    with f.open('rb') as s:
        for block in iter(lambda:s.read(1024*1024),b''):h.update(block)
    return h.hexdigest()
# Kiểm tra điều kiện bắt buộc trước khi thực hiện bước tiếp theo.
def ensure(ok,msg):
    if not ok: raise ValueError(str(msg))
def file(n):
    f=(ROOT/n).resolve()
    ensure(ROOT in f.parents and f.is_file(),n)
    return f
def j(n):
    return json.loads(file(n).read_text('utf-8-sig'))
# So từng tệp với danh mục của bản đang mở. Tệp sai dấu vân tay có thể do sửa chú thích hoặc đổi nội dung, cần xem khác biệt trước khi kết luận.
def main():
    supplied=set()
    for line in file('SHA256SUMS.txt').read_text('utf8').splitlines():
        h,name=line.split('  ',1)
        ensure(name not in supplied,name)
        supplied.add(name)
        ensure(digest(file(name))==h,'file modified: '+name)
    lock='ed5e2d580d263ccf42402980fe416f98a89d84abb070cd0b165f451d1966e150'
    ensure(digest(file('LOCK-T18.json'))==lock,'model manifest')
    for name,h in j('LOCK-T18.json')['source_sha256'].items():
        ensure(digest(file(name))==h,name)
    for name,h in j('T18/sha256.json').items():ensure(digest(file('T18/'+name))==h,name)
    build=j('live/verified-build.json')
    # Đối chiếu riêng bảng khóa mô hình và hồ sơ nạp. Kiểm tra tệp cục bộ không đọc lại phần cứng ở thời điểm hiện tại.
    flash=j('live/flash-verified.json')
    ensure(build['lock']==flash['model_sha256']==lock,'version')
    ensure(flash['readback_md5_matches'] and flash['write_verified'],'records of readback')
    app=file('live/build/VoltisTFT.ino.bin')
    ensure(build['bytes']==app.stat().st_size==1773536,'firmware length')
    ensure(digest(app)==build['hash']==flash['sha256'],'firmware hash')
    for name,h in build['sketch'].items():ensure(digest(file('live/VoltisTFT/'+name))==h,name)
    print('OK',len(supplied),'file hashes. T18 lock and recorded firmware match.')
    # So các bảng đã lưu. Muốn kiểm tra lại từ mẫu ADC cần thực hiện phép phát lại thay vì chỉ chạy lệnh này.
    rows=list(csv.DictReader(file('check/scores.csv').open(encoding='utf-8-sig')))
    for mode,r0 in [('ref',8237),('site',8221),('session',8204)]:
        part=[r for r in rows if r['mode']==mode]
        n,right,wrong,hidden,forced=(sum(int(r[k]) for r in part) for k in
                           ('n','right','wrong_shown','hidden','forced'))
        ensure(''.join(r['ep'] for r in part)=='ABCDEFGH' and n==right+wrong+hidden==8249 and right==r0,mode)
        for stem in ['cpp/host_','mat/mat_']:
            m=j('check/'+stem+mode+'.json')
            ensure(m['n']==n and m['t18_different']==0 and
                   all(v==0 for k,v in m.items() if k.endswith('_different')),mode+' '+stem)
        print(mode,'n',n,'correct',right,'shown errors',wrong,'hidden',hidden,'forced correct',forced)
    print('Archive check only. See README.md for fresh computations.')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':main()
