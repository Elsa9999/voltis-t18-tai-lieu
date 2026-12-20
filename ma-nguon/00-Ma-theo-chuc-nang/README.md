# Đọc mã theo chức năng

Chọn một nhóm để xem phần giải thích bằng tiếng Việt ngay trong tệp. Các bản ở đây được sắp xếp lại để đọc. Để chạy, dùng các thư mục gốc và lệnh trong README của bộ mã.

| Phần | Nên đọc trước |
|---|---|
| [01 - Frontend - Giao diện web](01%20-%20Frontend%20-%20Giao%20di%E1%BB%87n%20web/) | [panel.js](01%20-%20Frontend%20-%20Giao%20di%E1%BB%87n%20web/panel.js) |
| [02 - Backend - Máy chủ](02%20-%20Backend%20-%20M%C3%A1y%20ch%E1%BB%A7/) | [worker.mjs](02%20-%20Backend%20-%20M%C3%A1y%20ch%E1%BB%A7/worker.mjs) |
| [03 - Cơ sở dữ liệu SQL](03%20-%20C%C6%A1%20s%E1%BB%9F%20d%E1%BB%AF%20li%E1%BB%87u%20SQL/) | [dryer.sql](03%20-%20C%C6%A1%20s%E1%BB%9F%20d%E1%BB%AF%20li%E1%BB%87u%20SQL/dryer.sql) |
| [04 - Firmware - ESP32-S3 và TFT](04%20-%20Firmware%20-%20ESP32-S3%20v%C3%A0%20TFT/) | [VoltisTFT.ino](04%20-%20Firmware%20-%20ESP32-S3%20v%C3%A0%20TFT/VoltisTFT.ino) |
| [05 - Mô hình nhận dạng T18](05%20-%20M%C3%B4%20h%C3%ACnh%20nh%E1%BA%ADn%20d%E1%BA%A1ng%20T18/) | [inference.py](05%20-%20M%C3%B4%20h%C3%ACnh%20nh%E1%BA%ADn%20d%E1%BA%A1ng%20T18/inference.py) |
| [06 - MATLAB và đối chiếu](06%20-%20MATLAB%20v%C3%A0%20%C4%91%E1%BB%91i%20chi%E1%BA%BFu/) | [run_t18.m](06%20-%20MATLAB%20v%C3%A0%20%C4%91%E1%BB%91i%20chi%E1%BA%BFu/run_t18.m) |
| [07 - Kiểm thử và phân tích](07%20-%20Ki%E1%BB%83m%20th%E1%BB%AD%20v%C3%A0%20ph%C3%A2n%20t%C3%ADch/) | [dryer-check.mjs](07%20-%20Ki%E1%BB%83m%20th%E1%BB%AD%20v%C3%A0%20ph%C3%A2n%20t%C3%ADch/dryer-check.mjs) |
| [08 - Công cụ tạo gói](08%20-%20C%C3%B4ng%20c%E1%BB%A5%20t%E1%BA%A1o%20g%C3%B3i/) | [bundle.py](08%20-%20C%C3%B4ng%20c%E1%BB%A5%20t%E1%BA%A1o%20g%C3%B3i/bundle.py) |

Thử lần theo một số đo từ tủ lên web. Bắt đầu ở nhóm 04 với bộ lọc nền và bộ đếm Wh, tiếp tục ở nhóm 02 với MQTT và phần lưu dữ liệu, rồi mở nhóm 01 để xem giao diện. Phần nhắc máy sấy theo thời gian nằm trong DryerWatch.h trên bo và dryer.mjs trên máy chủ.

Bản tra cứu thay thông tin kết nối bằng giá trị minh họa. Tệp assets.mjs chỉ hướng dẫn cách đóng gói giao diện. Dùng bundle.py trong bản nguồn để tạo lại tài nguyên.
