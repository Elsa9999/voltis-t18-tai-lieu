# VOLTIS T18

Từ một điểm đo trên nhánh điện, VOLTIS nhận dạng trạng thái quạt bàn, đèn LED, bộ sạc máy tính và máy sấy tóc. Mô hình T18 xử lý điện áp và dòng điện trên ESP32-S3.

## Hồ sơ thực nghiệm

### [Mở hồ sơ VOLTIS T18](https://elsa9999.github.io/voltis-t18-tai-lieu/)

Xem ba video, tìm nguồn của 40 hình và 63 bảng, tra 8.249 lượt đo hoặc chọn một trong bốn hồ sơ ở Phụ lục A.

**[Tải ZIP kèm video và dữ liệu ADC](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-video-2026-12-26/VOLTIS-T18-HS01-HS04.zip)** · [Tải riêng ADC-A-H.npz](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz)

**[Tải Gerber R6 hai lớp · ZIP, 181 kB](https://elsa9999.github.io/voltis-t18-tai-lieu/ho-so/HS-02/Gerber-R6-2-lop/NILM-R6-100x100-2L-Gerber.zip)** · [Xem hai mặt bo và cách đối chiếu](ho-so/HS-02/Gerber-R6-2-lop/) · [Hình 1.2, ảnh gốc và minh họa](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-1.2)

Đọc theo Bảng A.1, trang in 83, trang PDF 100 của bản 108 trang. Khi dùng điện thoại, có thể tìm bằng số hình, số bảng hoặc chỉ số i dưới chú thích.

| Mã | Minh chứng của nhóm | Mở nhanh |
|---|---|---|
| [HS-01](ho-so/HS-01/) | Kết quả T18, nhật ký tủ, điện năng và tin MQTT | [Excel](ho-so/HS-01/VOLTIS-T18-So-lieu.xlsx) · [8.249 lượt](ho-so/HS-01/Tach-noi-do-8249.csv) |
| [HS-02](ho-so/HS-02/) | Tủ điện, bản vẽ R6, ảnh thật và [ba video thực nghiệm](https://elsa9999.github.io/voltis-t18-tai-lieu/#video) | [Gerber hai lớp](ho-so/HS-02/Gerber-R6-2-lop/) · [8 trang bản vẽ](ho-so/HS-02/VOLTIS-R6-PTIT-05.pdf) · [Ảnh](ho-so/HS-02/VOLTIS-Anh-nguyen-mau.pdf) |
| [HS-03](ho-so/HS-03/) | Tín hiệu ADC, nhãn, hệ số T18, mã Python, C++ và MATLAB | [Cách chạy](ho-so/HS-03/README.md) · [Bảng nhãn](ho-so/HS-03/samples/labels.csv) |
| [HS-04](ho-so/HS-04/) | Đối chiếu PZEM-004T, 68 lượt thử và 21 lượt có tải ổn định | [Excel](ho-so/HS-04/VOLTIS-PZEM-1812.xlsx) · [Nhật ký](ho-so/HS-04/Doi-chieu-1812/Nhat-ky/) |

**Cần đủ dữ liệu để chạy lại?** Tải [VOLTIS-T18-HS01-HS04.zip](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-video-2026-12-26/VOLTIS-T18-HS01-HS04.zip) từ mục Releases, giải nén rồi mở **index.html**. Tệp ADC gốc nằm trong **ho-so/HS-03/samples/** của gói này. Nếu tải bằng Code → Download ZIP của GitHub, cần tải riêng [ADC-A-H.npz](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz) và đặt vào đúng thư mục đó.

[40 hình và 63 bảng](https://elsa9999.github.io/voltis-t18-tai-lieu/#tra-cuu) · [Tra lượt i = 8.054](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot-8054) · [34 tài liệu tham khảo](https://elsa9999.github.io/voltis-t18-tai-lieu/#nguon) · [Mã kiểm tra và mô tả bản phát hành](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/tag/t18-video-2026-12-26)

## Đọc một kết quả

Ở [Hình 2.1](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-2.1), chọn [i = 6.833](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot-6833) để xem quạt nấc 2 và [i = 6.755](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot-6755) để xem đèn LED. Mỗi bản ghi gồm 4.000 cặp mẫu điện áp và dòng điện. Trang tra cứu hiển thị 60 ms đầu của kênh dòng và có thể xuất đoạn sóng đó ra CSV.

Khi tách theo địa điểm, T18 nhận dạng đúng bật/tắt cả bốn tải trong 8.244 trên 8.249 lượt. Trong đó, 8.221 lượt khớp cả nấc quạt và chế độ máy sấy. Ba điểm đo dùng cùng tủ và bốn thiết bị. Nhóm đã dùng đợt H trong quá trình chọn quy tắc lịch sử. Đọc [Bảng 5.3](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-5.3) và [đối chiếu ba cách đánh giá](ho-so/Doi-chieu-T18.csv).

## Cách tìm và kiểm tra hồ sơ

- [Mã QR in trong báo cáo](VOLTIS-T18-QR.png) vẫn mở [thư mục mã nguồn](ma-nguon/). Liên kết ở đầu README của thư mục này đưa tới bốn mã hồ sơ.
- [Chỉ mục hình và bảng](ho-so/Tra-hinh-va-bang.csv) kèm số trang in, trang PDF và số mục cũ khi có đối chiếu. [Danh mục tài liệu](ho-so/Tai-lieu-tham-khao.csv) dẫn tới công trình và tài liệu kỹ thuật bên ngoài.
- [SHA256SUMS.txt](SHA256SUMS.txt) ở thư mục gốc dùng cho các tệp của kho. Bản ZIP phát hành có danh sách riêng cho chính các tệp trong gói, gồm cả tín hiệu ADC.
- Có thể [xem lại trang ngày 20/12](https://elsa9999.github.io/voltis-t18-tai-lieu/tra-cuu-2012.html) để tra các số bảng và tài liệu ở bản trước. Khi đọc bản 108 trang, dùng [trang hiện tại](https://elsa9999.github.io/voltis-t18-tai-lieu/).

Bản phát hành chia sẻ hồ sơ kỹ thuật và số liệu thực nghiệm. Báo cáo toàn văn, giấy tờ cá nhân, cấu hình truy cập dịch vụ và khóa riêng được giữ ngoài kho công khai. Gói Gerber R6 và hai ảnh minh họa Hình 1.2 nằm trong [HS-02](ho-so/HS-02/). Đây là phần bổ sung sau khi đóng gói bộ ZIP dữ liệu ADC. Tải Gerber riêng bằng liên kết ở đầu trang.
