# Công cụ · Biên dịch và xuất tệp   /   sketch.py
# Mục đích · Chuẩn bị thư mục thử Arduino bằng cách tập hợp mã, hệ số và mẫu phát lại. Lưu riêng để tránh
# ghi nhầm vào chương trình đo của tủ.
# Đầu vào · Các thành phần nguồn và cấu hình của gói cần tạo.
# Đầu ra · Bản dựng hoặc tệp sinh ra để chạy trong môi trường đã chọn. Dò lệnh ghi đích trước khi chạy.
# Xem các đường dẫn đầu vào, đầu ra trước khi chạy lại vì lệnh ghi tệp có thể thay bản trước.
"""Create an ESP32-S3 no-peripheral replay sketch. Compile only. Never upload."""
from build import B,D,run
# Bản tạo ra để thử biên dịch khi không có ngoại vi. Không dùng thay chương trình đang đo trên tủ.
from pathlib import Path
import csv,shutil,numpy as np,hashlib,sys,json
s=B/'CheckT18';s.mkdir(exist_ok=True)
for x in ('CheckT18.ino','t18.hpp','spectrum.hpp','classify.hpp','trained.hpp','model.hpp'):shutil.copy2(D/x,s/x)
a=np.load(D.parent/'T18/adc_H.npz')['adc'][:104]
# Tạo expected từ các thành phần csv.
expected=list(csv.DictReader((B.parent/'oracle_ref.csv').open(encoding='utf-8-sig')))[-252:][:len(a)]
# Kiểm tra ràng buộc trên all, expected. Nếu sai, kết quả phía sau không còn đủ điều kiện đối chiếu.
assert all(i['ep']=='H'for i in expected)
with (s/'vectors.cpp').open('w',encoding='ascii')as f:
    f.write('#include "spectrum.hpp"\nusing namespace voltis18;\nextern const unsigned numFrames='+str(len(a))+';\n')
    f.write('extern const int reference[][3]={\n')
    for r in expected:f.write('{'+','.join(r[k]for k in ('reason','t18','forced'))+'},\n')
    f.write('};\nextern const Sample records[][N]={\n')
    for r in a:
        f.write('{\n')
        for q in np.array_split(r,100):
            f.write(''.join('{%d,%d,%d},'%tuple(row)for row in q)+'\n')
        f.write('},\n')
    f.write('};\n')
if '--source-only' in sys.argv:sys.exit(0)
board='esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc'
# Tạo cli từ các thành phần shutil, Path.
cli=shutil.which('arduino-cli')or Path.home()/'AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
# Tạo args từ các thành phần cli, board.
args=[cli,'compile','--fqbn',board,'--jobs','3','--build-path',B/'s3build',s]
print(run([cli,'version']),flush=True)
v=run(args)
print(v[-710:],flush=True)
(B/'firmware_size.txt').write_text(board+'\n'+v+'\n','utf-8')
# Tạo cc từ các thành phần sorted, Path.
cc=sorted((Path.home()/'AppData/Local/Arduino15/packages/esp32/tools').glob('*/*/bin/xtensa-esp32s3-elf-nm.exe'))
if cc:
    names=run([cc[-1],'-S','-C',B/'s3build/CheckT18.ino.elf'])
    (B/'symbols.txt').write_text('\n'.join(l for l in names.splitlines() if 'voltis18::' in l or l.endswith((' records',' reference',' numFrames'))),'utf8')
