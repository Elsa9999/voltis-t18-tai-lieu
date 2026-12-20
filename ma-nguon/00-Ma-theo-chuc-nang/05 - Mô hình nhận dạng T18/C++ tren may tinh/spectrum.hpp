// Nhận dạng · T18 và mô hình   /   Bộ T18   /   spectrum.hpp
// Khôi phục thời gian, lấy phổ và các đặc trưng cần cho từng nhánh. Chú ý mã lỗi chất lượng khi một lượt bị ẩn.
// Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
#pragma once
// T18. Input is (jitter_us, voltage_adc, current_adc), all signed 16-bit.
// No device ID, tag, timestamp of day, episode number or target enters this file.
#include "model.hpp"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace voltis18 {
constexpr int N=4000, H=19;
constexpr R pi=3.14159265358979323846, rad=pi/180., root2=1.4142135623730951;
// Tính bình phương, giữ nguyên kiểu số đang sử dụng.
inline R square(R x){return x*x;}
inline R high(R a,R b){return a>b?a:b;}
inline R low(R a,R b){return a<b?a:b;}
// Giới hạn giá trị trong khoảng được phép.
inline R clip(R x,R a,R b){return high(a,low(x,b));}
// Tạo số phức đơn vị từ góc pha.
inline C unit(R a){return C(std::cos(a),std::sin(a));}
// Giảm trọng số ở biên cửa sổ nhằm hạn chế rò phổ khi đoạn thu không chứa trọn số chu kỳ.
inline R hann(int i,int n){return .5-.5*std::cos(2*pi*i/n);}
inline R sinc(R x){return x==0.?1.:std::sin(pi*x)/(pi*x);}
// Các thành phần của Sample dùng chung trạng thái khai báo trong khối này.
struct Sample{int16_t dt,voltage,current;};
static_assert(sizeof(Sample)==6,"Sample padding is unsupported");
// Các thao tác của Spectrum gồm u, scale, corrected.
struct Spectrum {
    C V[H],I[H]; R f;
    R u()const{return V[0].real()/2200.;}
    R scale()const{return high(.5,u());}
    // Hiệu chỉnh thành phần phức trước khi dùng trong đặc trưng để duy trì cùng quy ước pha.
    C corrected(int k)const{return k?I[k]:I[0]*unit(-rad*.35*(f-50.));}
};
// One workspace can be shared by multiple monitors if calls are serialized.
// Allocate it outside the task stack. All arrays have fixed capacity.
// Các thao tác của Work gồm timeAt, spectrum, correlations, solve, taper, edges.
struct Work{
    C wave[N];
    R v[N],i[N];
    R features[100][12];
    // Khôi phục thời điểm mẫu theo bước lấy mẫu và sai lệch đồng hồ ghi kèm. Sai đơn vị thời gian làm dịch pha phổ.
    R timeAt(const Sample* p,int k)const{return .0005*k+(int(p[k].dt)-int(p[0].dt))*1e-6;}
    // Tạo phổ cho cửa sổ mẫu. Tần số cơ bản là mốc để xác định các bậc hài điện áp và dòng.
    int spectrum(const Sample* a,Spectrum& q){
        q=Spectrum{};
        R sv=0,si=0,small=1e30,big=-1,lo=1e9,hi=-1e9;
        bool clipped=false,invalid=false;
        for(int k=0;k<N;k++){
            R x=a[k].voltage,y=a[k].current;
            sv+=x;si+=y;lo=low(lo,x);hi=high(hi,x);
            clipped|=std::abs(x)>=32760.||std::abs(y)>=32760.;
            invalid|=std::abs(int(a[k].dt)-int(a[0].dt))>500||
                    (k&&std::abs(int(a[k].dt)-int(a[k-1].dt))>50);
        }
        if(clipped)return 2;
        if(invalid)return 3;
        if(hi-lo<=2)return 4;
        sv/=N;si/=N;
        R vsq=0;
        for(int g=0;g<20;g++){
            R s=0,ss=0;
            for(int r=0;r<200;r++){
                int k=200*g+r;
                v[k]=a[k].voltage-sv;i[k]=si-a[k].current;
                s+=a[k].current;ss+=square(a[k].current);
                vsq+=v[k]*v[k];
                wave[k]=unit(-2*pi*50.*timeAt(a,k));
            }
            R rho=std::sqrt(high(0.,ss/200.-square(s/200.)));
            small=low(small,rho);big=high(big,rho);
        }
        C walk{},prev{};
        for(int g=0;g<40;g++){
            C t{};
            for(int r=0;r<100;r++){int k=g*100+r;t+=wave[k]*(v[k]*hann(r,100));}
            if(g)walk+=t*std::conj(prev);
            prev=t;
        }
        R rough=std::arg(walk)/(2*pi*.05);
        R freq=50.+(std::abs(rough)>.4?rough:0.);
        for(int it=0;it<2;it++){
            C acc{},at{};R den=0;
            for(int k=0;k<N;k++){
                R t=timeAt(a,k)-1.,w=hann(k,N)/2000.;
                C s=unit(-2*pi*freq*t)*(w*v[k]);
                acc+=s;at+=s*t;den+=square(.0005*(k-2000))*w;
            }
            freq+=clip((at*std::conj(acc)).imag()/(2*pi*high(1e-9,den*std::norm(acc))),-2.,2.);
        }
        if(freq<47.||freq>53.||std::abs(rough)>3.2)return 5;
        R amp=0;
        Spectrum z{};z.f=freq;
        for(int g=0;g<20;g++){
            C b{};
            for(int r=0;r<200;r++){
                int k=200*g+r;
                wave[k]=unit(-2*pi*freq*timeAt(a,k));
                b+=wave[k]*(v[k]*(root2/100.)*hann(r,200));
            }
            R mag=std::abs(b);
            if(mag<=1.)return 4;
            amp+=mag;
            C phase=std::conj(b)/mag;
            for(int r=0;r<200;r++){
                int k=200*g+r;
                R wt=(root2/100.)*hann(r,200);
                C w=wave[k]*phase,t=w;
                for(int h=0;h<H;h++){
                    z.V[h]+=t*(v[k]*wt);z.I[h]+=t*(i[k]*wt);t*=w;
                }
            }
        }
        if(amp/20.<.5*std::sqrt(vsq/N))return 4;
        R bias=si*(5./32768.);
        if(bias<=1.5||bias>=3.5)return 11;
        if(big-small>500.)return 12;
        for(int h=0;h<H;h++){
            z.V[h]/=20.;z.I[h]/=20.;
            if(!std::isfinite(std::abs(z.V[h]))||!std::isfinite(std::abs(z.I[h])))return 6;
        }
        z.V[0]=C(amp/20.);
        q=z;return 0;
    }
    // The 44 features of the charger at d=6. Match the two float roundings in Python.
    // Tính độ lớn từ các thành phần bình phương.
    void correlations(const Spectrum& q,R* out){
        C ac{};
        for(int k=0;k<N;k++)ac+=wave[k]*i[k];
        C ph=unit(-std::arg(ac));
        for(auto& x:wave)x*=ph;
        for(int pass=0;pass<2;pass++){
            C A[H]{},B[H]{};
            for(int k=0;k<N;k++){
                C w=wave[k];
                for(int h=0;h<H;h++){A[h]+=w*v[k];B[h]+=w*i[k];w*=wave[k];}
            }
            for(int h=0;h<H;h++){A[h]*=2./N;B[h]*=2./N;}
            for(int k=0;k<N;k++){
                C w=wave[k];
                for(int h=0;h<H;h++){
                    v[k]-=w.real()*A[h].real()+w.imag()*A[h].imag();
                    i[k]-=w.real()*B[h].real()+w.imag()*B[h].imag();
                    w*=wave[k];
                }
            }
        }
        for(int g=0;g<100;g++){
            C a{},b[5]{};
            for(int j=0;j<40;j++){
                int k=40*g+j;
                C w=wave[k],step=w*w;
                a+=w*v[k];
                for(int h=0;h<5;h++){b[h]+=w*i[k];w*=step;}
            }
            R f=root2/40./q.scale();
            R* x=features[g];
            for(int h=0;h<5;h++){
                x[h?h+1:0]=(float)(f*b[h].real());x[h?h+5:1]=(float)(f*b[h].imag());
            }
            x[10]=(float)(f*a.real());x[11]=(float)(f*a.imag());
        }
        const int lags[4]={1,2,4,10},rc[11]={1,2,3,6,7,10,11,2,6,10,11};
        for(int lag:lags){
            R ss[12]{},xy[11]{};
            for(int k=lag;k<100;k++){
                R d[12];
                for(int j=0;j<12;j++){d[j]=features[k][j]-features[k-lag][j];ss[j]+=d[j]*d[j];}
                for(int j=0;j<11;j++)xy[j]+=d[j>=7]*d[rc[j]];
            }
            for(R& r:ss)r=std::sqrt(high(1e-8,r/(100-lag)));
            for(int j=0;j<11;j++)*out++=(float)(xy[j]/(100-lag)/ss[j>=7]/ss[rc[j]]);
        }
    }
    // Fundamental removal with an 80-sample taper. The small system is symmetric.
    static bool solve(R (&M)[3][5]){
        for(int d=0;d<3;d++){
            R piv=M[d][d];if(std::abs(piv)<1e-14)return false;
            for(int j=d;j<5;j++)M[d][j]/=piv;
            for(int r=0;r<3;r++)if(r!=d){
                R u=M[r][d];for(int j=d;j<5;j++)M[r][j]-=u*M[d][j];
            }
        }
        return true;
    }
    static R taper(int k){return k<80?hann(k,160):(k>=3920?hann(N-k,160):1.);}
    bool edges(const Spectrum& q,C (&out)[H]){
        R arg[20]{},prev=0,base=0,offset=0;
        for(int g=0;g<20;g++){
            C vr{},ir{};
            for(int j=0;j<200;j++){
                int k=g*200+j;R w=hann(j,200);vr+=wave[k]*(v[k]*w);ir+=wave[k]*(i[k]*w);
            }
            R a=std::arg(vr);
            if(g){if(a-prev>pi)offset-=2*pi;if(a-prev< -pi)offset+=2*pi;}
            prev=a;arg[g]=a+offset;
            if(std::abs(q.I[0])>250.)arg[g]+=std::arg(unit(std::arg(ir*std::conj(vr))-std::arg(q.I[0])));
        }
        R M[3][5]{};
        for(int k=0;k<N;k++){
            int g=(k-100)/200;
            R a=k<=100?arg[0]:k>=3900?arg[19]:arg[g]+(arg[g+1]-arg[g])*((k-100-200*g)/200.);
            wave[k]*=unit(-a);
            R wt=taper(k);base+=wt;
            R r[5]={1.,wave[k].real(),wave[k].imag(),v[k],i[k]};
            for(int u=0;u<3;u++)for(int j=0;j<5;j++)M[u][j]+=wt*r[u]*r[j];
        }
        if(!solve(M))return false;
        C ref=unit(-std::arg(C(M[1][3],M[2][3])));
        for(int k=0;k<N;k++){
            R w=(i[k]-(M[0][4]+wave[k].real()*M[1][4]+wave[k].imag()*M[2][4]))*taper(k)*root2/base;
            C u=wave[k]*ref,p=u;
            for(auto& a:out){a+=p*w;p*=u;}
        }
        out[0]+=C(M[1][4],M[2][4])/root2*ref;
        return true;
    }
};
}
