-- Cơ sở dữ liệu · SQL   /   Bản 19/12   /   dryer.sql
-- Lưu cấu hình, trạng thái máy sấy và thông tin gửi. Dữ liệu bền vững cần thiết vì lần gọi Worker tiếp theo có thể chạy ở tiến trình khác.
-- Đối chiếu tên cột, đơn vị và khóa với câu lệnh ghi ở máy chủ. Mã nâng cấp có thể chỉ dùng cho một phiên bản cơ sở dữ liệu.
-- R9 additive tables. Never mix a demonstration with live measurements.
-- Cấu hình lời nhắc được tách khỏi trạng thái đang chạy để thay đổi ngưỡng không xóa lịch sử.
-- Khai báo bảng dryer_config. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS dryer_config(
 id INTEGER PRIMARY KEY CHECK(id=1),
 rev INTEGER NOT NULL DEFAULT 1,
 first_min INTEGER NOT NULL DEFAULT 5 CHECK(first_min BETWEEN 1 AND 9),
 destination TEXT,
 film_from INTEGER NOT NULL DEFAULT 0,
 film_until INTEGER NOT NULL DEFAULT 0,
 last_test INTEGER NOT NULL DEFAULT 0
);
INSERT OR IGNORE INTO dryer_config(id) VALUES(1);
-- Giữ trạng thái hiện tại qua các lần gọi máy chủ. Số phiên bản giúp phát hiện cập nhật đồng thời.
-- Khai báo bảng dryer_state. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS dryer_state(
 id INTEGER PRIMARY KEY CHECK(id=1), rev INTEGER NOT NULL DEFAULT 0,
 snapshot TEXT NOT NULL DEFAULT '{}'
);
INSERT OR IGNORE INTO dryer_state(id) VALUES(1);
-- Mã tham chiếu dùng ngăn gửi lại cùng một lời nhắc và theo dõi kết quả gửi.
-- Khai báo bảng dryer_sends. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS dryer_sends(
 ref TEXT PRIMARY KEY, at INTEGER NOT NULL, state TEXT NOT NULL, test INTEGER NOT NULL
);
-- Tạo chỉ mục dryer_recent. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE INDEX IF NOT EXISTS dryer_recent ON dryer_sends(at DESC);

-- Thông tin ghép người nhận chỉ hợp lệ trong một khoảng thời gian. Cần kiểm tra mốc hết hạn trước khi liên kết.
-- Khai báo bảng dryer_pair. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS dryer_pair(id INTEGER PRIMARY KEY CHECK(id=1),digest TEXT,expires INTEGER,rev INTEGER,last_seen INTEGER,reason TEXT);
INSERT OR IGNORE INTO dryer_pair(id) VALUES(1);