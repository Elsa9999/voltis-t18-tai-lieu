# Kiểm thử · Đối chiếu   /   dao-thu-tu.py
# Mục đích · Phát lại cùng dữ liệu theo nhiều thứ tự để xem bộ nhớ lịch sử ảnh hưởng quyết định đến đâu.
# Mỗi lần xáo vẫn dùng lại cùng nguồn đo.
# Đầu vào · Các bản ghi đã có với trình tự phát lại được thay đổi.
# Đầu ra · So số lượt sai qua các trật tự để xem mức phụ thuộc lịch sử.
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

# Lịch thử gốc do nhóm xây dựng trong audit18.py. Nhãn chỉ dùng để lập các thứ tự thử và chấm điểm.
# Ghép các đại lượng thành cột · nối mảng theo trục đã chọn · liệt kê các giá trị phân biệt. Kết quả được
# trả lần lượt qua yield.
def alltrials(y,rng,N=512):
    idx=np.arange(len(y));f,l,t,d=np.column_stack((y//28,y//14%2,y//7%2,y%7)).T
    for i in range(len(idx)):
        yield 'forward',i,np.roll(idx,-i)
        yield 'backward',i,np.roll(idx[::-1],-i)
    block=[idx[y==code]for code in sorted(set(y))]
    for i in range(N):
        yield 'iid',i,rng.permutation(idx)
        # Ghép các dãy theo trục đã chọn, giữ thứ tự các phần đầu vào để đối chiếu được khi tách lại.
        yield 'state',i,np.concatenate([block[a]for a in rng.permutation(len(block))])
        if i>=96:continue
        for name,col in [('fan',f),('dryer',d),('pc',t),('lamp',l)]:
            # Permute entire mode blocks, then shuffle inside each block
            # Tìm các giá trị khác nhau để tách nhóm hoặc phát hiện phần tử trùng lặp.
            seq=rng.permutation(np.unique(col))
            yield name+'blocks',i,np.concatenate([rng.permutation(idx[col==a])for a in seq])
            for a in np.unique(col):
                ix=idx[col==a]
                yield name+'only'+str(a),i,(ix if i==0 else ix[::-1] if i==1 else rng.permutation(ix))
        for name,mask in [('fan_and_hot',(f>0)&(d==6)),('onlyhot',d==6),
                          ('no46',~np.isin(d,[4,6])),('no45',~np.isin(d,[4,5])),
                          ('fanonlyhotpc',(d==6)&(t==1)&(f>0)),('mixedfan',f>0),
                          ('halfonly',np.isin(d,[4,5]))]:
            g=rng.permutation(idx[mask]);r=rng.permutation(idx[~mask])
            yield 'first_'+name,i,np.r_[g,r]
    for code,a in enumerate(block):yield 'single',code,np.array(a)

# Tạo bộ sinh số ngẫu nhiên · xếp mảng theo trục mới · cộng các phần tử theo trục.
def run():
 x=[row for row in ref.reading(code/'check/oracle_ref.csv') if row['ep']=='H']
 a=ref.reading(code/'T18/tests/audit18_classic_session.csv')
 a={(row['kind'],int(row['rep'])):row for row in a if int(row['n'])==252}
 # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy lại
 # đầu vào.
 assert len(a)==2584
 y=np.array([int(row['y']) for row in x],dtype=int)
 data=[(int(row['g4c']),float(row['x']),np.array([float(row['V'+str(j)])+1j*float(row['W'+str(j)]) for j in range(1,8)]),float(row['p'])) for row in x]
 w,_=ref.weights('ABCDEFG')
 rng=np.random.default_rng(18677219)
 # H never exceeds the 512-record window. Count prior nearby observations in the 3 other modes.
 # Ghép các mảng có cùng kích thước trên một trục mới, giữ thứ tự đối tượng theo đầu vào.
 V=np.stack([m[2]for m in data]); z=2200*V[:,1:7]/np.maximum(1.,V[:,0].real[:,None]);z[:,::2]*=.5
 fp=np.c_[z.real,z.imag]
 distances=np.sum((fp[:,None,:]-fp[None,:,:])**2,axis=2)
 close=distances<44**2
 results=[]
 # Xử lý lần lượt (name, t, j) theo alltrials, rng.
 for name,t,j in alltrials(y,rng):
  if len(j)!=252:continue
  assert np.array_equal(np.sort(j),np.arange(252))
  relay=ref.Relay(w['inv']);support=np.zeros(len(y),int)
  wrong=badon=alert=alert_good=caught=onCaught=baseFlags=0
  for i in j:
   _,h,_,N,P,E,_=relay.advance(*data[i])
   d=h%7 if h>=0 else -1
   mark=d==6 and support[i]<2
   baseFlags+=int(mark)
   # B: only warn while the original detector lacks directional evidence.
   mark=bool(mark and not ((N>=2 and P<2)or E))
   if d in (2,4,5):support+=close[i]
   err=h!=y[i];on=h<0 or ((h>=28)!=(y[i]>=28))
   wrong+=int(err);badon+=int(on)
   alert+=int(mark);alert_good+=int(mark and not err)
   caught+=int(mark and err);onCaught+=int(mark and on)
  row=a[name,t]
  assert int(row['t18'])==wrong and int(row['wrong_on'])==badon,(name,t,row,wrong,badon)
  results.append(dict(kich_ban=name,lan=t,sai_ma=wrong,sai_bat_quat=badon,bao_don=baseFlags,bao=alert,bao_khi_dung=alert_good,bao_khi_sai_ma=caught,bao_khi_sai_bat_quat=onCaught))
 assert len(results)==2584
 ref.save(out/'Thu-tu-2584.csv',results)
 stats={'thu_tu':len(results),'kiem_tra':'Đúng số sai mã và số sai bật/tắt quạt so với toàn bộ 2.584 kịch bản gốc'}
 for k in list(results[0])[2:]:
  v=[j[k]for j in results]
  stats[k]={'min':min(v),'median':float(np.median(v)),'mean':float(np.mean(v)),'max':max(v),'sum':sum(v)}
 (out/'Thong-ke-2584.json').write_text(json.dumps(stats,ensure_ascii=False,indent=2),'utf8')
 print(stats)
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':run()
