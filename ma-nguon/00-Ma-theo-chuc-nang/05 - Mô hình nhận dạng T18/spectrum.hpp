// Nhận dạng · T18 và mô hình   /   Bản 19/12   /   spectrum.hpp
// Khôi phục thời gian, lấy phổ và các đặc trưng cần cho từng nhánh. Chú ý mã lỗi chất lượng khi một lượt bị ẩn.
// Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
#pragma once
// T18. Input is (jitter_us, voltage_adc, current_adc), all signed 16-bit.
// No device ID, tag, timestamp of day, episode number or target enters this file.
#include "model.hpp"
#include <atomic>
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
struct Spectrum {
    C V[H],I[H]; R f;
    // Mốc chuẩn 2.200 thuộc thang ADC. Giới hạn mẫu số khi biên độ nhỏ để phép chuẩn hóa không phóng đại nhiễu.
    R u()const{return V[0].real()/2200.;}
    R scale()const{return high(.5,u());}
    C corrected(int k)const{return k?I[k]:I[0]*unit(-rad*.35*(f-50.));}
};
// One workspace can be shared by multiple monitors if calls are serialized.
// Allocate it outside the task stack. All arrays have fixed capacity.
// Gate lives in internal RAM. Only the measuring task can take a slice.
// Các thao tác của Lane gồm start, take, stop.
struct Lane {
    void (*checkpoint)()=nullptr; // Optional callback for the compute task only.
    // 0 idle, 1 offered, 2 in progress, 3 last owner finishing.
    std::atomic<int> state{0};
    void* context=nullptr;
    bool (*step)(void*)=nullptr;
    void start(void* p,bool(*f)(void*)){
        context=p;step=f;state.store(1);
    }
    bool take(){
        int expected=1;
        if(!state.compare_exchange_strong(expected,2))return false;
        const bool more=step(context);
        expected=2;
        if(!state.compare_exchange_strong(expected,more?1:0))state.store(0);
        return true;
    }
    void stop(){
        const int owner=state.exchange(3);
        if(owner==2){while(state.load()!=0){}}
        else state.store(0);
    }
};
struct Work{
    Lane* lane=nullptr;
    // Nhường thời gian cho hệ điều hành giữa các phần tính toán. Mục tiêu là tránh chặn tác vụ khác, không thay đổi số mẫu.
    void cooperate(){if(lane && lane->checkpoint)lane->checkpoint();}
    struct Split {
        C A[H],B[H],ph,term;
        int k,h,lo,hi;
        int doneFirst,doneSub,doneSecond;
    } split{};
    bool early=false;
    // One contiguous range per harmonic, fully ordered. No partial sums are merged.
    // Kết quả trả về theo nhánh của addSlice gồm false.
    template<bool make> bool addSlice(){
        auto& t=split;
        const int k=t.k;
        if(k>=N)return false;
        if(make && t.h==0)t.term=wave[k]*t.ph;
        const R vk=v[k],ik=i[k];
        int end=t.h+7;if(end>t.hi)end=t.hi;
        for(int h=t.h;h<end;h++){
            const C z=make?t.term:reuse[k][h];
            if(make)reuse[k][h]=z;
            t.A[h]+=z*vk;t.B[h]+=z*ik;
            if(make && h+1<H)t.term*=reuse[k][0];
        }
        t.h=end;
        if(end==t.hi){t.h=t.lo;t.k++;}
        return t.k<N;
    }
    template<bool make> static bool projection(void* arg){
        return static_cast<Work*>(arg)->addSlice<make>();
    }
    void endEarly(){
        if(early&&lane){lane->stop();split.doneFirst=split.k;}
    }
    void subtract(int k,int from,int to){
        R vk=v[k],ik=i[k];
        for(int h=from;h<to;h++){
            const auto z=reuse[k][h];
            vk-=z.real()*split.A[h].real()+z.imag()*split.A[h].imag();
            ik-=z.real()*split.B[h].real()+z.imag()*split.B[h].imag();
        }
        v[k]=vk;i[k]=ik;
    }
    bool subSlice(){
        if(split.k>=split.hi)return false;
        int end=split.h?H:10;
        subtract(split.k,split.h,end);split.h=end;
        if(end==H){split.h=0;split.k++;}
        return split.k<split.hi;
    }
    static bool residual(void* arg){return static_cast<Work*>(arg)->subSlice();}
    int tail=0;
    static bool prepareLast(void* p){
        Work* w=static_cast<Work*>(p);
        int k=w->tail;
        if(k>=N)return false;
        C* row=w->reuse[k];
        row[0]=w->wave[k]*w->split.ph;
        for(int h=1;h<H;h++)row[h]=row[h-1]*row[0];
        return ++w->tail<N;
    }
    void dualPass(){
        auto& t=split;
        const int cut=t.k+(N-t.k+1)/2;
        tail=cut;
        lane->start(this,prepareLast);
        while(t.k<cut)addSlice<true>();
        cooperate();
        lane->stop();
        while(t.k<tail)addSlice<false>();
        cooperate();
        while(t.k<N)addSlice<true>();
        cooperate();
        for(int pass=0;pass<2;pass++){
            if(pass){
                for(int h=0;h<H;h++){t.A[h]=C{};t.B[h]=C{};}
                constexpr int left=6;
                t.k=t.h=t.lo=0;t.hi=left;
                lane->start(this,projection<false>);
                for(int k=0;k<N;k++){
                    if((k&511)==0)cooperate();
                    const R vk=v[k],ik=i[k];
                    for(int h=left;h<H;h++){
                        const C z=reuse[k][h];
                        t.A[h]+=z*vk;t.B[h]+=z*ik;
                    }
                }
                lane->stop();t.doneSecond=t.k;
                while(addSlice<false>()){}
                cooperate();
            }
            for(int h=0;h<H;h++){t.A[h]*=2./N;t.B[h]*=2./N;}
            t.k=t.h=0;t.hi=1280;
            lane->start(this,residual);
            for(int k=1280;k<N;k++)subtract(k,0,H);
            cooperate();
            lane->stop();t.doneSub+=t.k;
            while(subSlice()){}
            cooperate();
        }
        for(int k=0;k<N;k++)wave[k]=reuse[k][0];
    }
    C wave[N];
    struct Tables{
        R w100[100],w200[200],w4000[N],t160[81],den;
        C tone[11][N],centre[11][N];
        Tables(){
            for(int k=0;k<100;k++)w100[k]=hann(k,100);
            for(int k=0;k<200;k++)w200[k]=hann(k,200);
            for(int k=0;k<N;k++)w4000[k]=hann(k,N)/2000.;
            for(int k=0;k<=80;k++)t160[k]=hann(k,160);
            den=0;
            for(int k=0;k<N;k++){
                den+=square(.0005*(k-2000))*w4000[k];
                for(int d=-8;d<=2;d++){
                    const R t=.0005*k+d*1e-6;
                    tone[d+8][k]=unit(-2*pi*50.*t);
                    centre[d+8][k]=unit(-2*pi*50.*(t-1.));
                }
            }
        }
    } tables;
    // Store only the first pass powers. Reuse the same binary64 values in all four loops.
    C (*reuse)[H]=nullptr;
    void bindPowers(void* p){reuse=static_cast<C(*)[H]>(p);}
    R v[N],i[N];
    R features[100][12];
    R timeAt(const Sample* p,int k)const{return .0005*k+(int(p[k].dt)-int(p[0].dt))*1e-6;}
    // Đầu vào cần đủ 4.000 thời điểm, áp và dòng được ghép theo từng thời điểm. Kiểm tra cờ lỗi trước khi dùng phổ để ra quyết định.
    int spectrum(const Sample* a,Spectrum& q){
        q=Spectrum{};early=false;
        R sv=0,si=0,small=1e30,big=-1,lo=1e9,hi=-1e9;
        bool clipped=false,invalid=false;
        for(int k=0;k<N;k++){
            if((k&511)==0)cooperate();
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
            cooperate();
            R s=0,ss=0;
            for(int r=0;r<200;r++){
                int k=200*g+r;
                v[k]=a[k].voltage-sv;i[k]=si-a[k].current;
                s+=a[k].current;ss+=square(a[k].current);
                vsq+=v[k]*v[k];
                int dt=int(a[k].dt)-int(a[0].dt);
                wave[k]=(dt>=-8&&dt<=2)?tables.tone[dt+8][k]:unit(-2*pi*50.*timeAt(a,k));
            }
            R rho=std::sqrt(high(0.,ss/200.-square(s/200.)));
            small=low(small,rho);big=high(big,rho);
        }
        C walk{},prev{};
        for(int g=0;g<40;g++){
            C t{};
            for(int r=0;r<100;r++){int k=g*100+r;t+=wave[k]*(v[k]*tables.w100[r]);}
            if(g)walk+=t*std::conj(prev);
            prev=t;
        }
        R rough=std::arg(walk)/(2*pi*.05);
        R freq=50.+(std::abs(rough)>.4?rough:0.);
        for(int it=0;it<2;it++){
            C acc{},at{};R den=tables.den;
            for(int k=0;k<N;k++){
                if((k&511)==0)cooperate();
                R t=timeAt(a,k)-1.,w=tables.w4000[k];
                int dt=int(a[k].dt)-int(a[0].dt);
                C z=(freq==50.&&dt>=-8&&dt<=2)?tables.centre[dt+8][k]:unit(-2*pi*freq*t);
                C s=z*(w*v[k]);
                acc+=s;at+=s*t;
            }
            freq+=clip((at*std::conj(acc)).imag()/(2*pi*high(1e-9,den*std::norm(acc))),-2.,2.);
        }
        if(freq<47.||freq>53.||std::abs(rough)>3.2)return 5;
        R amp=0;
        Spectrum z{};z.f=freq;
        for(int k=0;k<N;k++)wave[k]=unit(-2*pi*freq*timeAt(a,k));
        cooperate();
        // Scheduling hint only. No decision depends on the size of the idle budget.
        // Fallback for every other signal is the original serial correlation path.
        if(lane && reuse && big>1000.){
            split=Split{};
            C ac{};
            for(int k=0;k<N;k++)ac+=wave[k]*i[k];
            split.ph=unit(-std::arg(ac));
            split.hi=H;early=true;
            lane->start(this,projection<true>);
        }
        for(int g=0;g<20;g++){
            cooperate();
            C b{};
            for(int r=0;r<200;r++){
                int k=200*g+r;

                b+=wave[k]*(v[k]*(root2/100.)*tables.w200[r]);
            }
            R mag=std::abs(b);
            if(mag<=1.){endEarly();early=false;return 4;}
            amp+=mag;
            C phase=std::conj(b)/mag;
            for(int r=0;r<200;r++){
                int k=200*g+r;
                R wt=(root2/100.)*tables.w200[r];
                C w=wave[k]*phase,t=w; const R vw=v[k]*wt,iw=i[k]*wt;
                for(int h=0;h<H;h++){
                    z.V[h]+=t*vw;z.I[h]+=t*iw;if(h+1<H)t*=w;
                }
            }
        }
        endEarly();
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
    C fA,fB[5];int grp=0,pos=0;
    void featureStep(C& a,C* b,int k){
        C w=wave[k],step=w*w;
        a+=w*v[k];
        for(int h=0;h<5;h++){b[h]+=w*i[k];if(h<4)w*=step;}
    }
    void featureSave(C a,const C* b,int g){
        R* x=features[g];
        for(int h=0;h<5;h++){
            x[h?h+1:0]=b[h].real();x[h?h+5:1]=b[h].imag();
        }
        x[10]=a.real();x[11]=a.imag();
    }
    static bool featureSlice(void* p){
        auto w=static_cast<Work*>(p);
        if(w->grp>=33)return false;
        if(!w->pos){w->fA=C{};for(auto& x:w->fB)x=C{};}
        for(int j=0;j<2;j++)w->featureStep(w->fA,w->fB,w->grp*40+w->pos++);
        if(w->pos==40){w->featureSave(w->fA,w->fB,w->grp++);w->pos=0;}
        return w->grp<33;
    }
    // Ở sấy 6, phần biến thiên theo nhóm 40 mẫu bổ sung thông tin mà phổ trung bình làm mờ. Bốn khoảng trễ nhân 11 cặp thành 44 đặc trưng.
    void correlations(const Spectrum& q,R* out){
        if(early){dualPass();}else{
        C ac{};
        for(int k=0;k<N;k++)ac+=wave[k]*i[k];
        C ph=unit(-std::arg(ac));
        for(auto& x:wave)x*=ph;
        for(int pass=0;pass<2;pass++){
            C A[H]{},B[H]{};
            for(int k=0;k<N;k++){
                if((k&511)==0)cooperate();
                C w=wave[k];
                if(pass && reuse){
                    for(int h=0;h<H;h++){
                        C z=reuse[k][h];
                        A[h]+=z*v[k];B[h]+=z*i[k];
                    }
                }else{
                    for(int h=0;h<H;h++){
                        if(reuse)reuse[k][h]=w;
                        A[h]+=w*v[k];B[h]+=w*i[k];
                        if(h+1<H)w*=wave[k];
                    }
                }
            }
            for(int h=0;h<H;h++){A[h]*=2./N;B[h]*=2./N;}
            for(int k=0;k<N;k++){
                if((k&511)==0)cooperate();
                C w=wave[k];
                for(int h=0;h<H;h++){
                    if(reuse)w=reuse[k][h];
                    v[k]-=w.real()*A[h].real()+w.imag()*A[h].imag();
                    i[k]-=w.real()*B[h].real()+w.imag()*B[h].imag();
                    if(!reuse && h+1<H)w*=wave[k];
                }
            }
        }
        }
        int first=0;
        if(early){
            grp=pos=0;
            lane->start(this,featureSlice);
            first=33;
        }
        for(int g=first;g<100;g++){
            cooperate();
            C a{},b[5]{};
            for(int j=0;j<40;j++)featureStep(a,b,40*g+j);
            featureSave(a,b,g);
        }
        if(early){
            lane->stop();
            while(grp<first)featureSlice(this);
        }
        for(int g=0;g<100;g++){
            R f=root2/40./q.scale();
            for(int j=0;j<12;j++)features[g][j]=float(features[g][j]*f);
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
    R taper(int k)const{return k<80?tables.t160[k]:(k>=3920?tables.t160[N-k]:1.);}
    // Ở sấy 4, căn lại pha trước khi chiếu phần dư lên 19 bậc. Các hệ số này đi vào nhánh half trong classify.hpp.
    bool edges(const Spectrum& q,C (&out)[H]){
        R arg[20]{},prev=0,base=0,offset=0;
        for(int g=0;g<20;g++){
            cooperate();
            C vr{},ir{};
            for(int j=0;j<200;j++){
                int k=g*200+j;R w=tables.w200[j];vr+=wave[k]*(v[k]*w);ir+=wave[k]*(i[k]*w);
            }
            R a=std::arg(vr);
            if(g){if(a-prev>pi)offset-=2*pi;if(a-prev< -pi)offset+=2*pi;}
            prev=a;arg[g]=a+offset;
            if(std::abs(q.I[0])>250.)arg[g]+=std::arg(unit(std::arg(ir*std::conj(vr))-std::arg(q.I[0])));
        }
        R M[3][5]{};
        for(int k=0;k<N;k++){
            if((k&511)==0)cooperate();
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
            if((k&511)==0)cooperate();
            R w=(i[k]-(M[0][4]+wave[k].real()*M[1][4]+wave[k].imag()*M[2][4]))*taper(k)*root2/base;
            C u=wave[k]*ref,p=u;
            for(auto& a:out){a+=p*w;p*=u;}
        }
        out[0]+=C(M[1][4],M[2][4])/root2*ref;
        return true;
    }
};
}
