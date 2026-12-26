# VOLTIS   /   TRẠM ĐO TRÊN MÁY TÍNH   /   PYTHON   /   ĐỐI CHIẾU PZEM
#
# Vì sao cần tệp này? Tủ và mô-đun PZEM đo cùng một nhánh nhưng trả dữ liệu khác thời điểm.
# Chương trình ghép hai nguồn và kiểm tra độ ổn định trước khi so sánh.
# Đầu vào • Một lượt lấy mẫu trên ESP32-S3, số đọc PZEM và mã tải do người đo đặt. Tệp
# bench_protocol.py cùng thư mục giải mã các phản hồi.
# Đầu ra • Nhật ký từng lượt có thời điểm, mã tải và cờ ok. Khi đọc lại cần tách lượt bị loại,
# không tải và có tải trước khi tính độ lệch.
# Đọc theo thứ tự • PLAN mô tả thứ tự tải, paired_burst thu hai nguồn, match kiểm tra số đọc,
# capture lưu kết quả. Các thao tác này chạy trên máy tính.
# Cách đọc mã • Bốn chữ số lần lượt chỉ nấc quạt, đèn, sạc laptop và chế độ máy sấy. Ví dụ 2106
# là quạt 2, đèn bật, sạc tắt, sấy 6. Giữ cả số 0 ở đầu mã.
#
# Vị trí trong thử nghiệm • Đợt A xác định hệ số. Đợt B dùng các lượt khác để kiểm tra trên máy
# tính. Kế hoạch đã loại các trạng thái có sạc laptop vì dòng và công suất dao động.

"""VOLTIS T18. Đối chiếu tương đối trên PC. Không có lệnh nạp firmware."""
# File chạy trên máy tính. NumPy xử lý mẫu, pySerial trao đổi qua USB, threading và
# ThreadPoolExecutor giữ hai đường đọc hoạt động cùng lúc.
from pathlib import Path
import csv,hashlib,json,math,re,time,zlib,threading
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime,timezone
from statistics import median
import numpy as np
import serial
from bench_protocol import frame_status,decode,PROFILE_ID

# Tính đường dẫn từ vị trí của tệp này để tìm cấu hình của chính phiên đó dù mở chương trình từ
# thư mục khác.
ROOT=Path(__file__).resolve().parent
# Đối chiếu dấu kiểm tra của mô hình và cấu hình khi nhận dạng bo. Tránh ghép một lượt từ bản
# khác vào hồ sơ đang thử.
MODEL='ed5e2d580d263ccf42402980fe416f98a89d84abb070cd0b165f451d1966e150'
PROFILE='59c09bb9d4640320bcd758e340d9b0827c317d045ed2e17f547fbcf8eb76c598'
# KV đổi điện áp đầu đo ra V, KI đổi kênh dòng ra A, PHI là góc bù theo độ. Các giá trị này
# thuộc lần chạy gốc, dùng làm mốc trước hiệu chỉnh.
KV,KI,PHI=635.775394829401,20.335832526613697,26.38
# U_V là điện áp hiệu dụng, I_A là dòng hiệu dụng và P_W là công suất tác dụng của nhánh. Dùng
# chung danh sách để ghép đúng đại lượng.
CHANNELS=['U_V','I_A','P_W']
PAUSED=b'PAUSED: ADC IO released to INPUT.'
# Lệnh hỏi địa chỉ 1, hàm 04, bắt đầu từ thanh ghi 0 và đọc 10 thanh ghi. Hai byte cuối là
# CRC-16, chỉ đọc số đo.
REQUEST=bytes.fromhex('01040000000A700D')
# Một hàng gồm số thứ tự 2 byte, mốc thời gian 4 byte, trạng thái 1 byte và 8 giá trị ADC có
# dấu, mỗi giá trị 2 byte. 4.000 × 23 = 92.000 byte.
ROW=np.dtype([('slot','<u2'),('us','<u4'),('status','u1'),('adc','<i2',(8,))])
# Dự kiến lặp ba lượt mỗi trạng thái. Mã FLTD theo thứ tự quạt, đèn, sạc máy tính và máy sấy.
# Giữ kiểu chuỗi để 0004 còn đủ bốn chữ số.
COUNT=3
# FIT dùng để ước lượng hệ số. VAL dành cho lượt kiểm tra riêng sau khi đã chốt hệ số, tránh
# đánh giá trên chính các lượt vừa dùng để khớp.
FIT=['0000','1000','2000','0100','0010','0004']
VAL=['0000','0100','2000','1000','0010','1100','1010','0004','1004']
# Chữ số thứ ba là trạng thái sạc laptop. Giữ các mã có chữ số này bằng 0 ở cả hai tập để tải
# dao động không chi phối hệ số.
FIT=[x for x in FIT if x[2]=='0']
VAL=[x for x in VAL if x[2]=='0']
PLAN=FIT+VAL
# Ghi thời điểm theo UTC để so hai nguồn nhật ký. Khi đo thời lượng, chương trình dùng đồng hồ
# monotonic không bị ảnh hưởng khi chỉnh giờ máy.
def utc():
    return datetime.now(timezone.utc).isoformat(timespec='milliseconds')
# Điều kiện không đạt làm dừng riêng bước đang đo và giữ nguyên lời giải thích. Không thay phản
# hồi lỗi bằng số 0 làm sai trung bình.
def require(x,s):
    if not x:raise ValueError(s)
# Ghi JSON vào tệp tạm rồi mới thay tên. allow_nan=False chặn số không xác định và
# ensure_ascii=False giữ dấu tiếng Việt.
def save(f,obj):
    tmp=f.with_suffix(f.suffix+'.tmp')
    tmp.write_text(json.dumps(obj,ensure_ascii=False,indent=2,allow_nan=False),'utf8')
    tmp.replace(f)
# Tách bốn chữ số thành tên trạng thái để người thao tác đối chiếu với tải đã đặt. Ví dụ 2106 là
# quạt 2, đèn bật, sạc tắt, sấy 6.
def name(code):
    a,b,c,d=map(int,code)
    return ' + '.join(([f'Quạt nấc {a}'] if a else [])+(['Đèn LED'] if b else [])+
        (['Sạc laptop'] if c else [])+([f'Máy sấy chế độ {d}'] if d else [])) or 'Tắt cả bốn tải'
# Gửi một lệnh và đợi đúng chuỗi đánh dấu. Cổng USB có thể chia một dòng làm nhiều phần nên mỗi
# lần đọc được nối vào bộ đệm.
def and_wait(port,cmd,marker,timeout=5):
    port.write(cmd)
    buf=bytearray()
    deadline=time.monotonic()+timeout
    # Dùng hạn chờ thay vì lặp vô hạn. Nếu bo đang bận thì trả lỗi rõ ràng để tránh gán dữ liệu
    # cũ cho lệnh vừa gửi.
    while time.monotonic()<deadline:
        new=port.read(port.in_waiting or 1)
        buf.extend(new)
        if marker in buf and b'\n' in buf.split(marker,1)[-1]:return bytes(buf)
        if b'NET_CONFIG_REJECTED' in buf:raise ValueError('Bo đang bận. Chờ bo rảnh rồi thử lại.')
        require(len(buf)<500000,'Quá nhiều dữ liệu trên cổng. Tắt tự đo và thử lại.')
    raise TimeoutError('Không nhận được phản hồi USB đúng hạn. Kiểm tra cổng đã chọn và tắt tự đo.')
# Hỏi định danh và tình trạng T18 trước khi thu. Phiên bản phải khớp để kết quả còn so được với
# lần chốt trước.
def identify(port):
    msg=and_wait(port,b'?',b'TFT_BURST_ANIMATION',9)
    require(re.search(rb'T18_STATUS ready=1 [^\r\n]*hash='+MODEL.encode()+rb'\s',msg),'Không đúng bản T18 đã chốt hoặc bo chưa sẵn sàng.')
    require(re.search(rb'SCADA_STATUS[, ][^\r\n]*\bauto=0\b',msg),'Hãy dừng tự đo trên TFT rồi thử lại.')
    and_wait(port,b'p',PAUSED,4)
# Đường đọc qua S3. Tách chuỗi hex của khung gửi và khung nhận trong nhật ký. Cấu hình hai cổng
# dùng direct_reference bên dưới.
def reference(port):
    t0=utc()
    data=and_wait(port,b'@PZEM FC04 1\n',b'RESULT ',4)
    tx=re.search(rb'(?:^|\n)TX ([\da-fA-F]+)\s',data)
    rx=re.search(rb'(?:^|\n)RX ([\da-fA-F]+)\s',data)
    require(tx and rx and b'RESULT VALID' in data,'PZEM không trả khung FC04 hợp lệ. Kiểm tra cấu hình trước khi tiếp tục.')
    packet=bytes.fromhex(rx[1].decode())
    require(bytes.fromhex(tx[1].decode())==REQUEST and frame_status(packet,1,PROFILE_ID)=='VALID','Sai CRC, địa chỉ hoặc hàm Modbus.')
    return decode_reference(packet,t0)
# Chuyển các byte của phản hồi đã được kiểm tra thành V, A, W, Hz và hệ số công suất. Giữ lại
# chuỗi byte để truy ngược khi một con số bất thường.
def decode_reference(packet,t0):
    ref=decode(packet,1,PROFILE_ID)
    require(80<=ref['U_V']<=300 and 40<=ref['frequency_Hz']<=65,'PZEM không có số đo lưới hợp lệ.')
    return dict(start=t0,end=utc(),tx=REQUEST.hex(),rx=packet.hex(),**{k:ref[k] for k in CHANNELS+['frequency_Hz','PF']})
# Đường đọc qua CH340G riêng của PZEM. Xóa byte đang đọng, gửi lệnh mới rồi ghi cả hai mốc đầu
# cuối của giao dịch.
def direct_reference(p,origin=None):
    """Read ten input registers only. Timestamps bracket USB traffic, not device integration."""
    p.reset_input_buffer()
    t0=utc()
    start=time.monotonic()
    require(p.write(REQUEST)==len(REQUEST),'Gửi thiếu yêu cầu đọc PZEM.')
    header=p.read(3)
    # Đầu khung 3 byte cho biết loại phản hồi. Hàm lỗi 0x84 chỉ cần thêm hai byte CRC, khung
    # thường còn 20 byte dữ liệu và hai byte CRC.
    require(len(header)==3,'PZEM chưa phản hồi đủ. Kiểm tra COM, địa chỉ 1 và tốc độ 9600.')
    packet=header+p.read(2 if header[1]==0x84 else 22)
    end=time.monotonic()
    status=frame_status(packet,1,PROFILE_ID)
    require(status=='VALID','Khung PZEM qua USB không hợp lệ ('+status+').')
    result=decode_reference(packet,t0)
    # roundtrip_ms là thời gian một lần giao dịch trên máy tính. Đây là đại lượng khác với chu
    # kỳ PZEM thay số đo nội bộ.
    result['roundtrip_ms']=round((end-start)*1000,2)
    if origin is not None:
        result.update(start_ms=round(1000*(start-origin),2),end_ms=round(1000*(end-origin),2))
    return result
# Kiểm tra nhận diện bo và đường PZEM trước khi bắt đầu cả chuỗi đo. Tránh mở được cổng nhưng
# nhận sai thiết bị.
def probe(port,pzem=None):
    identify(port)
    return reference(port) if pzem is None else direct_reference(pzem)
# Hai cổng dùng tốc độ khác nhau. PZEM dùng 9.600 bit/s, cổng lệnh của bo dùng 115.200 bit/s.
# Cấu hình trạng thái chân điều khiển trước khi mở.
def open_usb(com,*,pzem=False):
    require(re.fullmatch(r'COM[0-9]+',com) is not None,'Chọn đúng cổng COM.')
    p=serial.Serial(baudrate=9600 if pzem else 115200,timeout=.45 if pzem else .15,write_timeout=2)
    p.dtr=p.rts=False
    p.port=com
    p.open()
    return p
# Yêu cầu một lượt trên tủ. Dữ liệu trả về trộn dòng thông báo và khối ADC nhị phân, nên chỉ
# tách theo xuống dòng ở phần văn bản.
def burst(p,marker=None):
    p.write(b'f')
    t=time.monotonic()+30
    b=bytearray()
    payload=None
    lines=[]
    while time.monotonic()<t:
        chunk=p.read(max(1,min(p.in_waiting,16384)))
        b.extend(chunk)
        while b'\n' in b:
            pos=b.index(b'\n')
            line=bytes(b[:pos]).rstrip(b'\r')
            del b[:pos+1]
            if marker and line.startswith((b'BURST_BEGIN ',b'BURST_IO_RELEASED:')):
                marker(line)
            # Dòng RAW_PACKED_V1 công bố số mẫu, số byte và CRC32. Đọc đúng chiều dài trước khi
            # chuyển về phần văn bản tiếp theo.
            elif line.startswith(b'RAW_PACKED_V1'):
                h=re.fullmatch(rb'RAW_PACKED_V1 4000 92000 ([\da-fA-F]{8})',line)
                require(h and payload is None,'Bản ghi không đủ 4.000 mẫu hoặc có khung trùng.')
                while len(b)<92001 and time.monotonic()<t:
                    b.extend(p.read(92001-len(b)))
                # 92.000 byte là dữ liệu. Byte thứ 92.001 là dấu kết thúc khối. Các byte xuống
                # dòng nằm trong bản ghi nhị phân phải được giữ nguyên.
                require(len(b)>=92001 and b[92000]==10,'Khung ADC bị thiếu hoặc mất kết nối.')
                payload=bytes(b[:92000])
                del b[:92001]
                # Kiểm tra CRC32 của phần ADC sau khi gom đủ byte. Đây là kiểm tra riêng, khác
                # CRC-16 trong phản hồi của PZEM.
                require(zlib.crc32(payload)==int(h[1],16),'CRC32 của khung ADC không đúng.')
            elif line.startswith((b'ADC_DEFERRED',b'R7_ADC_TIMING_ABORT',b'RAW_PACKED_WRITE_INCOMPLETE')):
                raise ValueError('Lỗi nhịp lấy mẫu, màn hình đang bận hoặc lỗi truyền ADC.')
            elif line.startswith((b'BURST_END ',b'METER_POWER ')):
                lines.append(line)
            elif line.startswith(PAUSED):
                require(payload is not None,'Chưa nhận được dữ liệu ADC.')
                return payload,lines
    raise TimeoutError('Hết thời gian chờ khung ADC.')
# Tính độc lập trên máy tính từ cùng dữ liệu thô để so với số hiển thị trên tủ. Việc này giúp
# tách lỗi giải khung khỏi lỗi đổi hệ số.
def calculate(raw):
    x=np.frombuffer(raw,dtype=ROW)
    # Kiểm tra đủ 4.000 mẫu, đúng thứ tự, trạng thái hợp lệ và nhịp 500 ± 50 µs. Loại lượt chạm
    # biên ADC vì đỉnh bị cắt có thể làm sai RMS.
    require(len(x)==4000 and np.all(x['slot']==np.arange(4000)) and not x['status'].any(),'Sai số mẫu hoặc trạng thái ADC.')
    dt=np.diff(x['us'])
    require(np.all((dt>=450)&(dt<=550)),'Nhịp ADC vượt 450–550 µs.')
    require(np.max(abs(x['adc'][:,:2].astype('i4')))<32760,'Bão hòa ADC.')
    # Chỉ phần đo U, I và P lấy 2.000 cặp cuối, tức giây thứ hai. T18 dùng cửa sổ 4.000 cặp.
    # Thang ±5 V và mã có dấu cho bước 5/32.768 V.
    a=x['adc'][2000:,:2].astype(float)*(5./32768.)
    # Trục thời gian được đặt giữa hai mẫu trung tâm. Trừ trung bình để bỏ mức DC rồi trừ đường
    # xu thế tuyến tính của từng kênh.
    t=(np.arange(2000)-999.5)/2000.
    a-=a.mean(axis=0)
    a-=t[:,None]*(t@a)/(t@t)
    # Dấu trừ ở kênh dòng theo chiều quy ước cảm biến của bộ đo. Đổi dấu tùy tiện có thể đảo dấu
    # công suất tác dụng.
    u=KV*a[:,0]; i=-KI*a[:,1]
    # Tạo thành phần dòng vuông pha bằng biến đổi Hilbert. Bỏ thành phần DC và điểm Nyquist
    # trước khi nhân phổ với −j rồi biến đổi ngược.
    f=np.fft.rfft(i)
    f[0]=f[-1]=0
    ih=np.fft.irfft(-1j*f,n=2000)
    # RMS bằng căn của trung bình bình phương. direct là trung bình tích u và i. quad dùng dòng
    # vuông pha để thử nhiều góc bù mà không cần đọc lại ADC.
    return dict(U_V=float(np.sqrt(np.mean(u*u))),I_A=float(np.sqrt(np.mean(i*i))),
                direct=float(np.mean(u*i)),quad=float(np.mean(u*ih)))
# math.sin và math.cos nhận radian nên phải đổi từ độ. Giữ đúng dấu của thành phần vuông pha
# theo quy ước đã dùng khi tính quad.
def watts(b,phi):
    return b['direct']*math.cos(math.radians(phi))-b['quad']*math.sin(math.radians(phi))
# Đối chiếu thông báo cuối lượt, trạng thái và cấu hình với số tính lại từ ADC. Lượt chỉ được
# ghép nếu hai phía thật sự dùng cùng phép đo.
def inspect_burst(payload,lines):
    end=[l for l in lines if l.startswith(b'BURST_END ')]
    m=[l for l in lines if l.startswith(b'METER_POWER ')]
    require(len(end)==len(m)==1 and b'captured=4000 valid=4000 invalid=0 skipped=0 ' in end[0] and
            b'warmup_errors=0 ' in end[0],'Bo không xác nhận đủ 4.000 mẫu hợp lệ.')
    config=json.loads(m[0].split(b' ',1)[1])
    require(config.get('ok') is True and config.get('calibration_sha256')==PROFILE and
            config.get('input_current_polarity')==-1,'Cấu hình đo điện trên bo khác bản T18 cần đối chiếu.')
    a=calculate(payload)
    a['P_W']=watts(a,PHI)
    # Ngưỡng so phần mềm theo thứ tự V, A, W. Đây là dung sai khi tính lại trên cùng dữ liệu,
    # khác kết quả đối chiếu bằng hai thiết bị.
    for k,tol in zip(CHANNELS,[.0001,.00001,.01]):
        require(abs(a[k]-config[k])<tol,'Khác kết quả tính trên bo ở '+k)
    a['actual']={k:config[k] for k in CHANNELS}
    return a
# Đối chiếu theo thời gian và độ ổn định. Trong chế độ hai cổng chỉ lấy hai lần đọc cuối nằm
# trong cửa sổ để tính trung bình PZEM.
def match(before,after,bo,during=None):
    all_reads=[before,*(during or []),after]
    # Các lần đọc trước, trong và sau đều được dùng để phát hiện tải dao động. Chỉ hai mốc ở
    # 1,20 s và 1,70 s được dùng làm số đối chiếu ở chế độ hai cổng.
    selected=during[-2:] if during else all_reads
    r={k:sum(x[k] for x in selected)/len(selected) for k in CHANNELS}
    stable={}; allowed={}
    # So độ trải lớn nhất trừ nhỏ nhất trên từng đại lượng. Có ngưỡng sàn để hạn chế tỷ số thiếu
    # ổn định khi điện áp, dòng hoặc công suất quá thấp.
    for k,floor,tol in zip(CHANNELS,[80,.1,10],[1.,max(.005,.03*r['I_A']),max(2.,.03*r['P_W'])]):
        stable[k]=max(x[k] for x in all_reads)-min(x[k] for x in all_reads)<=tol+1e-10
        allowed[k]=stable[k] and min(before[k],after[k],bo[k])>=floor
    return r,stable,allowed
# Tổ chức hai luồng. Luồng chính nhận dữ liệu tủ, luồng phụ hỏi PZEM. Các tín hiệu đồng bộ giúp
# việc hỏi bám theo mốc thu thực tế trên máy tính.
def paired_burst(port,pzem,log):
    # Use T18 control lines rather than the end of the 92 kB USB transfer.
    marks={}
    started=threading.Event()
    cancel=threading.Event()
    log['during']=[]
    # Ghi nhận thời điểm bo báo bắt đầu và nhả ADC. Hai dấu này khoanh khoảng thu để kiểm tra
    # thời gian phản hồi.
    def marker(line):
        tag='begin' if line.startswith(b'BURST_BEGIN ') else 'released'
        require(tag not in marks,'Bo đã lặp lượt thu. Cần ghép lại thời gian.')
        marks[tag]=time.monotonic()
        log[tag+'_received']=utc()
        if tag=='begin':
            require(line.startswith(b'BURST_BEGIN slots=4000 period_us=500 '),'Khác cấu hình thời gian T18.')
            started.set()
        else:
            require('begin' in marks,'Thiếu mốc bắt đầu T18.')
            log['host_window_ms']=round(1000*(marks[tag]-marks['begin']),2)
    # Lên lịch hỏi PZEM theo thời gian đã trôi từ đầu lượt. Lần ở 0,45 s theo dõi độ ổn định.
    # Hai lần ở 1,20 s và 1,70 s ghép với giây tính điện.
    def sample():
        started.wait()
        if cancel.is_set():return
        origin=marks['begin']
        for delta in (.45,1.20,1.70):
            if cancel.wait(max(0,origin+delta-time.monotonic())):return
            read=direct_reference(pzem,origin)
            log['during'].append(read)
            require(read['end_ms']<=delta*1000+250,'PZEM phản hồi trễ trong cửa sổ đo.')
        # Wait until the firmware has actually released the ADC.
        # Đợi tủ báo kết thúc hoặc tín hiệu hủy rồi mới kết thúc việc đọc. Hạn chờ ngăn luồng
        # phụ bị treo.
        if not released.wait(4) or cancel.is_set():return
        if cancel.wait(.25):return
        log['after']=direct_reference(pzem,origin)
    released=threading.Event()
    # Chuyển thông báo từ bộ đọc USB cho luồng đang đợi. Tránh khóa cả hai cổng trong khi chờ
    # một cổng.
    def notify(line):
        marker(line)
        if 'released' in marks:released.set()
    log['before']=direct_reference(pzem)
    with ThreadPoolExecutor(max_workers=1) as executor:
        job=executor.submit(sample)
        try:
            raw,lines=burst(port,notify)
            require('released' in marks and 'begin' in marks,'Không nhận đủ mốc đo từ T18.')
        except Exception:
            cancel.set();started.set();released.set()
            raise
        job.result()
    require(1900<=log['host_window_ms']<=2150,'Thời gian nhận hai mốc T18 bất thường.')
    require(len(log['during'])==3 and 'after' in log,'Thiếu mẫu PZEM ghép thời gian.')
    last=log['during'][-2:]
    # Yêu cầu trọn vẹn hai giao dịch trong giây cuối. So tâm trung bình với mốc 1,5 s để lưu độ
    # lệch ghép thời gian.
    require(all(1000<=v['start_ms']<v['end_ms']<=min(2000,log['host_window_ms']) for v in last),
            'Không đủ hai lần đọc PZEM trong giây cuối.')
    log['read_center_offset_ms']=round(sum(v['start_ms']+v['end_ms'] for v in last)/4-1500,2)
    return raw,lines

# Đơn vị lưu là một lượt, gồm trạng thái đặt, khung ADC, số đo trên tủ, phản hồi PZEM và cờ chất
# lượng. Lượt lỗi vẫn có lý do để kiểm tra lại.
def capture(port,step,out,seen,pzem=None):
    log=dict(created=utc(),step=step,code=PLAN[step],stage='A' if step<len(FIT) else 'B',ok=False)
    log.update(mode='dual' if pzem is not None else 'bridge',
               t18_com=getattr(port,'port',None),pzem_com=getattr(pzem,'port',None))
    try:
        if pzem is None:log['before']=reference(port)
        a=time.monotonic()
        log['adc_start']=utc()
        raw,lines=burst(port) if pzem is None else paired_burst(port,pzem,log)
        b=time.monotonic()
        log['adc_end']=utc()
        if pzem is None:log['after']=reference(port)
        log['burst_wall_seconds']=round(b-a,4)
        out.with_suffix('.bin').write_bytes(raw)
        log['raw_sha256']=hashlib.sha256(raw).hexdigest()
        # Lấy riêng hai cột tín hiệu áp và dòng để tạo dấu kiểm tra. Nhờ vậy hai khối có thời
        # gian khác nhau nhưng cùng dạng sóng vẫn có thể được nhận ra.
        data=np.frombuffer(raw,dtype=ROW)['adc'][:,:2].copy()
        fingerprint=hashlib.sha256(data.tobytes()).hexdigest()
        log['signal_sha256']=fingerprint
        require(fingerprint not in seen,'Dạng sóng đã thu trùng lượt cũ.')
        seen.add(fingerprint)
        # Ghép các kênh sau khi kiểm tra số tính lại. Nếu PZEM thay đổi vượt ngưỡng thì loại
        # lượt và ghi tên đại lượng không ổn định.
        log['meter']=inspect_burst(raw,lines)
        ref,stable,eligible=match(log['before'],log['after'],log['meter'],log.get('during'))
        log.update(ref=ref,stable=stable,eligible=eligible)
        require(all(stable.values()),'PZEM dao động ở '+', '.join(k for k in stable if not stable[k])+'. Chờ tải ổn định.')
        if PLAN[step]=='0000':
            # Mã 0000 được kiểm riêng theo ngưỡng nền. Không dùng tỷ lệ với công suất đối chiếu
            # bằng 0.
            require(ref['I_A']<.05 and ref['P_W']<2,'PZEM vẫn có tải, kiểm tra lại trạng thái.')
        else:
            require(ref['P_W']>=5 and ref['I_A']>.02,'Số đo PZEM quá nhỏ so với trạng thái có tải.')
        log['ok']=True
        return log
    except Exception as exc:
        log['error']=str(exc)
        raise
    # Dù thành công hay lỗi vẫn ghi nhật ký. Đếm lọc theo trường ok khi tổng hợp, không bỏ mất
    # bằng chứng của lần bị loại.
    finally:
        save(out.with_suffix('.json'),log)

# Gom theo bước lập kế hoạch để các lượt lặp của cùng trạng thái được xử lý cùng nhau.
def groups(rows):
    return {index:[r for r in rows if r['step']==index] for index in sorted(set(r['step'] for r in rows))}
# Khóa bộ hệ số dựa trên các lượt A đạt điều kiện. Bước B sẽ kiểm lại khóa trước khi dùng, tránh
# thay dữ liệu đầu vào sau lúc chọn.
def lock(rows):
    require(len({r.get('mode','bridge') for r in rows if r['ok']})<=1,'Phiên có hai cách ghép PZEM khác nhau.')
    a=groups([r for r in rows if r['stage']=='A' and r['ok']])
    require(set(a)==set(range(len(FIT))) and all(len(rr)==COUNT for rr in a.values()),'Thiếu một bước đối chiếu A.')
    scales={}
    blocks={}
    for k in CHANNELS[:2]:
        med={}
        # Từng mức tải lấy trung vị tỷ số PZEM chia số đo bo. Lấy tiếp trung vị giữa các mức để
        # một tải có nhiều lượt không lấn át các tải khác.
        for step,rr in a.items():
            pairs=[r['ref'][k]/r['meter'][k] for r in rr if r['eligible'][k] and r['code']!='0000']
            if len(pairs)>=2:med[step]=median(pairs)
        require(len(med)>=3,'Chưa đủ ba mức tải hợp lệ cho '+k+'. Giữ nguyên cấu hình.')
        scales[k]=median(med.values())
        blocks[k]=len(med)
    su,si=(scales[k] for k in CHANNELS[:2])
    require(.8<su<1.2 and .8<si<1.2,'Hệ số lệch lớn. Kiểm tra lại nhánh đo, cảm biến và cấu hình PZEM.')
    # Chỉ dùng nhóm có số đọc tin cậy đồng thời trên ba kênh khi thử bù pha cho công suất.
    phase_sets=[[r for r in rr if r['eligible']['P_W'] and r['eligible']['I_A'] and r['eligible']['U_V']]
                for rr in a.values()]
    phase_sets=[rr for rr in phase_sets if len(rr)>=2]
    # Hàm mục tiêu gom lệch công suất tương đối theo trung vị. Mẫu số có sàn 20 W để trường hợp
    # công suất nhỏ không chi phối quá trình chọn góc.
    def score(phi):
        return median([median([abs(watts(r['meter'],phi)*su*si-r['ref']['P_W'])/max(20,r['ref']['P_W']) for r in rr])
                       for rr in phase_sets])
    best=PHI
    note='Giữ góc gốc. Chưa đủ mức tải để khảo sát pha.'
    if len(phase_sets)>=3:
        # Quét quanh góc cũ trong khoảng ±5° với bước 0,05°. Khi bằng điểm, ưu tiên phương án
        # gần góc cũ để tránh đổi quá mức.
        trial=min([PHI+j/20 for j in range(-100,101)],key=lambda p:(score(p),abs(p-PHI)))
        if abs(trial-PHI)>=4.999:note='Nghiệm ở biên quét. Giữ góc gốc, cần kiểm tra lại phần cứng.'
        else:
            best=trial
            note='Góc thử trên máy tính, chưa nạp. Phải xem sai số trên lượt B.'
    return dict(status='PC_ONLY',source_profile=PROFILE,model=MODEL,
                original=dict(KV=KV,KI=KI,phase=PHI),proposal=dict(KV=su*KV,KI=si*KI,phase=round(best,3)),
                blocks=blocks,phase_note=note,phase_groups=len(phase_sets),
                A_signals=[r['signal_sha256'] for rr in a.values() for r in rr])
# Dùng các lượt B riêng để so ba cột sai lệch. Kết quả trên máy tính là cơ sở chọn hệ số đem
# kiểm tra trên bo ở giai đoạn sau.
def compare(rows,candidate,directory):
    require(lock(rows)==candidate,'Tập A thay đổi sau khi chốt.')
    val=[r for r in rows if r['ok'] and r['stage']=='B']
    # Không dùng lại chính dạng sóng trong tập A làm lượt kiểm tra B. Dấu kiểm tra được đối
    # chiếu trước khi tính thống kê.
    require(not(set(candidate['A_signals']) & set(r['signal_sha256'] for r in val)),'Dạng sóng B trùng với A.')
    a=candidate['proposal']
    su=a['KV']/KV;si=a['KI']/KI
    vals=[]
    for row in val:
        s=row['meter']
        for k in CHANNELS:
            pred={'U_V':s['U_V']*su,'I_A':s['I_A']*si,'P_W':watts(s,a['phase'])*su*si}[k]
            # Tách tác động hiệu chỉnh biên độ U và I khỏi tác động bù góc pha. Nhờ vậy có thể
            # giải thích công suất thay đổi ở bước nào.
            gain_only=pred if k!='P_W' else s['P_W']*su*si
            ref=row['ref'][k]
            vals.append(dict(step=row['step']+1,state=PLAN[row['step']],load=name(row['code']),channel=k,
              use_for_stats=row['code']!='0000',reference=ref,old=s[k],gain_only=gain_only,trial=pred,
              mode=row.get('mode','bridge'),signal_sha256=row['signal_sha256'],host_window_ms=row.get('host_window_ms'),
              read_center_offset_ms=row.get('read_center_offset_ms'),
              abs_before=abs(s[k]-ref),abs_gain=abs(gain_only-ref),abs_trial=abs(pred-ref),fit_floor=row['eligible'][k]))
    require(len(val)==len(VAL)*COUNT,'Chưa đủ lượt B.')
    with (directory/'Doi-chieu-B.csv').open('w',encoding='utf-8-sig',newline='') as fh:
        writer=csv.DictWriter(fh,list(vals[0]))
        writer.writeheader();writer.writerows(vals)
    text=['T18 • So sánh với PZEM trên lượt B','Chỉ tính trên PC. Bo vẫn giữ nguyên hệ số.',
          'Các dòng lần lượt là MAE gốc | chỉ chỉnh hệ số U, I | chỉnh thêm góc thử.',
          'Tất cả các cặp ổn định có tải được tính, kể cả dòng dưới 0,1 A.',
          'Không tải báo riêng. Mẫu truyền lỗi và cặp không ổn định được lưu ở từng tệp JSON.','']
    for code in [None]+VAL:
        label=name(code) if code else 'Chung các mức có tải'
        # MAE là trung bình độ lớn các sai lệch. Các lệch dương và âm không triệt tiêu nhau như
        # khi lấy trung bình có dấu.
        for k in CHANNELS:
            records=[v for v in vals if v['channel']==k and (v['use_for_stats'] if code is None else v['state']==code)]
            avgs=[sum(v[col] for v in records)/len(records) for col in ['abs_before','abs_gain','abs_trial']]
            text.append('%s · %s (%s)    %.5f | %.5f | %.5f'%(label,k,len(records),*avgs))
        text.append('')
    # Đánh giá chung mức lệch tâm ghép để biết các lượt được so tại vị trí nào trong giây tính
    # điện.
    if val[0].get('mode')=='dual':
        offsets=[abs(r['read_center_offset_ms']) for r in val]
        text.extend(['Hai cổng USB. Dùng trung bình hai lần đọc PZEM trong giây cuối theo mốc máy tính.',
          f'Độ lệch tuyệt đối của tâm hai giao dịch so với mốc 1,5 s trên PC (trung vị / lớn nhất) = {median(offsets):.1f} / {max(offsets):.1f} ms.',
          'Các mốc USB không xác định được lúc PZEM lấy mẫu nội bộ.'])
    errors=sum(1 for f in directory.glob('buoc-*.json') if not json.loads(f.read_text('utf8'))['ok'])
    text.extend([f'Số lần thu lỗi hoặc không ổn định được lưu riêng: {errors}.',candidate['phase_note'],
      'Nếu sai lệch xấu hơn ở quạt hoặc thay đổi theo phiên, giữ nguyên hệ số trên bo và đối chiếu thêm.',
      'Đây là chênh lệch so với PZEM. Chưa có kết luận về sai số tuyệt đối của VOLTIS.'])
    (directory/'Ket-qua-B.txt').write_text('\n'.join(text),encoding='utf-8-sig')
    return '\n'.join(text[5:8])
