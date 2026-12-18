# VOLTIS T18

**[Mở trang tra cứu hồ sơ đồ án](https://elsa9999.github.io/voltis-t18-tai-lieu/)**

Thiết bị đo tại một điểm trên nhánh cấp cho quạt, đèn LED, sạc laptop và máy sấy. Mục tiêu chính là nhận ra đồng thời bốn trạng thái bật và tắt. Nấc quạt và chế độ sấy là mục tiêu mở rộng.

## Tìm số liệu

| Câu hỏi | Tra cứu | Tệp |
|---|---|---|
| Đã thu những tổ hợp nào? | [Tra cứu theo mã](https://elsa9999.github.io/voltis-t18-tai-lieu/#to-hop) | [Phân bố theo đợt](du-lieu/bang-5-1.csv) |
| Nếu giữ riêng một địa điểm thì đúng bao nhiêu lượt? | [Bảng 5.10](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-5.10) | [Theo tổ hợp](du-lieu/to-hop-noi.csv) |
| Bộ nhớ quạt có tác dụng lúc nào? | [Phân tích khởi động](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-5.14) | [Kịch bản bổ sung](du-lieu/thu-02.csv) |
| Kết quả sau khi đối chiếu với PZEM ra sao? | [Bảng 5.20](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-5.20) | [21 cặp số đo](du-lieu/pzem-21.csv) |
| Khi nào kết quả có thể suy giảm? | [Năm vấn đề kỹ thuật](https://elsa9999.github.io/voltis-t18-tai-lieu/#kiem-tra) | [Mô phỏng sai lệch kênh đo](du-lieu/thu-03.csv) |

Tám đợt A–H có 8.249 lượt đo trên cùng bộ thiết bị. Ba cách đánh giá sử dụng lại các bản ghi. Khi giữ riêng từng nơi, 8.244 lượt nhận đúng bốn trạng thái và 8.221 lượt đúng toàn bộ mã. Nhóm từng dùng đợt H để chọn quy tắc hiệu chỉnh nên cần kiểm chứng trên dữ liệu độc lập mới. Số liệu thử sau khi khóa T18 được gắn mục riêng.

## Đọc tệp

Mã 2106 biểu thị quạt nấc 2, đèn bật, sạc tắt và máy sấy chế độ 6. Với CSV, dùng UTF-8 và nhập mã tải dưới dạng văn bản. Cột số lượt không xuất mã vẫn thuộc mẫu số.

- [49 nguồn và số trang tương ứng](https://elsa9999.github.io/voltis-t18-tai-lieu/#nguon)
- [Công thức và quy ước](https://elsa9999.github.io/voltis-t18-tai-lieu/#cong-thuc)
- [Bảy phụ lục](https://elsa9999.github.io/voltis-t18-tai-lieu/#phu-luc)

Phần công khai gồm bảng tổng hợp, số liệu đối chiếu không kèm định danh và liên kết đến nguồn gốc. Nhóm lưu bản ghi ADC, báo cáo có thông tin sinh viên và mã triển khai trong bộ hồ sơ riêng. Tài liệu bên thứ ba thuộc quyền của tác giả và đơn vị phát hành.
