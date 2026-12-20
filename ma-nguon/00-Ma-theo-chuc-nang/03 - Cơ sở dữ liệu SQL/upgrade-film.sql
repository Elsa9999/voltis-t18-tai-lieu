-- Cơ sở dữ liệu · SQL   /   Bản 19/12   /   upgrade-film.sql
-- Bổ sung thời điểm kết thúc chế độ quay cho cơ sở dữ liệu cũ. Chạy lại trên bảng đã có cột sẽ gây lỗi trùng tên.
-- Đối chiếu tên cột, đơn vị và khóa với câu lệnh ghi ở máy chủ. Mã nâng cấp có thể chỉ dùng cho một phiên bản cơ sở dữ liệu.
-- Apply once to R10 only. Skip on new installations with dryer.sql.
-- Bổ sung trường cho dryer_config. Kiểm tra lược đồ hiện có trước khi chạy.
ALTER TABLE dryer_config ADD COLUMN film_until INTEGER NOT NULL DEFAULT 0;
