# VOLTIS T18 · Mã nguồn kèm Phụ lục A

[Tra cứu HS-03](https://elsa9999.github.io/voltis-t18-tai-lieu/#hs-03) · [Bảng A.1](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-a.1) · [Kết quả thực nghiệm](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-5.10)

## Hai kênh đo của bo R6

| Hình | Đường tín hiệu | Trang in | Trang PDF |
|---|---|---:|---:|
| [3.2a · Kênh điện áp](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.2a) | [ZMPT101B → TP4 → V1](../du-lieu/R6-ZMPT101B.png) | 14 | 28 |
| [3.2b · Kênh dòng điện](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.2b) | [SCT013 → mạch đệm → TP5 → V2](../du-lieu/R6-SCT013.png) | 15 | 29 |

[Hai sơ đồ và điểm đo trên khổ A3](../du-lieu/VOLTIS-R6-Hinh-3-2.pdf) · [Bảng 3.1 về cấu hình thu mẫu](https://elsa9999.github.io/voltis-t18-tai-lieu/#bang-3.1)

## Cập nhật ngày 20/12/2026

- [Mã có chú thích theo tám nhóm chức năng](00-Ma-theo-chuc-nang/) tách giao diện, máy chủ, SQL, firmware, mô hình, MATLAB, phép thử và công cụ đóng gói.
- [ESP32-S3](VoltisTFT/VoltisTFT.ino) tự đo sau khi khởi động. [Bộ lọc nền](VoltisTFT/NoLoadMeter.h) xử lý số đo trước khi hiển thị, gửi qua MQTT và tính điện năng. [Bộ theo dõi máy sấy](VoltisTFT/DryerWatch.h) đếm thời gian hoạt động.
- [Web R14](web/worker.mjs) có [quy tắc nhắc](web/dryer.mjs) và [kênh Zalo](web/notify.mjs). Mốc 45 giây cho cả gió mát thuộc chế độ trình diễn. Hệ thống không đo nhiệt độ và không tự ngắt điện.
- [Bốn hàm MATLAB](matlab/) dùng để phát lại dữ liệu, tính phổ, trích đặc trưng và đối chiếu dự đoán T18. Đọc lần lượt run_t18.m, t18_predict.m, t18_spectrum.m và t18_features.m. Bộ này chạy bằng mã MATLAB, không yêu cầu mô hình Simulink.

Các thay đổi sau đợt đo ngày 18/12 giữ nguyên trọng số T18. [Kiểm tra bổ sung](../du-lieu/Kiem-tra-1912.md) được ghi riêng, không cộng thêm vào 8.249 lượt của báo cáo.

## Chạy thử trên máy tính

Tải kho bằng **Code → Download ZIP** ở [trang chính](https://github.com/Elsa9999/voltis-t18-tai-lieu). Giải nén, mở cửa sổ lệnh trong thư mục `ma-nguon` và chạy với Python 3.12.

```sh
python -m pip install numpy==2.4.4
python kiem_tra.py
```

Chương trình [kiem_tra.py](kiem_tra.py) in ba mã SHA-256 theo thứ tự ở mục A.2, sau đó tạo tín hiệu điện áp hình sin với dòng điện bằng 0. Phép thử kiểm tra việc nạp hệ số, nhận ra bản ghi lặp và khởi tạo lại lịch sử. Sau khi cài NumPy, có thể chạy ngoại tuyến. Muốn đánh giá độ chính xác cần có các lượt đo thật và nhãn độc lập.

## Tìm mã tương ứng với báo cáo

| Thành phần | Nội dung |
|---|---|
| [LOCK-T18.json](LOCK-T18.json), [weights.npz](T18/weights.npz), [transfer.npz](T18/transfer.npz) | Ba tệp đối chiếu ở mục A.2. Tệp khóa ghi nhận cấu hình, phạm vi học hệ số và các mã băm. |
| [inference.py](T18/inference.py) | Xử lý tín hiệu và nhận dạng từng lượt đo. |
| [relay18_online.py](T18/relay18_online.py) | Hàm `Monitor.push(adc)` xử lý từng lượt theo thứ tự thu. Trường `t18` là kết quả của mô hình trong báo cáo. Dùng `fmt` để đọc mã bốn chữ số. |
| [VoltisTFT](VoltisTFT/) | Mã ESP32-S3 cho hai mạng Wi-Fi, màn hình TFT và bộ đếm Wh. Xem [PowerMeter.h](VoltisTFT/PowerMeter.h), [EnergyCounter.h](VoltisTFT/EnergyCounter.h) và [DualWiFi.h](VoltisTFT/DualWiFi.h). |
| [web](web/) | Giao diện, nhận dữ liệu qua MQTT, lưu lịch sử và ước tính điện năng. |
| [cpp](cpp/) và [matlab](matlab/) | Mã đối chiếu trên máy tính. |
| [fit_kernel.py](fit_kernel.py), [refit.py](refit.py), [replay.py](replay.py) và [decisions.py](decisions.py) | Quy trình học hệ số và phát lại dữ liệu, cần thêm hồ sơ HS-01. |

Một lượt gồm 4.000 hàng ở 2 kHz. Ba cột số nguyên 16 bit có dấu lần lượt là độ lệch thời gian lấy mẫu tính bằng µs, mã ADC điện áp và mã ADC dòng điện. Khởi tạo một `Monitor` cho mỗi phiên. Khởi tạo lại ở đầu phiên vì kết quả T18 phụ thuộc lịch sử. Mã bốn chữ số biểu thị quạt, đèn, sạc và máy sấy theo đúng thứ tự đó.

## Kiểm tra phần web

Trong thư mục `web`, dùng Python và Node.js 22 để đóng gói tài nguyên và chạy các phép thử ngoại tuyến.

```sh
python bundle.py
node --no-warnings collect-check.mjs
node --no-warnings history-check.mjs
node --no-warnings projection-check.mjs
node --no-warnings tariff-check.mjs
node --no-warnings roles-check.mjs
node --no-warnings gate-check.mjs
node --no-warnings dryer-check.mjs
node --no-warnings film-check.mjs
node --no-warnings film-day-check.mjs
node --no-warnings quota-check.mjs
```

## Phạm vi của bản công khai

Các hệ số và mã suy luận Python được giữ nguyên. Kho này không chứa các lượt ADC gốc, nhãn theo phiên hoặc bộ dữ liệu chia tập dùng trong phép thử đầy đủ. Mã huấn luyện, đối chiếu C++ và MATLAB cần các tệp đo cùng lịch phát lại trong hồ sơ riêng.

Các tên đăng nhập được thay bằng tên minh họa. Thư viện gồm 33 hình và hai sơ đồ nguyên lý ở Phụ lục F. Các ảnh bàn thử 5.1 và 5.2 được trích từ phần hình của báo cáo, có chú thích của nhóm. Bản công khai không kèm thông tin xác thực, máy chủ đang dùng, cấu hình Wi-Fi hay khóa ký. Tệp `OtaTrust.h` sử dụng tên miền giả và để trống dữ liệu xác thực cập nhật từ xa. Đây là bản để đọc và kiểm tra ngoại tuyến. Muốn triển khai cần cấu hình thiết bị, dịch vụ, chứng thư và khóa riêng của nơi sử dụng.
