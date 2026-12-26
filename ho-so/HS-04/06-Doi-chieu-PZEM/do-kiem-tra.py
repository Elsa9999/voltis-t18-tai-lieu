# Kiểm thử · Đối chiếu   /   do-kiem-tra.py
# Mục đích · Tính lại kết quả đo từ hồ sơ gốc rồi thử một cách lọc bằng tín hiệu tổng hợp. Hai phần trả
# lời hai câu hỏi riêng về phép đo và đáp ứng giả lập.
# Đầu vào · Bản ghi đã thu và điều kiện chọn lượt của cách lọc đang khảo sát.
# Đầu ra · So số đo tính lại với kết quả giữ hoặc bỏ từng lượt của phương án thử.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Tái tính phần đo theo hồ sơ gốc và thử đáp ứng một phương án lọc trên tín hiệu tổng hợp."""
from pathlib import Path
import numpy as np, csv, json,math,statistics
root=Path(__file__).resolve().parents[2]
data=root/'03-So-lieu/Doi-chieu-1812'
trial=root/'08-Thu-nghiem-rieng'
out=trial/'06-Doi-chieu-PZEM'
out.mkdir(exist_ok=True,parents=True)
# Ghi kết quả bằng cấu trúc trường mà các bước sau sẽ đọc. Mã hóa dữ liệu thành JSON.
def save(p,v):p.write_text(json.dumps(v,ensure_ascii=False,indent=2),'utf8')
# Ghi bảng theo tên trường.
def tab(p,rows):
 with p.open('w',encoding='utf-8-sig',newline='')as f:
  w=csv.DictWriter(f,list(rows[0].keys()));w.writeheader();w.writerows(rows)
# Nạp dữ liệu cho các bước xử lý bên dưới. Giải mã JSON.
def load(p):return json.loads(p.read_text(encoding='utf-8-sig'))
d=load(data/'ket-qua.json')
allr=d['rows']
good=[r for r in allr if r['stage'] in ['C','D'] and r['ok']]
# Kiểm tra ràng buộc trên good, allr. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert len(good)==24 and len(allr)==68 and sum(r['ok']for r in allr)==60
# Kiểm tra ràng buộc trên allr. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert len([r for r in allr if r['stage']=='L'and not r['ok']])==3
import struct
# Hàm unpack đọc hoặc tách đầu vào thành thành phần cần dùng. Chú ý trường hợp dữ liệu thiếu, sai kiểu
# hoặc sai cấu trúc.
def unpack(hextext):
 b=bytes.fromhex(hextext)
 assert b[:3]==b'\x01\x04\x14' and len(b)==25
 crc=65535
 for item in b[:-2]:
  crc^=item
  for _ in range(8):crc=(crc>>1)^(0xA001 if crc&1 else 0)
 assert crc==int.from_bytes(b[-2:],'little')
 return list(struct.unpack('>10H',b[3:-2]))
pairs=[]
for r in good:
 original=load(data/r['file'])
 frames=[f['rx']for f in [original['before'],*original['during'],original['after']]]
 registers=[unpack(h)for h in frames]
 assert len(registers)==5
 assert r['equal']==(frames[2]==frames[3])
 for vals,actual in zip(registers,r['reads']):
  assert np.allclose([vals[0]/10,(vals[1]+65536*vals[2])/1000,(vals[3]+65536*vals[4])/10],actual,atol=1e-10)
 a1,a2=registers[2:4];dc=(a2[5]+65536*a2[6])-(a1[5]+65536*a1[6])
 same=a1[:5]==a2[:5];change=[i for i in range(10)if a1[i]!=a2[i]]
 if same and not r['equal']:assert change==[5] and dc==1
 pairs.append(dict(dot=r['stage'],ma=r['code'],luc=r['time'],trung_khung=int(r['equal']),trung_ui_p=int(same),chenh_Wh=dc,thanh_ghi_doi=' '.join(map(str,change))))
# Kiểm tra ràng buộc trên pairs. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert sum(r['trung_ui_p']for r in pairs)==12
tab(out/'Hai-khung-PZEM.csv',pairs)
# Kiểm tra ràng buộc trên all, good. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert all(np.allclose(r['ref'],np.mean(r['reads'][2:4],axis=0),atol=1e-10)for r in good)
rows=[];raw=[]
# Xử lý lần lượt (name, test) theo good.
for name,test in [('C_va_D_co_tai',[r for r in good if r['code']!='0000']),('C_D_dien_ap',good),('C_D_hai_so_doc_khac',[r for r in good if r['code']!='0000' and not r['equal']]),('C_D_hai_so_doc_trung',[r for r in good if r['code']!='0000' and r['equal']]),('D_tai_lon',[r for r in good if r['stage']=='D'])]:
 for k,key in enumerate(('U','I','P')):
  if name=='C_D_dien_ap' and k>0:continue
  assert all(i['eligible'][k]for i in test)
  for pick in ('hai_moc','moc_120','moc_170','trung_vi_5'):
   er=[]
   for r in test:
    # Chọn mốc giữa của dãy đã sắp để giảm ảnh hưởng của vài giá trị khác thường.
    ref={'hai_moc':r['ref'][k],'moc_120':r['reads'][2][k],'moc_170':r['reads'][3][k],'trung_vi_5':np.median(r['reads'],axis=0)[k]}[pick]
    val=r['actual'][k];assert ref>0
    err=100*(val-ref)/ref;er.append(abs(err))
    if name=='C_va_D_co_tai' and pick=='hai_moc':
     raw.append(dict(dot=r['stage'],ma=r['code'],luc=r['time'],kenh=key,PZEM=ref,VOLTIS=val,chenh_phan_tram=err,trung_khung=int(r['equal'])))
   rows.append(dict(nhom=name,kenh=key,moc=pick,n=len(er),so_duoi_1=sum(t<1 for t in er),trung_binh_tuyet_doi=round(float(np.mean(er)),6),lon_nhat_tuyet_doi=round(float(max(er)),6)))
tab(out/'So-sanh-moc-doc.csv',rows);tab(out/'Dung-21-luot.csv',raw)
replies=[]
for file in sorted((data/'Thu-giao-tiep').rglob('Ket-qua.json')):
 f=load(file)
 for k,p in f['phases'].items():
  replies.append(dict(dot=file.parent.name[:15],dat_ms=k,hop_le=p['valid'],so_lenh=p['requests'],hoi_dap_ms_trung_vi_phien=f['roundtrip_ms']['median'],khoang_hoi_ms=p['polls_ms']['median'],doi_UI_P=p['changes']['UIP'],trung_vi_hai_lan_doi_ms=p['change_gaps_ms']['UIP']['median']))
tab(out/'Nhip-doc.csv',replies)
a=19.829935507536668;b=d['cur'][1]
facts=dict(khung_CRC=len(pairs)*5,trung_UIP=sum(r['trung_ui_p']for r in pairs),C_D=len(good),C_D_co_tai=len(raw)//3,so_to_hop=len(set(r['ma']for r in raw)),lap_lai=sum(r['equal']for r in good),lap_lai_co_tai=sum(r['equal']for r in good if r['code']!='0000'),hoi_dap=sum(r['hop_le']for r in replies),hoi_dap_ms=sorted(set(r['hoi_dap_ms_trung_vi_phien']for r in replies)),KI_kiem_tra=a,KI_do=b,chenh_so_voi_KI_moi_pct=100*(b-a)/b,chenh_so_voi_KI_cu_pct=100*(b-a)/a)
save(out/'kiem-tra.json',facts);print(facts)
print([(r['nhom'],r['kenh'],r['n'],r['lon_nhat_tuyet_doi'])for r in rows if r['moc']=='hai_moc'])
# FIR candidate using a normalized sinc with Kaiser window. Only feeds synthetic signals sampled at 8 kHz.
od=trial/'03-Do-nhay'
fs=8000;target=2000;fc=1/(2*np.pi*1e3*1e-7)
N=401;n=np.arange(N)-(N-1)/2
fcut=1000
h=2*fcut/fs*np.sinc(2*fcut/fs*n)*np.kaiser(N,7.85)
h=(h/h.sum()).astype('float32')
# Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy lại
# đầu vào.
assert np.allclose(h,h[::-1])
f=np.fft.rfftfreq(131072,1/fs);H=abs(np.fft.rfft(h.astype(float),131072))
db=lambda x:-20*math.log10(max(1e-15,abs(x)))
passband=max(abs(20*np.log10(H[f<=950])))
stopband=db(max(H[f>=1050]))
# Kiểm tra ràng buộc trên passband, stopband. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert passband<.05 and stopband>65
t=np.arange(2*fs)/fs
tr=[]
for fin in [50,450,850,900,950,975,1000,1050,1100,1950,2000,2950,3950,7050,7950,8050]:
 fold=lambda x,r:abs((x+r/2)%r-r/2)
 rc=1/(1+1j*fin/fc)
 fp=fold(fin,fs)
 outfreq=fold(fin,target)
 fir=np.dot(h,np.exp(-2j*np.pi*fp/fs*n))
 wave=np.cos(2*np.pi*fin*t)
 y=np.convolve(wave,h,mode='valid')[::4]
 testtimes=t[200:-200:4]
 assert np.allclose(y,abs(fir)*np.cos(2*np.pi*fin*testtimes+np.angle(fir)),rtol=1e-6,atol=1e-9)
 tr.append(dict(Hz=fin,Hz_sau_ADC_8k=fp,Hz_sau_2k=outfreq,RC_dB=round(db(rc),6),FIR_dB=round(db(fir),6),tong_dB=round(db(rc*fir),6)))
tab(od/'Gap-pho.csv',tr)
tab(od/'He-so-FIR.csv',[dict(i=k,h=float(q))for k,q in enumerate(h)])
info=dict(R_ohm=1000,C_nF=100,fc=fc,N=N,fs=fs,output=target,transition=[950,1050],delay_ms=1000*(N-1)/2/fs,pass_ripple_db=float(passband),stop_db=float(stopband),attenuation_at_1k=tr[6]['RC_dB'],max_h19_53Hz=53*19)
save(od/'FIR.json',info);print(info)
