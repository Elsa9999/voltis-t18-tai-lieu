// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   VoltisPool.h
// Nhánh thử nghiệm riêng cho quạt. Phải kiểm tra nơi sử dụng đầu ra trước khi coi nó là mã cuối.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
// VOLTIS exploratory single-burst fan refinement. No online learning or previous observations.
// Must call only after the capture and the meter/front-end checks. No heap allocation.
#include "Voltis.h"
namespace voltis {
constexpr int POOL_HOP=100;
constexpr int POOL_COUNT=(NS-NSEG)/POOL_HOP+1;
constexpr int POOL_TRIM=9;
static_assert(POOL_COUNT%2==1 && POOL_COUNT>2*POOL_TRIM,"Fan pooling");
struct FanBuffer {
    float sorted[POOL_COUNT];
    float x[76];
};
// Tính độ lớn từ các thành phần bình phương.
inline float fanAtPoint(const Weights& w,const Observation& q,int g,FanBuffer& scratch){
    const int d=g%7,l=g/14,t=g/7%2;
    float* x=scratch.x;
    const float u=q.v[0]/U_REF,inv=1.f/u;
    const float* law=w.law[d];
    const float al=float(l)*std::pow(u,law[1]),at=float(t)*std::pow(u,law[2]);
    const Cx j1=adjust(q.hz).mul({q.i[0],q.i[19]});
    for(int h=0;h<38;++h){
        const float bg=w.base[0][h]+al*w.base[1][h]+at*w.base[2][h];
        const float z=h==0?j1.re:(h==19?j1.im:q.i[h]);
        x[h]=(z-bg)*inv-w.dry[d][h];
    }
    x[38]=q.v[0]-U_REF;x[39]=150.f*(q.hz-50.f);
    for(int h=1;h<19;++h){
        x[39+h]=q.v[h]*inv;x[57+h]=q.v[h+19]*inv;
        if(h%2){x[39+h]=hypotV(x[39+h],x[57+h]);x[57+h]=0.f;}
    }
    const int shape=int(law[4]);
    if(shape==1){
        for(int j=0;j<9;++j)x[58+2*j]=(sqV(x[41+2*j])+sqV(x[59+2*j]))/800.f;
    }else if(shape==2){
        float ev=0.f;
        for(int j=0;j<9;++j)ev+=sqV(x[40+2*j]);
        ev=std::sqrt(ev);
        for(int j=0;j<9;++j)x[58+2*j]=x[40+2*j]*ev/700.f;
    }
    return affineV(w.fan[g],x,76)/std::pow(u,law[0]-1.f);
}
// Every local projection uses d,t,l from the whole burst. Immutable input samples.
// A bad window cannot publish a result. Deliberately no previous-frame fallback.
inline Prediction inferPool(const Weights& w,const uint32_t* ticks,const int16_t* v,
    const int16_t* i,size_t n,DspScratch& work,FanBuffer& pool,Observation& obs) {
    const Fault fault=extract(ticks,v,i,n,work,obs);
    if(fault!=PASS)return invalid(int(fault));
    Prediction a=classify(w,obs);
    if(a.forced<0)return a;
    const int g=a.forced%28;
    const float* law=w.law[g%7];
    if(!(law[4]==0.f||law[4]==1.f||law[4]==2.f))return invalid(ARITHMETIC);
    int32_t vs=0,is=0;
    for(int k=0;k<NS;++k){vs+=v[k];is+=i[k];}
    const float mv=float(vs)/float(NS),mi=float(is)/float(NS);
    const float df=obs.hz-50.f;
    Observation &point=work.next;
    if(&point==&obs)return invalid(ARITHMETIC);
    for(int j=0;j<POOL_COUNT;++j){
        const int b=j*POOL_HOP;
        for(int h=0;h<HARM;++h){work.v[h]=Cx{};work.i[h]=Cx{};}
        for(int r=0;r<NSEG;++r){
            const int k=b+r;
            const float taper=.5f-.5f*std::cos(TAU_V*float(r)/float(NSEG));
            const float dv=taper*(float(v[k])-mv),di=taper*(mi-float(i[k]));
            const int32_t dev=int32_t(ticks[k]-ticks[b])-r*500;
            const Cx z=atTime(r-NSEG/2,dev,df);
            Cx rot=z;
            for(int h=0;h<HARM;++h){
                work.v[h].accum(rot,dv);work.i[h].accum(rot,di);rot=rot.mul(z);
            }
        }
        constexpr float scale=2.8284271247461901f/float(NSEG);
        const Cx u=work.v[0];const float mag=u.norm();
        if(!(mag*scale>1.f))return invalid(NO_VOLTAGE);
        const Cx ref={u.re/mag,-u.im/mag};
        Cx rot=ref;
        point.hz=obs.hz;
        for(int h=0;h<HARM;++h){
            const Cx vt=work.v[h].mul(rot),it=work.i[h].mul(rot);
            point.v[h]=(h?vt.re:mag)*scale;
            point.v[h+HARM]=(h?vt.im:0.f)*scale;
            point.i[h]=it.re*scale;point.i[h+HARM]=it.im*scale;
            rot=rot.mul(ref);
        }
        const float z=fanAtPoint(w,point,g,pool);
        if(!std::isfinite(z))return invalid(ARITHMETIC);
        int pos=j;
        while(pos>0&&pool.sorted[pos-1]>z){pool.sorted[pos]=pool.sorted[pos-1];--pos;}
        pool.sorted[pos]=z;
    }
    float val=0.f;
    for(int j=POOL_TRIM;j<POOL_COUNT-POOL_TRIM;++j)val+=pool.sorted[j];
    val/=float(POOL_COUNT-2*POOL_TRIM);
    a.f01=val/law[3]-.5f;
    a.f12=(val-.5f*(1.f+law[3]))/(1.f-law[3]);
    if(!std::isfinite(a.f01+a.f12))return invalid(ARITHMETIC);
    const int f=a.f01<0.f?0:(a.f12<0.f?1:2);
    a.forced=28*f+g;a.shown=a.reason?-1:a.forced;
    const float* r=w.limits;
    a.caution=!a.reason&&(std::fabs(a.f01)<r[10]||std::fabs(a.f12)<r[10]||
               std::fabs(a.l)<r[11]||std::fabs(a.t)<r[12]||a.dGap<r[13]);
    return a;
}
} // namespace voltis
