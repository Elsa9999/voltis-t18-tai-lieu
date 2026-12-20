# VOLTIS T18

Một điểm đo dùng để nhận dạng trạng thái của quạt, đèn LED, sạc máy tính và máy sấy tóc. T18 xử lý dòng điện và điện áp tổng trên ESP32-S3.

**[Mở trang tra cứu](https://elsa9999.github.io/voltis-t18-tai-lieu/)** · [Mã nguồn và cách chạy](ma-nguon/) · [Phụ lục A](https://elsa9999.github.io/voltis-t18-tai-lieu/#phu-luc-a) · [Bảng A.1](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-a.1)

## Bản ngày 20/12/2026

### Hai kênh đo của bo R6

| Hình | Đường tín hiệu | Trang in | Trang PDF |
|---|---|---:|---:|
| [3.2a · Kênh điện áp](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.2a) | [ZMPT101B → TP4 → V1](du-lieu/R6-ZMPT101B.png) | 14 | 28 |
| [3.2b · Kênh dòng điện](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.2b) | [SCT013 → mạch đệm → TP5 → V2](du-lieu/R6-SCT013.png) | 15 | 29 |

[Hai sơ đồ và điểm đo trên khổ A3](du-lieu/VOLTIS-R6-Hinh-3-2.pdf) · [Bảng 3.1 về cấu hình thu mẫu](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-3.1)

[Mã theo chức năng](ma-nguon/00-Ma-theo-chuc-nang/) · [MATLAB](ma-nguon/matlab/) · [Web R14](ma-nguon/web/) · [Kiểm tra không tải và tải nhỏ](du-lieu/Kiem-tra-1912.md)

Chương trình trên tủ tự đo khi khởi động. Web có thể nhắc qua Zalo khi máy sấy hoạt động lâu. Các phép thử sau báo cáo được tách riêng để đối chiếu với kết quả của T18.

## Đọc cùng báo cáo

| Nội dung cần tìm | Nơi tra cứu |
|---|---|
| HS-01 · Dữ liệu nhận dạng | [Tra từng tổ hợp phụ tải](https://elsa9999.github.io/voltis-t18-tai-lieu/#to-hop) và [bảng kết quả](du-lieu/) |
| HS-02 · Phần cứng | [Bản vẽ và ảnh tủ đo](du-lieu/Hinh-3-5.png) · [Xem 33 hình theo số trang báo cáo](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh) |
| HS-03 · Mã nguồn | [Python, hệ số T18, ESP32-S3, web và chương trình đối chiếu](ma-nguon/) |
| HS-04 · Kiểm tra đo điện | [21 cặp số đo ổn định](du-lieu/pzem-21.csv) và [phạm vi các lượt đã đo](du-lieu/pzem-68.csv) |
| Tài liệu tham khảo | [46 nguồn bên ngoài và vị trí trích dẫn trong hai bản](https://elsa9999.github.io/voltis-t18-tai-lieu/#nguon) |

Khi lần lượt tách từng địa điểm để đánh giá, T18 nhận dạng đúng trạng thái bật hoặc tắt của cả bốn tải trong 8.244 trên 8.249 lượt. Trong đó, 8.221 lượt đúng cả nấc quạt và chế độ sấy. Ba nơi dùng cùng bộ thiết bị. Đợt H đã được phân tích khi thiết kế quy tắc dùng lịch sử. [Xem giới hạn khi khởi động và thay đổi điều kiện đo](https://elsa9999.github.io/voltis-t18-tai-lieu/#kiem-tra).

## Phạm vi chia sẻ

Mã QR tại Phụ lục A, trang in 74, mở thẳng [thư mục mã nguồn](ma-nguon/). Có thể [tải hình QR](VOLTIS-T18-QR.png) và [đối chiếu mã băm SHA-256 của từng tệp](SHA256SUMS.txt). Bản nộp đầy đủ, nhật ký vận hành, dữ liệu ADC thô và cấu hình triển khai được lưu riêng. Các tệp CSV dùng UTF-8. Khi mở bằng Excel, đặt kiểu văn bản cho cột mã tải để giữ số 0 ở đầu.
