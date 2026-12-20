// Nhận dạng · T18 và mô hình   /   Bản 19/12   /   t18.hpp
// Quản lý trạng thái T18 trong C++. Nhận một lượt mới, bỏ lượt trùng, phân loại rồi điều chỉnh nấc quạt khi đủ bằng chứng.
// Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
#pragma once
#include "classify.hpp"
namespace voltis18 {
struct Decision{
    Scores base;
    int reason,g4c,n17,t18,forced,negative,positive;
    bool extra,duplicate;
    R p,f,u;
};
// Độ dịch ngưỡng phụ thuộc mức dòng tương đối của chế độ sấy. Giá trị này chỉ dùng trong bước xét quạt sau phân loại từng lượt.
inline R slope(const Model& w,int d){
    int j=(d==4||d==5)?4:6;
    R ratio=std::abs(w.inv[d][0]-w.inv[0][0])/std::abs(w.inv[j][0]-w.inv[0][0]);
    return (j==4?-.25:1.)*std::pow(ratio,.8);
}
// Quy đổi tín hiệu ở sấy 4 hoặc 5 sang mốc sấy 6 để lấy thêm bằng chứng. Kết quả phụ không thay trực tiếp mã thiết bị.
inline R estimateTransfer(const Spectrum& q,int code,R x,const Model& w){
    int d=code%7;
    if(code<0||(d!=4&&d!=5))return 0.;
    int l=code/14%2,t=code/7%2;
    C ratio=(w.bridge[6][0]-w.bridge[0][0])/(w.bridge[d][0]-w.bridge[0][0]);
    R b=slope(w,d),p[3],g[3];
    const R centers[3]={0.,.67,1.};
    Spectrum v=q;
    for(auto& z:v.I)z=C{};
    for(int f=0;f<3;f++){
        R r=std::pow(q.u()/w.u0[f],t?1.:1.5);
        for(int k=0;k<10;k++){
            C fan=C(w.fan[f][k],w.fan[f][k+10])*r;
            C res=q.corrected(2*k)/q.scale()-w.bridge[d+14*l+7*t][k]-fan;
            v.I[2*k]=q.u()*(w.bridge[6+14*l+7*t][k]+ratio*res);
        }
        v.I[0]*=unit(rad*.35*(q.f-50.));
        p[f]=bank6(v,w,l,t,true,0.);g[f]=centers[f]+b*p[f];
    }
    int j=x>=g[1];
    return p[j]+(x-g[j])/high(.1,g[j+1]-g[j])*(p[j+1]-p[j]);
}
// Bộ nhớ vòng chứa tối đa 512 lượt kể cả lượt hiện tại. Đây là trạng thái theo thời gian, không phải thao tác huấn luyện lại trọng số.
struct Relay {
    enum{width=512};
    struct Entry{
        R v[12],score;
        bool valid,negative,positive,eligible,witness,opposite;
    };
    Entry slots[width];
    int pos;
    // Khi bắt đầu phiên mới, xóa phiếu cũ để không mang đặc điểm điện áp của phiên trước sang.
    void reset(){pos=0;for(auto& s:slots)s.valid=false;}
    // Tách chế độ sấy và cờ sạc từ mã hiện tại. Chỉ các chế độ đủ điều kiện mới tham gia nhóm lịch sử.
    void step(Decision& a,const Spectrum& q,const Model& w){
        Entry& s=slots[pos];pos=(pos+1)%width;
        s.valid=false;
        int h=a.g4c,d=h%7,t=h/7%2;
        a.t18=h;a.n17=h;
        if(h<0||(d!=2&&d!=4&&d!=5&&d!=6))return;
        // Sáu hài áp từ 2 đến 7 tạo 12 tọa độ thực và ảo. Chuẩn hóa theo áp cơ bản để xét hình dạng tương đối.
        for(int k=0;k<6;k++){
            C z=2200.*q.V[k+1]/high(1.,q.V[0].real());
            if(!(k%2))z*=.5;
            s.v[k]=z.real();s.v[k+6]=z.imag();
        }
        R x=a.base.x,p=a.p;
        // Hai phía lệch có ngưỡng riêng. Phiếu âm và dương là dấu của bằng chứng, không phải số lần quạt bật hoặc tắt.
        R lower=d==6?(t?.5:.67):(d==2&&t?.5025:.335);
        R upper=d==6?.50:.165;
        bool n=-x/lower>=1.,r=(x-1.)/upper>=1.;
        bool reverse=d==4||d==5;
        s.negative=reverse?r:n;s.positive=reverse?n:r;
        s.eligible=d==5||(d==4&&!t);
        s.witness=s.eligible&&p<=-.6&&!s.positive;
        s.opposite=(d==6&&x>.5)||(d==2&&x>.95);
        R k=slope(w,d),shift=-.835*k*(d==6?1.+.075*(1.-2.*t):1.);
        R sigma=(d==6?.16:d==4?.11:.078)*(1.+.35*t);
        R r0=low(square(x),low(square(x-.67),square(x-1.)));
        R r1=low(square(x-shift),low(square(x-.67-shift),square(x-1.-shift)));
        // Giới hạn mức đóng góp từng lượt để một điểm quá xa không lấn át toàn bộ nhóm.
        s.score=clip(std::log((square(sigma)+r0)/(square(sigma)+r1)),-2.,2.);
        s.valid=true;
        int eligible=0,witness=0,opposite=0,support=0;
        R sum=0.,sub=0.;
        for(auto const& b:slots){
            if(!b.valid)continue;
            // Chỉ cộng phiếu có phổ áp đủ gần. So bình phương khoảng cách với 44² tránh phải lấy căn bậc hai cho từng ô nhớ.
            R distance=0.;
            for(int j=0;j<12;j++)distance+=square(s.v[j]-b.v[j]);
            if(distance>=44.*44.)continue;
            a.negative+=b.negative;a.positive+=b.positive;
            eligible+=b.eligible;witness+=b.witness;opposite+=b.opposite;
            support+=b.negative||b.witness;
            if(b.eligible)sub+=b.score;
            sum+=b.score;
        }
        bool basic=a.negative>=2&&a.positive<2;
        a.extra=!basic&&support>=2&&a.positive<2&&2*witness>=eligible&&opposite<1&&sub>1e-7&&sum>1e-7;
        if(!basic&&!a.extra)return;
        // Khi đủ điều kiện, chỉ tính lại hai ngưỡng quạt. Phần dư của mã khi chia 28 giữ nguyên ba thiết bị còn lại.
        R lo=.335+(reverse?0.:shift*(d==6&&t?.825:1.));
        R hi=.835+(reverse?clip(shift,-.165,.165):shift);
        if(basic)a.n17=h%28+28*((x>=lo)+(x>=hi));
        if(reverse&&!t){
            R fixed=low(.165,shift);
            hi=.835+(fixed+.5*(k*clip(p,-1.,0.)-fixed));
        }
        a.t18=h%28+28*((x>=lo)+(x>=hi));
    }
};
// Giữ bộ nhận dạng và trạng thái phiên qua nhiều lần gọi. Tạo mới đối tượng giữa các lượt sẽ làm mất lịch sử.
class Monitor{
    Relay relay;
    Sample last[N];
    Decision cached;
    bool have;
    const Model& w;
public:
    explicit Monitor(const Model& weights):w(weights){reset();}
    // Xóa dấu hợp lệ của bộ nhớ và đưa con trỏ về đầu để lượt trước không ảnh hưởng phiên mới.
    void reset(){relay.reset();have=false;}
    // A structural error returns false and leaves history untouched.
    // Bad ADC quality returns true, reason!=0 and t18=-1. Never display forced.
    // Phân biệt lỗi cấu trúc, khung trùng và lỗi chất lượng. Khung trùng trả lại quyết định trước để lịch sử không nhận cùng một lượt hai lần.
    bool push(const Sample* a,size_t count,Work& work,Decision& out){
        if(!a||count!=N)return false;
        if(have&&!std::memcmp(last,a,sizeof(last))){out=cached;out.duplicate=true;return true;}
        Spectrum q{};
        Decision z{};
        // Tính phổ trước khi phân loại. Mã −1 yêu cầu ẩn kết quả, kể cả khi trường forced có một mã dùng để phân tích lỗi.
        z.reason=work.spectrum(a,q);z.f=q.f;z.u=q.u();
        if(!classify(q,w,work,z.base))z.reason=6;
        z.g4c=z.reason?-1:z.base.code();
        z.p=estimateTransfer(q,z.g4c,z.base.x,w);
        if(!std::isfinite(z.p)){z.g4c=-1;z.reason=6;z.p=0.;}
        relay.step(z,q,w);
        z.forced=z.t18<0?(z.reason==6?-1:z.base.code()):z.t18;
        std::memcpy(last,a,sizeof(last));cached=z;have=true;out=z;
        return true;
    }
};
}
