// Kiểm thử · Đối chiếu   /   host.cpp
// Mục đích · Chạy T18 trên máy tính từ tệp nhị phân và lịch nhóm. Không đọc nhãn thiết bị. Cần đặt lại
// trạng thái đúng ranh giới trước khi đối chiếu với Python.
// Đầu vào · Tín hiệu đã lưu và bộ dự đoán mốc cho cùng một phiên bản.
// Đầu ra · So theo từng bản ghi để tìm vị trí khác kết quả khi đổi môi trường chạy.
// Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
// command: host.exe input.bin output.csv chunks.txt
// chunks.txt only requests resets and selection of a frozen coefficient table.
#include "t18.hpp"
#include "trained.hpp"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
using namespace voltis18;
static Model other;
static Sample samples[N];
static Work work;
static Monitor prod(trained),experiment(other);
// Điểm vào của chương trình. Xem các bước theo thứ tự gọi bên dưới.
int main(int argc,char** argv){
    if(argc!=4)return 1;
    FILE* in=std::fopen(argv[1],"rb"),*out=std::fopen(argv[2],"wb"),*seq=std::fopen(argv[3],"r");
    if(!in||!out||!seq)return 2;
    std::fprintf(out,"i,reason,d,g4c,n17,t18,forced,neg,pos,extra,f,u,x,lamp,pc,p\n");
    char name[260];int count=0,total=0;
    while(std::fscanf(seq,"%259s%d",name,&count)==2){
        Monitor* m=&prod;
        if(std::strcmp(name,"-")){
            FILE* f=std::fopen(name,"rb");
            if(!f||std::fread(&other,sizeof(other),1,f)!=1||std::fgetc(f)!=EOF)return 3;
            std::fclose(f);m=&experiment;
        }
        m->reset();
        for(int j=0;j<count;j++){
            if(std::fread(samples,sizeof(samples),1,in)!=1)return 4;
            Decision z,dup;
            if(m->push(samples,N-1,work,dup)||!m->push(samples,N,work,z)||z.duplicate)return 5;
            if(!m->push(samples,N,work,dup)||!dup.duplicate||dup.t18!=z.t18||dup.reason!=z.reason)return 6;
            std::fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n",
              total,z.reason,z.base.d,z.g4c,z.n17,z.t18,z.forced,z.negative,z.positive,int(z.extra),z.f,z.u,z.base.x,z.base.lamp,z.base.pc,z.p);
            total++;
        }
    }
    if(std::fgetc(in)!=EOF||!total)return 7;
    std::fclose(in);std::fclose(out);std::fclose(seq);
    std::printf("n=%d state=%zu work=%zu input=%zu const=%zu\n",total,sizeof(Monitor),sizeof(Work),sizeof(samples),sizeof(trained));return 0;
}
