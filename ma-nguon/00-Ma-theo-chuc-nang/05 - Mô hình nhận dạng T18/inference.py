# Nhận dạng · T18 và mô hình   /   Bộ T18   /   inference.py
# Tính đặc trưng và dự đoán từng lượt trong Python. Trạng thái đúng được giữ riêng để chấm sau, không đưa vào đặc trưng.
# Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
"""Stateless VOLTIS ADC reference. NumPy only. No file or sensor access.

r[i,k] = [jitter_us, V_adc, I_adc] with jitter relative to t[0]+500*k.
Labels, capture identity, session order, and civil time are never inputs.
Signed ADC, timestamps in microseconds. Aligned current has sign reversed.
"""
from dataclasses import dataclass
import numpy as np

LENGTH = 4000
COUNT = 20
WIN = 200
ORDER = 19
U0 = 2200.
BETA = .35
FLAGS = {0:'OK', 1:'LENGTH', 2:'CLIP', 3:'TIME', 4:'NO_VOLTAGE', 5:'FREQ', 6:'NUMERIC',
         11:'CURRENT_BIAS',12:'CURRENT_TRANSIENT'}

# Nhóm phổ phức cùng tần số và cờ chất lượng theo lượt. Cùng chỉ số dòng phải chỉ tới cùng bản ghi ở tất cả các trường.
@dataclass(frozen=True)
class Spectra:
    V: np.ndarray
    I: np.ndarray
    f: np.ndarray
    vpc: np.ndarray
    cv: np.ndarray
    step: np.ndarray
    fast: np.ndarray
    reason: np.ndarray
    @property
    # Giữ nguyên vị trí các lượt bị ẩn để còn đối chiếu theo chỉ số gốc. Cờ chất lượng 0 mới là lượt đủ điều kiện.
    def ok(self):return self.reason==0
    @property
    def u(self):return self.V[:,0].real/U0
    def take(self,mask):return Spectra(*(v[mask]for v in vars(self).values()))
    # Dòng cơ bản được xoay pha theo độ lệch tần số so với 50 Hz. Thao tác này áp dụng cho nhánh dự đoán, tách khỏi hệ số đo điện của bo.
    def J(self):
        c=self.I.copy()
        c[:,0]*=np.exp(-1j*np.deg2rad(BETA*(self.f-50.)))
        return c
    # Ghép các đại lượng thành cột.
    def pack(self):
        return np.column_stack([self.V.real,self.V.imag,self.I.real,self.I.imag,
                                self.f,self.vpc,self.cv,self.step,self.fast,self.reason])
    @classmethod
    def unpack(cls,q):
        if q.ndim!=2 or q.shape[1]!=82:raise ValueError('Expected N x 82')
        return cls(q[:,:19]+1j*q[:,19:38],q[:,38:57]+1j*q[:,57:76],
                   q[:,76],q[:,77],q[:,78],q[:,79],q[:,80],q[:,81].astype('u1'))

# Mã thời gian giúp khôi phục khoảng cách thực giữa các mẫu. Dùng mốc tương đối thay vì đồng hồ dân dụng để tránh sai khác do thời điểm mở phiên.
def pack_ticks(tick_us,voltage,current):
    """Convert absolute uint32 ticks, including wrap, to the portable jitter format."""
    ticks,v,i=map(np.asarray,(tick_us,voltage,current))
    for x in (ticks,v,i):
        if x.ndim!=1 or len(x)!=LENGTH or x.dtype.kind not in 'iu':
            raise ValueError('Supply three integer vectors with 4000 entries')
    if ticks.min()<0 or ticks.max()>0xffffffff:raise ValueError('uint32 tick counter required')
    if any(x.min()<-32768 or x.max()>32767 for x in (v,i)):
        raise ValueError('V and I must be signed 16 bit ADC')
    t=(ticks.astype('i8')-int(ticks[0]))%2**32
    drift=t-500*np.arange(LENGTH)
    if (np.abs(drift)>32767).any():raise ValueError('Unrepresentable tick drift')
    return np.column_stack([drift,v,i]).astype('<i2')

# Tính hàm mũ · đổi độ sang radian · lấy độ lớn.
def summarize(V,I,f,reason=None,fast=None):
    """Average 20 local complex spectra after alignment to the voltage fundamental."""
    V1=V[:,:,0].real
    a=np.maximum(V1,1.)/U0
    c=I[:,:,0]*np.exp(-1j*np.deg2rad(BETA*(f[:,None]-50.)))/a
    z=c.real-.5*c.imag
    dyn=np.log1p(z.std(axis=1,ddof=0))
    cv=V1.std(axis=1)/np.maximum(1.,V1.mean(axis=1))
    step=np.abs(c[:,:10].mean(axis=1)-c[:,10:].mean(axis=1))
    if reason is None:reason=np.zeros(len(f),dtype='u1')
    if fast is None:fast=np.zeros(len(f))
    return Spectra(V.mean(axis=1),I.mean(axis=1),f,dyn,cv,step,fast,reason)

# Xử lý một cửa sổ. Cặp áp và dòng phải cùng vị trí, nếu đảo kênh thì cả pha tham chiếu lẫn độ lớn hài đều thay đổi.
def _burst(r,return_windows=False):
    n=len(r)
    jitter=r[:,:,0].astype('i8')
    t=np.arange(LENGTH)[None,:]*.0005+(jitter-jitter[:,:1])*1.e-6
    X=r[:,:,1:].astype('f8')
    clipped=np.any((X<=-32760)|(X>=32760),axis=(1,2))
    bad_ticks=(np.abs(np.diff(jitter,axis=1)).max(axis=1)>50)|(
        np.abs(jitter-jitter[:,:1]).max(axis=1)>500)
    flat=np.ptp(X[:,:,0],axis=1)<=2.
    dc=X.mean(axis=1,keepdims=True)
    bias=dc[:,0,1]*(5./32768.)
    ibad=(bias<=1.5)|(bias>=3.5)
    chunks=X[:,:,1].reshape(n,COUNT,WIN)
    rms=np.sqrt(np.maximum(0.,np.mean(chunks**2,axis=2)-chunks.mean(axis=2)**2))
    ibusy=np.ptp(rms,axis=1)>500.
    X-=dc
    # Offset from nominal 50 Hz estimated by two Hann-weighted refinements.
    s=t-1.
    w=np.hanning(LENGTH+1)[:-1];w/=w.sum()
    den=(((np.arange(LENGTH)-LENGTH//2)*.0005)**2)@w
    # A long-window estimate can lock to a sidelobe for inputs such as 55 Hz.
    # Phase progression of 40 local phasors gives an independent coarse search.
    small=(X[:,:,0]*np.exp(-2j*np.pi*50.*t)).reshape(n,40,100)@np.hanning(101)[:-1]
    walk=(small[:,1:]*small[:,:-1].conj()).sum(axis=1)
    rough=np.angle(walk)/(2.*np.pi*.05)
    f=50.+np.where(abs(rough)>.4,rough,0.)
    for _ in range(2):
        phasor=X[:,:,0]*np.exp(-2j*np.pi*f[:,None]*s)
        c=phasor@w
        ct=(phasor*s)@w
        delta=np.imag(ct*c.conj())/(2*np.pi*np.maximum(1.e-9,den*abs(c)**2))
        f+=np.clip(delta,-2.,2.)
    win=np.hanning(WIN+1)[:-1];win*=np.sqrt(2.)/win.sum()
    Z=X.reshape(-1,COUNT,WIN,2)*win[None,None,:,None]
    e=np.exp(-2j*np.pi*f[:,None]*t).reshape(n,COUNT,WIN)
    # 100 fixed blocks of 40 samples. Reference to one V1 phasor for
    # the whole burst. The windows need not be exactly one line cycle.
    cyc=np.einsum('bst,bstk->bsk',e.reshape(n,100,40),X.reshape(n,100,40,2))*(np.sqrt(2.)/40.)
    vr=cyc[:,:,0].mean(1)
    v=np.sum(Z[:,:,:,0]*e,axis=2)
    v1=np.abs(v)
    low=(v1.min(axis=1)<=1.)|(v1.mean(axis=1)<.5*np.sqrt((X[:,:,0]**2).mean(axis=1)))
    e*=np.conj(v/np.maximum(v1,1.e-20))[:,:,None]
    V=np.empty((n,COUNT,ORDER),complex)
    I=np.empty_like(V)
    rot=e.copy()
    for h in range(ORDER):
        V[:,:,h]=np.einsum('bsk,bsk->bs',Z[:,:,:,0],rot)
        I[:,:,h]=-np.einsum('bsk,bsk->bs',Z[:,:,:,1],rot)
        if h+1<ORDER:rot*=e
    V[:,:,0]=v1
    flags=np.select([clipped,bad_ticks,flat,(f<47.)|(f>53.)|(np.abs(rough)>3.2),low,ibad,ibusy],
                    [2,3,4,5,4,11,12],default=0).astype('u1')
    den=np.maximum(1.e-8,abs(vr)*v1.mean(axis=1)/U0)
    ic=-cyc[:,:,1]*(vr.conj()/den)[:,None]
    fast=np.log1p(np.std(np.diff(ic.real-ic.imag,axis=1),axis=1))
    out=summarize(V,I,f,flags,fast)
    flags[~np.isfinite(out.pack()).all(axis=1)]=6
    # Zero fields on invalid entries to avoid reuse of previous predictions.
    for x in (out.V,out.I,out.f,out.vpc,out.cv,out.step,out.fast):x[flags!=0]=0.
    return (out,V,I) if return_windows else out

# Phân biệt lỗi kích thước của toàn bộ đầu vào với cờ chất lượng của một cửa sổ. Chỉ một lượt xấu không phải lý do mất cả đợt đánh giá.
def observe(raw,batch=64,*,with_windows=False):
    r=np.asarray(raw)
    if r.ndim==2:r=r[None]
    # Chặn đầu vào sai cấu trúc trước khi truy cập các trục lô, thời gian và kênh đo.
    if r.ndim!=3 or r.shape[1:]!=(4000,3) or r.dtype.kind not in 'iu' or not len(r):
        raise ValueError('Expected signed ADC with jitter in N x 4000 x 3')
    if r.min()<-32768 or r.max()>32767:raise ValueError('ADC or deviation exceeds int16')
    if batch<1:raise ValueError('Batch must be positive')
    parts=[_burst(r[i:i+batch],with_windows) for i in range(0,len(r),batch)]
    if with_windows:
        parts,v,i=zip(*parts)
    obs=Spectra(*(np.concatenate([getattr(p,k) for p in parts]) for k in vars(parts[0])))
    if with_windows:
        if not obs.ok.all():raise ValueError('Invalid training signal')
        return obs,np.concatenate(v),np.concatenate(i)
    return obs

from pathlib import Path
from functools import lru_cache
H=np.arange(1,20,dtype=float)
ODD=H[::2]
EVEN=H[1::2]
HFZ=np.isin(np.arange(7),[1,3,4,5])
CUT=np.array([0.,.67,1.])
# Tách phần thực và ảo theo thứ tự cố định. Đổi thứ tự vẫn có thể nhân đúng kích thước nhưng sẽ gán sai trọng số cho từng thành phần.
def rv(q):return np.concatenate((q.real,q.imag),axis=-1)

def check(t,msg='requirement failed'):
    if not t:raise ValueError(msg)

# Chia tập lớn thành lô để giới hạn bộ nhớ. Lô cuối có thể ngắn hơn kích thước yêu cầu.
def batching(n,size=64):
    for i in range(0,n,size):yield slice(i,min(i+size,n))

def zload(p):
    with np.load(p,allow_pickle=False)as z:return {k:z[k]for k in z.files}

# Giải mã số nguyên sang bốn thành phần theo thứ tự quạt, đèn, sạc, máy sấy. Giữ các chữ số 0 đầu mã.
def id4(y):
    x=np.asarray(y,dtype=int)
    return np.stack([x//28,x//14%2,x//7%2,x%7],axis=-1)

def fmt(k):return ''.join(map(str,id4(k)))if 0<=k<84 else ''
def dx(q):
    return abs(q.J()[:,:2])/np.maximum(q.u[:,None],.5)*[1.,3.]

def dest(X,centers):
    return np.argmin(((X[:,None]-centers[None])**2).sum(2),axis=1)

# Chuẩn hóa chiều dựa vào hài bậc 2 để so tín hiệu cùng quy ước ngay cả khi phích cắm đổi chiều.
def canonical(J,d):
    j=J.copy()
    s=np.where(HFZ[d]&(J[:,1].real>0),-1.,1.)
    j[:,1::2]*=s[:,None]
    return j,s

def signal(q,d):
    u=np.maximum(q.u[:,None],.5)
    V=q.V/u
    J,s=canonical(q.J(),d)
    return J/u,V,u,s

# Mã hóa FLTD theo cơ số hỗn hợp. Chữ số sấy có 7 giá trị nên không thể đọc mã nội bộ như bốn chữ số thập phân.
def decode(t,d,ok=None):
    f=(t[:,0]>=.5*CUT[1]).astype(int)+(t[:,0]>=.5*(1+CUT[1]))
    a=28*f+14*(t[:,1]>=.5)+7*(t[:,2]>=.5)+d
    if ok is not None:a=np.where(ok,a,-1)
    return a
# Trừ phần dòng ước lượng theo điện áp để các tải nhỏ dễ phân biệt hơn khi thành phần gia nhiệt lớn.
def linearize(q,d,coef):
    J,V,u,s=signal(q,d)
    H0=H[::2]
    a=abs(coef[:,0]-coef[0,0])/2200.
    phase=np.angle(coef[:,0]-coef[0,0])
    p=phase[d,None]
    g=a[d,None]
    G=g*np.exp(1j*p/H0[None,:])
    J1=J[:,::2]
    V1=V[:,::2]
    E=V[:,1::2]
    S=J1-G*V1
    U=np.c_[(u-1)*2200.,(q.f-50)*100.]
    return J1,V1,E,S,G,U,g,u,p
@lru_cache(maxsize=32)
def signs(cut):
    h=ODD[None,:];n=EVEN[:,None]
    # signed half-period projection. If cos(θ) >= 0, s(θ)*odd(θ)=odd(θ); extend by π.
    c=np.sinc((h-n)*cut/2);d=np.sinc((h+n)*cut/2)
    if cut!=1:
        avg=np.sinc(h*cut/2)*np.sinc(n*cut/2)
        c-=avg;d-=avg
    return c.T,d.T

@lru_cache(maxsize=16)
def restr(cut):
    h=EVEN[None,:];n=EVEN[:,None]
    avg=np.sinc(h*cut/2)*np.sinc(n*cut/2)
    return (np.sinc((h-n)*cut/2)-avg).T,(np.sinc((h+n)*cut/2)-avg).T

# Lấy góc pha của số phức · đổi độ sang radian · tính hàm mũ.
def fixed(z,b,d,k,frame='M',cut=1.,shift=0.,mode='even'):
    a=z[:,1::2]
    ang=.5*np.angle(-a[:,0])
    if frame=='H2':ang=.5*np.angle(-a[:,0]/k[d,0])
    if frame=='J':ang=np.angle(z[:,0])
    if frame=='blend':ang=.25*np.angle(-a[:,0])+.5*np.angle(z[:,0])
    if frame=='V':ang*=0.
    ang+=np.deg2rad(shift)
    o=z[:,::2]*np.exp(-1j*ang[:,None]*ODD[None,:])
    e=(a/k[d])*np.exp(-1j*ang[:,None]*EVEN[None,:])
    if cut==0:raise ValueError(cut)
    if mode=='even':
        A,B=signs(cut)
        x=o@A+o.conj()@B
        if cut==1.:return x+e
        X,Y=restr(cut)
        return x+e@X+e.conj()@Y
    if mode=='time':
        theta=np.linspace(-.5*np.pi*cut,.5*np.pi*cut,32)
        y=(e@np.exp(1j*EVEN[:,None]*theta[None,:])+o@np.exp(1j*ODD[:,None]*theta[None,:])).real
        return (y-y.mean(1,keepdims=True))/4.
    raise ValueError(mode)
# Chọn theo điều kiện trên mảng · tính hàm mũ · lấy góc pha của số phức.
def align(r,q):
    n=len(r)
    f=np.where(q.ok,q.f,50.)
    # Đổi mốc mẫu 0,5 ms và độ lệch µs về giây. Trừ độ lệch ở mẫu đầu để mốc thời gian của cả lượt bắt đầu từ 0.
    t=np.arange(4000)[None,:]*.0005+(r[:,:,0].astype(float)-r[:,:1,0])*1e-6
    x=r[:,:,1:].astype(float)*[1,-1]
    x-=x.mean(1,keepdims=True)
    w=np.exp(-2j*np.pi*f[:,None]*t)
    mean=np.angle(np.sum(x[:,:,1]*w,axis=1))
    # Preserve all stationary odd and even content in the model of the carrier.
    w*=np.exp(-1j*mean[:,None])
    for _ in range(2):
        p=w.copy();res=x.copy()
        for k in range(19):
            z=np.einsum('bn,bni->bi',p,x)*2./4000
            res-=p.real[:,:,None]*z.real[:,None,:]+p.imag[:,:,None]*z.imag[:,None,:]
            if k<18:p*=w
        x=res
    w=w.reshape(n,100,40)
    a=x.reshape(n,100,40,2)
    zr=np.empty((n,100,19,2),complex)
    p=w.copy()
    for h in range(19):
        zr[:,:,h]=np.einsum('bmn,bmni->bmi',p,a)*np.sqrt(2.)/40
        if h<18:p*=w
    return zr/np.maximum(q.u,.5)[:,None,None,None]
# Đo thay đổi giữa các nhóm thay vì chỉ nhìn phổ trung bình. 44 đại lượng này khác với ngưỡng khoảng cách 44 của bộ nhớ lịch sử.
def correlate(z):
    # The phase axis is the phase of the total current, not an absolute clock.
    ix=[0,2,4,6,8];M=rv(z[:,:,ix,1]);M=M[:,:,[0,5,1,2,3,4,6,7,8,9]]
    B=rv(z[:,:,:1,0])
    X=np.concatenate([M,B],axis=2)
    out=[]
    for n in [1,2,4,10]:
        x=X[:,n:]-X[:,:-n]
        K=x.transpose(0,2,1)@x/x.shape[1]
        scale=np.sqrt(np.maximum(1.e-8,np.diagonal(K,axis1=1,axis2=2)))
        corr=K/scale[:,:,None]/scale[:,None,:]
        out.append(np.c_[corr[:,0,[1,2,3,6,7,10,11]],corr[:,1,[2,6,10,11]]])
    return np.concatenate(out,axis=1).astype('f4').astype(float)

# Nối mảng theo trục đã chọn.
def current_raw(r,q):
    return np.concatenate([correlate(align(r[k],q.take(k)).astype('c8').astype(complex))for k in batching(len(r),40)])

def elements(q,d,ref):
    j,v,ev,S,G,U,g,u,p=linearize(q,d,ref)
    S[:,0]*=.2
    l=np.c_[rv(S[:,1:4]),abs(S[:,1:4])]
    t=np.c_[rv(S[:,:2]),rv(ev)*g*.02,U*.1]
    dy=np.c_[q.fast*15,q.vpc*4,np.log1p(q.step),np.log1p(1e3*q.cv)]
    return l,t,dy

# Nhân và cộng theo các trục được chỉ định.
def lapply(x,d,P,k):return np.einsum('ij,ij->i',x,P[k+'_w'][d])+P[k+'_b'][d]

def estimate(q,d,corr,ref,P):
    L,T,D=elements(q,d,ref)
    lamp=lapply(L,d,P,'lamp')
    laptop=lapply(np.c_[T*.15,corr/P['stdT']],d,P,'pc')
    coef=P['offT'][(lamp>=.5).astype(int)]
    noheat=(q.J()[:,0].real*q.u-coef[:,0])/coef[:,1]
    return np.c_[lamp,laptop,noheat]
# Nhân và cộng theo các trục được chỉ định · chọn theo điều kiện trên mảng · chọn vị trí lớn nhất.
def score(X,g,u,U,power,mu,BB,method='gls'):
    W,K=BB
    N=(u/U[None,:])**power
    S=np.einsum('ij,ijk->ik',X-mu[g],W[g])*N
    norm=np.diagonal(K,axis1=1,axis2=2)[g]*N**2
    logits=S-.5*norm
    if method=='direct':
        # Estimates along the empirical 0 -> 2 direction.
        return S[:,2]/np.maximum(1.e-9,norm[:,2])
    if method=='pair':
        # Piecewise-linear Fisher contrast at the two boundaries.
        a=S[:,1]/np.maximum(1e-9,norm[:,1])
        b=(logits[:,2]-logits[:,1])/np.maximum(1.e-9,norm[:,2]+norm[:,1]-2*K[g,1,2]*N[:,1]*N[:,2])+.5
        return np.where(a<.68,a*.67,.67+b*.33)
    return CUT[np.argmax(logits,axis=1)]
# Đưa đầu vào về mảng NumPy. Trả theo thứ tự (q, c).
def source0(r,w):
    r=np.asarray(r)
    if r.ndim==2:r=r[None]
    q=observe(r)
    d=dest(dx(q),w['centers'])
    c=np.zeros((len(r),44))
    v=d==6
    if v.any():c[v]=current_raw(r[v],q.take(v))
    return q,c

# Nhân theo biểu thức ratio * lamp * ((u0 / np.maximum(0.5, u)) ** 2 - 1.0).
def power_shift(u,u0,lamp,ratio=.75):
    return ratio*lamp*((u0/np.maximum(.5,u))**2-1.)
# Tính hàm mũ · lấy góc pha của số phức.
def motor_inputs(j,d,k):
    current=rv(fixed(j,None,d,k,'J',1.))
    co=rv((j*np.exp(-1j*np.angle(j[:,:1])*H))[:,::2])
    return np.c_[current,.15*co]

# Nhánh nửa chu kỳ khai thác tương quan giữa thành phần lẻ và chẵn. Trạng thái đèn và quạt làm thay đổi nền dùng để tìm sạc.
def half_heads(q,d,w):
    j=signal(q,d)[0]
    x0=np.c_[rv(fixed(j,None,d,w['h0k'],'H2',1.)),.15*rv(j[:,::2])]
    x1=rv(fixed(j,None,d,w['h1k'],'J',.7))
    z=np.empty((len(d),3))
    z[:,0]=np.einsum('ij,ij->i',x0,w['h0B'][d])+w['h0c'][d]
    z[:,1]=np.einsum('ij,ij->i',x1,w['h1B'][d])+w['h1c'][d]
    lamp=(z[:,1]>=.5).astype(int)
    present=z[:,0]>=.335
    cond=2*lamp+present
    z[:,2]=np.einsum('ij,ij->i',x0,w['tc'][d])+w['ti'][d,cond]-power_shift(q.u,w['tu'],lamp)
    ix=present&(d!=4)
    if ix.any():
        X=motor_inputs(j[ix],d[ix],w['h0k'])
        g=4*((d[ix]-1)//2)+2*lamp[ix]+(z[ix,2]>=.5)
        aux=(np.einsum('ij,ij->i',X,w['mc'][g])+w['mi'][g])*(w['mu']/np.maximum(.5,q.u[ix]))**.75
        z[ix,0]=np.maximum(.335,.5*(z[ix,0]+aux))
    return z

def measure_electronics(q,d,corr,w):
    v=estimate(q,d,corr,w['inv'],w)
    j,_,u,_=signal(q,d)
    x=np.c_[rv(j[:,:1]),q.f-50,u-1,q.fast,q.vpc,np.log1p(q.step),np.log1p(1e3*q.cv)]
    result=np.zeros((len(d),3))
    result[:,1]=v[:,0]
    result[:,2]=np.where(d==0,v[:,2],np.where(d==2,score2(q,v[:,0]>=.5,w['lamp2']),v[:,1]))
    return result

def fan_score(q,ds,p,w):
    J,V,E,S,G,U,g,u,phase=linearize(q,ds,w['inv'])
    l=(p[:,1]>=.5).astype(int)
    t=(p[:,2]>=.5).astype(int)
    out=np.empty(len(ds))
    k=ds==0
    if k.any():
        X=rv(J[k])
        out[k]=score(X,l[k]*2+t[k],u[k],w['u0'],.7,w['f0_center'],(w['f0_scores'],w['f0_gram']),'pair')
    for di in [2,6]:
        for ti in [0,1]:
            k=(ds==di)&(t==ti)
            if not k.any():continue
            key=f'fan{di}_t{ti}_'
            E0=np.c_[rv(E[k]),abs(E[k])]
            if di==2:
                x=np.c_[rv(J[k] if ti else S[k]),U[k]*(.1 if ti else 1.),.1*E0]
                method='pair'
            else:
                if ti:
                    a=rv(J[k])
                    a[:,4:10]=0.;a[:,14:]=0.
                    x=np.c_[a,U[k]*.15,rv(E[k,1:3])]
                else:x=np.c_[rv(S[k]),V[k,1:4].imag]
                x=np.c_[x,abs(E[k])*(.1 if ti else 1.)]
                method='direct'
            out[k]=score(x,l[k],u[k],w['u0'],(1. if di==6 and ti else 1.5),w[key+'mu'],(w[key+'B'],w[key+'K']),method)
    return out

# Kiểm tra giá trị hữu hạn. Trả theo thứ tự (z, d).
def stages0(q,corr,w):
    d=dest(dx(q),w['centers'])
    h=HFZ[d]
    z=np.empty((len(d),3))
    if h.any():z[h]=half_heads(q.take(h),d[h],w)
    if (~h).any():
        s=~h
        part=q.take(s)
        z[s]=measure_electronics(part,d[s],corr[s],w)
        z[s,0]=fan_score(part,d[s],z[s],w)
    check(np.isfinite(z).all())
    return z,d

def carrier(r,q,align='I',win=200):
    n=len(r)
    f=np.where(q.ok,q.f,50.)
    # Tính thời điểm thực từng mẫu từ bước danh định và sai lệch tích lũy để pha hài không bị lệch vì nhịp thu.
    tick=np.arange(4000)[None,:]*.0005+(r[:,:,0].astype(float)-r[:,:1,0])*1e-6
    x=r[:,:,1:].astype(float)*[1.,-1.]
    x-=x.mean(1,keepdims=True)
    z=np.exp(-2j*np.pi*f[:,None]*tick)
    if align in ['I','V','mix']:
        # Số cửa sổ con bằng độ dài lượt chia cho số mẫu mỗi cửa sổ. Đây là các đoạn của cùng một lượt.
        N=4000//win
        v=(z*x[:,:,0]).reshape(n,N,win)@np.hanning(win+1)[:-1]
        i=(z*x[:,:,1]).reshape(n,N,win)@np.hanning(win+1)[:-1]
        arg=np.unwrap(np.angle(v),axis=1)
        if align!='V':
            a=np.angle(i*np.conj(v))
            dev=np.angle(np.exp(1j*(a-np.angle(q.I[:,:1]))))
            weight=np.where(abs(q.I[:,:1])>250.,1. if align=='I' else .5,0.)
            arg+=dev*weight
        mid=np.arange(win//2,4000,win)
        phi=np.stack([np.interp(np.arange(4000),mid,p)for p in arg])
    else:
        phi=np.angle(np.sum(z*x[:,:,0],axis=1,keepdims=True))
    return x,z*np.exp(-1j*phi)

def weights(z,mode,win=200):
    N=4000
    if mode=='hann':base=np.tile(np.hanning(win+1)[:-1],N//win)
    elif mode=='full':base=np.hanning(N+1)[:-1]
    elif mode=='flat':base=np.ones(N)
    elif mode.startswith('edge'):
        size=int(mode[4:])
        base=np.ones(N)
        w=np.hanning(2*size+1)
        base[:size]=w[:size];base[-size:]=w[size:-1]
    else:raise KeyError(mode)
    return np.broadcast_to(base/base.sum(),z.shape)

# Xếp mảng theo trục mới · giải hệ tuyến tính · lấy căn bậc hai. Trả theo thứ tự (r, y).
def deflate(x,z,wt,limit=2):
    # Linear projection in the real time domain, includes DC at index zero.
    basis=np.stack([np.ones(z.shape),*[r for h in range(1,limit+1) for r in ((z**h).real,(z**h).imag)]],axis=-1)
    D=basis.transpose(0,2,1)*wt[:,None,:]
    # Giải hệ tuyến tính và lưu kết quả vào c.
    c=np.linalg.solve(D@basis,D@x)
    r=x-basis@c
    y=(c[:,1::2]+1j*c[:,2::2])/np.sqrt(2.)
    return r,y
def rotor_deform(j,k=0.,alpha=0.):return j*np.exp(-1j*np.deg2rad(k/H+alpha*H))
# Tính lại phổ dòng có hiệu chỉnh pha cho sấy 4. Phần dư sau khớp cơ bản chứa dấu hiệu của tải khác.
def edge_current(r,q):
    x,z=carrier(r,q,'I',200)
    wt=weights(z,'edge80')
    rem,fit=deflate(x,z,wt,1)
    # Re-using the residual avoids leakage from the fundamental.
    ref=np.exp(-1j*np.angle(fit[:,0,0]))
    W=rem[:,:,1]*wt*np.sqrt(2.)
    zz=z*ref[:,None]
    ph=zz.copy();v=np.empty((len(r),19),complex)
    for h in range(19):
        v[:,h]=np.einsum('bs,bs->b',ph,W)
        ph*=zz
    v[:,0]+=fit[:,0,1]*ref
    return v

# Tính hàm mũ · đổi độ sang radian.
def unpack(q,d,c):
    i=c[:,44:63]+1j*c[:,63:82]
    i[:,0]*=np.exp(-1j*np.deg2rad(.35*(q.f-50.)))
    return canonical(i,d)[0]/np.maximum(.5,q.u[:,None])

def edge_design(j,d,coef):
    z=rotor_deform(j,4.)
    h=rv(fixed(z,None,d,coef,'J',1.))
    co=rv((j*np.exp(-1j*np.angle(j[:,:1])*H[None,:]))[:,::2])
    return np.c_[h,.15*co]

def edge_score(q,d,c,s,w):
    J=unpack(q,d,c)
    coeff=np.broadcast_to(w['ek'],(7,9))
    X=enriched(J,d,coeff)
    g=(s[:,1]>=.5).astype(int)*2+(s[:,2]>=.5)
    v=np.einsum('ki,ki->k',X,w['ew'][g])+w['eb'][g]
    ax=np.c_[s[:,1:],s[:,0],v]
    return fuse4(ax,readout(ax,w))

def stages6(q,c,w):
    z,d=stages0(q,c[:,:44],w)
    k=d==4
    if k.any():z[k,0]=edge_score(q.take(k),d[k],c[k],z[k],w)
    check(np.isfinite(z).all())
    return z,d

# Chuẩn bị hoặc áp dụng các nhánh suy luận theo lượt. Hiệu chỉnh dựa trên lịch sử được thực hiện riêng ở bước kế tiếp.
def source(r,w):
    if r.ndim==2:r=r[None]
    q,c=source0(r,w)
    iv=np.zeros((len(r),38))
    d=dest(dx(q),w['centers'])
    h=d==4
    if h.any():iv[h]=rv(edge_current(r[h],q.take(h)))
    return q,np.c_[c,iv]

BASE=['base_b6_1.0_speed_0.25_0.0_5.0_21', '0.0-4-V_linear_2.0_all_1.0_0.25_5.0_2']
def feature(x,pc):
    # A smaller additive asymmetry term in the PC-on branch.
    return np.c_[fbase(x,pc),abs(x[2])*(.1 if pc else 1.)]
def fbase(x,pc):
    j,v,ev,S,G,U,g,u,p=x
    if pc:
        a=rv(j)
        a[:,4:10]=0.;a[:,14:]=0.
        return np.c_[a,U*.15,rv(ev[:,1:3])]
    return np.c_[rv(S),v[:,1:4].imag]
def designs(m,pc,version):
    J,V,E,S,G,U,g,u,p=m
    if version=='base':return feature(m,pc)
    filt,order,context=version
    h=J-(G*filt)*V
    a=rv(h);a[:,order:10]=0.;a[:,10+order:]=0.
    feats=[a,U*.15,rv(E[:,1:3]),abs(E)*.1]
    if context in ('V','VE'):feats+=[rv(V[:,1:4])*.15]
    if context=='VI':feats+=[V[:,1:4].imag]
    if context=='VE':feats+=[abs(V[:,1:4])*.15]
    return np.concatenate(feats,1)
def codebook(m,fit,order,pow0):
    a,U,K=fit;u=m[7];P=(u/U)**pow0
    x=P[:,:,None]*a[None]
    if K is not None:
        V=rv(m[1][:,1:4])
        x+=np.einsum('ij,kjl->ikl',np.c_[np.ones(len(u)),(u-1.)*2200,V][:,:K.shape[1]],K)
    x[:,:,order:10]=0;x[:,:,10+order:]=0
    return x
def unpack_speed(tag):
    ver,prior,pow0,subset,mixwithin,perlamp,lam,ct=tag.split('_')
    if ver!='base':
        s,n,c=ver.split('-');ver=(float(s),int(n),c)
    return ver,prior,float(pow0),subset,float(mixwithin),float(perlamp),float(lam),ct

def order_for(v,pc):return ((4 if pc else 10) if v=='base' else v[1])

def speed_one(m,l,pc,config,w0,w):
    ver,prior,pow0,*_=unpack_speed(config)
    X=designs(m,pc,ver)
    K=w0['K'][l]
    a=np.einsum('ij,ij->i',K,X)+w0['b'][l]
    adj=w0['fc']
    f=codebook(m,(w['fan'],w['u0'],adj if adj.shape[1] else None),order_for(ver,pc),pow0)
    bound=np.einsum('ik,ijk->ij',K[:,:20],f[:,1:])
    den=bound[:,1]-bound[:,0]
    return .835+.33*(a-bound.mean(1))/np.maximum(den,1.e-6),den

def mediate(m,pc):
    E=m[2]
    return np.c_[rv(E),abs(E)] if pc else abs(E)

def offset(m,pc,B):
    j,v,ev,S,G,U,g,u,p=m
    delta=G*(mediate(m,pc)@B)
    return j-delta,v,ev,S-delta,G,U,g,u,p

# Chọn theo điều kiện trên mảng · kiểm tra giá trị hữu hạn. Trả theo thứ tự (z, d).
def stages8(q,c,w):
    z,d=stages6(q,c,w)
    for pc,tag in enumerate(BASE):
        ix=(d==6)&((z[:,2]>=.5)==pc)&(z[:,0]>=.335)
        if not ix.any():continue
        w0={k:w[f's6{pc}2_'+k]for k in ['K','b','fc','B']}
        m=offset(linearize(q.take(ix),d[ix],w['inv']),pc,w0['B'])
        l=(z[ix,1]>=.5).astype(int)
        sc,den=speed_one(m,l,pc,tag,w0,w)
        z[ix,0]=np.where(den>1e-6,np.maximum(sc,.335),z[ix,0])
    check(np.isfinite(z).all())
    return z,d
def enriched(j,d,coef):
    return np.c_[edge_design(j,d,coef),np.sqrt(8.)*rv(j[:,1::2])]

D2=(('1.0-4-0.1-0.0-0.0_1.0_4.0_5.0_21', '1.0-4-0.1-0.0-0.0_1.5_4.0_5.0_21'), ('1.0-4-0.075-0.4-0.15_1.5_4.0_5.0_21', '0.0-4-0.1-0.4-0.25_1.0_4.0_5.0_21'))
def basic_design(m,config):
    kind,n,alpha,beta,gamma=config
    J,V,E,S,G,U,g,u,p=m
    Y=(J-kind*G*V)
    X=rv(Y)
    X[:,n:10]=0.;X[:,10+n:]=0.
    if alpha:X=np.c_[X,alpha*U]
    if beta:X=np.c_[X,rv(E)*beta,abs(E)*beta]
    if gamma:X=np.c_[X,rv(V[:,1:4])*gamma]
    return X
def parse(s):
    x,p,ww,reg,ct=s.split('_')
    k,n,a,b,c=x.split('-')
    return (float(k),int(n),float(a),float(b),float(c)),float(p),float(ww),float(reg),ct

# Xét riêng trường hợp chế độ 2. Kết quả trung gian cần qua bước ghép với các thiết bị còn lại.
def infer2(m,l,w,sub,spec):
    config,p,ww,reg,ct=parse(spec)
    x=basic_design(m,config)
    a=x@sub['K']+sub['b'][l]
    b=(m[7]/w['u0'][None,1:])**p*sub['gap']
    den=b[:,1]-b[:,0]
    return .835+.33*(a-b.mean(1))/np.maximum(den,1.e-6),den

def stages4y(q,c,w):
    z,d=stages8(q,c,w)
    for pc in [0,1]:
        hit=(d==2)&((z[:,2]>=.5)==pc)
        if not hit.any():continue
        m=linearize(q.take(hit),d[hit],w['inv'])
        l=(z[hit,1]>=.5).astype(int)
        values=[]
        for n,defn in enumerate(D2[pc],1):
            sub={k:w[f's2{pc}{n}_'+k] for k in ('K','b','gap')}
            a,den=infer2(m,l,w,sub,defn)
            values.append(np.where(den>1.e-6,np.maximum(.335,a),z[hit,0]))
        z[hit,0]=correct(q.take(hit),z[hit],z[hit,0],np.mean(values,axis=0),w)
    return z,d
def score2(q,lp,cal):
    p,a,b=cal
    u=np.maximum(.5,q.u)
    return (q.J()[:,0].real/u-lp*p/u**2-a)/(b-a)
def motor2(q,lp,w):
    u=np.maximum(.5,q.u)
    j=q.J()[:,0]/u
    residual=j.real-w['inv'][2,0].real-lp*w['lamp2'][0]/u**2
    return (-j.imag+.125*residual)/u**.75

# Chọn theo điều kiện trên mảng.
def correct(q,z,prior,aux,w):
    x=motor2(q,z[:,1]>=.5,w)
    a,b,c,g,h=w['axis2']
    gate=.67*(x-a)/(b-a)
    speed=.67+.33*(x-b)/(c-b)
    pc0=z[:,2]<.5
    gate=np.where(pc0,prior+g*(gate-prior),prior)
    speed=np.where(pc0,aux+h*(speed-aux),aux)
    return np.where(gate>=.335,np.maximum(.335,speed),gate)
def speed_x(z):
    return np.c_[z[:,:2],z[:,2]-z[:,3]]

# Chọn theo điều kiện trên mảng · giới hạn miền giá trị.
def readout(z,w):
    a=z[:,:4]@w['ga4'][:4]+w['ga4'][4]
    on=np.where(abs(a)>2.,a>=0.,z[:,2]>=.335)
    sp=speed_x(z)@w['sp4'][:3]+w['sp4'][3]
    speed=z[:,3]+.25*np.clip(sp,-.12,.12)
    return np.where(on,np.maximum(.335,speed),np.minimum(z[:,2],.334))
def exponent(pc):
    return 1. if pc else 1.5
# Dùng tỷ số hài làm dấu hiệu hình dạng để so với các điểm mốc khi sấy 6. Chọn bộ mốc tương ứng việc có sạc hay không.
def footprint6(q,pc):
    x=np.abs(q.J())
    j=x[:,[2,4]]/np.maximum(1.,x[:,:1])
    if not pc:return np.c_[.25*q.u,.5*j]
    v=np.abs(q.V)
    return np.c_[.5*j,v[:,[2,4]]/np.maximum(1.,v[:,:1])]

# Xử lý nhánh dành cho máy sấy chế độ 6. Điểm của các trường hợp có sạc và không sạc được xét theo cấu hình tương ứng.
def trust6(q,w,pc):
    c=footprint6(q,pc)
    ref=w['anchors6_'+str(pc)]
    gap=w['fraction6'][0]
    m=np.min(np.sum((c[:,None,:]-ref[None])**2,axis=2),axis=1)
    asym=np.linalg.norm(q.V[:,1::2],axis=1)/np.maximum(abs(q.V[:,0]),1.)
    return np.exp(-.5*(m/gap**2)**2)/(1.+(asym/((1. if pc else 2.)*gap))**2)

def map6(m,w,pc,speed):
    if speed:
        ver,prior,pow0,*_=unpack_speed(BASE[pc])
        order=order_for(ver,pc)
        fc=w[f's6{pc}2_fc']
        fc=fc if fc.shape[1] else None
        m=offset(m,pc,w[f's6{pc}2_B'])
    else:
        ver,pow0,order,fc='base',exponent(pc),4 if pc else 10,None
    X=designs(m,pc,ver)
    F=codebook(m,(w['fan'],w['u0'],fc),order,pow0)
    return X,F,order

def two6(m,w,pc,speed,l,gate):
    X,F,_=map6(m,w,pc,speed)
    K=w[f'read6_{pc}_{speed}'][:,l,:]
    s=np.einsum('kni,ni->nk',K[:,:,:-1],X)+K[:,:,-1].T
    b=np.einsum('kni,ni->nk',K[:,:,:20],F[:,2])
    if speed:
        a=np.einsum('kni,ni->nk',K[:,:,:20],F[:,1])
        r=.835+.33*(s-.5*(b+a))/np.maximum(b-a,1.e-6)
        return np.where((b-a)>1.e-6,np.maximum(.335,r),gate[:,None])
    return s/np.maximum(1.e-9,b)

def apply6(q,w,z):
    out=z[:,0].copy()
    for pc in [0,1]:
        k=(z[:,2]>=.5)==pc
        if not k.any():continue
        x=q.take(k)
        w0=trust6(x,w,pc)
        l=(z[k,1]>=.5).astype(int)
        m=linearize(x,np.full(len(l),6),w['inv'])
        if not pc:
            g=two6(m,w,pc,0,l,None)
            gate=g[:,0]+w0*(g[:,1]-g[:,0])
            old=g[:,0]
        else:
            # Only use this value for a fan-presence comparison. If a
            # degenerate denominator occurs, the R4Y speed is the fallback.
            gate=old=z[k,0]
        r=two6(m,w,pc,1,l,old)
        speed=r[:,0]+w0*(r[:,1]-r[:,0])
        out[k]=np.where(gate>=.335,speed,gate)
    return out

# Chỉ thay điểm quạt trên các hàng sấy 6. Mặt nạ chọn hàng phải giữ đúng vị trí gốc để không đổi nhãn của lượt khác.
def stages(q,c,w):
    z,d=stages4y(q,c,w)
    k=d==6
    if k.any():z[k,0]=apply6(q.take(k),w,z[k])
    return z,d
def fuse4(ax,z):
    # ax = lamp, charger, broad motor, conditional speed, ...
    active=(z>=.335)&(ax[:,0]>=.5)&(ax[:,1]<.5)
    strong=(z>=.67)|(ax[:,2]>=1.)
    return np.where(active&strong,np.maximum(ax[:,2],z),z)

# Đọc bộ hệ số từ đường dẫn chỉ định, mặc định dùng weights.npz đi kèm tệp suy luận.
def load_weights(path=None):
    if path is None:path=Path(__file__).with_name('weights.npz')
    return zload(path)

# Đầu vào là lượt ADC có 4.000 hàng gồm sai lệch thời điểm, áp và dòng. Trả mã hiển thị, mã buộc chọn, lý do và điểm. Điểm không phải xác suất.
def infer(raw,w=None):
    """No history or labels. Raw input is (4000,3) or (N,4000,3), integer.
    Columns are tick deviation from 500 us, voltage ADC and current ADC.
    Scores are regression coordinates, NOT probabilities.
    Always check reason and shown before displaying FLTD.
    """
    if w is None:w=load_weights()
    q,c=source(raw,w)
    z,d=stages(q,c,w)
    return dict(shown=decode(z,d,q.ok),forced=decode(z,d),reason=q.reason.copy(),score=z)

# Chỉ trả mã được phép hiển thị. Muốn chẩn đoán lượt bị ẩn cần xem thêm trường reason trong kết quả infer.
def predict(raw,w=None):
    return infer(raw,w)['shown']

# Điểm vào của chương trình. Xem các bước theo thứ tự gọi bên dưới. Đọc dữ liệu NumPy · mã hóa dữ liệu thành JSON.
def main():
    import argparse,json
    cli=argparse.ArgumentParser(description='VOLTIS, one decision per 2-second ADC record')
    cli.add_argument('adc',help='Signed 16-bit .npy data, (4000,3) or (N,4000,3)')
    cli.add_argument('--weights',help='Optional NPZ parameters')
    args=cli.parse_args()
    # Đọc dữ liệu NumPy và lưu kết quả vào raw.
    raw=np.load(args.adc,allow_pickle=False,mmap_mode='r')
    # Bổ sung chiều lô khi người dùng chỉ truyền một cửa sổ. Không đổi thứ tự thời gian và kênh đo.
    if raw.ndim==2:raw=raw[None]
    w=load_weights(args.weights)
    for k in batching(len(raw),32):
        z=infer(raw[k],w)
        for h,r in zip(z['shown'],z['reason']):
            print(json.dumps(dict(FLTD=fmt(h)if h>=0 else None,status=FLAGS[int(r)])))

# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':main()
