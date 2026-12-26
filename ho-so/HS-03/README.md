# HS-03 · Tín hiệu, hệ số và cách chạy lại T18

[Tải cả bộ kèm ADC](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-video-2026-12-26/VOLTIS-T18-HS01-HS04.zip) · [Tải riêng tín hiệu](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz) · [Bảng nhãn](samples/labels.csv) · [Kết quả so sánh](../Doi-chieu-T18.csv)

**Bắt đầu từ bản ZIP hồ sơ.** Giải nén vào một thư mục mới. Nếu dùng chức năng Download ZIP của mã nguồn GitHub, cần tải thêm ADC-A-H.npz từ mục phát hành và đặt trong samples. Thư mục cần chạy các lệnh dưới đây là ho-so/HS-03. Dùng bản sao khi thử nghiệm vì vài lệnh tạo lại các bảng kết quả.

### 1. Phát lại tín hiệu

Đã kiểm tra trên Windows với Python 3.12 và thư viện trong [requirements.txt](requirements.txt). Cần có NumPy và SciPy trong môi trường Python đang dùng. Sau khi cài thư viện, các bước xử lý dữ liệu chạy tại máy. Có thể thử nhanh với đợt H trước khi chạy toàn bộ.

~~~sh
python -m pip install -r requirements.txt
python -B T18/demo.py
python -B replay.py --out lan-thu-moi --make-bin
~~~

Mở lan-thu-moi/scores.csv và pred_site.csv trong cùng thư mục kết quả. Tùy chọn --make-bin tạo thêm samples/signal.bin để C++ và MATLAB đọc. Cần khoảng 198 MB trống riêng cho tệp nhị phân. [Hướng dẫn đọc tín hiệu](samples/) mô tả thứ tự cột.

### 2. Đối chiếu phiên bản C++ và MATLAB

Với C++ cần g++ hoặc bộ công cụ C++ của Visual Studio. Bản kiểm tra chạy trên máy tính, không cần nối tủ. Trước khi chạy, giữ nguyên thứ tự bản ghi và bộ hệ số.

~~~sh
python -B cpp/export.py
python -B cpp/build.py
python -B cpp/verify.py
~~~

Nếu có MATLAB, chạy lần lượt các lệnh sau từ thư mục HS-03. Bốn hàm .m phát lại các bản ghi thực, tính phổ, rút đặc trưng và dự đoán.

~~~sh
python -B matlab/export_mat.py
matlab -batch "cd('matlab'); run_t18"
python -B matlab/compare_mat.py
~~~

**Đọc kết quả.** [check](check/) chứa các bảng chuẩn của Python cùng kết quả C++ và MATLAB. Mỗi cấu hình có 8.249 dòng. Cột t18 khớp trong 24.747 lượt đối chiếu của ba cấu hình, trong khi các giá trị trung gian có sai số làm tròn. Xem [HS-01](../HS-01/) để tính tỷ lệ đúng so với nhãn.

### 3. Tìm đúng tệp

| Thành phần | Vai trò |
|---|---|
| [LOCK-T18.json](LOCK-T18.json) và [T18](T18/) | Cấu hình đã chốt, bộ hệ số, hàm nhận dạng, dữ liệu kiểm thử. Chọn đầu ra t18 khi lập kết quả chính. |
| [Lịch thu](samples/chronology.csv), [phân nhóm](samples/folds/) | Kiểm tra thứ tự nhận dạng và các đợt tham gia học hệ số. |
| [Tính lại hệ số](refit.py), [phát lại](replay.py), [chấm điểm](decisions.py) | Phân biệt bước học trên máy tính, bước dự đoán và bước chấm. |
| [Phân tích bổ sung](study/) | Tra chi tiết việc dùng lịch sử, ví dụ [các điểm đợt H](study/points_H.csv). |
| [ESP32-S3](02-Cap-nhat-1912/01-ESP32-S3/VoltisTFT/) và [web](02-Cap-nhat-1912/02-Web-R14/) | Mã tham khảo triển khai, hiển thị, truyền dữ liệu và theo dõi từ xa. Cần cấu hình riêng để vận hành. |

Cấu hình cố định dùng hệ số từ A–G. H được xem trong quá trình chọn quy tắc lịch sử. Khi báo cáo kết quả tách theo địa điểm, dùng đúng lịch site và cột shown. Không gộp điểm của ba cách đánh giá thành ba tập đo độc lập.
