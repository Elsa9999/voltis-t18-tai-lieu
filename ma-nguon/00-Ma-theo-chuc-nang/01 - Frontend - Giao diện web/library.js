// Frontend · Giao diện web   /   Bản 20/12   /   library.js
// Danh mục hình, tải và cấu tạo. Các khóa được giao diện dùng để ghép tên, số trang và ảnh tương ứng.
// Màn hình trình bày dữ liệu. Khi một giá trị sai, kiểm tra bản tin đầu vào trước khi thay đổi cách vẽ hoặc định dạng.
// Khai báo tập trung số hình, tên, nhóm và trang báo cáo. Khi đánh lại số trang, cập nhật ánh xạ ở đây trước khi đóng gói.
const figures={
 wave:["2.1","Dạng sóng dòng điện của quạt và đèn","Thí nghiệm","Tải hoạt động riêng · tr. 9","ADC",9,"Dạng sóng dòng điện khi quạt và đèn lần lượt hoạt động riêng","887461dd06"],
 harmonic:["2.2","Phổ dòng điện của quạt và đèn","Thí nghiệm","Quạt nấc 2 và đèn LED · tr. 9","hài",9,"Phổ dòng khi chỉ bật quạt nấc 2 hoặc đèn","55f1310b5a"],
 block:["3.1","Sơ đồ khối VOLTIS","Sơ đồ","Kiến trúc hệ thống · tr. 13","USB MQTT ADC ESP32-S3",13,"Sơ đồ khối của thiết bị VOLTIS sử dụng bộ nhận dạng T18","09ce898d88"],
 // Hai đường tín hiệu trên cùng bo R6. Số trang là số in trong hai bản báo cáo.
 // Hình 3.2a và 3.2b có trang riêng. Hai trường cuối là chú thích và phần đầu mã băm của ảnh để trình duyệt tải đúng bản đã cập nhật.
 zmpt:["3.2a","Kênh áp ZMPT101B đến V1","Sơ đồ","Bo R6 · tr. 14","TV1 J5 J3 R11 R3 C6 ZMPT_OUT ZMPT_ADC lọc RC TP4 điện áp cảm biến 1 kΩ 100 nF",14,"Kênh điện áp từ ZMPT101B đến đầu vào V1 của AD7606","fb442481a7"],
 vmid:["3.2b","VMID và kênh dòng SCT013 đến V2","Sơ đồ","Bo R6 · tr. 15","MCP6022 TA1 U201A U201B J203 JP201 J3 C202 R204 R202 R203 CT_BIASED CT_OP_OUT CT_ADC R2 C5 TP5 lọc RC phân cực khuếch đại nguồn 1 kΩ 100 nF",15,"Mạch tạo VMID và kênh dòng từ SCT013 đến V2 của AD7606","67ff054d5e"],
 spi:["3.3","Giao tiếp SPI và chân GPIO","Sơ đồ","ESP32-S3 · tr. 16","AD7606 TFT SPI",16,"Chiều tín hiệu và các chân GPIO của ESP32-S3","84e7970ce2"],
 wiring:["3.4","Mạch động lực và vị trí biến dòng","Sơ đồ","Bản vẽ R6-04 · tr. 17","TA1 RCBO HL1 X1 FU1",17,"Sơ đồ nguyên lý mạch động lực và vị trí biến dòng TA1","242ac18565"],
 cabplan:["3.5","Bố trí tấm gá và ảnh tủ khi mở nắp","Sơ đồ","R6-01 và HA-05 · Lần sửa 05A · tr. 18","J302 PS1 TA1 TV1 QF1 X1 FU1 AD7606 ESP32-S3 cáp dẹt TFT",18,"Bản vẽ bố trí trên tấm gá và ảnh tủ đo khi mở nắp","de3c5c6f7e"],
 assembled:["3.6","Mô hình 3D và bo R6 sau khi lắp","Phần cứng","Bo mạch theo chiều chữ PTIT · tr. 19","ESP32-S3 AD7606 J302 PCB KiCad",19,"Mô hình 3D và bo R6 sau khi lắp mô-đun","34f89f79a9"],
 tft:["3.7","Kết quả nhận dạng trên màn hình TFT","Phần cứng","Ảnh màn hình tại tủ · tr. 19","1010 T18",19,"Kết quả nhận dạng của T18 trên màn hình TFT tại tủ đo","de97c8c48b"],
 measure:["3.8","Thu mẫu trên ESP32-S3","Thuật toán","Lưu đồ thu mẫu · tr. 22","ADC kiểm tra T18",22,"Lưu đồ thu mẫu và chuyển bản ghi cho T18 trên ESP32-S3","21f9a027f7"],
 paths:["3.9","Các đường truyền dữ liệu của VOLTIS","Sơ đồ","TFT, USB và Wi-Fi · tr. 23","MQTT WebSocket EMQX Internet máy chủ",23,"Các đường truyền dữ liệu từ ESP32-S3 đến người dùng","0ed7d0b166"],
 mqttflow:["3.10","Hiển thị tại tủ và truyền qua MQTT","Sơ đồ","Từ kết quả T18 đến web · tr. 24","TFT Wh EMQX FLTD",24,"Lưu đồ hiển thị kết quả T18 tại tủ và truyền qua MQTT","6414e40411"],
 monitor:["3.11","Trạng thái bốn tải và công suất","Giao diện","Ảnh chụp ngày 18/12/2026 · tr. 25","VOLTIS giám sát web",25,"Trạng thái bốn tải và công suất trên trang giám sát VOLTIS","d25915f6f2"],
 energyview:["3.12","Điện năng và chi phí ước tính","Giao diện","Ảnh chụp ngày 18/12/2026 · tr. 25","VOLTIS tiền điện web Wh",25,"Điện năng đã ghi nhận và chi phí ước tính của nhánh bốn tải","4d363d7982"],
 compare:["3.13","Bố trí hai biến dòng khi đối chiếu PZEM","Sơ đồ","Hai đường truyền USB · tr. 27","SCT CH340G UART PZEM-004T",27,"Vị trí hai biến dòng và hai đường truyền số liệu về máy tính","6e25c10779"],
 sampling:["3.14","Thời điểm đọc PZEM trong một lượt đo","Sơ đồ","Đối chiếu trong 2 giây · tr. 28","lấy mẫu thời gian 1,20 1,70",28,"Thời điểm đọc PZEM trong một lượt thu của VOLTIS","b2c0ca6b8a"],
 flow:["4.1","Hai bước nhận dạng của T18","Thuật toán","Nhận dạng và hiệu chỉnh · tr. 29","G4C lịch sử",29,"Nhận dạng từng lượt và hiệu chỉnh nấc quạt trong T18","b32fc8045c"],
 spectrum:["4.2","Kiểm tra tín hiệu và tính phổ","Thuật toán","Đặc trưng đầu vào · tr. 33","FFT pha hài",33,"Lưu đồ kiểm tra tín hiệu và tính phổ đầu vào của T18","e212bbc91a"],
 training:["4.3","Huấn luyện và đánh giá T18","Thuật toán","Phân chia dữ liệu · tr. 36","TinyML",36,"Lưu đồ huấn luyện và đánh giá T18 trên dữ liệu giữ lại","531f6cbd0f"],
 offset:["4.4","Ước lượng độ lệch theo ba nấc quạt","Thuật toán","Ba giả thuyết về nấc quạt · tr. 40","điểm quạt",40,"Ước lượng độ lệch từ ba giả thuyết về nấc quạt","0f3e5afd3a"],
 history:["4.5","Hiệu chỉnh theo lịch sử đo","Thuật toán","Quyết định mã tải · tr. 43","T18 FLTD nấc quạt",43,"Lưu đồ xử lý lịch sử và quyết định mã tải của T18","d1cc9a6241"],
 bench:["5.1","Bốn phụ tải trên bàn thử","Thí nghiệm","Quy ước mã FLTD · tr. 44","quạt đèn LED laptop sấy",44,"Bốn phụ tải dùng trong thí nghiệm và ký hiệu trong mã FLTD","d23314cf80"],
 setup:["5.2","Vị trí tủ đo và các phụ tải","Thí nghiệm","Bố trí bàn thử · tr. 45","USB cảm biến",45,"Vị trí tủ đo và các thiết bị trong thí nghiệm","b808ece297"],
 voltage:["5.3","Biên độ cơ bản của kênh áp theo đợt","Thí nghiệm","Các đợt A đến D · tr. 50","ADC điện áp phân bố",50,"Phân bố biên độ cơ bản của kênh áp theo đợt","006397d097"],
 cycle:["5.4","Dòng của quạt và máy sấy trong một chu kỳ","Thí nghiệm","Mô phỏng và đo thực tế · tr. 51","MATLAB chu kỳ",51,"Dòng của tổ hợp quạt và máy sấy trong một chu kỳ điện áp","c9067687ea"],
 ledscore:["5.5","Điểm nhận dạng đèn của V2 và V4","Thí nghiệm","Mô hình đối chứng · tr. 53","LED phân bố điểm",53,"Điểm nhận dạng đèn của hai mô hình đối chứng V2 và V4","795a8967bd"],
 phasor:["5.6","Hài dòng bậc hai trước khi thống nhất dấu","Thí nghiệm","Hai chiều phích cắm · tr. 58","máy sấy số phức",58,"Hài dòng bậc hai trên mặt phẳng phức trước khi thống nhất dấu","180b47832e"],
 fanscore:["5.7","Điểm quạt khi máy sấy ở chế độ 6","Thí nghiệm","Hai ngưỡng phân nấc ở đợt H · tr. 60","T18 G4C sạc",60,"Điểm quạt và hai ngưỡng phân nấc ở chế độ sấy 6 trong đợt H","4a8356584b"],
 response:["5.8","Ảnh hưởng của đáp ứng phụ tải","Thí nghiệm","Số lượt chưa đạt · tr. 62","giả thiết điện áp",62,"Số lượt chưa đạt theo giả thiết về đáp ứng của phụ tải","1cd9f1bd8c"],
 delta:["5.9","Sai lệch so với PZEM theo trạng thái tải","Thí nghiệm","Ba lượt mỗi trạng thái · tr. 68","hiệu chỉnh điện áp dòng công suất",68,"Sai lệch tương đối lớn nhất trong ba lượt ở mỗi trạng thái tải","98036bda82"],
 schemeadc:["F.1","Bộ xử lý, bộ chuyển đổi và hai kênh đo","Sơ đồ","Sơ đồ nguyên lý R6 · tr. 84","KiCad J1 J2 J3 ESP32-S3 AD7606 V1 V2",84,"Bộ xử lý, bộ chuyển đổi và hai kênh đo","88b7b2ab32"],
 schemetft:["F.2","Nguồn cấp, màn hình và giao tiếp ngoại vi","Sơ đồ","Sơ đồ nguyên lý R6 · tr. 85","KiCad TFT J302 J201 LED SPI",85,"Nguồn cấp, màn hình và giao tiếp ngoại vi","c61e40d2c2"],
 pzemold:["G.1","PZEM-004T dùng trong tháng 11","Phần cứng","Mô-đun của đợt đo cũ · tr. 86","tháng 11/2026",86,"Mô-đun PZEM-004T dùng trong đợt đối chiếu tháng 11/2026","b2ea561c8d"],
 pzem:["G.2","Bố trí đối chiếu VOLTIS với PZEM","Thí nghiệm","Ảnh ngày 18/12/2026 · tr. 88","USB UART CH340G SCT013 PZEM-004T",88,"Bố trí thực nghiệm đối chiếu VOLTIS với PZEM-004T ngày 18/12/2026","80ab1ebf77"],
 board:["3.6","Bo R6 đã lắp mô-đun","Phần cứng","Ảnh cận cảnh · tr. 19","ESP32-S3 AD7606",null,null,"19a0a2e322"],
 cabinet:["3.5","Bên trong tủ điện","Phần cứng","Ảnh gốc HA-05 · tr. 18","Cầu đấu TA1 RCBO nguồn",null,null,"2fae36438f"],
 pcb:["3.6","Mô hình PCB R6","Phần cứng","KiCad · tr. 19","mạch 3D",null,null,"5ed32aa6b6"]
}
// Danh sách linh kiện dùng để tra vị trí và chức năng trong tủ.
const components={
 'so-do':['Sơ đồ khối','block',[
 [1.5,5,24.7,27,'Nguồn và điểm đo','X1 · Sau RCBO','Cầu đấu X1 phân phối điện cho tủ và ổ cắm bốn tải. Kẹp dòng chỉ đo nhánh đi tới ổ cắm.','wiring'],
 [31.3,2.2,30.7,14.9,'Điện áp','ZMPT101B · Kênh V1','Mô-đun lấy điện áp tại X1. T18 sử dụng pha điện áp làm mốc để so sánh các thành phần dòng.','zmpt'],
 [31.3,21.4,30.7,14.9,'Dòng điện','SCT013 · Kênh V2','Biến dòng bao quanh dây pha cấp cho bốn tải, nên dòng nuôi bo và đèn báo nằm ngoài phép đo.','vmid'],
 [67.5,4.6,30.6,28.9,'Thu tín hiệu','R6 · AD7606','Mạch điều hòa tín hiệu đưa hai kênh vào AD7606. Hai kênh được lấy mẫu đồng thời ở 2.000 mẫu mỗi giây trên mỗi kênh.','board'],
 [1.9,46.2,96.2,11.9,'Xử lý tại tủ','ESP32-S3 · 4.000 cặp mẫu','Trong một lượt đo, vi điều khiển đọc 4.000 cặp điện áp và dòng điện qua SPI. Thời gian lấy mẫu danh định là 2 giây.','spi'],
 [1.9,63.5,47.7,15.5,'Đo điện','2.000 cặp cuối','VOLTIS tính điện áp và dòng hiệu dụng, công suất tác dụng, công suất biểu kiến và hệ số công suất cho cả nhánh.','measure'],
 [50.3,63.5,47.7,15.5,'Nhận dạng','T18 · Mã FLTD','Thuật toán dùng cả 4.000 cặp mẫu để nhận dạng. Lịch sử dạng sóng điện áp giúp hiệu chỉnh khi phân biệt các nấc quạt.','flow'],
 [1.9,87.4,30.1,10.9,'Hiển thị','TFT · 320 × 240','Màn hình cảm ứng hiển thị kết quả tại tủ ngay cả khi không có kết nối Internet.','tft'],
 [34.9,87.4,30.1,10.9,'Thu qua USB','Máy tính · Bản ghi ADC','Trạm Python nhận bản ghi thô từ tủ để lưu, đối chiếu và chuẩn bị dữ liệu huấn luyện.','setup'],
 [67.9,87.4,30.1,10.9,'Giám sát từ xa','Wi-Fi · MQTT','ESP32-S3 gửi số đo và trạng thái tải qua MQTT. Máy chủ lưu điện năng theo giờ và chuyển dữ liệu đến trình duyệt qua WebSocket.','paths']
 ]],
 'tu':['Trong tủ','cabinet',[
 [43,51,'Bo xử lý R6','Thu nhận và tính toán','Trên bo R6, ESP32-S3 nằm dọc bên phải. Cáp màn hình đi qua ESP32-S3 rồi cắm vào J302 ở mép dưới. AD7606 nằm bên trái ESP32-S3.','cabplan'],
 [23,51,'Nguồn PS1','AC/DC · 5 V','Bộ nguồn nhận điện tại X1 và cấp 5 V cho bo qua J201. Phần này nằm ngoài nhánh đo dòng.','wiring'],
 [32,65,'Biến dòng TA1','SCT013 · 20 A / 1 V','Kẹp xanh đo dòng tổng của ổ cắm bốn tải. Dòng cấp cho các phần tử trong tủ không đi qua kẹp.','vmid'],
 [32,76,'Cảm biến áp TV1','ZMPT101B','Tín hiệu điện áp tại X1 đi qua mô-đun cảm biến và tới đầu nối J5 của bo R6.','zmpt'],
 [48,72,'Cầu đấu X1','Phân phối nguồn','X1 là hai điểm điện L và N sau RCBO. Bộ nguồn, đèn báo và nhánh đo áp đều lấy điện tại đây.','wiring'],
 [57,74,'Cầu chì FU1','Nhánh đo áp','FU1 thuộc đường cấp điện cho mô-đun TV1. Vị trí trên ray DIN nằm cạnh RCBO.','wiring'],
 [66,75,'RCBO QF1','Đầu vào tủ','Thiết bị bảo vệ quá dòng và dòng dư nằm trước cầu đấu X1. Cảnh báo phần mềm độc lập với chức năng bảo vệ của QF1.','wiring'],
 [33,15,'Màn hình TFT','Điều khiển tại chỗ','Mặt sau màn hình gắn trên nắp tủ. Màn hình nhận dữ liệu từ ESP32-S3 qua bus SPI riêng.','tft'],
 [70,19,'Đèn báo HL1','Báo nguồn sau RCBO','Đèn xanh nối giữa L và N tại X1, song song với nguồn PS1. Đèn sáng chưa xác nhận đầu ra 5 V của bộ nguồn.','wiring']
 ]],
 'bo':['Bo R6','board',[
 [30,19,'Vi điều khiển','ESP32-S3 · J1','Nhận dữ liệu từ AD7606, tính các đại lượng điện và chạy mô hình T18. Kết quả được chuyển tới màn hình và dịch vụ giám sát.','spi'],
 [70,56,'Bộ chuyển đổi','AD7606 · J2 và J3','Bộ chuyển đổi 16 bit lấy mẫu đồng thời các kênh. Hệ thống dùng V1 cho điện áp và V2 cho dòng điện.','measure'],
 [92,25,'Màn hình và cảm ứng','J302 · SPI','Khi đọc xuôi chữ PTIT, J302 nằm ở cạnh phải. Khi lắp vào tủ, bo xoay 90° theo chiều kim đồng hồ nên J302 nằm ở cạnh dưới.','cabplan'],
 [16,90,'Cấp nguồn','J201 · 5 V DC','Đầu nối nhận nguồn 5 V từ PS1. Phần nguồn của tủ tách khỏi nhánh bốn phụ tải.','wiring'],
 [44,91,'Tín hiệu dòng','J203 · SCT013','Tín hiệu từ J203 đi qua C202. R204 đặt mức phân cực theo VMID. Tầng U201B và bộ lọc R2, C5 đưa tín hiệu đến TP5 và chân 3 của J3, nối với V2 của AD7606.','vmid'],
 [81,88,'Tín hiệu áp','J5 · ZMPT101B','Chân 2 của J5 đưa tín hiệu qua R3 đến TP4 và chân 1 của J3, nối với V1 của AD7606. Tụ C6 nối từ nút sau R3 xuống GND.','zmpt']
 ]],
 'tft':['Màn hình TFT','tft',[
 [46,23,'Mã phụ tải','1010 · Ví dụ trên ảnh','Quạt ở nấc 1 và sạc laptop hoạt động. Đèn LED và máy sấy tắt. Bốn vị trí lần lượt là F, L, T và D.','bench'],
 [66,42,'Số đo toàn nhánh','78 W · 233,8 V','Ảnh chụp trước đợt hiệu chỉnh ngày 18/12. Công suất 78 W là của cả nhánh ở thời điểm chụp, không phải số đo hiện tại.','compare'],
 [32,51,'Bốn thiết bị','Trạng thái tại tủ','Giao diện hiển thị kết quả nhận dạng cho từng tải. Chỉ số công suất riêng từng thiết bị chưa được kiểm chứng.','bench'],
 [46,73,'Chế độ đo','Đo một lượt hoặc tự đo','Tủ tự đo sau khi cấp nguồn. Chọn Tạm dừng để đo một lượt, sau đó chọn Đo tiếp. Đăng nhập chỉ áp dụng khi truy cập trang giám sát từ xa.','measure']
 ]]
}
const phases=[
 ['thu','Thu tín hiệu','measure','4.000 cặp mẫu trong 2 giây','AD7606 lấy mẫu đồng thời V1 và V2 ở thang ±5 V, 16 bit. ESP32-S3 đọc 8 từ mỗi khung qua SPI 1 MHz. Sau 32 khung khởi động, bo ghi 4.000 cặp mẫu cách nhau 500 µs.','Nhánh đo điện dùng 2.000 cặp cuối. Nhánh nhận dạng dùng toàn bộ bản ghi để giữ thông tin về dạng sóng.','Bảng 3.1 · Hình 3.8'],
 ['pho','Phân tích phổ','wave','Cùng điểm đo, khác dạng sóng','Quạt tạo ra dòng biến thiên khá đều. Đèn LED trong phép thử có các đỉnh dòng hẹp, lặp lại theo chu kỳ. Hai dạng sóng cho thấy vì sao chỉ nhìn công suất tổng có thể thiếu thông tin.','T18 lấy pha điện áp làm mốc chung. Biên độ và pha của các thành phần hài giúp phân biệt tải. Trục dọc của hai đồ thị dùng thang khác nhau.','Hình 2.1 · Mục 4.2'],
 ['nhan-dang','Nhận dạng từng lượt','flow','Tách ảnh hưởng của máy sấy','Khi bật nhiệt, máy sấy có thể chiếm phần lớn dòng của cả nhánh. T18 xét chế độ sấy từ hai thành phần đầu của phổ dòng và chọn cách xử lý tương ứng.','Bộ phân loại từng lượt, ký hiệu G4C, ước lượng trạng thái ban đầu của quạt, đèn, bộ sạc và máy sấy.','Mục 4.1 và 4.3'],
 ['hieu-chinh','Hiệu chỉnh nấc quạt','history','Khi nào cần xét lịch sử?','T18 đối chiếu các lượt trước có dạng điện áp tương tự. Khi đủ thông tin và điểm quạt gần ngưỡng, thuật toán có thể dịch ngưỡng để xét lại trạng thái quạt.','Ba chữ số của đèn, sạc và máy sấy được giữ nguyên. Khi vừa cấp nguồn, bộ nhớ còn trống nên kết quả có thể khác lúc đã đo liên tục.','Mục 4.5 · Hình 4.5'],
 ['danh-gia','Huấn luyện và đánh giá','training','Đánh giá trên phần dữ liệu giữ lại','Máy tính học hệ số trên tập huấn luyện. Với phép tách theo địa điểm, nhóm giữ lại toàn bộ dữ liệu ở một nơi, học từ hai nơi còn lại và lặp lại cho cả ba nơi.','Nhãn thực tế dùng để chấm kết quả. Lịch sử của T18 được xây dựng từ các tín hiệu đã quan sát, không dùng nhãn đáp án. Đợt H đã được xem khi phát triển quy tắc.','Hình 4.3 · Mục 5.5']
]
// Chỉ số của mỗi phần tử con là nấc hoặc trạng thái được hiển thị. Chỉ số 0 luôn là tắt.
const options=[['Tắt','Nấc 1','Nấc 2'],['Tắt','Bật'],['Tắt','Bật'],['Tắt','Gió 1 · Mát','Gió 2 · Mát','Gió 1 · Nhiệt vừa','Gió 2 · Nhiệt vừa','Gió 1 · Nhiệt cao nhất','Gió 2 · Nhiệt cao nhất']]
const loads=['Quạt bàn','Đèn LED','Sạc laptop','Máy sấy tóc']
const photos=['fan','lamp','laptop','dryer']
// Duy trì thứ tự FLTD giống bốn danh sách tên tải, ảnh và trạng thái trên giao diện.
const codes=['F','L','T','D']
export {figures,components,phases,loads,options,photos,codes}
