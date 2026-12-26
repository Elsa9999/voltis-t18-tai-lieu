# Kiểm thử · Đối chiếu   /   study.py
# Mục đích · Lập các bảng trong báo cáo từ quyết định và dữ liệu hài. Nhãn dùng để chia nhóm chấm, không
# làm đầu vào bộ nhận dạng.
# Đầu vào · Bảng nhãn, kết quả từng lượt và quy tắc chia dữ liệu.
# Đầu ra · Số đếm và thống kê theo từng phép thử. Luôn nêu mẫu số trước khi trích phần trăm.
# Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
"""Derived tables for the thesis. Read existing decisions and re-extract harmonic data.
The reference implementation receives only the raw signal. Labels locate subgroups for scoring."""
from pathlib import Path
import sys, os, csv, json, argparse
for v in ['OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS','BLIS_NUM_THREADS']:os.environ[v]='1'
import numpy as np
B=Path(__file__).resolve().parent
sys.path.insert(0,str(B/'T18'))
import inference as engine
from relay18_online import Monitor, Relay, fmt, slopes
# Nạp dữ liệu cho các bước xử lý bên dưới.
def load(path):
    return np.genfromtxt(path,dtype=None,names=True,encoding='utf-8-sig',delimiter=',',autostrip=True)
# Ghi bảng theo tên trường.
def output(path,rows):
    with open(path,'w',newline='',encoding='utf-8-sig')as f:
        w=csv.DictWriter(f,list(rows[0]));w.writeheader();w.writerows(rows)
# Các tỷ lệ đúng phụ thuộc mẫu số. Cần phân biệt lượt bị ẩn, lượt hiển thị sai và lượt hiển thị đúng.
def stat(a,r):
    y=a['y']
    i=r>=0; n=len(r);right=int((r==y).sum()); m=int(i.sum())
    h=engine.id4(y);g=engine.id4(r)
    f,l,t,d=((h!=g)&i[:,None]).sum(0)
    return dict(n=n,C=right,W=m-right,R=n-m,Ferr=f,Lerr=l,Terr=t,Derr=d,
          active=int((((g>0)==(h>0)).all(1)&i).sum()),Pct=100*right/n,shownPct=100*right/m if m else '')
# Xuất bảng theo cùng thứ tự cột đã khai báo để tra lại số liệu báo cáo. Nhãn chỉ dùng chia nhóm khi
# chấm.
def emit(out):
    out.mkdir(exist_ok=True,parents=True)
    data={m:load(B/'check'/f'oracle_{m}.csv')for m in ['ref','site','session']}
    main=data['ref'];ep=main['ep'];y=main['y'];f,l,t,d=engine.id4(y).T
    met=[];impact=[]
    # Xử lý lần lượt (mode, a) theo data.
    for mode,a in data.items():
        assert np.array_equal(a['i'],np.arange(len(main))) and np.array_equal(a['ep'],ep) and np.array_equal(a['y'],y)
        masks={'ALL':ep!='X'}
        masks.update({s:np.isin(ep,list(s)) for s in [*'ABCDEFGH','ABC','DEH','DE','FG','ABCDEFG']})
        masks.update({f'D{v}':d==v for v in range(7)})
        masks.update({f'joint{v}':((engine.id4(y)>0).sum(1)==v) for v in range(5)})
        masks.update({'fan+heat':(f>0)&(d>0),'fan+D6':(f>0)&(d==6)})
        for key,take in masks.items():
            z=a[take]
            for m in ['g4c','n17','t18','forced']:
                met.append(dict(mode=mode,group=key,reader=m,**stat(z,z[m])))
            for left,right in [('g4c','n17'),('n17','t18'),('g4c','t18')]:
                h=z[left]==z['y'];g=z[right]==z['y']
                impact.append(dict(mode=mode,group=key,old=left,new=right,both=(h&g).sum(),fix=(g&~h).sum(),loss=(h&~g).sum(),neither=(~g&~h).sum(),extra=z['extra'].sum()))
    output(out/'metrics.csv',met);output(out/'impact.csv',impact)
    # Integrity and independent breaks at every decision boundary.
    # Mở mảng đã lưu. Tên khóa và kích thước phải phù hợp với bước sử dụng bên dưới.
    adc=np.load(B/'samples/ADC-A-H.npz',allow_pickle=False)['adc']
    q=engine.observe(adc)
    assert np.array_equal(q.reason,main['reason'])
    w=engine.load_weights()
    b=slopes(w['inv'])
    # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy
    # lại đầu vào.
    assert np.max(abs(main['V1']-q.V[:,0].real))<1.e-7
    # Compare original plug F with reversed plug G, after pairing by code. 
    fgs=[]
    for k in range(1,7):
        tab=[];ra=[];rb=[]
        for code in range(k,84,7):
            z=[]
            for s in 'FG':
                iz=(ep==s)&(y==code)
                assert iz.sum()==3
                u=q.u[iz]
                cur=q.J()[iz]/u[:,None]
                V=q.V[iz]
                z.append([np.median(abs(V[:,0])),np.median(abs(V[:,1])),cur[:,1].mean(),cur[:,2].mean()])
                (ra if s=='F' else rb).append(cur[:,1].mean())
            tab.append([z[1][0]-z[0][0],z[1][1]-z[0][1],abs(z[1][3]-z[0][3]),abs(np.angle(z[1][2]*np.conj(z[0][2]),deg=True))])
        # Chọn mốc giữa của dãy đã sắp để giảm ảnh hưởng của vài giá trị khác thường.
        u1,u2,I3,alpha=np.median(tab,axis=0)
        r1=np.mean(ra);r2=np.mean(rb)
        row=dict(D=k,DeltaV1=u1,DeltaAbsV2=u2,DeltaI3=I3,median_angle=alpha,
                 angle_of_means=abs(np.angle(r1*np.conj(r2),deg=True)),absMeanIF=abs(r1),absMeanIG=abs(r2))
        for s in 'FG':
            iz=(ep==s)&(d==k)
            for m in ['g4c','t18']:
                row[s+'_'+m+'_wrong']=int((data['site'][m][iz]!=y[iz]).sum())
        fgs.append(row)
    output(out/'plug.csv',fgs)
    episodes=[]
    for s in 'ABCDEFGH':
        ix=(ep==s)&q.ok
        v=q.V[ix]
        episodes.append(dict(ep=s,count=int((ep==s).sum()),valid=int(ix.sum()),V1_median=np.median(v[:,0].real),V1_min=np.min(v[:,0].real),V1_max=np.max(v[:,0].real),V2_median=np.median(abs(v[:,1])),V3_median=np.median(abs(v[:,2])),V5_median=np.median(abs(v[:,4])),frequency=np.median(q.f[ix])))
    output(out/'voltage.csv',episodes)
    # Reset policies are imposed externally for sensitivity checks. Only raw model scores are passed into Relay.
    h=np.flatnonzero(ep=='H')
    tests={'observed':h,'reversed':h[::-1],'groups3':h,'individual':h,'fanD6':h[(d[h]==6)&(f[h]>0)]}
    rows=[];points=[]
    # Xử lý lần lượt (tag, ix) theo tests.
    for tag,ix in tests.items():
        relay=Relay(w['inv']);a=main[ix];res=[]
        # Xử lý lần lượt (j, k) theo enumerate, ix.
        for j,k in enumerate(ix):
            if tag=='individual' or (tag=='groups3' and j%3==0):relay.reset()
            m=main[k]
            ro=relay.advance(m['g4c'],m['x'],q.V[k],m['p'])
            if tag=='observed':
                assert ro[1]==m['t18'] and ro[0]==m['n17']
                di=m['g4c']%7;ti=m['g4c']//7%2
                action=(ro[3]>=2 and ro[4]<2)or ro[5]
                shift=-.835*b[di]*(1+.075*(1-2*ti) if di==6 else 1.)
                lo=.335+(shift*(.825 if di==6 and ti else 1.) if di in (2,6) else 0.)
                high=.835+(shift if di in (2,6) else np.clip(shift,-.165,.165))
                if di in (4,5)and ti==0:high=.835+.5*(min(.165,shift)+b[di]*np.clip(m['p'],-1.,0.))
                if not action:lo=.335;high=.835
                points.append(dict(index=j+1,i=k,truth=fmt(m['y']),prior=fmt(m['g4c']),n17=fmt(ro[0]),final=fmt(ro[1]),x=m['x'],p=m['p'],neg=ro[3],pos=ro[4],extra=ro[5],lo=lo,hi=high,b=b[di]))
            res.append((ro[0],ro[1]))
        for name,pred in [('g4c',a['g4c']),('n17',np.array(res)[:,0]),('t18',np.array(res)[:,1])]:
            rows.append(dict(policy=tag,reader=name,**stat(a,pred)))
    output(out/'history.csv',rows);output(out/'points_H.csv',points)
    print('Reviewed',len(main),'records in each of',list(data),'=>',out)
    for row in met:
        if row['group']=='ALL' and row['reader']=='t18':print(row)
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--out',type=Path,default=B/'study')
    emit(ap.parse_args().out)
