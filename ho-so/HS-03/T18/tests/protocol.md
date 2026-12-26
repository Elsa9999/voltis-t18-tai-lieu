# T18 · Quy tắc kiểm tra bổ sung ngày 17/12

T18 là lựa chọn phát triển sau khi đã xem H. Không có kết quả độc lập mới. Chọn cấu hình `extra_0.5_2` trong `relay18.py`. Trọng số chính học từ A–G, không dùng H để huấn luyện hệ số. Thực hiện so sánh với G4C và N17. Không đưa vào firmware. Chỉ được dùng thông số tính trên chính bản ghi, từ tập nguồn và lịch sử đo quá khứ, không dùng bất cứ chỉ dẫn về mã thật hay thứ tự thực nghiệm ở đầu vào.

## Giữ nguyên trước loạt kiểm mới

1. Luôn giữ N17 khi có hai tín hiệu âm gốc cục bộ và dưới hai tín hiệu dương gốc. Cho phép bằng chứng rút từ phép quy đổi 4 không sạc hoặc 5 sang 6 nếu p ≤ −0,60. Mỗi bản ghi chỉ được một phiếu cùng chiều. Cần từ hai phiếu âm, dưới hai phiếu dương, tỷ lệ ủng hộ từ phép quy đổi ít nhất một nửa. Cả hai tổng mức phù hợp của quan sát gốc đều dương. Bác bỏ nhánh phụ nếu xuất hiện x > 0,5 ở sấy 6 hoặc x > 0,95 ở sấy 2. Xét tối đa 512 lượt mới nhất kể cả hiện tại. Khoảng cách điện áp nhỏ hơn 44 như N17.
2. Khi đã được phép bù, dùng ngưỡng của N17 cho sấy 2, 6 và 4–5 có sạc. Nếu 4–5 không sạc, dịch ranh giới hai nấc quạt bằng trung bình g₀ và g₁ từ tài liệu T17. Giữ quyết định có quạt ở hai nấc sấy này. Không điều chỉnh đèn, sạc, máy sấy, ẩn hoặc loại bỏ thêm lượt nào.
3. Không dùng chỉnh ngưỡng sấy 6 bằng trung bình các quan sát ảo kèm sạc. Bảy lựa chọn đạt 252/252 khi phát lại theo trật tự thu đã bị loại do yếu hơn trên các lịch khác. Các biến thể khác nếu thử sau loạt kiểm bổ sung sẽ mang tên riêng.

## Các phép kiểm sẽ chạy

- Kiểm hết điểm bắt đầu của lịch H xuôi và ngược, đảo thứ tự độc lập, xáo theo nhóm trạng thái, đổi thứ tự theo tải, chuỗi chỉ có một nấc sấy, một nấc quạt và khởi động từ rỗng ở từng mã. Chỉ trình tạo kịch bản biết nhãn.
- Kiểm chuyển lịch sử giữa hai nguồn và giữa hai điều kiện cảm biến. Đối chiếu sau chuyển với cả N17 và trường hợp T18 được xóa lịch sử. Đo tình huống xấu nhất và thời gian duy trì lỗi.
- Thử các trường hợp ít thay đổi, thiên lệch một số tải và chuỗi kéo dài quá 512 lượt. Không tuyên bố tính độc lập của lịch phát lại.
- Nếu đủ ổn định, kiểm tra mã Python dùng mỗi lần một bản ghi trực tiếp từ dữ liệu ADC, kiểm việc trùng mẫu, thay đổi phần tương lai, thứ tự gọi, khởi động lại và ghi tham số kèm mã băm. Báo cả kết quả buộc chọn, kết quả đã xuất trên tổng số lượt và số trường hợp ẩn.
