// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   VoltisDSP.h
// Xử lý tín hiệu số từ cửa sổ áp và dòng lấy đồng thời. Mọi thành phần phụ thuộc pha đều cần chung mốc thời gian.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
// VOLTIS | 2 s of simultaneous V/I, 2 kHz, signed ADC. No Wi-Fi, USB or files.
// Keep the buffers alive while extract() runs. All memory is caller-owned.
#include <cmath>
#include <stdint.h>
#include <stddef.h>
namespace voltis {
static constexpr int NS = 4000;
static constexpr int SEG = 20;
static constexpr int NSEG = NS / SEG;
static constexpr int HARM = 19;
static constexpr float TAU_V = 6.2831853071795864769f;
static constexpr float U_REF = 2200.0f;
enum Fault : uint8_t { PASS = 0, BAD_LENGTH, SATURATED, CLOCK_GAP, NO_VOLTAGE, OFF_BAND, ARITHMETIC, BIAS_PROFILE=11, CURRENT_JUMP=12 };

// Các thao tác của Cx gồm mul, norm, accum.
struct Cx {
    float re, im;
    Cx mul(const Cx& b) const {return {re*b.re-im*b.im,re*b.im+im*b.re};}
    // Tính độ lớn từ các thành phần bình phương.
    float norm() const {return std::sqrt(re*re+im*im);}
    void accum(const Cx& b,float k) {re+=k*b.re;im+=k*b.im;}
};
inline Cx phasor(float x){return {std::cos(x),std::sin(x)};}
inline Cx adjust(float hz){return phasor((-0.35f*TAU_V/360.0f)*(hz-50.0f));}
struct Observation {
    float v[38],i[38]; // Re(H1..H19), Im(H1..H19), BEFORE residual frequency correction
    float hz, vpc, cv, step, fast;
};
struct DspScratch {
    Cx v[HARM],i[HARM];
    Cx cycle[100];
    Observation next;
};
// Các thao tác của Variance gồm put, sd.
struct Variance {
    float m,s;
    void put(float x, int n){const float d=x-m;m+=d/float(n);s+=d*(x-m);}
    float sd(int n=SEG) const {return std::sqrt(s>0.0f?s/float(n):0.0f);}
};
inline bool finiteInput(const Observation &q){
    if(!(q.hz>=47.f && q.hz<=53.f && q.v[0]>1.0f))return false;
    for(int k=0;k<38;++k)
        if(!std::isfinite(q.v[k])||!std::isfinite(q.i[k]))return false;
    return std::isfinite(q.vpc)&&std::isfinite(q.cv)&&std::isfinite(q.step)&&std::isfinite(q.fast);
}
// Phase about a nominally centred window. Reduce the large 50 Hz term modulo
// 40 samples before multiplying by 2*pi. Preserve the actual jitter in us.
inline Cx atTime(int k,int32_t jitter,float df){
    const float f=50.f+df;
    const float cyc=float(k%40)*0.025f+df*(float(k)*0.0005f)+float(jitter)*(f*1.e-6f);
    return phasor(-TAU_V*cyc);
}
// Tính độ lớn từ các thành phần bình phương. Kiểm tra số hữu hạn.
inline Fault extract(const uint32_t* tick, const int16_t* v, const int16_t* i,
                     size_t n, DspScratch& m, Observation& out){
    out=Observation{};
    if(n!=size_t(NS)||!tick||!v||!i)return BAD_LENGTH;
    int32_t vs=0,is=0,lo=v[0],hi=v[0];
    bool skew=false;
    for(int k=0;k<NS;++k){
        if(v[k]>=32760||v[k]<=-32760||i[k]>=32760||i[k]<=-32760)return SATURATED;
        if(k){
            const uint32_t dt=tick[k]-tick[k-1],elapsed=tick[k]-tick[0];
            if(dt<450u || dt>550u || elapsed+500u<uint32_t(k*500) || elapsed>uint32_t(k*500+500))skew=true;
        }
        if(v[k]<lo)lo=v[k];
        if(v[k]>hi)hi=v[k];
        vs+=v[k];is+=i[k];
    }
    if(skew)return CLOCK_GAP;
    if(hi-lo<=2)return NO_VOLTAGE;
    const float mv=float(vs)/float(NS),mi=float(is)/float(NS);
    // Coarse lock from 40 local 50 Hz phasors, unambiguous to +/-10 Hz.
    // Beyond that range the coherent-amplitude test further below is essential.
    Cx prev={0,0},walk={0,0};
    float vr2=0.f;
    for(int seg=0;seg<40;++seg){
        Cx loc={0,0};
        for(int q=0;q<100;++q){
            const int k=seg*100+q;
            const float val=float(v[k])-mv;
            vr2+=val*val;
            const int32_t j=int32_t(tick[k]-tick[0])-k*500;
            const float weight=.5f-.5f*std::cos(TAU_V*float(q)/100.f);
            loc.accum(atTime(k,j,0.f),weight*val);
        }
        walk.accum(loc.mul({prev.re,-prev.im}),1.f);
        prev=loc;
    }
    const float rough=std::atan2(walk.im,walk.re)/(TAU_V*.05f);
    if(std::fabs(rough)>3.2f)return OFF_BAND;
    float df=std::fabs(rough)>.4f?rough:0.f;
    for(int pass=0;pass<2;++pass){
        Cx c={0,0},ct={0,0};
        for(int k=0;k<NS;++k){
            const int32_t j=int32_t(tick[k]-tick[0])-k*500;
            const float t=float(k-2000)*.0005f+float(j)*1.e-6f;
            const float v0=(.5f-.5f*std::cos(TAU_V*float(k)/float(NS)))*(float(v[k])-mv);
            const Cx z=atTime(k-2000,j,df);
            c.accum(z,v0);ct.accum(z,v0*t);
        }
        // var = sum(t^2 * Hann) / sum(Hann), nominal 2 s support
        float denom=(c.re*c.re+c.im*c.im)*0.130690966f;
        if(denom<.004f)denom=.004f; // equivalent to 1e-9 with normalized weights
        const float delta=(ct.im*c.re-ct.re*c.im)/(TAU_V*denom);
        if(!std::isfinite(delta))return ARITHMETIC;
        df+=delta>2.0f?2.0f:(delta< -2.0f?-2.0f:delta);
    }
    if(df< -3.f||df>3.f)return OFF_BAND;
    Observation &a=m.next;
    a=Observation{};a.hz=50.f+df;
    const Cx cor=adjust(a.hz);
    Variance su={0,0},sx={0,0};
    Cx jump={0,0}, uTotal={0,0};
    for(int seg=0;seg<SEG;++seg){
        for(int h=0;h<HARM;++h){m.v[h]=Cx{};m.i[h]=Cx{};}
        const int b=seg*NSEG;
        const int32_t shift=int32_t(tick[b]-tick[0])-b*500;
        const Cx base=atTime(b+NSEG/2,shift,df);
        Cx locV={}, locI={};
        for(int j=0;j<NSEG;++j){
            const int k=b+j;
            const float wk=.5f-.5f*std::cos(TAU_V*float(j)/float(NSEG));
            const float dv=wk*(float(v[k])-mv),di=wk*(mi-float(i[k]));
            const int32_t dev=int32_t(tick[k]-tick[b])-j*500;
            const Cx z=atTime(j-NSEG/2,dev,df);
            // Unwindowed 40-sample current blocks. Reuse the oscillator.
            locV.accum(z,float(v[k])-mv);
            locI.accum(z,mi-float(i[k]));
            if((j+1)%40==0){
                uTotal.accum(locV.mul(base),1.f);
                m.cycle[k/40]=locI.mul(base);
                locV=Cx{};locI=Cx{};
            }
            Cx w=z;
            for(int h=0;h<HARM;++h){
                m.v[h].accum(w,dv);m.i[h].accum(w,di);w=w.mul(z);
            }
        }
        constexpr float scale=2.8284271247461901f/float(NSEG);
        const Cx u=m.v[0];
        const float mag=u.norm();
        if(!(mag*scale>1.0f))return NO_VOLTAGE;
        const Cx toReference={u.re/mag,-u.im/mag};
        Cx rot=toReference;
        for(int h=0;h<HARM;++h){
            const Cx vt=m.v[h].mul(rot),it=m.i[h].mul(rot);
            a.v[h]+=(h?vt.re:mag)*scale;
            a.v[h+HARM]+=(h?vt.im:0.0f)*scale;
            a.i[h]+=it.re*scale;
            a.i[h+HARM]+=it.im*scale;
            if(h==0){
                Cx point=it.mul(cor);
                const float k0=U_REF/mag;
                point.re*=k0;point.im*=k0;
                jump.accum(point,seg<10?.1f:-.1f);
                sx.put(point.re-.5f*point.im,seg+1);su.put(mag*scale,seg+1);
            }
            rot=rot.mul(toReference);
        }
    }
    for(int j=0;j<2*HARM;++j){a.v[j]/=float(SEG);a.i[j]/=float(SEG);}
    if(a.v[0]<.5f*std::sqrt(vr2/float(NS)))return NO_VOLTAGE;
    a.cv=su.sd()/su.m;a.vpc=std::log1p(sx.sd());a.step=jump.norm();
    // Standard deviation across the 99 successive Re - Im differences.
    const float scale=(1.4142135623730951f/40.f)*(U_REF/a.v[0]);
    const float den=uTotal.norm();
    if(!(den>1.e-8f))return NO_VOLTAGE;
    const Cx ref={uTotal.re/den,-uTotal.im/den};
    Variance changes={0,0};
    for(int k=1;k<100;++k){
        const Cx d={m.cycle[k].re-m.cycle[k-1].re,m.cycle[k].im-m.cycle[k-1].im};
        const Cx z=d.mul(ref);
        changes.put((z.re-z.im)*scale,k);
    }
    a.fast=std::log1p(changes.sd(99));
    if(!finiteInput(a))return ARITHMETIC;
    // Same DC and transient limits as the meter front end and P130 profile.
    if(int64_t(is)*5<=int64_t(NS)*49152 || int64_t(is)*5>=int64_t(NS)*114688)
        return BIAS_PROFILE;
    double minSd=1.e8,maxSd=0.;
    for(int b=0;b<20;++b){
        int32_t sum=0;int64_t ss=0;
        for(int j=0;j<200;++j){
            const int32_t x=i[b*200+j];
            sum+=x;ss+=int64_t(x)*x;
        }
        const double mu=double(sum)/200.;
        const double var=double(ss)/200.-mu*mu;
        const double sd=std::sqrt(var>0.?var:0.);
        if(sd<minSd)minSd=sd;
        if(sd>maxSd)maxSd=sd;
    }
    if(maxSd-minSd>500.)return CURRENT_JUMP;
    out=a;
    return PASS;
}
} // namespace voltis
