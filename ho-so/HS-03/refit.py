# Mô hình · Nhận dạng tải   /   refit.py
# Mục đích · Tính lại hệ số từ ADC vào thư mục độc lập, gồm bộ A–G và các cách tách lịch sử. Đợt H không
# được đưa vào phép khớp hệ số này.
# Đầu vào · Phần dữ liệu được phép học ở từng cách chia và các lựa chọn của lần khớp.
# Đầu ra · Bộ hệ số tương ứng để tách phần dùng khi học với phần cần chấm.
# Khi chấm độ chính xác, so dự đoán với trạng thái đã đặt trên đúng bản ghi của cùng phép thử.
"""Rebuild frozen coefficients in a separate directory. Raw ADC, CPU and NumPy only.
Train A-G and the ten historical splits. H never participates in these fits.
This is optional. replay.py uses the released weights, never the output of this file.
"""
from pathlib import Path
import csv,sys,hashlib,json,os,argparse
for key in ("OPENBLAS_NUM_THREADS","MKL_NUM_THREADS","OMP_NUM_THREADS","BLIS_NUM_THREADS"):os.environ[key]="1"
import numpy as np
import fit_kernel as fit
from replay import B,S,REF,SPANS,reading,pack,verify,fold,dsp
# Xếp mảng theo trục mới · nhân và cộng theo các trục được chỉ định · lấy căn bậc hai.
def auxiliary(raw,q):
    """Match the order of operations of the original quadrature training pass.
    Fit a DC term and one fundamental first. The first batched taper is the original
    80-sample raised-cosine edge. The second is the original alias-control projection,
    which is computed for comparison but does not enter T18. Inference applies the
    same alignment analytically with a different floating-point reduction order.
    """
    x,z=dsp.carrier(raw,q,'I',200)
    wt=dsp.weights(z,'edge80',200)
    rem,h0=dsp.deflate(x,z,wt,1)
    alias=z**40
    # Ghép các mảng có cùng kích thước trên một trục mới, giữ thứ tự đối tượng theo đầu vào.
    basis=np.stack([np.ones(z.shape),alias.real,alias.imag],axis=1)
    m=basis*wt[:,None,:]
    gram=m@basis.transpose(0,2,1)
    dual=np.linalg.inv(gram+np.diag([0.,.006,.006]))[:,0,:]
    correction=np.einsum('nk,nki->ni',dual,m)
    w=np.stack([wt,correction],axis=1)
    v=np.empty((len(raw),2,19,2),complex)
    ph=z.copy()
    for k in range(19):
        v[:,:,k]=np.sqrt(2.)*(w@(ph[:,:,None]*rem))
        if k==0:v[:,:,k]+=h0[:,k:k+1]
        ph*=z
    ang=np.exp(-1j*np.angle(v[:,:,0:1,0]))**np.arange(1,20)
    v*=ang[:,:,:,None]
    return dsp.rv(v[:,0,:,1])
# Đọc dữ liệu NumPy · giải mã JSON.
def select():
    raw=np.load(S/'ADC-A-H.npz',allow_pickle=False)['adc']
    sha=json.loads((B/'LOCK-T18.json').read_text('utf8'))['adc_sha256']
    verify(pack(memoryview(raw).cast('B'))==sha,'raw byte stream')
    rows=reading(S/'labels.csv')
    verify(len(rows)==len(raw),'number of references')
    ix=[];y=[];e=[]
    for j,r in enumerate(rows):
        verify(j==int(r['i']) and pack(raw[j])==r['sha256'],('row',j))
        if not int(r['eligible']):continue
        verify(r['ep'] in REF,'hold H out completely from fitting')
        f,l,t,d=map(int,r['fltd'])
        verify(f<3 and l<2 and t<2 and d<7,'FLTD encoding')
        ix.append(j);y.append(28*f+14*l+7*t+d);e.append(REF.index(r['ep']))
    verify(len(y)==7994 and set(range(7997))-set(ix)=={7386,7460,7518},'fit mask')
    return raw[np.array(ix)],np.array(y),np.array(e)
# Chia đầu vào thành từng lô trước khi tính đặc trưng. Ghép kết quả theo thứ tự ban đầu để không lệch
# nhãn khi chấm.
def project(r,batch=32):
    zz=[];cc=[]
    for i in range(0,len(r),batch):
        v=r[i:i+batch]
        q=dsp.observe(v)
        verify(q.ok.all(),('unexpected invalid training frame',i))
        zz.append(q.pack())
        cc.append(np.c_[dsp.current_raw(v,q),auxiliary(v,q)])
        if i%1024==0:print('Features',i,len(r),flush=True)
    return dsp.Spectra.unpack(np.vstack(zz)),np.vstack(cc)
# Chia phổ dòng cho mức áp rồi tính mốc theo từng tổ hợp trong 84 trạng thái. Các lượt được gộp theo chỉ
# số lớp đã biết.
def transfer(q,y,e):
    j=q.J()[:,::2]/q.u[:,None]
    mu=np.zeros((84,10),complex)
    for k in range(84):
        ids=y==k
        verify(ids.any(),('missing combination',k))
        mu[k]=np.average(j[ids],axis=0,weights=fit.lab_mass(y[ids],e[ids]))
    return mu
# Đọc dữ liệu NumPy · kiểm tra giá trị hữu hạn · tìm giá trị lớn nhất.
def check_weights(src,w,mu):
    target=B/'T18' if src==REF else S/'folds'/src
    base=dict(np.load(target/'weights.npz',allow_pickle=False))
    verify(set(w)==set(base),('array names',src))
    # Mở mảng đã lưu. Tên khóa và kích thước phải phù hợp với bước sử dụng bên dưới.
    base['centers_transfer']=np.load(target/'transfer.npz',allow_pickle=False)['centers']
    scores={}
    for key,v in {**w,'centers_transfer':mu}.items():
        a,b=base[key],v
        verify(a.shape==b.shape and a.dtype==b.dtype,(key,'layout'))
        # Kiểm giá trị vô hạn hoặc không xác định trước khi dùng chúng để so điểm hay đưa vào thống kê.
        verify(np.all(np.isfinite(b)),(key,'non-finite'))
        err=float(np.max(np.abs(a-b),initial=0))
        scores[key]=dict(exact=bool(np.array_equal(a,b)),max_abs=err,
                         pass_numeric=bool(np.allclose(a,b,rtol=1e-9,atol=1e-9)))
    return dict(exact=sum(int(s['exact'])for s in scores.values()),arrays=len(scores),
        max_abs=max(s['max_abs']for s in scores.values()),ok=all(s['pass_numeric']for s in scores.values()),values=scores)
# Chọn chỉ số thỏa mặt nạ · nén và lưu các mảng · mã hóa dữ liệu thành JSON.
def run(out,all_folds=False):
    out=Path(out).resolve()
    for parent in (B/'T18',S,B/'check',B/'cpp',B/'matlab'):
        if out.is_relative_to(parent.resolve()):raise ValueError('output must be separate')
    if out==B or (out.exists() and any(out.iterdir())):raise ValueError('choose an empty directory for rebuilt arrays')
    # Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
    out.mkdir(parents=True,exist_ok=True)
    raw,y,e=select()
    q,c=project(raw)
    stats={'numpy':str(np.__version__),'python':sys.version.split()[0],'models':{}}
    parts=[REF]
    if all_folds:parts+=sorted({fold(f,m)for f in ('site','session') for m in SPANS}-{REF})
    result=stats['models']
    for src in parts:
        idx=np.flatnonzero(np.isin(e,[REF.index(ep)for ep in src]))
        train=q.take(idx)
        w=fit.support6_train(train,y[idx],e[idx],c[idx])
        mu=transfer(train,y[idx],e[idx])
        report=check_weights(src,w,mu);report['n_fit']=len(idx)
        result[src]=report
        target=out/src;target.mkdir()
        np.savez_compressed(target/'weights.npz',**w)
        np.savez_compressed(target/'transfer.npz',centers=mu)
        print(src,report['n_fit'],report['exact'],'/',report['arrays'],'exact; max abs',report['max_abs'],flush=True)
        (out/'refit.json').write_text(json.dumps(stats,indent=2)+'\n','utf8')
    verify(all(r['ok']for r in result.values()),'check refit.json; different numerical backend or code')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=B/'refitted')
    p.add_argument('--all',action='store_true',help='also reconstruct all site and session folds')
    # Đọc các lựa chọn thực tế của lần chạy. Những mục không được truyền sẽ theo giá trị mặc định đã khai
    # báo.
    args=p.parse_args()
    run(args.out,args.all)
