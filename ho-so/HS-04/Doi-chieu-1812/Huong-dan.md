# Kiểm tra phép đối chiếu ngày 18/12/2026

Giữ HS-03 bên cạnh HS-04 khi giải nén. Hai chương trình dùng Python, NumPy và các tệp trong gói. Chạy trong thư mục chứa hướng dẫn này trên bản sao riêng của hồ sơ.

~~~sh
python -B doi_chieu_ho_so.py
python -B kiem_tra.py
~~~

**doi_chieu_ho_so.py** kiểm tra cấu hình, dấu kiểm tra bản ghi, thứ tự phiên, thời điểm đọc và nhóm lượt có tải. Đường dẫn nguồn trên máy đo đã được rút gọn trong bản chia sẻ.

**kiem_tra.py** đọc lại các khung, tính hệ số và ghi lại ket-qua.json. Đọc phần stats, nhóm CD, để kiểm tra kết quả sau khi nạp hệ số. Các tập tin trong Ma-nguon lưu các phần liên quan đến phép thử. Không cần kết nối thiết bị để chạy hai lệnh này.
