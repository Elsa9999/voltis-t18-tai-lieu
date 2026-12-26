# VOLTIS · T18 | Bản kiểm chứng Python

**Mô hình chính cần chấm là T18.** T18R3 là bản thử có thêm điều kiện ngừng bù khi gặp bằng chứng trái chiều. Khi lấy kết quả chính thức cho phiên mới, phải chỉ định một mô hình trước khi mở nhãn. Không chọn đáp án tốt nhất trong các cột của từng dòng. Bộ này đọc dữ liệu đã lưu cục bộ, không nạp ESP32-S3, không sửa V4, không phát MQTT và không tác động thiết bị điện.

## 1. Điểm cần biết trước khi thử

Hệ thống xét bốn tải đã có từ 12/12. Quạt hai nấc, đèn LED, sạc máy tính và máy sấy. Bốn chữ số FLTD tương ứng nấc quạt, đèn, sạc và nấc sấy. Mã 2016 nghĩa là quạt nấc 2, đèn tắt, sạc bật và sấy 6. T18 không nhận quạt ba nấc mới và chưa có chức năng nhận tải lạ đã được kiểm chứng.

Lượt H là 252 bản ghi tại nhà ngày 17/12. Mỗi bản ghi có 4.000 mẫu, khoảng 2 giây. Khi chưa mở nhãn H, G4C đạt 205/252, V4 đạt 180/252. Sau khi đã xem lỗi ở H, nhóm phát triển cơ chế N17, T17 và T18. Các tham số của bộ đọc chính và bảng chữ ký đóng gói lấy từ A–G. Các lựa chọn cách bù, ngưỡng và chiến lược được chọn sau khi xem H. **251/252 là phát lại dữ liệu phát triển, không phải điểm kiểm mù mới.**

| Thử trên chính H, học từ A–G | G4C | N17 | T18 |
|---|---:|---:|---:|
| Giữ lịch sử, chiều đã ghi | 205/252 | 250/252 | 251/252 |
| Giữ lịch sử, chiều ngược | 205/252 | 250/252 | 251/252 |
| Xóa lịch sử trước từng nhóm 3 lượt của một tổ hợp | 205/252 | 205/252 | 209/252 |
| Chỉ phát các lượt quạt đang chạy cùng sấy 6 từ bộ nhớ trống | 0/24 | 0/24 | 0/24 |

Ở chiều ghi, T18 còn nhầm 2016 thành 1016. Trường hợp cuối cùng trong bảng là giới hạn quan trọng. Nếu thiết bị mới khởi động trong trạng thái này thì giữ nguyên quạt và sấy có thể không khắc phục được lỗi. Khi chỉ phát các bản ghi cùng một mã, tín hiệu cũ được lấy lại nhiều lần trong mô phỏng cũng không tạo thông tin điện mới. Không dùng độ chính xác của một lịch thu đa dạng để bảo đảm kết quả ở mọi nhà.

## 2. Chạy lại

Giải nén toàn bộ. Dùng Python 3 với NumPy. Thử nghiệm trên máy phát triển dùng Python 3.12. Các lệnh dưới đây theo quy ước RTK của dự án. Nếu máy khác không có RTK thì bỏ hai từ đầu của mỗi lệnh.

```
rtk proxy python -B demo.py
rtk proxy python -B demo.py adc_H.npz
rtk proxy python -B demo.py raw_moi.npy --out du_doan.jsonl
```

Lệnh đầu kiểm mã băm, đọc hai chiều rồi so với kết quả tham chiếu, thử khởi động lại, lặp gói, bão hòa ADC và kích thước sai. Lệnh thứ hai chỉ xuất dự đoán. Lệnh thứ ba tạo tệp mới, từ chối ghi đè và in SHA-256 sau khi kết thúc. Đầu vào .npy là mảng số nguyên có dấu (N,4000,3) hoặc (4000,3), .npz dùng khóa adc. Dữ liệu nằm trong khoảng int16. Ba cột là độ lệch thời gian tính bằng micro giây so với mốc cách đều 500 micro giây, mã ADC điện áp và mã ADC dòng điện theo quy ước sẵn có của trạm. Không chuẩn hóa trước. Không đưa nhãn vào đường suy luận.

Dùng `Monitor().push` mỗi lần một lượt. Tạo đối tượng một lần và giữ nguyên giữa các lượt. Gọi `reset()` khi khởi động một đợt độc lập. Tạo đối tượng mới trước mỗi lượt sẽ bỏ toàn bộ tác dụng của lịch sử. Bản ghi liền kề có cùng mã băm được đánh dấu duplicate và không tính thêm phiếu. Trình phát không phát hiện mọi trường hợp trùng không liền kề.

- `g4c`, `n17`, `t18`, `t18r3` là các quyết định riêng. Trong Python dùng mã nguyên 28F + 14L + 7T + D và −1 khi bị ẩn. Hàm fmt trong gói chuẩn hóa thành chuỗi bốn chữ số, null khi ẩn.
- `reason` bằng 0 nếu qua kiểm đầu vào. Chỉ hiển thị kết quả mới khi reason bằng 0, t18 khác null và duplicate bằng false. `forced` dùng để chấm đối chứng khi buộc chọn. Không dùng cột này để điền vào trường hợp thiếu tín hiệu.
- `negative` và `positive` đếm bằng chứng từ trục G4C ở các chế độ sấy có xét. `extra` cho biết có thêm căn cứ từ phép quy đổi làm kích hoạt bù sớm hơn N17. `contrary` dùng riêng trong T18R3. Các trường này không phải xác suất.

## 3. Cách nhận dạng

G4C đọc các hài dòng và áp, ước lượng nhánh sấy và phân biệt đèn, sạc, quạt. Điểm quạt x có các tâm quy ước 0, 0,67, 1 và ranh giới 0,335 với 0,835. Khi đặc trưng của máy sấy thay đổi theo nguồn đo, độ lệch cùng chiều giữa các lần ghi có thể làm một quạt đang chạy trông giống quạt tắt.

Trong T18, khi bộ đọc ước lượng sấy 4 không sạc hoặc sấy 5, lấy 10 hài lẻ dòng trên pha điện áp cơ bản chia u = V₁/2200. Với từng giả thuyết về nấc quạt, trừ mẫu quạt và tâm của nhóm đèn, sạc, sấy. Chuyển phần dư sang sấy 6 bằng tỷ số phức của hai mẫu sấy ở hài cơ bản. Cộng lại tâm đo sấy 6 tương ứng và đọc trên trục của sấy 6. Không cần chuyển nấc thiết bị thực. Cách quy đổi chỉ là xấp xỉ cục bộ.

Gọi ba kết quả là bₖ, ba tâm quạt là cₖ. Nội suy tuyến tính qua các cặp (cₖ + a_d bₖ, bₖ) tại x để nhận p. Độ dốc a_d lấy theo tỷ lệ biên độ sấy của nguồn, với số mũ 0,8, dấu dương ở nấc 2,6 và dấu âm ở nấc 4,5. Khi p ≤ −0,60 và trục gốc không có tín hiệu dương mạnh, lượt đo có thể bổ sung một phiếu theo hướng âm. Không đếm hai lần một lượt trên cùng phía.

Bộ nhớ xét 512 lượt gần nhất, kể cả lượt hiện tại. So khớp các hệ số phức áp bậc 2–7 đã chia u, nhân 0,5 ở bậc chẵn, lấy khoảng cách Euclid dưới 44 theo đơn vị ADC quy đổi. Không dùng vị trí trong lịch thực nghiệm. Chỉ xét các trạng thái hợp lệ ở sấy 2,4,5,6. Giữ nhánh N17 với ít nhất hai dấu âm và dưới hai dấu dương. Nếu xét thêm bằng chứng mới, yêu cầu ít nhất nửa số lượt được quy đổi ủng hộ và hai tổng mức phù hợp đều dương. Mức phù hợp so khoảng cách đến các tâm khi có và không bù. Tín hiệu trái chiều rõ ở 2 hoặc 6 chặn nhánh phụ.

Khi có căn cứ bù, T18 chỉ điều chỉnh điểm quạt. Ở 4 và 5 không sạc, trung bình mức bù cố định và mức suy ra từ p để dịch ngưỡng giữa hai nấc. Cách này không đổi ngưỡng bật ở hai nhánh đó. Mã trong relay18_online.py chứa toàn bộ ngưỡng, không cần tải mô hình ngoài. Với độ dài cửa sổ W và 12 tọa độ thực cho điện áp, chi phí xét lịch sử là O(12W) trên mỗi lượt đủ điều kiện. Riêng ba mảng trạng thái của Relay chiếm 86.528 byte khi dùng float64 và bool. Đây chưa phải tổng RAM của toàn chương trình.

T18R3 có thêm bước đếm các dấu trái chiều trong vùng lân cận từ sau lần ủng hộ gần nhất, kể cả lượt hiện tại nếu phù hợp. Nếu có ít nhất ba dấu, trở về kết quả G4C cho lượt đó. Các dấu phản bác không cần liền kề. T18R3 chưa có phiên thực độc lập mới.

## 4. Đánh giá chéo và phản chứng

| Phép chia | Số lượt | G4C sai hoặc ẩn | N17 sai hoặc ẩn | T18 đúng/tổng | Sai đã xuất | Ẩn | Đúng khi đã xuất | Buộc chọn đúng |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Giữ ngoài từng địa điểm | 8.249 | 75 | 29 | 8.221/8.249 | 27 | 1 | 8.221/8.248 | 8.221/8.249 |
| Giữ ngoài từng phiên | 8.249 | 91 | 46 | 8.204/8.249 | 44 | 1 | 8.204/8.248 | 8.204/8.249 |

Từng phần kiểm sử dụng bộ trọng số khác theo phép chia. Không coi hai dòng là điểm kiểm độc lập của đúng một bộ trọng số phát hành. A,B,C ở công ty, D,E,H tại nhà, F,G ở nơi thứ ba. G chỉ gồm các tổ hợp có sấy. Các mẫu học được lọc theo quy tắc của nguồn. Giữ nguyên tất cả 8.249 lượt khi chấm, bao gồm trường hợp ẩn. Tỷ lệ nhận dạng đúng trên tổng mới là chỉ tiêu chính. Có sự phụ thuộc giữa nhiều lượt gần nhau.

- Sau khi ấn định T18, 2.584 cách phát lại đủ H với A–G cho trung bình 4,08 lỗi, trung vị 2 và cao nhất 27. N17 trung bình 7,02 lỗi. Nhóm chỉ có quạt nấc 1, 96 lịch của 84 lượt, trung bình 2,45 lỗi so với 23 ở N17. Chỉ dùng sấy 6 thì chưa cải thiện. Các lịch có chung dữ liệu, không dùng làm số phiên mới.
- Khi học một nơi rồi thử các nơi còn lại, T18 và N17 cùng sai 1.367/16.498 lượt tính theo lượt chấm lặp. Trong 527.782 quyết định khi thay các tập nguồn học, T18 sửa được 98 và làm sai 25 quyết định của N17. Chất lượng ở một nơi học không đại diện cho năng lực khi có nhiều nơi học.
- Trên 40 phép mô phỏng điện áp, T18 có 5.160 thất bại so với 5.196 của N17. Cùng 23 phép biến đổi kênh theo cách chia bỏ nơi, T18 có 7.989 và N17 có 8.019. Bỏ phiên cho 8.281 và 8.300. Mô phỏng không chứng minh nguyên nhân biến đổi điện lưới ở nhà.
- Khi đổi giữa H và các phiên cũ ở 3.136 lịch thử, T18 không thêm lỗi do mang lịch sử so với đặt lại. Một phần là phát lại chính dữ liệu nguồn để kiểm hồi quy. Mô phỏng kênh đột ngột sai lệch hoặc trở lại trạng thái cũ có thể làm lịch sử gây hại. Ở 3.200 lịch bỏ nơi, số lượt đúng khi đặt lại mà bị làm sai khi mang lịch sử là 7.569 với T18 và 494 với T18R3. T18R3 vẫn có thể gây lỗi mới. Khi học một nơi, T18R3 sai 1.369/16.498.
- Bộ trọng số đóng gói trên A–G đạt 8.237/8.249 khi phát lại toàn kho. Phần lớn là dữ liệu đã dùng để phát triển hoặc huấn luyện. Không dùng con số này để dự báo nơi mới.

## 5. Đợt kiểm chứng tiếp theo

Giữ nguyên tệp băm và cách chọn kết quả. Tách các kịch bản đo độc lập với lịch 84 tổ hợp. Cần có đợt bắt đầu lúc quạt đang chạy cùng sấy 6, đợt máy sấy vắng mặt, đợt chỉ một chế độ ít chuyển trạng thái và đợt có nhiều thay đổi bất kỳ. Giữ nguyên dữ liệu gốc, ghi nhãn thực tế riêng, không dùng nhãn để tính dự đoán. Chốt tệp dự đoán trước khi mở đáp án. Báo riêng sai khi vừa khởi động, sai sau khi đã xuất hiện bằng chứng và lỗi kéo dài. Không dùng phần dữ liệu sau để sửa kết quả trước đó.
