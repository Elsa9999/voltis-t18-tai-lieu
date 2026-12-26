# VOLTIS   /   TRẠM ĐO TRÊN MÁY TÍNH   /   PYTHON   /   ĐỐI CHIẾU PZEM
#
# Vì sao cần tệp này? PZEM trả về một dãy byte. Muốn dùng làm mốc so sánh phải loại khung lỗi,
# sắp đúng thứ tự thanh ghi và chuyển về đơn vị điện.
# Đầu vào • Khung trả lời nhận từ cổng nối tiếp. do_dien.py chuyển từng gói sang đây.
# Đầu ra • Số đọc theo từng đại lượng hoặc thông tin cho biết vì sao gói tin bị loại.
# Đọc theo thứ tự • frame_status kiểm tra phần đã nhận, decode xác nhận cả gói rồi mới giao cho
# phần giải mã. CRC là hai byte kiểm tra dữ liệu khi truyền.
# Khi đối chiếu • Điện áp tính bằng V, dòng bằng A và công suất tác dụng bằng W. Nhân dòng với
# 1.000 khi cần đổi A sang mA trong Excel.
#
# Vị trí trong thử nghiệm • Kiểm tra sau khi đã nạp hệ số. Bảy trạng thái gồm một trạng thái tắt
# hết và sáu trạng thái có tải. Mỗi trạng thái có tải góp ba lượt, tổng cộng 18 lượt.

"""Wire helpers from the R2 dependencies, with no serial or workspace imports."""
# struct ghép hoặc tách số nguyên trong chuỗi byte. Ký hiệu > đọc byte cao trước, < đọc byte
# thấp trước. Phải chọn riêng cho dữ liệu đo và phần CRC.
import struct

# Mã nhận diện cách giải khung 10 thanh ghi. do_dien.py truyền đúng cấu hình này khi đọc PZEM
# trong lần đối chiếu. Tên cấu hình mô tả dữ liệu trên dây, không xác nhận phiên bản in trên
# mạch.
PROFILE_ID = "PROVISIONAL_COMPAT_10REG_UNSIGNED"

# Vì sao cần CRC-16? Một byte trên đường truyền có thể hỏng nhưng số đo vẫn trông hợp lý. Tính
# lại hai byte kiểm tra rồi so với cuối phản hồi trước khi dùng.
def crc16(data):
    # Thanh ghi kiểm tra Modbus bắt đầu ở 0xFFFF. Mỗi byte mới được ghép bằng phép XOR rồi dịch
    # đủ 8 bit với đa thức phản chiếu 0xA001.
    c=0xffff
    for b in data:
        c^=b
        for _ in range(8): c=(c>>1)^0xa001 if c&1 else c>>1
    return c

# Đưa giá trị CRC vào sau dữ liệu. <H ghi một số 16 bit không dấu theo thứ tự byte thấp trước,
# đúng quy ước CRC trên đường truyền.
def frame(data): return data+struct.pack('<H',crc16(data))

# Dùng khi thiết bị trả về 10 thanh ghi theo hàm đọc 04. Hàm decode đã xác nhận địa chỉ, độ dài
# và CRC rồi mới đi đến đây.
def decode_compat(packet, address, profile):
    # Caller has already verified CRC, address, function and byte count.
    # Bỏ 3 byte đầu gồm địa chỉ, mã hàm và số byte, cùng 2 byte CRC cuối. Phần còn lại có 20
    # byte, tương ứng 10 số nguyên 16 bit không dấu.
    r = struct.unpack(">10H", packet[3:-2])
    # Dòng có bước 0,001 A, công suất có bước 0,1 W. Ví dụ hai thanh ghi dòng 190 và 0 cho kết
    # quả 0,190 A. Năng lượng đã tính theo Wh.
    data = dict(U_V=r[0]/10, I_A=(r[1]+65536*r[2])/1000,
                P_W=(r[3]+65536*r[4])/10, energy_Wh=r[5]+65536*r[6],
                # Tần số dùng bước 0,1 Hz. PF là hệ số công suất có bước 0,01. Cờ alarm là một
                # trường do mô-đun trả về, tách biệt với nhắc thời gian sấy của VOLTIS.
                frequency_Hz=r[7]/10, PF=r[8]/100, alarm=r[9],
                Q_Hilbert_var=None, protocol_profile=profile)
    # Giới hạn rộng để nhận ra trường hợp đọc lệch byte hoặc chọn nhầm cấu trúc. Qua bước này
    # chỉ cho biết số đọc có thể diễn giải được.
    if not (0 <= data["PF"] <= 1 and 0 <= data["U_V"] <= 300
            and 0 <= data["I_A"] <= 100 and 0 <= data["frequency_Hz"] <= 70):
        raise ValueError("range/protocol mismatch")
    return data

# Cấu hình thử cho khung khác. Chữ UNVERIFIED chỉ rằng bố cục này chưa được xác nhận. Không dùng
# nhánh thử để suy ra PZEM của nhóm là bản nào.
V4_PROFILE = "UNVERIFIED_V4_FC03_0100_11REG_SIGNED24"

# Mỗi bộ ba lần lượt là mã hàm Modbus, số byte dữ liệu và chiều dài toàn khung. Ví dụ 3 byte đầu
# + 20 dữ liệu + 2 kiểm tra = 25 byte.
PROFILES = {PROFILE_ID: (4, 20, 25), V4_PROFILE: (3, 22, 27)}

# Các nhãn dùng ghi điều kiện cần kiểm tra khi lập hồ sơ. Danh sách chuỗi này tự nó không xác
# minh tình trạng phần cứng.
CHECKS = (
    "exact_revision_and_ct", "ac_ct_terminal_mapping", "single_conductor_ct",
    "uart_pinout_and_logic_voltage", "electrical_enclosure_and_protection",
    "ac_to_uart_usb_isolation", "no_exposed_live_terminals",
    "qualified_review_and_supervision", "protocol_and_address_evidence",
)

# Phân loại nguyên nhân trước khi giải mã. Tách trường hợp hết thời gian, thiếu byte, CRC sai và
# phản hồi nhầm thiết bị để biết cần kiểm tra đâu.
def frame_status(packet, address, profile):
    # Gói trống là không nhận được phản hồi. Năm byte là độ dài tối thiểu của một khung báo
    # ngoại lệ có CRC.
    if not packet:
        return "TIMEOUT"
    if len(packet) < 5:
        return "SHORT_FRAME"
    if len(packet) > 260:
        return "BAD_LENGTH"
    # Tính CRC trên mọi byte trừ chính hai byte cuối. Nếu không khớp, bỏ gói này trước khi đọc
    # bất kỳ đại lượng điện nào.
    if crc16(packet[:-2]) != int.from_bytes(packet[-2:], "little"):
        return "CRC_ERROR"
    # Mỗi thiết bị được hỏi theo địa chỉ. Trả đúng dữ liệu nhưng sai địa chỉ vẫn không thể gán
    # cho phép đo đang chờ.
    if packet[0] != address:
        return "BAD_ADDRESS"
    function, count, size = PROFILES[profile]
    # Khi thiết bị trả ngoại lệ, bit cao của mã hàm được bật. Ví dụ 0x04 thành 0x84. Không lấy
    # mã ngoại lệ làm điện áp.
    if packet[1] == (function | 0x80):
        return "MODBUS_EXCEPTION" if len(packet) == 5 else "BAD_LENGTH"
    if packet[1] != function:
        return "BAD_FUNCTION"
    # Kiểm cả tổng chiều dài và trường đếm byte. Hai điều kiện này giúp tránh coi khung chắp từ
    # hai lần nhận là một phản hồi hoàn chỉnh.
    return "VALID" if len(packet) == size and packet[2] == count else "BAD_LENGTH"

# Điểm vào chung để chuyển gói nhị phân thành từ điển có tên và đơn vị. Khung hỏng trả ngoại lệ
# cho chương trình ghi lỗi thay vì âm thầm ghi 0.
def decode(packet, address, profile):
    status = frame_status(packet, address, profile)
    if status != "VALID":
        raise ValueError(status)
    # Hồ sơ 10 thanh ghi đi qua decode_compat. Phần bên dưới chỉ dùng cho nhánh thử có bố cục 22
    # byte.
    if profile == PROFILE_ID:
        return decode_compat(packet, address, profile)
    data = packet[3:-2]
    values = {
        # Nhánh thử chia theo hệ số riêng cho từng trường. Chỉ số của lát cắt Python tính cả đầu
        # và bỏ vị trí cuối.
        "U_V": int.from_bytes(data[0:2], "big") / 100,
        "I_A": int.from_bytes(data[2:4], "big") / 100,
        "frequency_Hz": int.from_bytes(data[4:6], "big") / 100,
        # signed=True nhận cả giá trị âm. Công suất tác dụng ở nhánh này dùng ba byte, còn công
        # suất biểu kiến S lưu riêng theo VA.
        "PF": int.from_bytes(data[6:7], "big", signed=True) / 100,
        "P_W": int.from_bytes(data[7:10], "big", signed=True) / 100,
        "S_VA": int.from_bytes(data[10:13], "big") / 100,
        # Hai bộ đếm Wh ở hai chiều được giữ riêng. Byte dự phòng lưu dạng hệ 16 để có thể so
        # với khung ban đầu.
        "energy_Wh": int.from_bytes(data[13:17], "big"),
        "export_energy_Wh": int.from_bytes(data[17:21], "big"),
        "reserved_hex": data[21:].hex(),
    }
    # Chặn giá trị vô lý trước khi trả kết quả cho bên gọi. Điều kiện kiểm tra được áp dụng sau
    # bước đổi đơn vị.
    if not (0 <= values["U_V"] <= 300 and 0 <= values["I_A"] <= 100
            and abs(values["PF"]) <= 1 and 0 <= values["frequency_Hz"] <= 70):
        raise ValueError("V4 values outside broad diagnostic bounds")
    return values

# Tạo phản hồi giả cho kiểm thử ngoại tuyến. n = 0 kiểm tra đúng trường hợp dòng và công suất
# bằng 0, tránh nhầm số 0 với mất kết nối.
def mock_packet(n, profile=V4_PROFILE):
    """Synthetic vector only, including a real zero-current representation."""
    # Tự tạo các byte của nhánh thử, sau đó đóng gói qua cùng hàm frame như khi kiểm tra dữ liệu
    # thực.
    if profile == V4_PROFILE:
        i = 0 if n == 0 else 19 + n % 3
        p = 0 if n == 0 else 3610 + n % 5
        data = (23050).to_bytes(2, "big") + i.to_bytes(2, "big") + (5001).to_bytes(2, "big")
        data += bytes([0 if n == 0 else 80]) + p.to_bytes(3, "big") + (i*230).to_bytes(3, "big")
        data += (123).to_bytes(4, "big") + bytes(5)
    else:
        import struct
        # Ở cấu trúc 10 thanh ghi, 2305 cho 230,5 V. Khi n khác 0, 190 cho 0,190 A và 361 cho
        # 36,1 W.
        data = struct.pack(">10H", 2305, 0 if n == 0 else 190, 0,
                           0 if n == 0 else 361, 0, 123, 0, 500, 80, 0)
    # Thêm địa chỉ 1, mã hàm và độ dài vào trước dữ liệu, rồi tính CRC cho toàn bộ phần vừa
    # ghép.
    return frame(bytes([1, PROFILES[profile][0], len(data)]) + data)

# Cổng nối tiếp có thể trả về nửa dòng hoặc nhiều dòng cùng lúc. Lớp Lines giữ phần dở giữa các
# lần gọi feed.
class Lines:
    # Giới hạn mặc định 4.096 byte chặn bộ đệm tăng mãi nếu thiếu ký tự kết thúc dòng. dropping
    # ghi nhớ trạng thái bỏ qua dòng quá dài.
    def __init__(self, limit=4096):
        self.limit = limit
        self.pending = bytearray()
        self.dropping = False

    # feed là hàm sinh. Mỗi yield trả một dòng hoàn chỉnh cho vòng lặp bên đọc mà vẫn giữ bộ đệm
    # cho đợt dữ liệu sau.
    def feed(self, data):
        for byte in data:
            # Byte 10 là ký tự xuống dòng LF. Khi đầu vào dùng cặp CR LF, loại thêm CR ở cuối
            # rồi chuẩn bị nhận dòng tiếp.
            if byte == 10:
                if not self.dropping:
                    yield bytes(self.pending).rstrip(b"\r")
                self.pending.clear()
                self.dropping = False
            elif not self.dropping:
                # Khi vượt giới hạn, báo một lần bằng None và bỏ phần đuôi đến LF. Nhờ vậy phần
                # đuôi không biến thành một dòng hợp lệ giả.
                if len(self.pending) >= self.limit:
                    yield None
                    self.pending.clear()
                    self.dropping = True
                else:
                    self.pending.append(byte)
