# Kiểm thử · Đối chiếu   /   tang-toc.py
# Mục đích · Chuẩn bị các cách tính phổ thử nghiệm, chạy cùng dữ liệu rồi đối chiếu thời gian và kết quả
# từng lượt.
# Đầu vào · Cùng dữ liệu mẫu và các cách thực hiện phép tính phổ.
# Đầu ra · Đối chiếu thời gian với mức khớp kết quả để đánh giá từng thay đổi thử.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Thử tối ưu trên bản sao. C++ không dùng nhãn. Yêu cầu MSVC trên Windows."""
from pathlib import Path
import numpy as np,hashlib,shutil,os,sys,json,csv,time,subprocess,tempfile
root=Path(__file__).resolve().parents[2]
src=root/'05-Ma-nguon-T18'
out=root/'08-Thu-nghiem-rieng/05-Thoi-gian'
# Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
out.mkdir(exist_ok=True,parents=True)
def create(kind):
 s=(src/'cpp/spectrum.hpp').read_text('utf8')
 if kind=='goc':return s
 # Keep all DSP/label thresholds and tables. Recur the phasor for actual integer timestamp steps, with frequent anchors.
 s=s.replace('    C wave[N];','''    C wave[N];
    R h100[100],h200[200],h4000[N];
    C delta[101];
    bool ready=false;
    void fillWindows(){
        if(ready)return;
        for(int j=0;j<100;++j)h100[j]=hann(j,100);
        for(int j=0;j<200;++j)h200[j]=hann(j,200);
        for(int j=0;j<N;++j)h4000[j]=hann(j,N)/2000.;
        ready=true;
    }
    void prepareWave(const Sample* a,R frequency,R origin){
        // {-50,...,50} is guaranteed by the frame gate. Re-anchor every 32 samples.
        const R omega=-2*pi*frequency;
        for(int j=0;j<=100;j++)delta[j]=unit(omega*(450+j)*1.e-6);
        for(int j=0;j<N;j++){
            if((j&31)==0)wave[j]=unit(omega*(timeAt(a,j)-origin));
            else wave[j]=wave[j-1]*delta[50+int(a[j].dt)-int(a[j-1].dt)];
        }
    }''')
 s=s.replace('sv/=N;si/=N;','sv/=N;si/=N;fillWindows();prepareWave(a,50.,0.);').replace('wave[k]=unit(-2*pi*50.*timeAt(a,k));','')
 s=s.replace('hann(r,100)','h100[r]').replace('hann(r,200)','h200[r]').replace('R w=hann(j,200)','R w=h200[j]')
 s=s.replace('C acc{},at{};R den=0;','C acc{},at{};R den=0;prepareWave(a,freq,1.);').replace('w=hann(k,N)/2000.;','w=h4000[k];').replace('C s=unit(-2*pi*freq*t)*(w*v[k]);','C s=wave[k]*(w*v[k]);')
 s=s.replace('Spectrum z{};z.f=freq;', 'Spectrum z{};z.f=freq;prepareWave(a,freq,0.);').replace('wave[k]=unit(-2*pi*freq*timeAt(a,k));','')
 if kind=='lap':return s
 # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy lại
 # đầu vào.
 assert kind=='hon-hop'
 s=s.replace('    C delta[101];','''    C delta[101];
    // Sum the 200-sample local chunks in float, then combine their results in double.
    float vr[H],vi[H],ir[H],ii[H];''')
 start=s.index('            for(int r=0;r<200;r++){',s.index('C phase='))
 end=s.index('        }\n        if(amp/20.',start)
 s=s[:start]+'''            for(int h=0;h<H;h++)vr[h]=vi[h]=ir[h]=ii[h]=0;
            for(int r=0;r<200;r++){
                int k=200*g+r;
                R wt=(root2/100.)*h200[r];
                C w=wave[k]*phase;
                const float re=float(w.real()),im=float(w.imag()),A=float(v[k]*wt),B=float(i[k]*wt);
                float tr=re,ti=im;
                for(int h=0;h<H;h++){
                    vr[h]+=tr*A;vi[h]+=ti*A;
                    ir[h]+=tr*B;ii[h]+=ti*B;
                    const float x=tr*re-ti*im;
                    ti=tr*im+ti*re;tr=x;
                }
            }
            for(int h=0;h<H;h++){
                z.V[h]+=C(vr[h],vi[h]);z.I[h]+=C(ir[h],ii[h]);
            }
'''+s[end:]
 # variable names in later methods may shadow member variables in other scopes
 return s
# Điểm điều phối của phép thử. Đọc tham số đầu vào rồi lần theo thứ tự chuẩn bị dữ liệu, tính kết quả và
# kiểm các điều kiện kết thúc.
def run(args,cwd,timeout=480):
 r=subprocess.run((['rtk','proxy']if shutil.which('rtk')else [])+list(map(str,args)),cwd=cwd,timeout=timeout,capture_output=True)
 if r.returncode:
  print(r.stdout.decode('utf8','replace')[-1400:],r.stderr.decode('utf8','replace')[-600:]);raise SystemExit(r.returncode)
 return r.stdout.decode('utf8','replace').strip()
# Ở table, đầu vào gồm path. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def table(path):
 with path.open(encoding='utf-8-sig')as f:return list(csv.DictReader(f))
# Điểm vào của chương trình. Xem các bước theo thứ tự gọi bên dưới. Đọc dữ liệu NumPy · tính dấu vết
# SHA-256 · đo thời gian trôi bằng đồng hồ đơn điệu.
def main():
 with tempfile.TemporaryDirectory(prefix='voltis_t18_compare_')as d:
  b=Path(d); (b/'cpp').mkdir();wd=b/'cpp'
  x=np.load(src/'samples/ADC-A-H.npz',allow_pickle=False)['adc']
  assert hashlib.sha256(x.tobytes()).hexdigest()=='9b022f25d1c951f9da6d2a8bbd6d4ce32abd13ff2a3a73c9359ab625e757fa60'
  x.tofile(wd/'input.bin')
  shutil.copytree(src/'check/models',b/'models')
  for f in (src/'cpp').glob('*.hpp'):shutil.copy2(f,wd)
  shutil.copy2(src/'cpp/host.cpp',wd)
  report=[]
  for k in ['goc','lap','hon-hop']:
   # Ghi nội dung đã chuẩn bị ra tệp văn bản. Xem đường dẫn chỉ định để biết lần chạy có thay bản trước
   # hay không.
   (wd/'spectrum.hpp').write_text(create(k),encoding='utf8')
   if k!='goc':shutil.copy2(wd/'spectrum.hpp',out/('spectrum-'+k+'.hpp'))
   if os.name=='nt':
    vc=sorted((Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio').glob('*/*/VC/Auxiliary/Build/vcvars64.bat'))[-1]
    (wd/'build.cmd').write_text('@echo off\ncall "'+str(vc)+'" >nul\nif errorlevel 1 exit /b 1\n'+('rtk proxy 'if shutil.which('rtk')else '')+'cl /nologo /O2 /fp:precise /W4 /EHsc /std:c++17 /D_CRT_SECURE_NO_WARNINGS host.cpp /Fe:trial.exe\n','ascii')
    run(['cmd.exe','/d','/c','build.cmd'],wd)
   else:run(['g++','-std=c++17','-O2','-ffp-contract=off','host.cpp','-o','trial.exe'],wd)
   for s in ['ref','site','session']:
    shutil.copy2(src/'check/cpp'/f'host_{s}.txt',wd/'model.txt')
    # Dùng đồng hồ đơn điệu để xét khoảng chờ, tránh phụ thuộc việc chỉnh giờ hệ thống.
    t0=time.monotonic()
    sizes=run([wd/'trial.exe','input.bin','local.csv','model.txt'],wd)
    sec=round(time.monotonic()-t0,3)
    rows=table(wd/'local.csv');orig=table(src/'check/cpp'/f'host_{s}.csv')
    assert len(rows)==len(orig)==8249
    diff={c:sum(r[c]!=a[c]for r,a in zip(rows,orig))for c in list(rows[0])[:10]}
    drift={c:max(abs(float(r[c])-float(a[c]))for r,a in zip(rows,orig))for c in list(rows[0])[10:]}
    # Tính dấu kiểm trước khi so hai bản dữ liệu. Đối chiếu trên nội dung byte, không dựa vào tên tệp.
    rec=dict(version=k,protocol=s,n=len(rows),diff=diff,max_abs=drift,host_seconds=sec,host_memory=sizes.splitlines()[-1],spectrum_sha256=hashlib.sha256((wd/'spectrum.hpp').read_bytes()).hexdigest())
    report.append(rec)
    print(k,s,sum(diff.values()),round(drift['x'],7),sec,flush=True)
    (out/'ket-qua.json').write_text(json.dumps(report,indent=1),'utf8')
    changed=[{'i':idx,'fields':','.join(c for c in diff if r[c]!=a[c])}for idx,(r,a) in enumerate(zip(rows,orig))if any(r[c]!=a[c]for c in diff)]
    if changed:(out/f'{k}-{s}-khac.json').write_text(json.dumps(changed,ensure_ascii=False,indent=1),'utf8')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':main()
