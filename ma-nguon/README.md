# VOLTIS T18 · Mã nguồn kèm Phụ lục A

## Hồ sơ thực nghiệm

### [Mở hồ sơ VOLTIS T18](https://elsa9999.github.io/voltis-t18-tai-lieu/)

Xem ba video, tìm nguồn của 40 hình và 63 bảng, tra 8.249 lượt đo hoặc chọn một trong bốn hồ sơ ở Phụ lục A.

**[Tải ZIP kèm video và dữ liệu ADC](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-video-2026-12-26/VOLTIS-T18-HS01-HS04.zip)** · [Tải riêng ADC-A-H.npz](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz)

**[Tải Gerber R6 hai lớp · ZIP, 181 kB](https://elsa9999.github.io/voltis-t18-tai-lieu/ho-so/HS-02/Gerber-R6-2-lop/NILM-R6-100x100-2L-Gerber.zip)** · [Xem hai mặt bo và cách đối chiếu](../ho-so/HS-02/Gerber-R6-2-lop/) · [Hình 1.2, ảnh gốc và minh họa](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-1.2)

Đọc theo Bảng A.1, trang in 83, trang PDF 100 của bản 108 trang. Khi dùng điện thoại, có thể tìm bằng số hình, số bảng hoặc chỉ số i dưới chú thích.

| Mã | Minh chứng của nhóm | Mở nhanh |
|---|---|---|
| [HS-01](../ho-so/HS-01/) | Kết quả T18, nhật ký tủ, điện năng và tin MQTT | [Excel](../ho-so/HS-01/VOLTIS-T18-So-lieu.xlsx) · [8.249 lượt](../ho-so/HS-01/Tach-noi-do-8249.csv) |
| [HS-02](../ho-so/HS-02/) | Tủ điện, bản vẽ R6, ảnh thật và [ba video thực nghiệm](https://elsa9999.github.io/voltis-t18-tai-lieu/#video) | [Gerber hai lớp](../ho-so/HS-02/Gerber-R6-2-lop/) · [8 trang bản vẽ](../ho-so/HS-02/VOLTIS-R6-PTIT-05.pdf) · [Ảnh](../ho-so/HS-02/VOLTIS-Anh-nguyen-mau.pdf) |
| [HS-03](../ho-so/HS-03/) | Tín hiệu ADC, nhãn, hệ số T18, mã Python, C++ và MATLAB | [Cách chạy](../ho-so/HS-03/README.md) · [Bảng nhãn](../ho-so/HS-03/samples/labels.csv) |
| [HS-04](../ho-so/HS-04/) | Đối chiếu PZEM-004T, 68 lượt thử và 21 lượt có tải ổn định | [Excel](../ho-so/HS-04/VOLTIS-PZEM-1812.xlsx) · [Nhật ký](../ho-so/HS-04/Doi-chieu-1812/Nhat-ky/) |

**Cần đủ dữ liệu để chạy lại?** Tải [VOLTIS-T18-HS01-HS04.zip](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-video-2026-12-26/VOLTIS-T18-HS01-HS04.zip) từ mục Releases, giải nén rồi mở **index.html**. Tệp ADC gốc nằm trong **ho-so/HS-03/samples/** của gói này. Nếu tải bằng Code → Download ZIP của GitHub, cần tải riêng [ADC-A-H.npz](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz) và đặt vào đúng thư mục đó.

[40 hình và 63 bảng](https://elsa9999.github.io/voltis-t18-tai-lieu/#tra-cuu) · [Tra lượt i = 8.054](https://elsa9999.github.io/voltis-t18-tai-lieu/#luot-8054) · [34 tài liệu tham khảo](https://elsa9999.github.io/voltis-t18-tai-lieu/#nguon) · [Mã kiểm tra và mô tả bản phát hành](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/tag/t18-video-2026-12-26)

## Hai kênh đo của bo R6

| Hình trong báo cáo 108 trang | Tín hiệu | Xem bản vẽ |
|---|---|---|
| [3.5 · Điện áp](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.5) | ZMPT101B → TP4 → V1 | [KiCad và PDF](../ho-so/HS-02/Hai-kenh-do/3.2a-Kenh-ap-ZMPT101B/) |
| [3.6 · Dòng điện](https://elsa9999.github.io/voltis-t18-tai-lieu/#hinh-3.6) | SCT013 → mạch đệm → TP5 → V2 | [KiCad và PDF](../ho-so/HS-02/Hai-kenh-do/3.2b-Kenh-dong-SCT013/) |

## Mã triển khai trên tủ và web

- [Mã có chú thích theo tám nhóm chức năng](00-Ma-theo-chuc-nang/) tách giao diện, máy chủ, SQL, firmware, mô hình, MATLAB, phép thử và công cụ đóng gói.
- [ESP32-S3](VoltisTFT/VoltisTFT.ino) tự đo sau khi khởi động. [Bộ lọc nền](VoltisTFT/NoLoadMeter.h) xử lý số đo trước khi hiển thị, gửi qua MQTT và tính điện năng. [Bộ theo dõi máy sấy](VoltisTFT/DryerWatch.h) đếm thời gian hoạt động.
- [Web R14](web/worker.mjs) có [quy tắc nhắc](web/dryer.mjs) và [kênh Zalo](web/notify.mjs). Mốc 45 giây cho cả gió mát thuộc chế độ trình diễn. Hệ thống không đo nhiệt độ và không tự ngắt điện.
- [Bốn hàm MATLAB](matlab/) dùng để phát lại dữ liệu, tính phổ, trích đặc trưng và đối chiếu dự đoán T18. Đọc lần lượt run_t18.m, t18_predict.m, t18_spectrum.m và t18_features.m. Bộ này chạy bằng mã MATLAB, không yêu cầu mô hình Simulink.

Các thay đổi sau đợt đo ngày 18/12 giữ nguyên trọng số T18. [Kiểm tra bổ sung](../du-lieu/Kiem-tra-1912.md) được ghi riêng, không cộng thêm vào 8.249 lượt của báo cáo.

## Chạy thử trên máy tính với tín hiệu mô phỏng

Tải kho bằng **Code → Download ZIP** ở [trang chính](https://github.com/Elsa9999/voltis-t18-tai-lieu). Giải nén, mở cửa sổ lệnh trong thư mục `ma-nguon` và chạy với Python 3.12.

```sh
python -m pip install numpy==2.4.4
python kiem_tra.py
```

Chương trình [kiem_tra.py](kiem_tra.py) in ba mã SHA-256 của ba tệp tham số, sau đó tạo tín hiệu điện áp hình sin với dòng điện bằng 0. Phép thử kiểm tra việc nạp hệ số, nhận ra bản ghi lặp và khởi tạo lại lịch sử. Sau khi cài NumPy, có thể chạy ngoại tuyến. Để chạy với cả 8.249 lượt đo, chuyển sang thư mục [HS-03](../ho-so/HS-03/) trong gói phát hành.

## Tìm mã tương ứng với báo cáo

| Thành phần | Nội dung |
|---|---|
| [LOCK-T18.json](LOCK-T18.json), [weights.npz](T18/weights.npz), [transfer.npz](T18/transfer.npz) | Ba tệp để đối chiếu cấu hình T18. Tệp khóa ghi nhận cấu hình, phạm vi học hệ số và các mã băm. |
| [inference.py](T18/inference.py) | Xử lý tín hiệu và nhận dạng từng lượt đo. |
| [relay18_online.py](T18/relay18_online.py) | Hàm `Monitor.push(adc)` xử lý từng lượt theo thứ tự thu. Trường `t18` là kết quả của mô hình trong báo cáo. Dùng `fmt` để đọc mã bốn chữ số. |
| [VoltisTFT](VoltisTFT/) | Mã ESP32-S3 cho hai mạng Wi-Fi, màn hình TFT và bộ đếm Wh. Xem [PowerMeter.h](VoltisTFT/PowerMeter.h), [EnergyCounter.h](VoltisTFT/EnergyCounter.h) và [DualWiFi.h](VoltisTFT/DualWiFi.h). |
| [web](web/) | Giao diện, nhận dữ liệu qua MQTT, lưu lịch sử và ước tính điện năng. |
| [cpp](cpp/) và [matlab](matlab/) | Mã đối chiếu trên máy tính. |
| [fit_kernel.py](fit_kernel.py), [refit.py](refit.py), [replay.py](replay.py) và [decisions.py](decisions.py) | Quy trình học hệ số và phát lại dữ liệu, dùng [HS-03](../ho-so/HS-03/) để chạy với dữ liệu đo. |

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

## Phạm vi chia sẻ

Thư mục này tiện đọc mã theo chức năng. Muốn tái hiện phép thử từ tín hiệu gốc, dùng bộ [HS-03](../ho-so/HS-03/) trong [bản phát hành](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/tag/t18-video-2026-12-26). Các hệ số T18 trong hai thư mục trùng nhau. Dữ liệu đo và nhật ký đã được kiểm tra để bỏ đường dẫn cá nhân, định danh dịch vụ và thông tin đăng nhập. Cấu hình kết nối, khóa và chứng thư riêng cần được thiết lập ở nơi triển khai.
