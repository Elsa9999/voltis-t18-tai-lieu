# Công cụ · Biên dịch và xuất tệp   /   build.py
# Mục đích · Biên dịch công cụ C++ trên máy tính và tùy chọn biên dịch chéo. Bước này không nạp chương
# trình qua USB.
# Đầu vào · Các thành phần nguồn và cấu hình của gói cần tạo.
# Đầu ra · Bản dựng hoặc tệp sinh ra để chạy trong môi trường đã chọn. Dò lệnh ghi đích trước khi chạy.
# Xem các đường dẫn đầu vào, đầu ra trước khi chạy lại vì lệnh ghi tệp có thể thay bản trước.
"""Host C++ standard build + optional cross-compilation. No serial or firmware action."""
from pathlib import Path
import sys,shutil,subprocess,os,json
D=Path(__file__).resolve().parent
# Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
B=D.parent/'check'/'cpp';B.mkdir(exist_ok=True,parents=True)
# Điểm điều phối. Theo thứ tự các lệnh để biết tệp nào được dùng làm đầu vào, tệp nào được tạo và lúc nào
# việc tạo gói bị dừng.
def run(args):
    r=subprocess.run((['rtk','proxy'] if shutil.which('rtk')else [])+list(map(str,args)),cwd=B,capture_output=True)
    out=(r.stdout+r.stderr).decode('utf8','replace')
    out='\n'.join(l for l in out.splitlines()if not l.startswith('[rtk]'))
    if r.returncode:raise RuntimeError(out[:2700]+'\n'+out[-900:])
    return out
# Lấy thành phần từ đường dẫn đã cấu hình và dựng kết quả cho lần chạy. Kiểm tra phiên bản nguồn trước
# khi so tệp sinh ra với bản lưu.
def build():
    for p in [*D.glob('*.hpp'),D/'host.cpp',D/'s3.cpp']:shutil.copy2(p,B/p.name)
    if shutil.which('g++'):
        print(run(['g++','-std=c++11','-O2','-Wall','-Wextra','-ffp-contract=off','host.cpp','-o','host.exe']))
    elif os.name=='nt':
        vc=sorted((Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio').glob('*/*/VC/Auxiliary/Build/vcvars64.bat'))[-1]
        (B/'build.cmd').write_text('@echo off\ncall "'+str(vc)+'" >nul\nif errorlevel 1 exit /b 1\n'+('rtk proxy 'if shutil.which('rtk')else '')+'cl /nologo /O2 /fp:precise /W4 /EHsc /std:c++17 /D_CRT_SECURE_NO_WARNINGS host.cpp /Fe:host.exe\n','ascii')
        print(run(['cmd.exe','/d','/c','build.cmd']))
    else:raise ValueError('Host compiler not found')
    cc=sorted((Path.home()/'AppData/Local/Arduino15/packages/esp32/tools').glob('*/*/bin/xtensa-esp32s3-elf-g++.exe'))
    if cc:
        host=cc[-1]
        args=['-std=gnu++11','-Os','-Wall','-Wextra','-ffunction-sections','-fdata-sections','-fno-fast-math','-ffp-contract=off','-fstack-usage','-fno-exceptions','-fno-rtti','-mlongcalls','-c','s3.cpp','-o','s3.o']
        v=run([host,'--version'])
        print(v[:132],flush=True)
        m=run([host]+args)
        if m:print(m[:740])
        data=run([host.with_name('xtensa-esp32s3-elf-size.exe'),'-A','s3.o'])
        # Ghi nội dung đã chuẩn bị ra tệp văn bản. Xem đường dẫn chỉ định để biết lần chạy có thay bản
        # trước hay không.
        (B/'object.txt').write_text(v+'\n'+' '.join(args)+'\n'+m+'\n'+data,'utf-8')
        print(run([host.with_name('xtensa-esp32s3-elf-size.exe'),'s3.o']))
        shutil.copy2(D/'sizes.cpp',B/'sizes.cpp')
        run([host,'-std=gnu++11','-Os','-c','sizes.cpp','-o','sizes.o'])
        dims=run([host.with_name('xtensa-esp32s3-elf-nm.exe'),'-S','--radix=d','sizes.o'])
        dims='\n'.join(s for s in dims.splitlines() if s.endswith('_bytes'))
        print(dims)
        (B/'sizes.txt').write_text(dims+'\n','utf8')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':build()
