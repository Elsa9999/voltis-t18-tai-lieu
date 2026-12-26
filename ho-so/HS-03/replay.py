# Mô hình · Nhận dạng tải   /   replay.py
# Mục đích · Tái hiện thứ tự đợt và cách chọn bộ hệ số. Kết quả được so với nhãn sau dự đoán nhằm tránh
# đưa đáp án vào mô hình.
# Đầu vào · Lịch phát lại, dữ liệu tín hiệu và hệ số tương ứng từng nhóm.
# Đầu ra · Dự đoán theo thứ tự thu để ghép với nhãn sau bước nhận dạng.
# Khi chấm độ chính xác, so dự đoán với trạng thái đã đặt trên đúng bản ghi của cùng phép thử.
"""Reproduce locked VOLTIS T18 scores directly from the 8,249 signed raw ADC records.
No training, no firmware access, no network. The signal pipeline is separate from scoring.
Run python -B replay.py --make-bin --out run to regenerate the common raw test vector.
"""
from pathlib import Path
import csv,hashlib,json,argparse,sys,os
for var in ['OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS','BLIS_NUM_THREADS']:os.environ[var]='1'
import numpy as np
B=Path(__file__).resolve().parent
S=B/'samples'
sys.path.insert(0,str(B/'T18'))
import inference as dsp
from relay18_online import Relay,transfer,fmt
L='ABCDEFGH'
SPANS=dict(zip(L,[5429,840,420,420,420,252,216,252]))
REF='ABCDEFG'
# Kiểm tra điều kiện đối chiếu và báo lỗi khi dữ liệu không đạt.
def verify(condition,detail):
    if not condition:raise ValueError(detail)
# Đọc một lượt và đưa vào bộ nhận dạng. Giữ nguyên thứ tự trong phiên để bộ nhớ phản ánh các lượt thật sự
# đi trước.
def reading(p):
    with open(p,encoding='utf-8-sig',newline='')as f:return list(csv.DictReader(f))
# Ghi kết quả bằng cấu trúc trường mà các bước sau sẽ đọc. Ghi bảng theo tên trường.
def save(p,r):
    with open(p,'w',encoding='utf-8-sig',newline='')as f:
        w=csv.DictWriter(f,list(r[0]));w.writeheader();w.writerows(r)
def pack(a):return hashlib.sha256(a).hexdigest()
# Đọc tham số và tâm chuyển đổi của cùng bộ mô hình để tránh trộn hai lần huấn luyện.
def weights(src):
    m=B/'T18' if src==REF else S/'folds'/src
    return dsp.load_weights(m/'weights.npz'),np.load(m/'transfer.npz',allow_pickle=False)['centers']
# Chọn bộ hệ số theo cách tách. Khi đối chiếu kết quả phải ghi rõ tách theo nơi, theo đợt hay dùng hệ số
# cố định.
def fold(tag,ep):
    if tag=='ref':return REF
    # Giữ toàn bộ các đợt cùng nơi đo ở phía kiểm tra. ABC, DEH và FG là ba nhóm địa điểm.
    if tag=='site':
        return 'DEFG' if ep in 'ABC' else 'ABCFG' if ep in 'DEH' else 'ABCDE'
    # Bỏ riêng đợt đang kiểm tra khỏi danh sách huấn luyện. Nếu đợt H vốn nằm ngoài tập đóng băng, tập
    # học giữ nguyên.
    if tag=='session':return REF.replace(ep,'')
    raise ValueError(tag)
def predict(raw,w,mu,batch):
    """Extract the features vectorially. Derive the state update on one row at a time later.
    The fixture contains no duplicates. Use Monitor.push for potentially repeated live frames."""
    hctx=[]
    # Trích đặc trưng theo lô để tiết kiệm bộ nhớ. Bước dùng lịch sử phía sau vẫn phải cập nhật tuần tự
    # từng lượt.
    for j in range(0,len(raw),batch):
        q,c=dsp.source(raw[j:j+batch],w)
        z,d=dsp.stages(q,c,w); h=dsp.decode(z,d,q.ok);fallback=dsp.decode(z,d)
        p=transfer(q,h,z[:,0],w,mu,dsp)
        hctx.extend(dict(g4c=int(h[i]),fallback=int(fallback[i]),reason=int(q.reason[i]),d=int(d[i]),
                        x=float(z[i,0]),lamp=float(z[i,1]),pc=float(z[i,2]),f=float(q.f[i]),u=float(q.u[i]),
                        V=q.V[i,:7].copy(),p=float(p[i])) for i in range(len(q.f)))
    return hctx
# Phát lại dữ liệu số theo thứ tự đã định. Giữ thông tin ranh giới phiên để đặt lại lịch sử đúng chỗ.
# Nhãn đặt chỉ dùng ở bước chấm.
def apply(w,prepared,indices):
    """Only numerical measurement values enter Relay. Session boundaries are explicit resets."""
    relay=Relay(w['inv'])
    result=[None]*len(prepared)
    for i in indices:
        r=prepared[i]
        n,t,alt,neg,pos,extra,_=relay.advance(r['g4c'],r['x'],r['V'],r['p'])
        result[i]=dict(g4c=r['g4c'],reason=r['reason'],d=r['d'],n17=n,t18=t,forced=t if t>=0 else r['fallback'],
                       neg=neg,pos=pos,extra=int(extra),shown=fmt(t)or'')
    return result
# Chấm sau khi dự đoán. Nhãn thực dùng để đối chiếu, không được đưa ngược vào quyết định từng lượt.
def score(ds,ref):
    return dict(n=len(ds),right=sum(d['t18']==t for d,t in zip(ds,ref)),wrong_shown=sum(0<=d['t18']!=t for d,t in zip(ds,ref)),
        hidden=sum(d['t18']<0 for d in ds),forced=sum(d['forced']==t for d,t in zip(ds,ref)))
# Đọc dữ liệu NumPy · đọc mảng trực tiếp từ tệp · mã hóa dữ liệu thành JSON.
def run(out,makebin=False,batch=48):
    verify(batch>=1,'positive batch size')
    if out.resolve() in [S,B,B/'check',B/'T18']:raise ValueError('use a separate output directory')
    out.mkdir(exist_ok=True,parents=True)
    # Mở mảng đã lưu. Tên khóa và kích thước phải phù hợp với bước sử dụng bên dưới.
    raw=np.load(S/'ADC-A-H.npz',allow_pickle=False)['adc']
    verify(raw.shape==(sum(SPANS.values()),4000,3) and raw.dtype=='<i2','raw data shape or type')
    n=len(raw)
    verify(pack(memoryview(raw).cast('B'))=='9b022f25d1c951f9da6d2a8bbd6d4ce32abd13ff2a3a73c9359ab625e757fa60','raw archive hash')
    if makebin:
        f=S/'signal.bin'
        if not f.exists():
            with open(f,'xb') as v:raw.tofile(v)
        # Đọc dãy số nhị phân theo kiểu đã quy định. Kiểm số phần tử trước khi định hình lại các hàng và
        # kênh.
        verify(np.array_equal(raw,np.fromfile(f,dtype='<i2').reshape(raw.shape)),'binary data mismatch')
    digests=[pack(v)for v in raw]
    verify(len(set(digests))==n,'duplicate in fixture')
    chrono=reading(S/'chronology.csv')
    orders={ep:[int(p['i'])for p in chrono if p['ep']==ep]for ep in L}
    logs={};snapshots={};summ=[]
    for tag in ['ref','site','session']:
        base=[];alt=[];stats=[];start=0
        for ep,m in SPANS.items():
            src=fold(tag,ep);w,mu=weights(src)
            verify(sorted(orders[ep])==list(range(start,start+m)),('order',ep))
            prepared=predict(raw[start:start+m],w,mu,batch)
            fixed=apply(w,prepared,range(m));time=apply(w,prepared,[i-start for i in orders[ep]])
            stats.append((ep,src,start,m,fixed,time))
            for i,r in enumerate(fixed):
                base.append(dict(i=i+start,ep=ep,src=src,**r,**{k:prepared[i][k]for k in ('x','lamp','pc','f','u','p')}))
                alt.append(dict(i=i+start,ep=ep,src=src,**time[i]))
            start+=m
        save(out/f'pred_{tag}.csv',base)
        save(out/f'chronological_{tag}.csv',alt)
        snapshots[tag]=(base,alt,stats)
        logs[tag]={'prediction_sha256':pack((out/f'pred_{tag}.csv').read_bytes())}
        print('Finished ADC predictions',tag,len(base),flush=True)
    # Only at this point, join the ground truth and the archived decisions.
    labels=reading(S/'labels.csv')
    verify(len(labels)==n and all(int(r['i'])==i and digests[i]==r['sha256'] for i,r in enumerate(labels)),'label alignment')
    y=[sum(a*int(b)for a,b in zip([28,14,7,1],r['fltd']))for r in labels]
    comparisons=[]
    # Xử lý lần lượt (tag, (base, alt, stats)) theo snapshots.
    for tag,(base,alt,stats)in snapshots.items():
        oracle=reading(B/'check'/f'oracle_{tag}.csv')
        verify(len(oracle)==len(base)==n and all(int(r['y'])==y[i] for i,r in enumerate(oracle)),'oracle labels')
        diff={}
        for field in ['i','ep','src','reason','d','g4c','n17','t18','forced','neg','pos','extra','shown']:
            diff[field]=sum(str(a[field])!=b[field]for a,b in zip(base,oracle))
        logs[tag]['differences']=diff
        logs[tag]['max_abs']={field:max(abs(float(a[field])-float(b[field])) for a,b in zip(base,oracle)) for field in ('f','u','x','lamp','pc','p')}
        verify(sum(diff.values())==0,(tag,diff))
        for ep,src,start,m,fixed,time in stats:
            ref=y[start:start+m]
            sc=score(fixed,ref);ts=score(time,ref)
            summ.append(dict(mode=tag,ep=ep,src=src,**sc))
            comparisons.append(dict(mode=tag,ep=ep,src=src,n=m,positions_changed=sum(k!=i+start for i,k in enumerate(orders[ep])),
               archive_right=sc['right'],time_right=ts['right'],changed=sum(i['t18']!=j['t18']for i,j in zip(fixed,time)),
               changed_votes=sum((i['neg'],i['pos'])!=(j['neg'],j['pos'])for i,j in zip(fixed,time))))
        logs[tag]['archive']=score(base,y);logs[tag]['chrono']=score(alt,y)
        print(tag,logs[tag]['archive'],logs[tag]['chrono'],flush=True)
    save(out/'scores.csv',summ);save(out/'order_test.csv',comparisons)
    (out/'results.json').write_text(json.dumps(logs,ensure_ascii=False,indent=2),'utf8')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=B/'run')
    p.add_argument('--batch',type=int,default=48)
    p.add_argument('--make-bin',action='store_true')
    # Đọc các lựa chọn thực tế của lần chạy. Những mục không được truyền sẽ theo giá trị mặc định đã khai
    # báo.
    a=p.parse_args();run(a.out,a.make_bin,a.batch)
