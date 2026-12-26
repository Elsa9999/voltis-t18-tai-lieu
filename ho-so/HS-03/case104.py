# Mô hình · Nhận dạng tải   /   case104.py
# Mục đích · Tính trực tiếp ba nút nội suy của lượt H-104 từ mẫu ADC để tra lại ví dụ trong báo cáo. Đọc
# các nút trước khi kết luận bước dịch ngưỡng làm đổi nấc.
# Đầu vào · Dữ liệu từng lượt và kết quả của những bước tính điểm.
# Đầu ra · Thông tin truy vết quyết định giúp giải thích vì sao hai trạng thái gần nhau có thể bị nhầm.
# Khi chấm độ chính xác, so dự đoán với trạng thái đã đặt trên đúng bản ghi của cùng phép thử.
"""Compute the three interpolation nodes for H-104 directly from its raw matrix."""
from pathlib import Path
import os,sys
for v in ['OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS']:os.environ[v]='1'
from study import B, engine as s, np, load, output
import relay18_online as m
# Điểm vào của chương trình. Xem các bước theo thứ tự gọi bên dưới. Đọc dữ liệu NumPy · tính hàm mũ · đổi
# độ sang radian.
def main():
    a=np.load(B/'T18'/'adc_H.npz')['adc'][103:104]
    w=s.load_weights();mu=np.load(B/'T18/transfer.npz')['centers']
    q,c=s.source(a,w);z,d=s.stages(q,c,w);x=z[0,0]
    h=s.decode(z,d,q.ok);lamp=int(h[0]//14%2);pc=int(h[0]//7%2);di=int(d[0])
    # Kiểm điều kiện đúng của bước vừa thực hiện. Khi điều kiện sai, lần kiểm tra dừng tại đây để truy
    # lại đầu vào.
    assert (di,lamp,pc)==(4,0,0)
    b=m.slopes(w['inv'])[di]; u=q.u[0]
    J=q.J()[0,::2]/max(u,.5)
    F=(w['fan'][:,:10]+1j*w['fan'][:,10:])*(u/w['u0'])[:,None]**s.exponent(pc)
    ratio=(mu[6,0]-mu[0,0])/(mu[di,0]-mu[0,0])
    delta=J-mu[di]-F
    current=(mu[6]+ratio*delta)*u
    current[:,0]*=np.exp(1j*np.deg2rad(s.BETA*(q.f[0]-50)))
    trial=q.take([0,0,0]);trial.I[:]=0;trial.I[:,::2]=current
    tk=m.project(trial,np.array([lamp]*3),pc,w,s)
    xx=np.array([0.,.67,1.])+b*tk
    k=int(x>=xx[1]);t=(x-xx[k])/max(.1,xx[k+1]-xx[k])
    p=tk[k]+t*(tk[k+1]-tk[k])
    expected=m.transfer(q,h,z[:,0],w,mu,s)[0]
    assert abs(expected-p)<1e-8
    # Chuẩn bị nơi chứa tệp đầu ra của lần chạy. Tên thư mục được tính từ cấu hình phía trên.
    out=B/'study';out.mkdir(exist_ok=True)
    rows=[dict(k=i,point=xx[i],projected=tk[i],x=x,p=p,frac=t,slope=b,u=u,ratio_re=ratio.real,ratio_im=ratio.imag) for i in range(3)]
    output(out/'nodes104.csv',rows)
    print('x',x,'p',p,'frac',t,'u',u,'xx',xx,'tk',tk,'ratio',ratio)
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':main()
