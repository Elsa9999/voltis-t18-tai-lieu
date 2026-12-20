// Nhận dạng · T18 và mô hình   /   Bản 19/12   /   classify.hpp
// Phân loại trạng thái từ một lượt đã tính phổ. Kết quả ban đầu đi tiếp tới cơ chế lịch sử trước khi hiển thị.
// Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
#pragma once
#include "spectrum.hpp"
namespace voltis18 {
// Các thao tác của Scores gồm code.
struct Scores {
    int d;
    R x,lamp,pc;
    // Mỗi nấc quạt chiếm 28 tổ hợp còn lại. Mã 32 là 28 + 4, tương ứng 1004 khi hiển thị theo quạt, đèn, sạc, sấy.
    int code() const {
        // Python decode uses .5*(1+.67), including its binary64 rounding.
        return 28*((x>=.335)+(x>=.5*(1.+.67)))+14*(lamp>=.5)+7*(pc>=.5)+d;
    }
};
// Các thao tác của Vec gồm put, rv, mags, dot.
struct Vec {
    R x[68];int n=0;
    void put(R v){x[n++]=v;}
    void rv(const C* z,int len,R gain=1.,int stride=1){
        for(int k=0;k<len;k++)put(gain*z[k*stride].real());
        for(int k=0;k<len;k++)put(gain*z[k*stride].imag());
    }
    void mags(const C* z,int len,R scale=1.){for(int j=0;j<len;j++)put(scale*std::abs(z[j]));}
    R dot(const R* a) const {R s=0.; for(int i=0;i<n;i++)s+=a[i]*x[i];return s;}
};
inline C rotor(R delta,int k){return unit(delta*(k+1));}
// Dùng cùng quy ước cho hai chiều cắm trước khi đưa các thành phần phức vào bộ hệ số đã học.
inline void normalize(C* j,int d,R u){
    R sign=(d==1||d==3||d==4||d==5)&&j[1].real()>0.?-1.:1.;
    for(int k=0;k<H;k++)j[k]*=(k%2?sign:1.)/u;
}
inline void fixed(Vec& x,const C* j,const C* k,bool h2,R cut){
    R ang=h2?.5*std::arg(-j[1]/k[0]):std::arg(j[0]);
    C e[9],o[10],y[9]{};
    for(int r=0;r<9;r++)e[r]=(j[2*r+1]/k[r])*rotor(-ang,2*r+1);
    for(int r=0;r<10;r++)o[r]=j[2*r]*rotor(-ang,2*r);
    for(int r=0;r<9;r++){
        R n=2*r+2;
        for(int i=0;i<10;i++){
            R h=2*i+1,avg=cut==1.?0.:sinc(h*cut/2.)*sinc(n*cut/2.);
            y[r]+=o[i]*(sinc((h-n)*cut/2.)-avg)+std::conj(o[i])*(sinc((h+n)*cut/2.)-avg);
        }
        if(cut==1.)y[r]+=e[r];
        else for(int i=0;i<9;i++){
            R h=2*i+2,avg=sinc(h*cut/2.)*sinc(n*cut/2.);
            y[r]+=e[i]*(sinc((h-n)*cut/2.)-avg)+std::conj(e[i])*(sinc((h+n)*cut/2.)-avg);
        }
    }
    x.rv(y,9);
}
inline void angular(Vec& x,const C* j){
    C a[10];R p=std::arg(j[0]);
    for(int k=0;k<10;k++)a[k]=j[2*k]*rotor(-p,2*k);
    x.rv(a,10,.15);
}
// Các thao tác của Linear gồm short10, addU, base6, offset6.
struct Linear {
    C J[10],V[10],E[9],S[10],G[10];
    R U[2],g,u;
    Linear(const Spectrum& q,int d,const Model& w){
        C a=w.inv[d][0]-w.inv[0][0];
        g=std::abs(a)/2200.;u=q.scale();
        U[0]=(u-1.)*2200.;U[1]=(q.f-50.)*100.;
        for(int k=0;k<10;k++){
            J[k]=q.corrected(2*k)/u;V[k]=q.V[2*k]/u;
            G[k]=g*unit(std::arg(a)/(2*k+1));S[k]=J[k]-G[k]*V[k];
            if(k<9)E[k]=q.V[2*k+1]/u;
        }
    }
    void short10(Vec& x,const C* a,int n) const {
        for(int k=0;k<10;k++)x.put(k<n?a[k].real():0.);
        for(int k=0;k<10;k++)x.put(k<n?a[k].imag():0.);
    }
    void addU(Vec& x,R factor)const{x.put(U[0]*factor);x.put(U[1]*factor);}
    // Tính thành phần của nhánh sấy 6 để phân biệt phần dòng của các tải còn lại. Không dùng điểm này làm công suất tính bằng W.
    void base6(Vec& x,bool pc,bool speed)const{
        if(pc){
            short10(x,J,4);addU(x,.15);x.rv(E+1,2);x.mags(E,9,.1);
            if(speed)x.rv(V+1,3,.15);
        }else{
            x.rv(S,10);
            for(int k=1;k<=3;k++)x.put(V[k].imag());
            x.mags(E,9);
        }
    }
    void offset6(bool pc,const Model& w){
        Vec x;if(pc)x.rv(E,9);x.mags(E,9);
        for(int k=0;k<10;k++){
            C v{};
            for(int r=0;r<x.n;r++)v+=x.x[r]*(pc?w.s612_B[r][k]:w.s602_B[r][k]);
            S[k]-=G[k]*v;J[k]-=G[k]*v;
        }
    }
};
inline R bounded_score(R a,R b1,R b2,R fallback,bool bound){
    if(b2-b1<=1e-6)return fallback;
    R x=.835+.33*(a-.5*(b1+b2))/(b2-b1);
    return bound?high(.335,x):x;
}
// Điểm gần các mốc phổ đã quan sát sẽ làm thay đổi trọng số giữa hai cách tính. Không đọc giá trị này như xác suất đúng.
inline R trust6(const Spectrum& q,int pc,const Model& w){
    R u=high(1.,std::abs(q.V[0])),j=high(1.,std::abs(q.I[0]));
    R f[4]={};int n=0;
    if(!pc)f[n++]=.25*q.u();
    for(int i=2;i<=4;i+=2)f[n++]=.5*std::abs(q.I[i])/j;
    if(pc)for(int i=2;i<=4;i+=2)f[n++]=std::abs(q.V[i])/u;
    R gap=w.fraction6[0],dist=1e99,as=0.;
    for(int a=0;a<7;a++){
        R s=0.;for(int k=0;k<n;k++)s+=square(f[k]-(pc?w.anchors6_1[a][k]:w.anchors6_0[a][k]));
        dist=low(dist,s);
    }
    for(int i=1;i<H;i+=2)as+=std::norm(q.V[i]);
    return std::exp(-.5*square(dist/square(gap)))/(1.+as/square(u*(pc?1.:2.)*gap));
}
inline R bank6(const Spectrum& q,const Model& w,int lamp,int pc,bool bridge,R initial){
    Linear m(q,6,w);
    R trust=trust6(q,pc,w);
    Vec x; R gate=initial,old=initial;
    if(!pc){
        m.base6(x,false,false);
        R g[2]{};
        for(int b=0;b<2;b++){
            auto& K=w.read6_0_0[b][lamp];R bound=0.;
            for(int k=0;k<20;k++)bound+=K[k]*w.fan[2][k];
            bound*=std::pow(m.u/w.u0[2],1.5);
            g[b]=(x.dot(K)+K[x.n])/high(1e-9,bound);
        }
        old=g[0];gate=g[0]+trust*(g[1]-g[0]);
        if(bridge)return gate;
    }
    if(!bridge&&gate<.335)return gate;
    m.offset6(pc,w);x.n=0;m.base6(x,pc,true);
    R F[2][20]{};
    for(int a=1;a<=2;a++){
        R r=m.u/w.u0[a];if(pc)r*=r;
        for(int k=0;k<20;k++)if(!pc||k%10<4){
            F[a-1][k]=r*w.fan[a][k];
            if(pc)F[a-1][k]+=w.s612_fc[a][0][k]+(m.u-1.)*2200.*w.s612_fc[a][1][k];
        }
    }
    R ans[2]{};
    for(int b=(pc&&!bridge)?-1:0;b<2;b++){
        const R* K=b<0?w.s612_K[lamp]:(pc?w.read6_1_1[b][lamp]:w.read6_0_1[b][lamp]);
        R v=x.dot(K)+(b<0?w.s612_b[lamp]:K[x.n]),gap[2]{};
        for(int a=0;a<2;a++)for(int k=0;k<20;k++)gap[a]+=K[k]*F[a][k];
        R s=bounded_score(v,gap[0],gap[1],bridge?.835:old,!bridge);
        if(b<0)old=s;
        else ans[b]=s;
    }
    return ans[0]+trust*(ans[1]-ans[0]);
}
template<int K>
// Chiếu vectơ đã trừ tâm lên các trục phân biệt quạt. Chuẩn hóa theo mức áp trước khi so các mốc nấc.
inline R fisher(const Vec& x,R u,const Model& w,const R(&mu)[K],const R(&B)[K][3],const R(&G)[3][3],R power,bool pair){
    R S[3]{},A[3]{},T[3]{};
    for(int p=1;p<=2;p++){
        for(int i=0;i<K;i++)S[p]+=(x.x[i]-mu[i])*B[i][p];
        A[p]=std::pow(u/w.u0[p],power);S[p]*=A[p];T[p]=G[p][p]*square(A[p]);
    }
    if(!pair)return S[2]/high(1e-9,T[2]);
    R a=S[1]/high(1e-9,T[1]);
    if(a<.68)return .67*a;
    R b=((S[2]-.5*T[2])-(S[1]-.5*T[1]))/high(1e-9,T[2]+T[1]-2*G[1][2]*A[1]*A[2])+.5;
    return .67+.33*b;
}
inline R second(const Linear& m,const Model& w,int lamp,int pc,R prior){
    R aux=0.;
    for(int j=0;j<2;j++){
        Vec x;m.short10(x,(pc&&j)?m.J:m.S,4);m.addU(x,(pc&&!j)?.075:.1);
        if(pc){
            x.rv(m.E,9,.4);x.mags(m.E,9,.4);x.rv(m.V+1,3,j?.25:.15);
        }
        const R *K=pc?(j?w.s212_K:w.s211_K):(j?w.s202_K:w.s201_K);
        const R *b=pc?(j?w.s212_b:w.s211_b):(j?w.s202_b:w.s201_b);
        const R *g=pc?(j?w.s212_gap:w.s211_gap):(j?w.s202_gap:w.s201_gap);
        R a=x.dot(K)+b[lamp],power=(pc!=j)?1.5:1.;
        aux+=.5*bounded_score(a,std::pow(m.u/w.u0[1],power)*g[0],std::pow(m.u/w.u0[2],power)*g[1],prior,true);
    }
    R gate=prior;
    if(!pc){
        R residual=m.J[0].real()-w.inv[2][0].real()-lamp*w.lamp2[0]/square(m.u);
        R x=(-m.J[0].imag()+.125*residual)/std::pow(m.u,.75);
        auto& a=w.axis2;
        gate+=a[3]*(.67*(x-a[0])/(a[1]-a[0])-prior);
        aux+=a[4]*(.67+.33*(x-a[1])/(a[2]-a[1])-aux);
    }
    return gate>=.335?high(.335,aux):gate;
}
// Nhận chế độ sấy trước vì dòng của nó thường che lấp tải nhỏ. Chế độ vừa chọn xác định bộ hệ số cho các bước tiếp theo.
inline int dryer(const Spectrum& q,const Model& w){
    int d=0;R best=1e100;
    R x=std::abs(q.corrected(0))/q.scale(),y=3.*std::abs(q.I[1])/q.scale();
    for(int l=0;l<7;l++){
        R dist=square(x-w.centers[l][0])+square(y-w.centers[l][1]);
        if(dist<best){d=l;best=dist;}
    }
    return d;
}
// Nhánh tắt sấy, sấy 2 và sấy 6 xét đèn và sạc trước khi phân biệt quạt. Mỗi tổ hợp có nền dòng khác nhau.
inline void general(const Spectrum& q,const Model& w,Work& a,Scores& s){
    int d=s.d;
    Linear m(q,d,w);
    Vec x;
    x.rv(m.S+1,3);x.mags(m.S+1,3);s.lamp=x.dot(w.lamp_w[d])+w.lamp_b[d];
    int l=s.lamp>=.5;
    x.n=0;
    if(d==0)s.pc=(q.corrected(0).real()*q.u()-w.offT[l][0])/w.offT[l][1];
    else if(d==2)s.pc=(m.J[0].real()-l*w.lamp2[0]/square(m.u)-w.lamp2[1])/(w.lamp2[2]-w.lamp2[1]);
    else{
        C ss[2]={.2*m.S[0],m.S[1]};
        x.rv(ss,2,.15);x.rv(m.E,9,m.g*.02*.15);m.addU(x,.015);
        R corr[44];a.correlations(q,corr);
        for(int i=0;i<44;i++)x.put(corr[i]/w.stdT[i]);
        s.pc=x.dot(w.pc_w[d])+w.pc_b[d];
    }
    x.n=0;int t=s.pc>=.5;
    if(d==0){
        x.rv(m.J,10);int k=l*2+t;
        s.x=fisher(x,m.u,w,w.f0_center[k],w.f0_scores[k],w.f0_gram[k],.7,true);
    }else if(d==2){
        x.rv(t?m.J:m.S,10);m.addU(x,t?.1:1.);
        x.rv(m.E,9,.1);x.mags(m.E,9,.1);
        R r=t?fisher(x,m.u,w,w.fan2_t1_mu[l],w.fan2_t1_B[l],w.fan2_t1_K[l],1.5,true):
              fisher(x,m.u,w,w.fan2_t0_mu[l],w.fan2_t0_B[l],w.fan2_t0_K[l],1.5,true);
        s.x=second(m,w,l,t,r);
    }else{
        R r=0.;
        if(t){
            m.base6(x,true,false);
            r=fisher(x,m.u,w,w.fan6_t1_mu[l],w.fan6_t1_B[l],w.fan6_t1_K[l],1.,false);
        }
        s.x=bank6(q,w,l,t,false,r);
    }
}
// Các chế độ có đặc trưng nửa chu kỳ dùng thêm hài chẵn. Chế độ 4 có phép tính phụ từ tín hiệu gốc.
inline bool half(const Spectrum& q,const Model& w,Work& a,Scores& s){
    const int d=s.d;
    C j[H];for(int k=0;k<H;k++)j[k]=q.corrected(k);normalize(j,d,q.scale());
    Vec x,y;
    fixed(x,j,w.h0k[d],true,1.);x.rv(j,10,.15,2);
    fixed(y,j,w.h1k[d],false,.7);
    s.x=x.dot(w.h0B[d])+w.h0c[d];s.lamp=y.dot(w.h1B[d])+w.h1c[d];
    int l=s.lamp>=.5,on=s.x>=.335;
    s.pc=x.dot(w.tc[d])+w.ti[d][2*l+on]-.75*l*(square(w.tu/q.scale())-1.);
    int t=s.pc>=.5;
    if(d!=4){
        if(on){
            x.n=0;fixed(x,j,w.h0k[d],false,1.);angular(x,j);
            int g=4*((d-1)/2)+2*l+t;
            R motor=(x.dot(w.mc[g])+w.mi[g])*std::pow(w.mu/q.scale(),.75);
            s.x=high(.335,.5*(s.x+motor));
        }
        return true;
    }
    C edge[H]{},def[H];
    if(!a.edges(q,edge))return false;
    edge[0]*=unit(-rad*.35*(q.f-50.));normalize(edge,4,q.scale());
    for(int k=0;k<H;k++)def[k]=edge[k]*unit(-rad*4./(k+1));
    x.n=0;fixed(x,def,w.ek,false,1.);angular(x,edge);x.rv(edge+1,9,std::sqrt(8.),2);
    R v=x.dot(w.ew[2*l+t])+w.eb[2*l+t];
    R g=s.lamp*w.ga4[0]+s.pc*w.ga4[1]+s.x*w.ga4[2]+v*w.ga4[3]+w.ga4[4];
    bool active=std::abs(g)>2.?g>=0.:s.x>=.335;
    R r=s.lamp*w.sp4[0]+s.pc*w.sp4[1]+(s.x-v)*w.sp4[2]+w.sp4[3];
    R z=active?high(.335,v+.25*clip(r,-.12,.12)):low(s.x,.334);
    s.x=(z>=.335&&l&&!t&&(z>=.67||s.x>=1.))?high(s.x,z):z;
    return true;
}
// Hàm phân loại một lượt chỉ trả kết quả ban đầu. Xem t18.hpp để biết khi nào lịch sử thay đổi quyết định quạt.
inline bool classify(const Spectrum& q,const Model& w,Work& a,Scores& s){
    s.d=dryer(q,w);
    if(s.d==0||s.d==2||s.d==6)general(q,w,a,s);
    else if(!half(q,w,a,s))return false;
    return std::isfinite(s.x)&&std::isfinite(s.lamp)&&std::isfinite(s.pc);
}
}
