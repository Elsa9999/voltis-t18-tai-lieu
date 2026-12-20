-- Cơ sở dữ liệu · SQL   /   Bản 19/12   /   extension.sql
-- Bổ sung bảng cho điện năng, sự kiện và cấu hình. Mốc thời gian và số đếm phải dùng cùng đơn vị với archive.mjs.
-- Đối chiếu tên cột, đơn vị và khóa với câu lệnh ghi ở máy chủ. Mã nâng cấp có thể chỉ dùng cho một phiên bản cơ sở dữ liệu.
-- VOLTIS for one station. Additive migration. Measurements use UTC ms.
-- Mỗi giờ có thể có nhiều lần khởi động. Phải giữ mã phiên để tránh lấy mốc cuối của phiên mới trừ mốc đầu phiên cũ.
-- Khai báo bảng meter_hours. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS meter_hours (
 hour INTEGER NOT NULL, boot TEXT NOT NULL,
 t0 INTEGER NOT NULL, t1 INTEGER NOT NULL,
 e0 REAL NOT NULL, e1 REAL NOT NULL,
 c0 INTEGER NOT NULL, c1 INTEGER NOT NULL,
 g0 INTEGER NOT NULL, g1 INTEGER NOT NULL,
 n0 INTEGER NOT NULL, n1 INTEGER NOT NULL,
 PRIMARY KEY(hour,boot)
) WITHOUT ROWID;
-- Khai báo bảng monitor_config. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS monitor_config (
 id INTEGER PRIMARY KEY CHECK(id=1),
 vmax REAL, imax REAL, price REAL, rev INTEGER NOT NULL DEFAULT 1
);
INSERT OR IGNORE INTO monitor_config(id) VALUES(1);
-- Lưu các thay đổi trạng thái để xem lại sau khi đóng trình duyệt. Số dòng ở đây không phải số lượt đo.
-- Khai báo bảng station_events. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS station_events (
 id INTEGER PRIMARY KEY, kind TEXT NOT NULL, code TEXT NOT NULL, t INTEGER NOT NULL, value REAL, bound REAL,
 rev INTEGER NOT NULL
);
-- Tạo chỉ mục event_last. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE INDEX IF NOT EXISTS event_last ON station_events(kind,t DESC);
-- Tạo chỉ mục event_time. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE INDEX IF NOT EXISTS event_time ON station_events(t DESC);

-- Khai báo bảng meter_collector. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS meter_collector (
 id INTEGER PRIMARY KEY CHECK(id=1), tick INTEGER NOT NULL, last_sample INTEGER,
 outcome TEXT NOT NULL, samples INTEGER NOT NULL DEFAULT 0
);
