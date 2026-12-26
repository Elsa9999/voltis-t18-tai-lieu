# HS-01 · Kết quả nhận dạng và phép đo trên tủ

[Tra bản ghi theo i](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot) · [Mở sổ tổng hợp](VOLTIS-T18-So-lieu.xlsx) · [Đối chiếu ba cách đánh giá](../Doi-chieu-T18.csv)

Mỗi dòng dữ liệu mô tả một lượt thu trong hai giây. Khi đọc thủ công nên dùng [bản Excel](Excel-de-doc/) để mã 0100 vẫn đủ bốn chữ số. Khi tính toán, đọc các cột ref và shown trong CSV dưới dạng văn bản.

| Dữ liệu | Đúng bật/tắt | Đúng cả nấc và chế độ |
|---|---:|---:|
| [Tách theo địa điểm](Tach-noi-do-8249.csv) | 8.244 / 8.249 | 8.221 / 8.249 |
| [Tách theo đợt](Tach-dot-do-8249.csv) | 8.241 / 8.249 | 8.204 / 8.249 |
| [Hệ số cố định](He-so-co-dinh-8249.csv) | 8.244 / 8.249 | 8.237 / 8.249 |

**Cách đọc một lượt.** i là chỉ số từ 0 đến 8248, ep là đợt thu, src là các đợt dùng để tính hệ số. ref là trạng thái đặt thực tế, shown là mã được hiển thị. Mã FLTD gồm quạt, đèn LED, sạc laptop, máy sấy. Số 0 nghĩa là tắt, số dương cho biết thiết bị bật ở nấc hoặc chế độ tương ứng. Một ô shown trống tính là một lượt chưa đạt. Không lấy cột forced thay vào ô trống.

**Cách tính.** So bật/tắt trên cả bốn thiết bị rồi đếm số dòng khớp. Khi chấm đủ mã, so trực tiếp chuỗi bốn chữ số. Tỷ lệ chung theo địa điểm lấy tổng số dòng đúng chia cho 8.249. Bảng 5.2 trong một số bản lưu ứng với Bảng 5.3 của báo cáo 108 trang.

| Thư mục | Câu hỏi có thể kiểm tra |
|---|---|
| [Độ nhạy](03-Do-nhay/) | Khi thay đổi một thông số của tín hiệu đầu vào, kết quả thay đổi ra sao? |
| [Khởi động](04-Khoi-dong/) | Nếu bỏ lịch sử các lượt trước, trường hợp nào dễ nhận sai? |
| [Thời gian xử lý](05-Thoi-gian/) | Một lượt cần bao nhiêu thời gian tính toán? |
| [Không tải](07-Khong-tai-1912/) và [lọc nền](08-Loc-nen-S3-1912/) | Đọc số nền và thử tải nhỏ như thế nào? |
| [Nhịp đo, MQTT và điện năng](Do-thoi-gian-va-dien-nang/) | So 62 lượt tại tủ với 9 bản tin và mức Wh tích lũy. |
| [Tái lập phép thử](09-Tai-lap/) | Mã hỗ trợ phân tích của đợt thử. Các số trong tên tệp theo bản lưu. |
