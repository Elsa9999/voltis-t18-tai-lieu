function q = t18_spectrum(raw)
% TÍNH PHỔ ÁP VÀ DÒNG CỦA MỘT LƯỢT 2 GIÂY
% raw gồm độ lệch thời gian (µs), mã ADC áp và mã ADC dòng.
% q.V và q.I chứa 19 hệ số phức, q.f tính bằng Hz, q.reason bằng 0 nếu hợp lệ.
% Khi hàm thoát sớm, các số 0 khởi tạo không phải là kết quả đo không tải.
% 4000 x 3 signed ADC. No Signal Processing Toolbox required.
% MATLAB · Phân tích tín hiệu   /   t18_spectrum.m
% Mục đích · Tìm tần số, kiểm tra chất lượng và căn pha các hệ số phức. Chỉ diễn giải phổ khi cờ chất
% lượng hợp lệ.
% Đầu vào · Một lượt 4.000 bộ ba gồm thông tin thời điểm và hai kênh ADC.
% Đầu ra · Ước lượng tần số và các thành phần phổ áp, dòng có căn pha.
% Ví dụ hài thứ ba ở khoảng 150 Hz khi tần số cơ bản là 50 Hz. Góc căn pha cũng phải nhân theo bậc hài.
assert(isequal(size(raw),[4000,3]) && isa(raw,'int16'))
% Khởi tạo đủ trường để phía nhận luôn đọc được lý do loại lượt.
q=struct('V',zeros(1,19),'I',zeros(1,19),'f',0,'reason',0);
% Chuyển sang double trước khi trừ, tránh tràn số nguyên 16 bit.
j=double(raw(:,1)); a=double(raw(:,2:3));
% Mã 2 khi có mẫu gần sát biên ADC. Mã 3 khi mốc thời gian lệch
% quá 50 µs giữa hai mẫu liền nhau hoặc quá 500 µs so với mẫu đầu.
if any(abs(a(:))>=32760), q.reason=2;return;end
if max(abs(diff(j)))>50 || max(abs(j-j(1)))>500, q.reason=3;return;end
% Mã 4 khi độ biến thiên điện áp quá nhỏ để xác định pha đáng tin cậy.
if max(a(:,1))-min(a(:,1))<=2, q.reason=4;return;end
% Tần số lấy mẫu 2 kHz tương ứng 0,5 ms giữa hai lần đọc lý tưởng.
% Cộng sai lệch tương đối của từng mẫu, đổi µs sang giây và lấy t(1) = 0.
t=(0:3999)'*.0005+(j-j(1))*1e-6;
% Khử thành phần một chiều từng kênh rồi đảo dấu dòng theo chiều quy ước.
x=a-mean(a,1); x(:,2)=-x(:,2);
% Lưu các cửa sổ Hann để những lần gọi sau không phải tính lại.
persistent w100 w4 w200 den
if isempty(w4)
    % Ba kích thước phục vụ ước lượng thô, tinh chỉnh và tính phổ từng đoạn.
    win=@(n) .5-.5*cos(2*pi*(0:n-1)'/n);
    w100=win(100);w4=win(4000)/2000;w200=win(200)*sqrt(2)/100;
    % den là hệ số chuẩn hóa theo thời gian quanh tâm cửa sổ ở giây thứ 1.
    den=sum(w4.*(((-2000:1999)'*.0005).^2));
end
% Chiếu áp lên mốc 50 Hz ở 40 đoạn, mỗi đoạn 100 mẫu (0,05 giây).
b=w100.'*reshape(x(:,1).*exp(-2i*pi*50*t),100,40);
% Độ quay pha giữa các đoạn kề nhau cho biết độ lệch tần số ban đầu.
rough=angle(sum(b(2:end).*conj(b(1:end-1))))/(2*pi*.05);
% Nếu độ lệch nhỏ, bắt đầu ngay ở 50 Hz. Dịch gốc thời gian về giữa lượt.
f=50+rough*(abs(rough)>.4);s=t-1;
% Tinh chỉnh hai vòng trên toàn bộ dữ liệu, giới hạn mỗi bước trong ±2 Hz.
for k=1:2
    a1=x(:,1).*exp(-2i*pi*f*s).*w4;
    % Sàn 1e-9 bảo vệ phép chia khi năng lượng ở tần số đang xét quá nhỏ.
    b=sum(a1);d=imag(sum(a1.*s)*conj(b))/(2*pi*max(1e-9,den*abs(b)^2));
    f=f+max(-2,min(2,d));
end
% Mã 5 khi tần số ra ngoài 47–53 Hz hoặc ước lượng thô lệch quá 3,2 Hz.
if f<47||f>53||abs(rough)>3.2, q.reason=5;return;end
% Tạo sóng tham chiếu phức theo thời gian thực và tần số vừa tìm.
wave=exp(-2i*pi*f*t);
% Mỗi cột là 200 mẫu. Hann giảm ảnh hưởng của hai đầu mỗi đoạn.
v=reshape(x(:,1),200,20).*w200; curr=reshape(x(:,2),200,20).*w200;
% u chứa biên độ và pha của áp cơ bản trong từng đoạn, dùng để căn pha.
u=sum(v.*reshape(wave,200,20),1);
% Chặn khi có đoạn áp quá yếu hoặc năng lượng cơ bản chiếm tỷ lệ quá thấp.
if min(abs(u))<=1||mean(abs(u))<.5*sqrt(mean(x(:,1).^2)), q.reason=4;return;end
% Mã 11 kiểm tra điện áp phân cực từ kênh dòng gốc, trước khi khử trung bình.
bias=mean(a(:,2))*5/32768;
if bias<=1.5 || bias>=3.5, q.reason=11;return;end
% Mã 12 phát hiện dòng biến thiên mạnh trong chính cửa sổ đang xét.
% So độ lệch chuẩn của 20 đoạn. Ngưỡng 500 tính bằng số đếm ADC.
sig=std(reshape(a(:,2),200,20),1,1);
if max(sig)-min(sig)>500, q.reason=12;return;end
% Xoay mốc mỗi đoạn về cùng pha áp để các thành phần không triệt tiêu
% chỉ vì thời điểm bắt đầu khác nhau giữa các đoạn.
p=reshape(wave,200,20).*conj(u./abs(u));
c=p;
% c khởi đầu ở bậc 1. Nhân thêm p sau mỗi vòng để chuyển sang bậc kế.
for n=1:19
    % Cộng theo 200 mẫu rồi lấy trung bình phức qua 20 đoạn cho mỗi kênh.
    q.V(n)=mean(sum(c.*v,1));q.I(n)=mean(sum(c.*curr,1));
    c=c.*p;
end
% Lưu tần số và biên độ áp cơ bản thực, dương sau khi đã căn pha.
q.f=f;q.V(1)=mean(abs(u));
end
