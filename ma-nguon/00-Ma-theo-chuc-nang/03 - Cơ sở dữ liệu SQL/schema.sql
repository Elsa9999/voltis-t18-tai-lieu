-- Cơ sở dữ liệu · SQL   /   Bản 19/12   /   schema.sql
-- Định nghĩa cấu trúc tài khoản và dữ liệu đăng nhập. Ràng buộc trong cơ sở dữ liệu bảo vệ tính nhất quán cả khi nhiều yêu cầu đến đồng thời.
-- Đối chiếu tên cột, đơn vị và khóa với câu lệnh ghi ở máy chủ. Mã nâng cấp có thể chỉ dùng cho một phiên bản cơ sở dữ liệu.
-- Lưu vai trò và trạng thái tài khoản. Kiểm tra quyền bằng dữ liệu ở đây kể cả khi biểu mẫu đã ẩn thao tác.
CREATE TABLE IF NOT EXISTS accounts (
 user TEXT PRIMARY KEY, role TEXT NOT NULL CHECK(role IN ('admin','viewer','collector')),
 pass TEXT, enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)), rev INTEGER NOT NULL DEFAULT 1,
 CHECK ((user='demoadmin' AND role='admin' AND enabled=1) OR (user<>'demoadmin' AND role<>'admin')),
 CHECK (pass IS NOT NULL OR user IN ('demoadmin','demoviewer'))
);
-- Khai báo bảng tickets. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE TABLE IF NOT EXISTS tickets (id TEXT PRIMARY KEY, user TEXT NOT NULL REFERENCES accounts(user), rev INTEGER NOT NULL, expires INTEGER NOT NULL);
-- Tạo chỉ mục expires_at. Kiểm tra lược đồ hiện có trước khi chạy.
CREATE INDEX IF NOT EXISTS expires_at ON tickets(expires);
INSERT OR IGNORE INTO accounts(user,role) VALUES ('demoadmin','admin'),('demoviewer','viewer');
