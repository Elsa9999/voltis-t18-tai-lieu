# Kiểm thử · Đối chiếu   /   kiem-tra-khoi-dong.py
# Mục đích · Đặt lại bộ nhớ khi phát lại để đo khả năng nhận dạng ngay sau khởi động. Dùng so với chuỗi
# liên tục khi đã có các mẫu trước.
# Đầu vào · Các lượt phát lại với bộ nhớ được đặt lại theo kịch bản.
# Đầu ra · Kết quả những lượt đầu khi chưa có lịch sử, dùng so với chạy liên tục.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Đánh giá lớp báo thiếu dữ liệu, ngoài T18. Chỉ cảnh báo, không sửa dự đoán."""
from pathlib import Path
import csv,numpy as np,sys,os,json,collections
root=Path(__file__).resolve().parents[2]
code=root/'05-Ma-nguon-T18'
sys.path.insert(0,str(code))
import replay as ref
out=root/'08-Thu-nghiem-rieng/04-Khoi-dong'
out.mkdir(exist_ok=True,parents=True)
# Lớp FanNotice tổ chức trạng thái và hành vi trong cùng một đối tượng. Các phương thức chính gồm next.
class FanNotice:
 """Only past measurements can support the present decision. No clock, file, order label or load target."""
 # Khởi tạo trạng thái riêng của đối tượng trước lần gọi đầu tiên.
 def __init__(self):
  self.samples=collections.deque(maxlen=511)
 # Nối mảng theo trục đã chọn.
 def next(self,shown,V):
  ok=bool(shown)
  if ok:
   z=2200.*V[1:7]/max(1.,float(V[0].real));z[::2]*=.5
   # Ghép các dãy theo trục đã chọn, giữ thứ tự các phần đầu vào để đối chiếu được khi tách lại.
   fp=np.concatenate((z.real,z.imag))
   d=int(shown[3])
  else:fp=d=None
  n=0
  if d==6:
   n=sum(1 for f in self.samples if f is not None and np.dot(fp-f,fp-f)<44**2)
  self.samples.append(fp if d in (2,4,5) else None)
  return d==6 and n<2,n
# Gộp các nấc đang chạy về bật để chấm tiêu chí bật tắt riêng với tiêu chí đủ mã.
def bin4(q):return ''.join('0' if x=='0'else'1'for x in q)
# Bắt đầu với bộ nhớ theo kịch bản rồi theo dõi thay đổi quyết định quạt ở từng lượt. Xem riêng nhóm quạt
# đi cùng mức sấy lớn.
def run():
 split=ref.reading(code/'samples/chronology.csv')
 allrows=[];summ=[]
 for mode in ('site','ref'):
  csvdata=ref.reading(code/('check/oracle_'+mode+'.csv'))
  val=[dict(g4c=int(row['g4c']),x=float(row['x']),V=np.array([float(row['V'+str(m)])+1j*float(row['W'+str(m)]) for m in range(1,8)]),p=float(row['p'])) for row in csvdata]
  for policy in ['thu_tu_thuc','H_moi_3','H_chi_say_6','H_quat_kem_say_6','H_tung_luot']:
   rows=[]
   # Xử lý lần lượt episode theo policy.
   for episode in ('ABCDEFGH' if policy=='thu_tu_thuc' else 'H'):
    # Separate test cohorts as in the thesis, fixed BEFORE scoring. Subsetting is never used by .next or Relay.
    ids=[int(i['i'])for i in split if i['ep']==episode]
    if policy in ['H_chi_say_6','H_quat_kem_say_6']:ids=[i for i in ids if csvdata[i]['ref'][3]=='6']
    if policy=='H_quat_kem_say_6':ids=[i for i in ids if csvdata[i]['ref'][0]!='0']
    w,_=ref.weights(ref.fold(mode,episode))
    tracker=ref.Relay(w['inv']);notice=FanNotice()
    # Xử lý lần lượt (n, i) theo enumerate, ids.
    for n,i in enumerate(ids):
     if policy=='H_tung_luot' or (policy=='H_moi_3' and n%3==0):
      tracker.reset();notice=FanNotice()
     q=val[i]
     rec18=tracker.advance(q['g4c'],q['x'],q['V'],q['p'])
     code18=rec18[1]
     predict=ref.fmt(code18)or''
     raw_mark,support=notice.next(predict,q['V'])
     # Comparison B. Suppress a notice when the original rule already has directional support.
     supported=(rec18[3]>=2 and rec18[4]<2)or rec18[5]
     mark=raw_mark and not supported
     if policy=='thu_tu_thuc':assert predict==csvdata[i]['shown']
     true=csvdata[i]['ref']
     rows.append(dict(phep=mode,thu=policy,ep=episode,i=i,du_doan=predict,ho_tro=support,bao_don=int(raw_mark),luu_y=int(mark),dap_an=true,dung_ma=int(predict==true),dung_bat_tat=int(bin4(predict)==bin4(true)),sai_quat=int(bool(predict)and predict[0]!=true[0]),sai_bat_quat=int(bool(predict) and bin4(predict)[0]!=bin4(true)[0])))
   allrows+=rows
   for g in (['ABCDEFGH','ABCDEFG','H',*'ABCDEFG'] if policy=='thu_tu_thuc' else ['H']):
    x=[j for j in rows if j['ep']in g]
    flags=[j for j in x if j['luu_y']]
    quiet=[j for j in x if not j['luu_y'] and j['du_doan']]
    rec=dict(phep=mode,thu=policy,nhom=g,n=len(x),dung_bat_tat=sum(j['dung_bat_tat']for j in x),dung_ma=sum(j['dung_ma']for j in x),an=sum(not j['du_doan']for j in x),bao_don=sum(j['bao_don']for j in x),bao=len(flags),bao_khi_dung_ma=sum(j['dung_ma']for j in flags),bao_khi_dung_bat_tat=sum(j['dung_bat_tat']for j in flags),sai_quat=sum(j['sai_quat']for j in x),sai_quat_co_bao=sum(j['sai_quat']for j in flags),sai_bat_quat_co_bao=sum(j['sai_bat_quat']for j in flags),khong_bao=len(quiet),khong_bao_dung_ma=sum(j['dung_ma']for j in quiet))
    summ.append(rec)
    if g in ('ABCDEFGH','H'):print(mode,policy,g,*list(rec.values())[3:13])
 ref.save(out/'Pham-vi-canh-bao.csv',summ);ref.save(out/'Nhat-ky.csv',allrows)
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':run()
