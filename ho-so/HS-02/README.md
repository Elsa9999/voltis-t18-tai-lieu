# HS-02 · Phần cứng R6 và nguyên mẫu

**[Xem video thực nghiệm](https://elsa9999.github.io/voltis-t18-tai-lieu/#video)** · [Tra tên tệp và mốc thời gian](Video/)

**[Tải Gerber R6 hai lớp · ZIP, 181 kB](https://elsa9999.github.io/voltis-t18-tai-lieu/ho-so/HS-02/Gerber-R6-2-lop/NILM-R6-100x100-2L-Gerber.zip)** · [Xem hai mặt PCB và kiểm tra tệp](Gerber-R6-2-lop/)

[Xem 8 trang bản vẽ](VOLTIS-R6-PTIT-05.pdf) · [Sơ đồ nguyên lý 2 trang](R6-A4-2-trang.pdf) · [Ảnh thiết bị](VOLTIS-Anh-nguyen-mau.pdf)

| Nội dung | Tệp có thể xem | Nguồn có thể mở để tra chi tiết |
|---|---|---|
| Kết nối R6, nguồn và tín hiệu | [Sơ đồ A4](R6-A4-2-trang.pdf) | [Sơ đồ KiCad](KiCad-R6-A4/NILM-R6-SMD-100x100.kicad_sch) · [Linh kiện](KiCad-R6-A4/BOM.csv) |
| Hình 3.4, PCB 100 × 100 mm | [Mặt trước](Gerber-R6-2-lop/Xem-truoc-R6-2L.png) · [Mặt sau](Gerber-R6-2-lop/Mat-sau-R6-2L.png) | [Gerber và tệp khoan](Gerber-R6-2-lop/NILM-R6-100x100-2L-Gerber.zip) |
| Hình 3.5, kênh áp ZMPT101B | [Đường áp tới V1](Hai-kenh-do/3.2a-Kenh-ap-ZMPT101B/R6-ZMPT101B.pdf) | [KiCad kênh áp](Hai-kenh-do/3.2a-Kenh-ap-ZMPT101B/) |
| Hình 3.6, kênh dòng SCT013 | [Đường dòng tới V2](Hai-kenh-do/3.2b-Kenh-dong-SCT013/R6-SCT013.pdf) | [KiCad kênh dòng](Hai-kenh-do/3.2b-Kenh-dong-SCT013/) |
| Đặt hai kênh cạnh nhau | [Bản A3](Hai-kenh-do/VOLTIS-R6-Hinh-3-2.pdf) | [DXF](Hai-kenh-do/VOLTIS-R6-Hinh-3-2.dxf) |
| Tủ và mặt bo | [Ảnh và chú thích](Anh/) · [Hình chiếu 3D](PCB-R6-3D.pdf) | [DXF của bộ bản vẽ](Ban-ve/VOLTIS-R6-PTIT-05.dxf) |
| Thu, xử lý, nhận dạng | [Sơ đồ khối và lưu đồ](So-do-va-luu-do-T18.pdf) | [Chương trình đối chiếu](../HS-03/) |

## Hình 1.2 · Quạt giữ ở nấc 1, đèn LED chuyển từ tắt sang bật

Hai khung hình gốc trích từ video **IMG_7278.MOV** của nhóm. Ảnh minh họa trong báo cáo được dựng lại bằng AI để chữ trên màn hình dễ đọc. Khi kiểm tra số đo, hãy mở khung hình gốc.

| Thời điểm | Mã tải | Công suất cả nhánh | Điện áp | Dòng điện | PF | Ảnh tham chiếu |
|---|---|---:|---:|---:|---:|---|
| 8,80 s | 1000 | 18 W | 232,6 V | 0,166 A | 0,47 | [Gốc](Anh/TFT-1000-18W.jpg) · [Minh họa AI](Anh/Minh-hoa-AI-1000-18W.png) |
| 18,18 s | 1100 | 56 W | 229,0 V | 0,321 A | 0,76 | [Gốc](Anh/TFT-1100-56W.jpg) · [Minh họa AI](Anh/Minh-hoa-AI-1100-56W.png) |

PF là hệ số công suất. Mức tăng 38 W là chênh lệch giữa hai số đo công suất của cả nhánh.

Tên thư mục 3.2a và 3.2b được giữ để các tệp dự án tìm đúng thư viện. Hai hình mang số 3.5 và 3.6 trong bản 108 trang. Bộ ZIP kèm video đã có gói Gerber, ảnh chụp và hai ảnh minh họa.
