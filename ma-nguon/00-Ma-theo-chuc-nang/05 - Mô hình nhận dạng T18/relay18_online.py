# Nhận dạng · T18 và mô hình   /   Bộ T18   /   relay18_online.py
# Bộ nhớ T18 trong Python. So với inference.py để thấy phần nào do một lượt hiện tại và phần nào do những lượt đã quan sát.
# Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
"""Causal Python reference for T18 and its separate recent-evidence variant T18R3.
Only inference.py, weights.npz and transfer.npz are needed with numpy.
No labels, site ID, time, path, order hints or future measurements enter the model.
"""
from pathlib import Path
import hashlib
import numpy as np

def fmt(code):
    code=int(code)
    if code<0:return None
    return f'{code//28}{code//14%2}{code//7%2}{code%7}'

# So độ lớn của từng tâm sấy với mốc tắt để đặt hướng dịch ngưỡng. Các hệ số này được chốt trước khi phát lại.
def slopes(inv):
    r=abs(inv[:,0]-inv[0,0])
    b=np.zeros(7)
    b[[2,6]]=(r[[2,6]]/r[6])**.8
    b[[4,5]]=-.25*(r[[4,5]]/r[4])**.8
    return b

# Nhân và cộng theo các trục được chỉ định · chọn theo điều kiện trên mảng.
def project(q,L,pc,w,s):
    d=np.full(len(L),6)
    m=s.linearize(q,d,w['inv'])
    if pc==0:
        g=s.two6(m,w,0,0,L,None)
    else:
        # Speed contrast BEFORE the floor at .335.
        X,F,_=s.map6(m,w,1,1)
        K=w['read6_1_1'][:,L,:]
        val=np.einsum('kni,ni->nk',K[:,:,:-1],X)+K[:,:,-1].T
        a,b=[np.einsum('kni,ni->nk',K[:,:,:20],F[:,k])for k in [1,2]]
        g=.835+.33*(val-.5*(a+b))/np.where(b>a+1.e-6,b-a,np.inf)
    return g[:,0]+s.trust6(q,w,pc)*(g[:,1]-g[:,0])

# Dựng điểm phụ cho sấy 4 và 5 theo các giả thiết về quạt. Chỉ dùng làm bằng chứng khi xét nhóm phổ áp gần.
def transfer(q,h,x,w,mu,s):
    """Independent computations, also vectorized for numerical verification."""
    n=len(h);z=np.zeros(n)
    b=slopes(w['inv'])
    fans=w['fan'][:,:10]+1j*w['fan'][:,10:]
    for pc in (0,1):
        j=np.flatnonzero((h>=0)&np.isin(h%7,[4,5])&(h//7%2==pc))
        if not len(j):continue
        v=q.take(j)
        d=h[j]%7;L=h[j]//14%2;u=v.u
        obs=v.J()[:,::2]/np.maximum(u[:,None],.5)
        F=fans[None]*(u[:,None,None]/w['u0'][None,:,None])**s.exponent(pc)
        ratio=(mu[6,0]-mu[0,0])/(mu[d,0]-mu[0,0])
        r=obs[:,None]-mu[d+14*L+7*pc,None]-F
        tgt=mu[6+14*L+7*pc,None]+ratio[:,None,None]*r
        a=tgt*u[:,None,None]
        a[:,:,0]*=np.exp(1j*np.deg2rad(s.BETA*(v.f[:,None]-50.)))
        trial=v.take(np.repeat(np.arange(len(j)),3))
        trial.I[:]=0.
        trial.I[:,::2]=a.reshape(-1,10)
        tick=project(trial,np.repeat(L,3),pc,w,s).reshape(-1,3)
        y=b[d,None]*tick+np.array([0.,.67,1.])
        k=(x[j]>=y[:,1]).astype(int);i=np.arange(len(k))
        frac=(x[j]-y[i,k])/np.maximum(.1,y[i,k+1]-y[i,k])
        z[j]=tick[i,k]+frac*(tick[i,k+1]-tick[i,k])
    return z

# Bộ nhớ vòng chứa tối đa 512 lượt kể cả lượt hiện tại. Đây là trạng thái theo thời gian, không phải thao tác huấn luyện lại trọng số.
class Relay:
    """Window of 512 measurements including the present one."""
    width=512
    # Khởi tạo trạng thái riêng của đối tượng trước lần gọi đầu tiên.
    def __init__(self,inv):
        self.b=slopes(inv)
        self.reset()
    # Xóa bộ nhớ giữa hai nhóm đánh giá. Xóa ở từng lượt sẽ biến toàn bộ phép thử thành khởi động lạnh.
    def reset(self):
        self.slot=0
        self.shape=np.zeros((self.width,12),float)
        self.valid=np.zeros(self.width,bool)
        self.votes=np.zeros((self.width,9),float)
    # Mỗi lần gọi tương ứng một lượt mới. Đánh dấu ô cũ hết hiệu lực trước khi xem lượt hiện tại có được bỏ phiếu hay không.
    def advance(self,h,x,V,p):
        h=int(h);x=float(x);p=float(p)
        a=self.slot
        # Tăng vị trí theo vòng, quay lại ô đầu khi chạm giới hạn bộ nhớ.
        self.slot=(a+1)%self.width
        self.valid[a]=False
        d=h%7;t=(h//7)%2
        if h<0 or d not in (2,4,5,6):
            return h,h,h,0,0,False,0
        if not (np.isfinite(x) and np.isfinite(p) and np.isfinite(V[:7]).all()):
            raise ValueError('nonfinite spectrum or score')
        # Chuẩn hóa các hài áp 2–7 theo bậc 1. Hai lượt gần nhau về hình dạng áp mới được dùng để hỗ trợ lẫn nhau.
        z=2200.*V[1:7]/max(1.,float(V[0].real))
        z[::2]*=.5
        fp=np.concatenate((z.real,z.imag))
        low=(.5 if t else .67) if d==6 else (.5025 if d==2 and t else .335)
        high=.50 if d==6 else .165
        neg=-x/low>=1.
        pos=(x-1.)/high>=1.
        if d in (4,5):neg,pos=pos,neg
        eligible=d==5 or (d==4 and t==0)
        witness=eligible and p<=-.6 and not pos
        opposite=(d==6 and x>.5)or(d==2 and x>.95)
        conflict=opposite or (eligible and p>=-.25)
        k=self.b[d]
        shift=-.835*k*(1.+.075*(1.-2.*t) if d==6 else 1.)
        sigma=(.16 if d==6 else .11 if d==4 else .078)*(1.+.35*t)
        r0=min(x*x,(x-.67)**2,(x-1.)**2)
        r1=min((x-shift)**2,(x-.67-shift)**2,(x-1.-shift)**2)
        value=float(np.clip(np.log((sigma*sigma+r0)/(sigma*sigma+r1)),-2.,2.))
        # Ghi lượt hiện tại rồi lọc theo khoảng cách. Vì vậy nhóm so sánh có thể gồm chính điểm vừa nhận.
        self.shape[a]=fp;self.valid[a]=True
        self.votes[a]=[neg,pos,eligible,witness,opposite,neg or witness,
                       value*eligible,value,conflict]
        # So bình phương khoảng cách với 44² để tránh lấy căn. Chỉ dùng các vị trí hợp lệ trong bộ nhớ 512 lượt.
        mask=self.valid&(np.sum((fp-self.shape)**2,axis=1)<44.**2)
        v=self.votes[mask]
        N,P,E,W,O,D,A,B,C=v.sum(0)
        # Bằng chứng cơ bản cần ít nhất hai dấu âm và dưới hai dấu dương. Nhánh bổ sung còn xét điểm chuyển đổi và bằng chứng ngược.
        basic=N>=2 and P<2
        extra=D>=2 and P<2 and 2*W>=E and O<1 and A>1.e-7 and B>1.e-7
        if not (basic or extra):return h,h,h,int(N),int(P),False,0
        full=d in (2,6)
        lo=.335+(shift*(.825 if d==6 and t else 1.)if full else 0.)
        hi=.835+(shift if full else np.clip(shift,-.165,.165))
        # Lấy phần dư theo 28 để giữ nguyên đèn, sạc và sấy. N17 là bước trung gian để đo riêng tác dụng từng quy tắc.
        score17=h%28+28*(int(x>=lo)+int(x>=hi))if basic else h
        if d in (4,5) and t==0:
            fixed=min(.165,shift);measured=k*np.clip(p,-1.,0.)
            hi=.835+(fixed+.5*(measured-fixed))
        score18=h%28+28*(int(x>=lo)+int(x>=hi))
        # Guard: count contrary votes since the latest matching support.
        # They need not be consecutive. Ineligible and distant votes do not count.
        ages=(a-np.flatnonzero(mask))%self.width
        since=np.min(ages[v[:,5]>0])
        recent=int(np.sum(v[ages<=since,8]))
        score18r=h if recent>=3 else score18
        return score17,score18,score18r,int(N),int(P),bool(extra and not basic),recent

# Giữ bộ nhận dạng và trạng thái phiên qua nhiều lần gọi. Tạo mới đối tượng giữa các lượt sẽ làm mất lịch sử.
class Monitor:
    # Khởi tạo trạng thái riêng của đối tượng trước lần gọi đầu tiên. Đọc dữ liệu NumPy · kiểm tra giá trị hữu hạn.
    def __init__(self):
        import inference
        self.engine=inference
        self.w=inference.load_weights()
        with np.load(Path(__file__).with_name('transfer.npz'),allow_pickle=False)as f:
            self.mu=f['centers']
        if self.mu.shape!=(84,10) or not np.isfinite(self.mu).all():raise ValueError('invalid reference table')
        self.relay=Relay(self.w['inv'])
        self.reset()
    # Xóa dấu hợp lệ của bộ nhớ và đưa con trỏ về đầu để lượt trước không ảnh hưởng phiên mới.
    def reset(self):
        self.relay.reset()
        self.last=None;self.last_output=None
    # Nhận từng khung theo thứ tự. Không dùng nhãn đặt để dự đoán, vì khi vận hành tủ chỉ thấy tín hiệu tổng.
    def push(self,adc):
        """One int16 measurement, columns [tick offset in us, voltage, current].
        Hidden decisions are -1. Exact consecutive repeats do not vote a second time.
        """
        a=np.asarray(adc)
        if a.shape!=(4000,3) or a.dtype.kind!='i' or np.any((a<-32768)|(a>32767)):
            raise ValueError('expected one signed integer (4000,3) ADC recording')
        a=np.ascontiguousarray(a,dtype='<i2')
        key=hashlib.sha256(a.tobytes()).digest()
        if key==self.last:
            # Nếu khung trùng thì trả bản quyết định trước và gắn cờ duplicate. Không tăng bộ đếm lịch sử do gửi lại cùng dữ liệu.
            return dict(self.last_output,duplicate=True)
        s=self.engine
        q,c=s.source(a[None],self.w)
        z,d=s.stages(q,c,self.w)
        h=s.decode(z,d,q.ok)
        p=transfer(q,h,z[:,0],self.w,self.mu,s)
        a,b,r,npos,ppos,extra,against=self.relay.advance(h[0],z[0,0],q.V[0],p[0])
        # Khi bị ẩn vẫn có thể tính mã buộc chọn để đối chiếu ngoại tuyến. Tránh lấy trường này thay cho kết quả hiển thị.
        forced=b if b>=0 else int(s.decode(z,d)[0])
        out=dict(g4c=int(h[0]),n17=int(a),t18=int(b),t18r3=int(r),forced=int(forced),
                 reason=int(q.reason[0]),negative=npos,positive=ppos,extra=extra,
                 contrary=against,duplicate=False)
        self.last=key;self.last_output=out.copy()
        return out
