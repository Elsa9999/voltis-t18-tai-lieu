# Kiểm thử · Đối chiếu   /   kiem_bang_515.py
# Mục đích · Áp thay đổi có kiểm soát vào dữ liệu đo và chấm lại để ước lượng độ nhạy của bộ nhận dạng.
# Số trong tên gắn với lần lập bảng ban đầu.
# Đầu vào · Tín hiệu gốc và thay đổi giả lập về kênh hoặc thời gian.
# Đầu ra · Kết quả trước và sau khi gây sai lệch có kiểm soát, giúp đánh giá độ nhạy.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Tính lại hai tiêu chí của Bảng 5.15 từ ADC gốc. Chạy ngoại tuyến.
Đối số 1 trỏ tới thư mục 05-Ma-nguon-T18, đối số 2 trỏ tới thư mục ghi kết quả mới.
Không dùng nhãn khi nhận dạng, không học lại hệ số, không ghi vào thiết bị.
"""
from pathlib import Path
import os, sys, time, csv
for key in ('OPENBLAS_NUM_THREADS','MKL_NUM_THREADS','OMP_NUM_THREADS','BLIS_NUM_THREADS'):
    os.environ[key]='1'
import numpy as np
if len(sys.argv)!=3:
    raise SystemExit('Dùng lệnh python -B kiem_bang_515.py <thu_muc_ma> <thu_muc_moi>')
code=Path(sys.argv[1]).resolve()
folder=Path(sys.argv[2]).resolve()
if not (code/'samples/ADC-A-H.npz').is_file():
    raise SystemExit('Chưa thấy ADC-A-H.npz. Hãy chọn đúng thư mục 05-Ma-nguon-T18.')
if any((folder/name).exists() for name in ('515-detail.csv','515-counts.csv')):
    raise SystemExit('Đã có kết quả ở nơi lưu. Hãy chọn tên thư mục mới.')
# Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
folder.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(code))
import replay as r

# Mỗi lần chỉ biến đổi một bản sao. Giữ nguyên độ lệch một chiều khi đổi độ lợi hoặc pha.
# Thay đổi có kiểm soát trên bản sao của tín hiệu. So kết quả với đầu vào gốc khi giữ nguyên nhãn để tách
# ảnh hưởng biên độ và pha.
def transform(raw,scenario,rng):
    if scenario=='origin':
        return raw
    # Ba cột lần lượt là độ lệch thời điểm lấy mẫu (µs), mã áp và mã dòng.
    # Với jitter3, chỉ độ lệch thời gian thay đổi. Khoảng [-3, 4) cho 7 giá trị nguyên.
    z=raw.copy()
    if scenario=='jitter3':
        z[:,:,0]+=rng.integers(-3,4,size=z.shape[:2],dtype='i2')
        return z
    x=z[:,:,1:].astype(float)
    dc=x.mean(1,keepdims=True)
    x-=dc
    if scenario.startswith('P'):
        # Kéo dài đối xứng hai đầu trước khi làm trễ dòng. Góc đặt tại tần số 50 Hz.
        pad=np.pad(x[:,:,1],((0,0),(48,48)),mode='reflect')
        n=pad.shape[1]
        # Chuyển giữa miền mẫu và miền tần số. Đọc cùng độ dài cửa sổ và cách chuẩn hóa hệ số.
        freqs=np.fft.rfftfreq(n,.0005)
        phase=np.exp(-1j*freqs*(float(scenario[1:])/180*np.pi)/50.)
        x[:,:,1]=np.fft.irfft(np.fft.rfft(pad,axis=1)*phase[None,:],n=n,axis=1)[:,48:-48]
    # Nhân phần xoay chiều của một hoặc cả hai kênh rồi khôi phục giá trị trung bình.
    # Dịch mức nền và thêm nhiễu là hai tình huống riêng. Chặn trong miền số nguyên 16 bit.
    gains={'I1.025':(1,1.025),'V1.025':(1.025,1),'U1.025':(1.025,1.025)}
    x*=gains.get(scenario,(1.,1.))
    x+=dc+((300.,-300.) if scenario=='bias' else (0.,0.))
    if scenario=='noise8':
        x+=rng.normal(0.,8.,size=x.shape)
    z[:,:,1:]=np.round(x).clip(-32768,32767).astype('i2')
    return z

# Nhóm thứ nhất là công ty, tiếp đến nhà, cuối cùng là địa điểm thứ ba.
# Thứ tự vòng lặp và cỡ khối phải khớp rawstate17.py để lặp đúng nhiễu giả ngẫu nhiên.
# Ghép đúng dữ liệu đo với điều kiện thử và giữ các mốc cần đối chiếu. Không dùng kết quả thử để thay mẫu
# gốc.
def replay_case(scenario):
    stream=np.random.default_rng(37751221)
    result=['']*len(samples)
    for ep in 'ABCDEHFG':
        start=sum(r.SPANS[prev] for prev in r.SPANS if prev<ep)
        n=r.SPANS[ep]
        source=r.fold('site',ep)
        coeffs,aux=r.weights(source)
        points=[]
        for j in range(start,start+n,128):
            window=samples[j:min(start+n,j+128)]
            points.extend(r.predict(transform(window,scenario,stream),coeffs,aux,batch=48))
        # Lịch sử của T18 chỉ được dùng bên trong một đợt, theo thứ tự thu ban đầu.
        pred=r.apply(coeffs,points,range(n))
        result[start:start+n]=[p['shown'] for p in pred]
    return result

# Ở states, đầu vào gồm code. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def states(code):
    # Mã bị ẩn không được quy về mã tắt hết tải.
    return tuple(x!='0' for x in code) if len(code)==4 else None

# Bảng tổng hợp và bảng từng lượt được lưu sau mỗi kịch bản đã hoàn tất.
def save(name,rows):
    with (folder/name).open('w',encoding='utf-8-sig',newline='')as file:
        # Cố định tên và thứ tự cột trước khi ghi để có thể ghép bảng với các kết quả khác.
        writer=csv.DictWriter(file,fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

# Kiểm tra toàn bộ byte ADC trước khi đọc nhãn và bộ kết quả đối chiếu.
samples=np.load(code/'samples/ADC-A-H.npz',allow_pickle=False)['adc']
assert r.pack(memoryview(samples).cast('B'))=='9b022f25d1c951f9da6d2a8bbd6d4ce32abd13ff2a3a73c9359ab625e757fa60'
gold=r.reading(code/'check/oracle_site.csv')
original=r.reading(code/'T18/tests/relay18_verify_site.csv')
# Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy lại
# đầu vào.
assert len(gold)==len(samples)==8249
details=[dict(i=y['i'],ep=y['ep'],ref=y['ref'])for y in gold]
summary=[]
for scenario in ('origin','bias','noise8','jitter3','I1.025','V1.025','U1.025','P0.25','P1.0'):
    tic=time.time()
    predicted=replay_case(scenario)
    if scenario=='origin':
        assert all(e['shown']==p for e,p in zip(gold,predicted,strict=True))
    # Chỉ so với nhãn chuẩn sau khi đã có dự đoán. Đối chiếu từng đợt với số sai gốc.
    for row,phat in zip(details,predicted,strict=True):
        row[scenario]=phat
    missed={ep:sum(y['ref']!=y[scenario] for y in details if y['ep']==ep) for ep in r.SPANS}
    baseline={item['ep']:int(item['t18'])for item in original if item['scenario']==scenario and item['replay']=='replay'}
    # on yêu cầu đúng đồng thời bốn trạng thái bật/tắt. full còn yêu cầu đúng nấc.
    on=sum(states(p)==states(y['ref']) for p,y in zip(predicted,gold))
    full=sum(p==y['ref']for p,y in zip(predicted,gold))
    row=dict(test=scenario,n=len(gold),on=on,full=full,hidden=predicted.count(''),valid=missed==baseline)
    print(row,missed,baseline,round(time.time()-tic,2),flush=True)
    summary.append(row)
    save('515-counts.csv',summary)
    save('515-detail.csv',details)
assert all(s['valid'] for s in summary)
