// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   PowerMeter.h
// Tính U, I, P, S và PF từ tín hiệu tổng. Hiệu chỉnh kênh đo phục vụ giá trị điện hiển thị, tách khỏi trọng số nhận dạng.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cmath>
#include <complex>
#include <cstddef>
#include <new>
#include "SignalPolarity.h"
// Same last-2000-sample detrend/Hilbert method with the frozen PZEM comparison profile, 2026-12-18.
// No inference labels or reference meter readings are used in this calculation.
namespace power_meter {
constexpr int N=2000;
constexpr double kPi=3.14159265358979323846;
constexpr double KV=614.2518462490182,KI=20.233492902386967,PHASE=28.03;
constexpr const char* PROFILE="b7cd1c924eff501e5e4f860b0444496a0582835083368f193de54b0f4654c872";
using C=std::complex<float>;
// Các thành phần của Workspace dùng chung trạng thái khai báo trong khối này.
struct Workspace { C in[N],packed[N]; };
inline void*& storage(){static void* p=nullptr;return p;}
// Liên kết vùng lưu trữ với phần xử lý. Kiểm tra điều kiện kích thước trước khi sử dụng.
inline bool bind(void* p,std::size_t n){if(n<sizeof(Workspace))return false;storage()=p;return true;}
// Tạo số phức đơn vị từ góc pha.
inline C unit(double a){return C(float(std::cos(a)),float(std::sin(a)));}
// The FFT size and factorization are fixed. Precompute the same float
// multipliers with the original operation order, including periodic resets.
// Các thao tác của Pass gồm setup, wk, power.
struct Pass {
 int n,p,m;
 C weight[5][5];
 C* factors;
 // Chuẩn bị trước hệ số quay cho FFT. Tái dùng các hệ số giúp giảm số phép lượng giác trong khi tủ tự đo.
 void setup(int size,C* table){
   n=size;p=n%2==0?2:5;m=n/p;factors=table;
   for(int r=0;r<p;r++){
     C root=unit(-2*kPi*r/p),w(1,0);
     for(int j=0;j<p;j++){weight[r][j]=w;w*=root;}
   }
   C wk(1,0),step=unit(-2*kPi/n);
   for(int k=0;k<m;k++){
     if((k&63)==0)wk=unit(-2*kPi*k/n);
     C power(1,0);
     for(int j=0;j<p;j++){factors[k*p+j]=power;power*=wk;}
     wk*=step;
   }
 }
};
struct Plan {
 C factors[2000+1000+500+250+125+25+5];
 Pass pass[7];
 Plan(){
   int offset=0,n=N;
   for(auto& v:pass){v.setup(n,factors+offset);offset+=n;n=v.m;}
 }
};
inline Plan*& plan(){static Plan* p=nullptr;return p;}
inline void fftDirect(C* out,const C* in,int stride,int n);
// Tách phép biến đổi lớn thành các bài toán nhỏ, sau đó ghép lại. Độ dài 2.000 không phải lũy thừa nguyên của 2.
inline void fft(C* out,const C* in,int stride,int n,int level=0){
 if(n==1){*out=*in;return;}
 if(!plan()||level>=7||plan()->pass[level].n!=n){fftDirect(out,in,stride,n);return;}
 const auto& v=plan()->pass[level];
 int p=v.p,m=v.m;
 for(int j=0;j<p;j++)fft(out+j*m,in+j*stride,stride*p,m,level+1);
 for(int k=0;k<m;k++){
   C a[5];
   for(int j=0;j<p;j++)a[j]=out[j*m+k]*v.factors[k*p+j];
   for(int r=0;r<p;r++){
     C sum(0,0);
     for(int j=0;j<p;j++)sum+=a[j]*v.weight[r][j];
     out[r*m+k]=sum;
   }
 }
}
// Tính trực tiếp các thành phần tần số của đoạn mẫu.
inline void fftDirect(C* out,const C* in,int stride,int n){
 if(n==1){*out=*in;return;}
 const int p=n%2==0?2:5,m=n/p;
 for(int j=0;j<p;j++)fftDirect(out+j*m,in+j*stride,stride*p,m);
 C roots[5];for(int r=0;r<p;r++)roots[r]=unit(-2*kPi*r/p);
 C wk(1,0),step=unit(-2*kPi/n);
 for(int k=0;k<m;k++){
   if((k&63)==0)wk=unit(-2*kPi*k/n);
   C a[5],power(1,0);
   for(int j=0;j<p;j++){a[j]=out[j*m+k]*power;power*=wk;}
   for(int r=0;r<p;r++){
     C sum(0,0),w(1,0);for(int j=0;j<p;j++){sum+=a[j]*w;w*=roots[r];}
     out[r*m+k]=sum;
   }
   wk*=step;
 }
}
struct Result {bool ok=false,pfOK=false,lowSignal=false;double U=0,I=0,P=0,PF=0,S=0,vr=0,ir=0;const char* error="NOT_COMPUTED";};
// Một lượt có 4.000 mẫu. Bình thường dùng 2.000 mẫu cuối để đo điện. Nửa đầu chỉ được gọi riêng khi cần kiểm chứng tín hiệu nền.
template<class Sample>Result measure(const Sample* samples,std::size_t count,bool firstHalf=false){
 const int offset=firstHalf?0:N; // optional idle evidence only; normal meter still uses samples 2000..3999
 Result r;if(count!=4000){r.error="INCOMPLETE_CAPTURE";return r;}
 if(!storage()){r.error="SCRATCH_UNAVAILABLE";return r;}
 // Soát lỗi chuyển đổi và bão hòa trước khi tính. Nếu dữ liệu đã cắt đỉnh, giá trị RMS thấp giả có thể trông giống tải nhỏ.
 for(int n=0;n<4000;n++)if(samples[n].slot!=n||samples[n].status||std::abs(int(samples[n].codes[0]))>=32760||std::abs(int(samples[n].codes[1]))>=32760){r.error="INVALID_ADC_FRAME";return r;}
 auto& w=*new(storage()) Workspace;
 double sum2[2]={},cross=0;
 // Trừ nền và xu thế tuyến tính của từng kênh trước khi tính hiệu dụng để điện áp phân cực của mạch không bị tính vào tải AC.
 for(int ch=0;ch<2;ch++){
   double mean=0,cov=0,var=0;
   for(int n=0;n<N;n++)mean+=samples[offset+n].codes[ch]*(5.0/32768);
   mean/=N;
   for(int n=0;n<N;n++){double t=(n-(N-1)/2.0)/2000;var+=t*t;cov+=t*(samples[offset+n].codes[ch]*(5.0/32768)-mean);}
   double slope=cov/var;
   for(int n=0;n<N;n++){
     float x=float(samples[offset+n].codes[ch]*(5.0/32768)-mean-slope*(n-(N-1)/2.0)/2000);
     if(ch==1)x*=signal_polarity::kCurrent;
     // Đặt áp ở phần thực, dòng ở phần ảo. Hai kênh dùng chung một phép biến đổi, sau đó tách bằng tính đối xứng liên hợp.
     if(ch==0)w.in[n]=C(x,0);else w.in[n].imag(x);
     sum2[ch]+=double(x)*x;
   }
 }
 // A single complex FFT carries two real transforms, Z=DFT(v+j*i).
 // Conjugate pairs recover V and I separately before applying the phase calibration.
 fft(w.packed,w.in,1,N);
 double vHilbertI=0;
 for(int k=0;k<=N/2;k++){
   // Ghép bậc k với bậc N−k để tách phổ áp và dòng. Phân biệt hai đầu phổ để không nhân đôi thành phần chỉ xuất hiện một lần.
   const C z=w.packed[k],reverse=w.packed[(N-k)%N];
   const double vr=(double(z.real())+reverse.real())*.5;
   const double vi=(double(z.imag())-reverse.imag())*.5;
   const double ir=(double(z.imag())+reverse.imag())*.5;
   const double ii=(double(reverse.real())-z.real())*.5;
   const bool edge=k==0||k==N/2;
   cross+=(edge?1:2)*(vr*ir+vi*ii);
   if(!edge)vHilbertI+=vr*ii-vi*ir;
 }
 // Chuẩn hóa theo kích thước FFT trước khi áp dụng hệ số đo và hiệu chỉnh pha. Nhầm hệ số chuẩn hóa sẽ làm công suất thay đổi theo độ dài cửa sổ.
 cross/=double(N)*N;
 vHilbertI*=2.0/(double(N)*N);
 r.vr=std::sqrt(sum2[0]/N);r.ir=std::sqrt(sum2[1]/N);
 // U và I đã đổi sang V và A. Tích của chúng là VA, còn W phụ thuộc độ đồng pha. Tín hiệu quá yếu làm phép chia để suy ra PF không đáng tin.
 r.U=r.vr*KV;r.I=r.ir*KI;r.S=r.U*r.I;
 r.P=KV*KI*(cross*std::cos(PHASE*kPi/180)-vHilbertI*std::sin(PHASE*kPi/180));
 r.PF=r.S>0?r.P/r.S:0;r.lowSignal=r.ir<.001;
 r.pfOK=!r.lowSignal&&std::abs(r.PF)<=1.000001;
 r.ok=std::isfinite(r.U)&&std::isfinite(r.I)&&std::isfinite(r.P)&&std::isfinite(r.PF);
 r.error=r.ok?"OK":"NONFINITE_RESULT";return r;
}
}
