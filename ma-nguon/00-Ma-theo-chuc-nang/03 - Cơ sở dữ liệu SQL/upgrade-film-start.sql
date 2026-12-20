-- Cơ sở dữ liệu · SQL   /   Bản 19/12   /   upgrade-film-start.sql
-- Lưu thời điểm bắt đầu để loại gói cũ tới trễ trước khi bật thử. Kiểm tra cấu trúc hiện có trước khi áp dụng.
-- Đối chiếu tên cột, đơn vị và khóa với câu lệnh ghi ở máy chủ. Mã nâng cấp có thể chỉ dùng cho một phiên bản cơ sở dữ liệu.
ALTER TABLE dryer_config ADD COLUMN film_from INTEGER NOT NULL DEFAULT 0;
