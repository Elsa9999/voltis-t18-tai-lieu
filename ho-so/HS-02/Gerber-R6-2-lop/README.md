# VOLTIS R6 · PCB hai lớp

**[Tải Gerber R6 hai lớp · ZIP, 181 kB](https://elsa9999.github.io/voltis-t18-tai-lieu/ho-so/HS-02/Gerber-R6-2-lop/NILM-R6-100x100-2L-Gerber.zip)** · [Sơ đồ nguyên lý](../R6-A4-2-trang.pdf) · [Ảnh bo đã lắp](../Anh/Bo-R6.png) · [Về HS-02](../)

Bo R6 có hai lớp đồng, kích thước danh định 100 × 100 mm. Tệp thiết kế khai báo vật liệu FR-4, dày 1,6 mm. Gói ZIP gốc do KiCad 10.0.7 xuất ngày 25/11/2026, giữ nguyên cả chín tệp.

| Mặt linh kiện | Mặt sau |
|:---:|:---:|
| [![Mặt linh kiện của R6](Xem-truoc-R6-2L.png)](Xem-truoc-R6-2L.png) | [![Mặt sau của R6](Mat-sau-R6-2L.png)](Mat-sau-R6-2L.png) |

Hai hình trên là bản xem trước từ KiCad. [Ảnh nguyên mẫu](../Anh/Bo-R6.png) cho thấy các mô-đun sau khi lắp.

## Đọc gói ZIP

| Đuôi tệp | Nội dung |
|---|---|
| .gtl, .gbl | Đồng mặt trên và mặt dưới. |
| .gts, .gbs | Cửa sổ trên lớp phủ chống hàn ở hai mặt. |
| .gto, .gbo | Chữ và ký hiệu in trên hai mặt. |
| .gm1 | Đường bao PCB. Khoảng cách giữa hai đường tâm đối diện là 100 mm. |
| .drl | Tệp khoan Excellon, 174 vị trí, gồm bốn lỗ bắt vít đường kính 3,2 mm. |
| .gbrjob | Thông tin bộ Gerber, thứ tự hai lớp đồng và cấu trúc vật liệu. |

Khi mở bằng GerbView, nạp cả các lớp Gerber và tệp khoan. Kích thước 100,05 mm trong tệp công việc tính cả bề rộng nét vẽ đường bao 0,05 mm.

## Cách nhận diện bản R6

1. Đối chiếu ảnh nguyên mẫu ở vùng R1, R204, TP202 và TP5. Hai đầu JP1 và JP302 đặt lệch hàng. Dòng chữ cạnh đầu J401 là **J401 AUX / 3V3 LOGIC**.
2. Kiểm tra lại từ bản KiCad đi kèm. Cả bảy tệp Gerber và tệp khoan đều khớp với gói gốc sau khi bỏ qua mốc thời gian xuất và cách xuống dòng.
3. So với sơ đồ của HS-02, cả 59 linh kiện, 59 mạng điện và 208 chân kết nối đều khớp. Kiểm tra quy tắc thiết kế trong KiCad theo cấu hình dự án không báo lỗi kết nối hay sai khác với sơ đồ.

Các đối chiếu trên xác định bản thiết kế phù hợp với nguyên mẫu. Hồ sơ hiện có không kèm xác nhận tệp đặt hàng từ xưởng.

**Tên tệp** NILM-R6-100x100-2L-Gerber.zip

**SHA-256** 2600330efba518f0e134197bea2e5ce8547bebecd6eca7aef0cb623bf4770b1d
