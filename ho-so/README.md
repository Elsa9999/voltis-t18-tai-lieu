# Phụ lục A · Hồ sơ thực nghiệm VOLTIS T18

[Tra 40 hình và 63 bảng](https://elsa9999.github.io/voltis-t18-tai-lieu/#tra-cuu) · [Tra một lượt đo](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot) · [Tải trọn bộ, gồm tín hiệu ADC](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/VOLTIS-T18-HS01-HS04.zip)

| Bạn muốn kiểm tra điều gì? | Mở hồ sơ | Xem trước |
|---|---|---|
| Tủ nhận đúng những tải nào? | [HS-01 · Kết quả nhận dạng và đo trên tủ](HS-01/) | [Bảng tính tổng hợp](HS-01/VOLTIS-T18-So-lieu.xlsx) |
| Từ cảm biến đến ADC có những khối nào? | [HS-02 · Thiết kế R6 và ảnh thật](HS-02/) | [Sơ đồ nguyên lý](HS-02/R6-A4-2-trang.pdf) |
| Từ tín hiệu gốc có tính lại được mã T18? | [HS-03 · Dữ liệu, mô hình và chương trình](HS-03/) | [Nhãn gốc](HS-03/samples/labels.csv) |
| Vì sao đối chiếu 21 lượt có tải? | [HS-04 · Đối chiếu PZEM-004T](HS-04/) | [Sổ sai lệch](HS-04/VOLTIS-PZEM-1812.xlsx) |

**Tra theo báo cáo 108 trang.** Bảng A.1 ở trang in 83, trang PDF 100. [Danh mục hình, bảng](Tra-hinh-va-bang.csv) ghi trang in, trang PDF và tên tệp. [34 tài liệu tham khảo](Tai-lieu-tham-khao.csv) là nguồn bên ngoài. Các mã HS chỉ bộ minh chứng do nhóm lập.

**Ví dụ đọc Hình 2.1.** Trong [bảng nhãn](HS-03/samples/labels.csv), tìm cột i bằng 6833 (quạt nấc 2, mã 2000) và 6755 (đèn LED, mã 0100). Chọn đúng hai chỉ số đó trong mảng adc của [tệp tín hiệu](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz). Chỉ số đầu tiên là 0. Cột thời gian và hai mã ADC có thứ tự như [hướng dẫn](HS-03/samples/).

**Kiểm chứng thuật toán.** [Bảng đối chiếu](Doi-chieu-T18.csv) tổng hợp ba cấu hình. Cả ba sử dụng lại cùng 8.249 bản ghi. Mỗi cấu hình so đầu ra C++ trên máy tính và MATLAB với Python. Tỷ lệ nhận dạng phải tính bằng cách so với nhãn thực, kể cả lượt bị từ chối.

Các nhật ký giữ số đo, thứ tự, mốc thời gian, cấu hình đo và mã kiểm tra cần thiết. Thông tin đăng nhập, đường dẫn cá nhân và bản thảo báo cáo nằm ngoài bản phát hành. Các tệp kỹ thuật mang tên gốc có thể dùng số hình, bảng ở thời điểm thu số liệu.
