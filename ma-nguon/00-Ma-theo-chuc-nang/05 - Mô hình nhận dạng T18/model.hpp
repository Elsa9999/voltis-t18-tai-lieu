// Nhận dạng · T18 và mô hình   /   Bản 19/12   /   model.hpp
// Khai báo cách sắp xếp các bảng hệ số. Kích thước mảng phải phù hợp thứ tự đặc trưng mà bộ phân loại đưa vào.
// Giữ đúng thứ tự đặc trưng khi chuyển giữa huấn luyện và dự đoán. So từng lượt trước khi tổng hợp tỷ lệ đúng.
#pragma once
#include <complex>
namespace voltis18 {
using R=double; using C=std::complex<R>;
struct Model {
  R centers[7][2];
  C inv[7][19];
  R stdT[44];
  R lamp_w[7][9];
  R lamp_b[7];
  R pc_w[7][68];
  R pc_b[7];
  C h0k[7][9];
  R h0B[7][38];
  R h0c[7];
  C h1k[7][9];
  R h1B[7][18];
  R h1c[7];
  R t2_w[7][8];
  R t2_b[7];
  R fan[3][20];
  R u0[3];
  R f0_center[4][20];
  R f0_scores[4][20][3];
  R f0_gram[4][3][3];
  R fan2_t0_mu[2][49];
  R fan2_t0_B[2][49][3];
  R fan2_t0_K[2][3][3];
  R fan2_t1_mu[2][49];
  R fan2_t1_B[2][49][3];
  R fan2_t1_K[2][3][3];
  R fan6_t0_mu[2][32];
  R fan6_t0_B[2][32][3];
  R fan6_t0_K[2][3][3];
  R fan6_t1_mu[2][35];
  R fan6_t1_B[2][35][3];
  R fan6_t1_K[2][3][3];
  R offT[2][2];
  C ek[9];
  R ew[4][56];
  R eb[4];
  R s201_K[22];
  R s201_b[2];
  R s201_gap[2];
  R s202_K[22];
  R s202_b[2];
  R s202_gap[2];
  R s211_K[55];
  R s211_b[2];
  R s211_gap[2];
  R s212_K[55];
  R s212_b[2];
  R s212_gap[2];
  R s602_K[2][32];
  R s602_b[2];
  C s602_B[9][10];
  R s612_K[2][41];
  R s612_b[2];
  R s612_fc[3][2][20];
  C s612_B[27][10];
  R tc[7][38];
  R ti[7][4];
  R tu;
  R mc[12][38];
  R mi[12];
  R mu;
  R lamp2[3];
  R axis2[5];
  R sp4[4];
  R ga4[5];
  R fraction6[1];
  R anchors6_0[7][3];
  R read6_0_0[2][2][33];
  R read6_0_1[2][2][33];
  R anchors6_1[7][4];
  R read6_1_1[2][2][42];
  C bridge[84][10];
};
static_assert(sizeof(Model)==62096,"model layout");
}
