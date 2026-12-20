# Kiểm tra sau khi lọc dòng nền ngày 19/12/2026

| Phép thử trên nguyên mẫu | Kết quả ghi nhận |
|---|---|
| Bốn ổ trống | 86 lượt có đủ bản ghi trước và sau lọc. Sau lọc, dòng và công suất bằng 0. Điện năng không tăng. Có 12 bản tin MQTT đối chiếu được. |
| Bật riêng đèn LED | 16 lượt đèn bật, công suất trung vị 38,946 W. Điện năng tăng 0,346692 Wh trong phép thử. |
| Sạc điện thoại | 29 lượt có công suất sau lọc từ 0,308 đến 9,239 W. Sáu bản tin MQTT ghi công suất dương. |

Khi các ổ trống, kênh dòng vẫn ghi nhận mức nền từ 14,806 đến 26,286 mA trong 86 lượt trên. Giá trị 0 sau lọc là kết quả xử lý tín hiệu. Hai số thứ tự bị thiếu trong đoạn ghi dữ liệu.

Sạc điện thoại nằm ngoài bốn tải T18 đã học. Mã 0000 có thể xuất hiện đồng thời với số đo công suất dương. Thử nghiệm này kiểm tra khả năng giữ tín hiệu nhỏ. Muốn kết luận sai số theo watt cần thiết bị đo đối chứng.

[Ca thử phần mềm](Tinh-huong-kiem-tra.csv) · [Thử thêm tín hiệu mô phỏng](Tai-nho-mo-phong.csv) · [Mã xử lý](../ma-nguon/VoltisTFT/NoLoadMeter.h)
