# Mô hình · Nhận dạng tải   /   decisions.py
# Mục đích · Giữ nguyên điểm gốc rồi xét riêng ảnh hưởng của phiếu âm, phiếu dương và điều kiện bổ sung.
# Dùng replay.py để kiểm tra bước từ tín hiệu tới điểm.
# Đầu vào · Dữ liệu từng lượt và kết quả của những bước tính điểm.
# Đầu ra · Thông tin truy vết quyết định giúp giải thích vì sao hai trạng thái gần nhau có thể bị nhầm.
# Khi chấm độ chính xác, so dự đoán với trạng thái đã đặt trên đúng bản ghi của cùng phép thử.
"""Audit the contribution of the positive/negative evidence and the T18 extension.
Feed the same stored *estimates* into Relay. Reference FLTD is joined only after scoring.
Use replay.py first to verify the ADC-to-score computation independently.
"""
from replay import *
# Cố định điểm đã tính trên đợt H để thay riêng quy tắc lịch sử. Cách này tách ảnh hưởng của lịch sử khỏi
# việc tính phổ.
def run(out):
    out.mkdir(parents=True,exist_ok=True)
    rows=reading(B/'check'/'oracle_ref.csv')[-252:]
    assert all(r['ep']=='H' for r in rows)
    w,_=weights(REF)
    summary=[];items=[]
    # Giữ cùng chuỗi đầu vào cho từng phép đối chiếu. Chỉ ghép nhãn FLTD sau khi thuật toán đã ra quyết
    # định.
    def apply_one(r,relay):
        v=np.array([float(r['V'+str(h)])+1j*float(r['W'+str(h)]) for h in range(1,8)])
        return relay.advance(int(r['g4c']),float(r['x']),v,float(r['p']))
    for name in ('observed','groups3','fanD6'):
        # The last subset mimics a controlled external operating condition.
        # Its labels are not available to apply_one or to the predictor.
        region=[r for r in rows if name!='fanD6' or int(r['y'])%7==6 and int(r['y'])>=28]
        relay=Relay(w['inv'])
        pred=[]
        for j,row in enumerate(region):
            if name=='groups3' and j%3==0:relay.reset()
            pred.append(apply_one(row,relay))
        a=np.array(pred)
        y=np.array([int(r['y'])for r in region])
        n,t,_,neg,pos,extra,_=a.T
        g=np.array([int(r['g4c'])for r in region])
        j=(n==y);k=(t==y)
        if name=='observed':assert all(u==int(r['t18']) for u,r in zip(t,region))
        for r,ans in zip(region,pred):
            h,u,_,p,m,ex,_=ans
            items.append(dict(policy=name,order=int(r['i'])-7996,i=r['i'],FLTD=r['ref'],G4C=fmt(int(r['g4c'])),
                    N17=fmt(h),T18=fmt(u),negative=p,positive=m,extra=int(ex)))
        summary.append(dict(policy=name,n=len(region),g4c_correct=int(sum(g==y)),n17_correct=int(j.sum()),
                    t18_correct=int(k.sum()),t18_wrong=int((~k).sum()),extra=int(extra.sum()),
                    extra_fix=int(sum((extra>0)&~j&k)),extra_harm=int(sum((extra>0)&j&~k)),
                    extra_same=int(sum((extra>0)&(t==n))),
                    fan_on_called_off=int(sum((y>=28)&(t>=0)&(t<28))),
                    wrong_speed_when_on=int(sum((y>=28)&(t>=28)&((y//28)!=(t//28))))))
    save(out/'history_details.csv',items)
    save(out/'history_switch.csv',summary)
    print(*summary,sep='\n')
# Chỉ chạy bước này khi gọi trực tiếp tệp. Nếu nhập làm mô-đun, Python bỏ qua khối bên dưới.
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--out',type=Path,default=B/'study')
    run(ap.parse_args().out)
