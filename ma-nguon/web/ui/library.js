const figures={
 board:['3.6','Bo R6 đã lắp mô-đun','Phần cứng','Ảnh nguyên mẫu · tr. 19','ESP32-S3 AD7606'],
 cabinet:['3.5','Bên trong tủ điện','Phần cứng','Ảnh gốc HA-05 · tr. 18','Cầu đấu TA1 RCBO nguồn'],
 block:['3.1','Sơ đồ khối VOLTIS','Sơ đồ','Kiến trúc hệ thống · tr. 13','T18 USB MQTT'],
 tft:['3.7','Màn hình TFT trên tủ','Phần cứng','Ảnh nguyên mẫu · tr. 19','1010'],
 pcb:['3.6','Mô hình PCB R6','Phần cứng','KiCad · tr. 19','mạch 3D'],
 cabplan:['3.5','Bản vẽ bố trí và ảnh tủ','Sơ đồ','Tấm gá · tr. 18','X1 PS1'],
 wiring:['3.4','Sơ đồ mạch động lực','Sơ đồ','Bản vẽ R6-04 · tr. 17','TA1 RCBO HL1 nguồn'],
 spi:['3.3','Giao tiếp SPI và chân GPIO','Sơ đồ','ESP32-S3 · tr. 16','AD7606 TFT'],
 bench:['HS-02','Tủ đo VOLTIS','Thí nghiệm','Ảnh tủ thay cho ảnh bàn thử trong bản công khai','tủ đo'],
 setup:['HS-02','Tủ đo VOLTIS','Thí nghiệm','Ảnh tủ thay cho ảnh bàn thử trong bản công khai','tủ đo'],
 wave:['2.1','Dạng sóng dòng của quạt và đèn','Thí nghiệm','Tải hoạt động riêng · tr. 9','ADC'],
 harmonic:['2.2','Phổ hài dòng của hai tải','Thí nghiệm','Quạt nấc 2 và đèn · tr. 9','LED'],
 measure:['3.8','Lưu đồ thu mẫu trên ESP32-S3','Thuật toán','Bản ghi đầu vào · tr. 23','ADC'],
 flow:['4.1','Hai bước nhận dạng T18','Thuật toán','Tín hiệu tổng · tr. 30','G4C'],
 spectrum:['4.2','Kiểm tra tín hiệu và tính phổ','Thuật toán','Đặc trưng đầu vào · tr. 34','pha'],
 training:['4.3','Huấn luyện và đánh giá','Thuật toán','Tách dữ liệu · tr. 37','TinyML'],
 history:['4.5','Hiệu chỉnh theo lịch sử đo','Thuật toán','Quyết định mã tải · tr. 44','quạt FLTD'],
 compare:['3.13','Sơ đồ đối chiếu với PZEM','Sơ đồ','Hai đường truyền USB · tr. 28','SCT CH340G'],
 pzem:['G.2','Bố trí thực nghiệm PZEM','Thí nghiệm','Ảnh ngày 18/12 · tr. 87','điện áp dòng điện'],
 delta:['5.9','Chênh lệch với PZEM','Thí nghiệm','Bảy trạng thái tải · tr. 68','hiệu chỉnh sai số']
}
const components={
 'so-do':['Sơ đồ khối','block',[
 [1.5,5,24.7,27,'Nguồn và điểm đo','X1 · Sau RCBO','Cầu đấu X1 phân phối điện cho tủ và ổ cắm bốn tải. Kẹp dòng chỉ đo nhánh đi tới ổ cắm.','wiring'],
 [31.3,2.2,30.7,14.9,'Điện áp','ZMPT101B · Kênh V1','Mô-đun lấy điện áp tại X1. T18 sử dụng pha điện áp làm mốc để so sánh các thành phần dòng.','cabinet'],
 [31.3,21.4,30.7,14.9,'Dòng điện','SCT013 · Kênh V2','Biến dòng bao quanh dây pha cấp cho bốn tải, nên dòng nuôi bo và đèn báo nằm ngoài phép đo.','cabplan'],
 [67.5,4.6,30.6,28.9,'Thu tín hiệu','R6 · AD7606','Mạch điều hòa tín hiệu đưa hai kênh vào AD7606. Hai kênh được lấy mẫu đồng thời ở 2.000 mẫu mỗi giây trên mỗi kênh.','board'],
 [1.9,46.2,96.2,11.9,'Xử lý tại tủ','ESP32-S3 · 4.000 cặp mẫu','Trong một lượt đo, vi điều khiển đọc 4.000 cặp điện áp và dòng điện qua SPI. Thời gian lấy mẫu danh định là 2 giây.','spi'],
 [1.9,63.5,47.7,15.5,'Đo điện','2.000 cặp cuối','VOLTIS tính điện áp và dòng hiệu dụng, công suất tác dụng, công suất biểu kiến và hệ số công suất cho cả nhánh.','measure'],
 [50.3,63.5,47.7,15.5,'Nhận dạng','T18 · Mã FLTD','Thuật toán dùng cả 4.000 cặp mẫu để nhận dạng. Lịch sử dạng sóng điện áp giúp hiệu chỉnh khi phân biệt các nấc quạt.','flow'],
 [1.9,87.4,30.1,10.9,'Hiển thị','TFT · 320 × 240','Màn hình cảm ứng hiển thị kết quả tại tủ ngay cả khi không có kết nối Internet.','tft'],
 [34.9,87.4,30.1,10.9,'Thu qua USB','Máy tính · Bản ghi ADC','Trạm Python nhận bản ghi thô từ tủ để lưu, đối chiếu và chuẩn bị dữ liệu huấn luyện.','setup'],
 [67.9,87.4,30.1,10.9,'Giám sát từ xa','Wi-Fi · MQTT','ESP32-S3 gửi số đo và trạng thái tải. Máy chủ xác thực bản tin rồi chuyển dữ liệu tới trình duyệt qua WebSocket.','tft']
 ]],
 'tu':['Trong tủ','cabinet',[
 [43,51,'Bo xử lý R6','Thu nhận và tính toán','Bo R6 đặt ở nửa trên tấm gá. Cáp dẹt nhiều màu nối bo với màn hình ở nắp tủ qua J302.','board'],
 [23,51,'Nguồn PS1','AC/DC · 5 V','Bộ nguồn nhận điện tại X1 và cấp 5 V cho bo qua J201. Phần này nằm ngoài nhánh đo dòng.','wiring'],
 [32,65,'Biến dòng TA1','SCT013 · 20 A / 1 V','Kẹp xanh đo dòng tổng của ổ cắm bốn tải. Dòng cấp cho các phần tử trong tủ không đi qua kẹp.','wiring'],
 [32,76,'Cảm biến áp TV1','ZMPT101B','Tín hiệu điện áp tại X1 đi qua mô-đun cảm biến và tới đầu nối J5 của bo R6.','cabplan'],
 [48,72,'Cầu đấu X1','Phân phối nguồn','X1 là hai điểm điện L và N sau RCBO. Bộ nguồn, đèn báo và nhánh đo áp đều lấy điện tại đây.','wiring'],
 [57,74,'Cầu chì FU1','Nhánh đo áp','FU1 thuộc đường cấp điện cho mô-đun TV1. Vị trí trên ray DIN nằm cạnh RCBO.','wiring'],
 [66,75,'RCBO QF1','Đầu vào tủ','Thiết bị bảo vệ quá dòng và dòng dư nằm trước cầu đấu X1. Cảnh báo phần mềm độc lập với chức năng bảo vệ của QF1.','wiring'],
 [33,15,'Màn hình TFT','Điều khiển tại chỗ','Mặt sau màn hình gắn trên nắp tủ. Màn hình nhận dữ liệu từ ESP32-S3 qua bus SPI riêng.','tft'],
 [70,19,'Đèn báo HL1','Báo nguồn sau RCBO','Đèn xanh nối giữa L và N tại X1, song song với nguồn PS1. Đèn sáng chưa xác nhận đầu ra 5 V của bộ nguồn.','wiring']
 ]],
 'bo':['Bo R6','board',[
 [30,19,'Vi điều khiển','ESP32-S3 · J1','Nhận dữ liệu từ AD7606, tính các đại lượng điện và chạy mô hình T18. Kết quả được chuyển tới màn hình và dịch vụ giám sát.','spi'],
 [70,56,'Bộ chuyển đổi','AD7606 · J2 và J3','Bộ chuyển đổi 16 bit lấy mẫu đồng thời các kênh. Hệ thống dùng V1 cho điện áp và V2 cho dòng điện.','measure'],
 [92,25,'Màn hình và cảm ứng','J302 · SPI','Đầu nối dọc ở cạnh phải đưa tín hiệu tới ST7789 và bộ điều khiển cảm ứng XPT2046.','spi'],
 [16,90,'Cấp nguồn','J201 · 5 V DC','Đầu nối nhận nguồn 5 V từ PS1. Phần nguồn của tủ tách khỏi nhánh bốn phụ tải.','wiring'],
 [44,91,'Tín hiệu dòng','J203 · SCT013','Tín hiệu từ biến dòng được điều hòa trước khi chuyển sang kênh V2 của AD7606.','block'],
 [81,88,'Tín hiệu áp','J5 · ZMPT101B','Đầu nối với mô-đun đo áp. Tín hiệu điện áp được lấy đồng thời với tín hiệu dòng.','block']
 ]],
 'tft':['Màn hình TFT','tft',[
 [46,23,'Mã phụ tải','1010 · Ví dụ trên ảnh','Quạt ở nấc 1 và sạc laptop hoạt động. Đèn LED và máy sấy tắt. Bốn vị trí lần lượt là F, L, T và D.','bench'],
 [66,42,'Số đo toàn nhánh','78 W · 233,8 V','Ảnh chụp trước đợt hiệu chỉnh ngày 18/12. Công suất 78 W là của cả nhánh ở thời điểm chụp, không phải số đo hiện tại.','compare'],
 [32,51,'Bốn thiết bị','Trạng thái tại tủ','Giao diện hiển thị kết quả nhận dạng cho từng tải. Chỉ số công suất riêng từng thiết bị chưa được kiểm chứng.','bench'],
 [46,73,'Chế độ đo','Đo một lượt hoặc tự đo','Bạn có thể yêu cầu một lượt đo hoặc để tủ lặp lại phép đo. Đăng nhập chỉ áp dụng khi truy cập trang giám sát từ xa.','measure']
 ]]
}
const phases=[
 ['thu','Thu tín hiệu','measure','4.000 cặp mẫu trong 2 giây','AD7606 đọc đồng thời điện áp và dòng điện. Sau 32 khung khởi động, mỗi bản ghi có 4.000 cặp mẫu cách nhau 500 µs.','Nhánh đo điện dùng 2.000 cặp cuối. Nhánh nhận dạng dùng toàn bộ bản ghi để giữ thông tin về dạng sóng.','Bảng 3.1 · Hình 3.8'],
 ['pho','Phân tích phổ','wave','Cùng điểm đo, khác dạng sóng','Quạt tạo ra dòng biến thiên khá đều. Đèn LED trong phép thử có các đỉnh dòng hẹp, lặp lại theo chu kỳ. Hai dạng sóng cho thấy vì sao chỉ nhìn công suất tổng có thể thiếu thông tin.','T18 lấy pha điện áp làm mốc chung. Biên độ và pha của các thành phần hài giúp phân biệt tải. Trục dọc của hai đồ thị dùng thang khác nhau.','Hình 2.1 · Mục 4.2'],
 ['nhan-dang','Nhận dạng từng lượt','flow','Tách ảnh hưởng của máy sấy','Khi bật nhiệt, máy sấy có thể chiếm phần lớn dòng của cả nhánh. T18 xét chế độ sấy từ hai thành phần đầu của phổ dòng và chọn cách xử lý tương ứng.','Bộ phân loại từng lượt, ký hiệu G4C, ước lượng trạng thái ban đầu của quạt, đèn, bộ sạc và máy sấy.','Mục 4.1 và 4.3'],
 ['hieu-chinh','Hiệu chỉnh nấc quạt','history','Khi nào cần xét lịch sử?','T18 đối chiếu các lượt trước có dạng điện áp tương tự. Khi đủ thông tin và điểm quạt gần ngưỡng, thuật toán có thể dịch ngưỡng để xét lại trạng thái quạt.','Ba chữ số của đèn, sạc và máy sấy được giữ nguyên. Khi vừa cấp nguồn, bộ nhớ còn trống nên kết quả có thể khác lúc đã đo liên tục.','Mục 4.5 · Hình 4.5'],
 ['danh-gia','Huấn luyện và đánh giá','training','Đánh giá trên phần dữ liệu giữ lại','Máy tính học hệ số trên tập huấn luyện. Với phép tách theo địa điểm, nhóm giữ lại toàn bộ dữ liệu ở một nơi, học từ hai nơi còn lại và lặp lại cho cả ba nơi.','Nhãn thực tế dùng để chấm kết quả. Lịch sử của T18 được xây dựng từ các tín hiệu đã quan sát, không dùng nhãn đáp án. Đợt H đã được xem khi phát triển quy tắc.','Hình 4.3 · Mục 5.5']
]
const options=[['Tắt','Nấc 1','Nấc 2'],['Tắt','Bật'],['Tắt','Bật'],['Tắt','Gió 1 · Mát','Gió 2 · Mát','Gió 1 · Nhiệt vừa','Gió 2 · Nhiệt vừa','Gió 1 · Nhiệt cao nhất','Gió 2 · Nhiệt cao nhất']]
const loads=['Quạt bàn','Đèn LED','Sạc laptop','Máy sấy tóc']
const photos=['fan','lamp','laptop','dryer']
const codes=['F','L','T','D']
export {figures,components,phases,loads,options,photos,codes}
