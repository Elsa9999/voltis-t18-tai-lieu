// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   Voltis.h
// Chứa xử lý một lượt của nhánh nhận dạng đi kèm. Xem nơi gọi trong chương trình chính trước khi quy kết quả này cho T18.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
// Portable inference. Requires VoltisDSP.h. No runtime allocation or previous state.
#include "VoltisDSP.h"

namespace voltis {
struct Weights {
    float dryer[7][2],pc[7][40],lamp[14][77],fan[28][77];
    float base[3][38],dry[7][38],law[7][5],drive[7],limits[14];
};
// Các thao tác của Prediction gồm available, text.
struct Prediction {
    int forced,shown,reason;
    bool caution;
    float dGap,dDistance,t,l,f01,f12;
    bool available()const{return shown>=0 && shown<84 && !reason;}
    // Return false and clear the text on failure. Never display the last valid label.
    bool text(char (&out)[5])const{
        out[0]='\0';
        if(!available())return false;
        out[0]=char('0'+shown/28);out[1]=char('0'+shown/14%2);
        out[2]=char('0'+shown/7%2);out[3]=char('0'+shown%7);out[4]='\0';
        return true;
    }
};
inline Prediction invalid(int code){
    Prediction a={};
    a.forced=a.shown=-1;a.reason=code;return a;
}
inline float sqV(float x){return x*x;}
// Tính độ lớn từ các thành phần bình phương.
inline float hypotV(float a,float b){return std::sqrt(a*a+b*b);}
inline float clamped(float x){return x>.8f?.8f:(x<-.8f?-.8f:x);}
inline float affineV(const float* w,const float* x,int n){
    float y=0.f;
    for(int i=0;i<n;++i)y+=w[i]*x[i];
    return y+w[n];
}
// Tính độ lớn từ các thành phần bình phương. Kiểm tra số hữu hạn.
inline Prediction classify(const Weights& w,const Observation& q){
    if(!finiteInput(q))return invalid(ARITHMETIC);
    const float u=q.v[0]/U_REF,inv=1.f/u;
    const float h1=hypotV(q.i[0],q.i[19])*inv;
    const float h2=hypotV(q.i[1],q.i[20])*inv;
    float first=1.e30f,second=first;
    int d=0;
    for(int k=0;k<7;++k){
        const float ds=hypotV(h1-w.dryer[k][0],3.f*(h2-w.dryer[k][1]));
        if(ds<first){second=first;first=ds;d=k;}
        else if(ds<second){second=ds;}
    }
    Prediction a={};a.dGap=second-first;a.dDistance=first;
    float j[38],x[76];
    for(int h=0;h<38;++h)j[h]=q.i[h];
    const Cx j1=adjust(q.hz).mul({j[0],j[19]});
    j[0]=j1.re;j[19]=j1.im;
    for(int h=0;h<38;++h)x[h]=j[h]*inv;
    x[38]=q.vpc;
    a.t=affineV(w.pc[d],x,39)+.8f*clamped(q.fast-std::log1p(4.f+w.drive[d]*.002f))+.05f;
    const int t=a.t>0.f?1:0;
    for(int h=0;h<38;++h)x[h]=(j[h]-w.base[0][h]-float(t)*w.base[2][h])*inv-w.dry[d][h];
    x[38]=q.v[0]-U_REF;
    x[39]=150.f*(q.hz-50.f);
    float distortion=0.f;
    for(int h=1;h<19;++h){
        x[39+h]=q.v[h]*inv;x[57+h]=q.v[h+19]*inv;
        distortion+=sqV(q.v[h])+sqV(q.v[h+19]);
    }
    const int k=d+7*t;
    a.l=affineV(w.lamp[k],x,76)*u-.5f;
    const int l=a.l>0.f?1:0;
    const int g=k+14*l;
    const float* law=w.law[d];
    const float al=float(l)*std::pow(u,law[1]),at=float(t)*std::pow(u,law[2]);
    for(int h=0;h<38;++h){
        const float bg=w.base[0][h]+al*w.base[1][h]+at*w.base[2][h];
        x[h]=(j[h]-bg)*inv-w.dry[d][h];
    }
    for(int h=1;h<19;h+=2){
        x[39+h]=hypotV(x[39+h],x[57+h]);x[57+h]=0.f;
    }
    const int shape=int(law[4]);
    if(shape==1){
        for(int j0=0;j0<9;++j0)x[58+2*j0]=(sqV(x[41+2*j0])+sqV(x[59+2*j0]))/800.f;
    }else if(shape==16){
        const float scale=2.f*(q.v[0]-U_REF)*inv/U_REF;
        for(int h=1;h<19;h+=2)x[57+h]=hypotV(j[h],j[19+h])*scale;
    }else if(shape==2||shape==3||shape==7){
        float e=0.f;
        for(int j0=0;j0<9;++j0)e+=sqV(x[40+2*j0]);
        e=std::sqrt(e);
        if(shape==7){
            for(int j0=0;j0<9;++j0)x[58+2*j0]=hypotV(x[41+2*j0],x[59+2*j0])*e/(e+120.f);
        }else if(shape==2){
            for(int j0=0;j0<9;++j0)x[58+2*j0]=x[40+2*j0]*e/700.f;
        }else{
            const float weight=.5f*e/(80.f+e);
            for(int j0=0;j0<4;++j0){
                x[58+2*j0]=x[41+2*j0]*weight;
                x[66+2*j0]=x[59+2*j0]*weight;
            }
            x[74]=weight*80.f;
        }
    }else if(shape!=0)return invalid(ARITHMETIC);
    const float val=affineV(w.fan[g],x,76)/std::pow(u,law[0]-1.f);
    a.f01=val/law[3]-.5f;
    a.f12=(val-.5f*(1.f+law[3]))/(1.f-law[3]);
    if(!std::isfinite(first+second+a.t+a.l+a.f01+a.f12+distortion))return invalid(ARITHMETIC);
    const int f=a.f01<0.f?0:(a.f12<0.f?1:2);
    a.forced=28*f+g;
    const float* r=w.limits;
    if(u<r[0]||u>r[1]||q.hz<r[2]||q.hz>r[3]||std::sqrt(distortion)/q.v[0]>r[6])a.reason=7;
    else if(q.cv>r[4]||q.step>r[5])a.reason=8;
    else if(first>r[7]||a.dGap<r[8]||std::fabs(h2-w.dryer[d][1])>r[9])a.reason=9;
    a.shown=a.reason?-1:a.forced;
    a.caution=!a.reason&&(std::fabs(a.f01)<r[10]||std::fabs(a.f12)<r[10]||
               std::fabs(a.l)<r[11]||std::fabs(a.t)<r[12]||a.dGap<r[13]);
    return a;
}
inline Prediction infer(const Weights& w,const uint32_t* ticks,const int16_t* voltage,
        const int16_t* current,size_t n,DspScratch& work){
    Observation q;
    const Fault reason=extract(ticks,voltage,current,n,work,q);
    return reason==PASS?classify(w,q):invalid(int(reason));
}
} // namespace voltis
