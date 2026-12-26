# Kiểm thử · Đối chiếu   /   thu-sai-lech.py
# Mục đích · Tính thử ảnh hưởng của sai lệch kênh tương tự, dấu và hệ số hiệu chỉnh khi đọc dữ liệu đo.
# Đầu vào · Tín hiệu gốc và thay đổi giả lập về kênh hoặc thời gian.
# Đầu ra · Kết quả trước và sau khi gây sai lệch có kiểm soát, giúp đánh giá độ nhạy.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Đánh giá ngoại tuyến bằng dữ liệu biến đổi. Không ghi firmware, không sửa số đo."""
from pathlib import Path
import os,sys,csv,json,time
for k in ('MKL_NUM_THREADS','OMP_NUM_THREADS','OPENBLAS_NUM_THREADS','BLIS_NUM_THREADS'):os.environ[k]='1'
import numpy as np
here=Path(__file__).resolve().parent
base=here.parents[1]
code=base/'05-Ma-nguon-T18'
sys.path.insert(0,str(code))
import replay as r
out=base/'08-Thu-nghiem-rieng/03-Do-nhay'
# Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
out.mkdir(exist_ok=True,parents=True)
# Thay đổi có kiểm soát trên bản sao của tín hiệu. So kết quả với đầu vào gốc khi giữ nguyên nhãn để tách
# ảnh hưởng biên độ và pha.
def analog(raw,gu,gi,lag):
 # Relative time lag at nominal 50 Hz, reflected 48 samples on each side.
 z=raw.copy()
 x=z[:,:,1:].astype(float)
 dc=x.mean(1,keepdims=True)
 x-=dc
 if lag:
  a=np.pad(x[:,:,1],((0,0),(48,48)),mode='reflect')
  N=a.shape[1]
  # Chuyển giữa miền mẫu và miền tần số. Đọc cùng độ dài cửa sổ và cách chuẩn hóa hệ số.
  F=np.fft.rfftfreq(N,.0005)
  ph=np.exp(-1j*F*(lag/180*np.pi)/50.)
  x[:,:,1]=np.fft.irfft(np.fft.rfft(a,axis=1)*ph[None,:],n=N,axis=1)[:,48:-48]
 x*=(gu,gi)
 x+=dc
 z[:,:,1:]=np.round(x).clip(-32768,32767).astype('i2')
 return z
# Ghép các đại lượng thành cột · đổi độ sang radian · tính hàm mũ.
def calibration(gu,gi,lag):
 # Synthetic synchronous bench providing a *separate* 50 Hz reference. Estimate fundamental ratio and delay.
 t=2*np.pi*np.arange(4000)/40.
 ref=np.column_stack([14000+3300*np.cos(t),15800+2100*np.cos(t-.65)])
 aux=np.column_stack([14000+3300*gu*np.cos(t),15800+2100*gi*np.cos(t-.65-np.deg2rad(lag))])
 Q=np.exp(-1j*t)
 ratio=(Q@np.round(aux))/(Q@np.round(ref))
 # Lấy góc của số phức theo radian, dùng làm mốc pha khi so hoặc xoay các thành phần phổ.
 return float(abs(ratio[0])),float(abs(ratio[1])),float(-np.angle(ratio[1]/ratio[0],deg=True))
def signs(v):return tuple(n!='0'for n in v)
scenarios=[
 ('goc',1,1,0,0), ('I_2.5',1,1.025,0,0), ('U_2.5',1.025,1,0,0),
 ('I_U_2.5',1.025,1.025,0,0),('tre_1',1,1,1,0),('tre_025',1,1,.25,0),
 ('I_2.5_bu',1,1.025,0,1), ('U_2.5_bu',1.025,1,0,1), ('tre_1_bu',1,1,1,1),
 ('dong_thoi',1.025,.975,1,0),('dong_thoi_bu',1.025,.975,1,1),
 ('dong_thoi_bu_lech',1.025,.975,1,2),('dong_thoi_bu_lech_nho',1.025,.975,1,3)]
# Điểm điều phối của phép thử. Đọc tham số đầu vào rồi lần theo thứ tự chuẩn bị dữ liệu, tính kết quả và
# kiểm các điều kiện kết thúc.
def run():
 raw=np.load(code/'samples/ADC-A-H.npz',allow_pickle=False)['adc']
 assert r.pack(memoryview(raw).cast('B'))=='9b022f25d1c951f9da6d2a8bbd6d4ce32abd13ff2a3a73c9359ab625e757fa60'
 expected=r.reading(code/'check/oracle_site.csv')
 rr=[];ep_rr=[];tables=[]
 # Xử lý lần lượt (name, u, i, d, cal) theo scenarios.
 for name,u,i,d,cal in scenarios:
  begin=time.time();gu,gi,lag=calibration(u,i,d)
  if cal==2:gu*=1.0025;gi*=.9975;lag+=.1
  if cal==3:gu*=1.001;gi*=.999;lag+=.04
  f=0;rows=[];nclip=0
  for ep,m in r.SPANS.items():
   w,aux=r.weights(r.fold('site',ep))
   pred=[]
   for j in range(f,f+m,48):
    x=raw[j:min(f+m,j+48)]
    if name!='goc':x=analog(x,u,i,d)
    nclip+=int(np.any((x[:,:,1:]==32767)|(x[:,:,1:]==-32768),axis=(1,2)).sum())
    if cal:x=analog(x,1/gu,1/gi,-lag)
    pred+=r.predict(x,w,aux,batch=48)
   records=r.apply(w,pred,range(m))
   if name=='goc':assert all(expected[f+j]['shown']==a['shown']for j,a in enumerate(records))
   f+=m
   rows+=records
  for g in ['ABCDEFGH','ABC','DEH','FG',*'ABCDEFGH']:
   keep=[(e['ref'],p['shown'],e['shown']) for p,e in zip(rows,expected,strict=True)if e['ep'] in g]
   q=dict(thu=name,nhom=g,n=len(keep),dung_bat_tat=sum(signs(a)==signs(b)for a,b,c in keep),dung_ma=sum(a==b for a,b,c in keep),an=sum(not b for a,b,c in keep),doi_ma=sum(c!=b for a,b,c in keep),moi_sai=sum(a==c!=b for a,b,c in keep),moi_dung=sum(a==b!=c for a,b,c in keep))
   ep_rr.append(q)
   if g=='ABCDEFGH':rr.append(dict(**q,gu=u,gi=i,tre_do=d,bu=cal,gu_do=gu if cal else '',gi_do=gi if cal else '',tre_do_dc=lag if cal else '',cham_bien=nclip))
  tables.append([p['shown']for p in rows])
  print(name,rr[-1]['dung_bat_tat'],rr[-1]['dung_ma'],rr[-1]['an'],round(time.time()-begin,1),'s',flush=True)
  r.save(out/'Do-nhay.csv',rr)
  r.save(out/'Theo-nhom.csv',ep_rr)
  r.save(out/'Du-doan.csv',[dict(i=j,**{spec[0]:table[j]for spec,table in zip(scenarios,tables)})for j in range(len(expected))])
 print('Mô phỏng hoàn tất')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':run()
