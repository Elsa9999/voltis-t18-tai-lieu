function [corr44,edge] = t18_features(raw,q,d)
% TRÍCH ĐẶC TRƯNG BỔ SUNG THEO CHẾ ĐỘ SẤY ĐÃ ƯỚC LƯỢNG
% raw là mẫu ADC, q là phổ và tần số từ t18_spectrum, d là chế độ sấy.
% Sấy 6 cần corr44 để xét biến thiên. Sấy 4 cần phổ edge đã căn lại pha.
% Dynamic features needed only for d=6 or d=4.
% Giữ kích thước cố định. Nhánh không cần đặc trưng phụ nhận mảng toàn 0.
% MATLAB · Phân tích tín hiệu   /   t18_features.m
% Mục đích · Tính thêm đặc trưng cho sấy 4 và 6 để bổ sung thông tin chưa thể hiện đầy đủ trên phổ trung
% bình.
% Đầu vào · Tín hiệu, phổ và chế độ sấy đã chọn.
% Đầu ra · Các biến bổ sung phục vụ phân biệt tải có tín hiệu chồng lên nhau.
% Giữ đúng thứ tự các thành phần khi đối chiếu MATLAB, Python và C++ theo cùng bộ hệ số.
corr44=zeros(1,44);edge=zeros(1,19);
if d~=6&&d~=4,return;end
% Lặp lại quy ước về chiều dòng, nền DC và mốc thời gian của t18_spectrum.
j=double(raw(:,1));x=double(raw(:,2:3)).*[1,-1];
x=x-mean(x,1); t=(0:3999)'*.0005+(j-j(1))*1e-6;w=exp(-2i*pi*q.f*t);
% NHÁNH SẤY 6
if d==6
    % Xoay mốc theo pha dòng cơ bản rồi lập 19 cột sóng tham chiếu phức.
    w=w.*exp(-1i*angle(sum(w.*x(:,2))));
    c=complex(zeros(4000,19));c(:,1)=w;
    for n=2:19,c(:,n)=c(:,n-1).*w;end
    % Chiếu cả áp và dòng lên các hài rồi trừ phần tái dựng khỏi tín hiệu.
    % Làm hai vòng để giảm phần tuần hoàn còn sót trước khi xét biến thiên.
    for k=1:2
        coef=(c.'*x)*2/4000;
        x=x-real(conj(c)*coef);
    end
    % Chuẩn hóa theo biên độ áp cơ bản với mốc 2.200 số đếm và mức sàn 0,5.
    u=max(.5,real(q.V(1))/2200);
    % Chia 4.000 mẫu thành 100 nhóm, mỗi nhóm 40 mẫu, khoảng 1 chu kỳ ở 50 Hz.
    % Lấy dòng dư ở bậc 1, 3, 5, 7, 9 và áp dư ở bậc 1.
    % Ép qua single để giữ mức làm tròn tương ứng trước khi tính tiếp bằng double.
    a=double(single(reshape(sum(reshape(c(:,1:2:9).*x(:,2),40,100,5),1),100,5)*sqrt(2)/40/u));
    b=double(single(sum(reshape(c(:,1).*x(:,1),40,100),1).'*sqrt(2)/40/u));
    % Mỗi hàng z gồm 10 thành phần thực và ảo của dòng cùng 2 thành phần của áp.
    z=[real(a(:,1)),imag(a(:,1)),real(a(:,2:5)),imag(a(:,2:5)),real(b),imag(b)];
    pos=0;
    % So các nhóm cách nhau 1, 2, 4 và 10 bước để xét nhiều khoảng thời gian.
    for lag=[1,2,4,10]
        % r là mức thay đổi giữa hai nhóm. Ma trận k đo tích chéo của các thay đổi.
        r=z(1+lag:end,:)-z(1:end-lag,:);
        % Chuẩn hóa theo năng lượng từng cột. Mức sàn tránh chia cho 0.
        k=r.'*r/size(r,1);scale=sqrt(max(1e-8,diag(k)));
        k=k./scale./scale.';
        % Chọn 7 cặp từ hàng 1 và 4 cặp từ hàng 2. Bốn khoảng × 11 cặp = 44 giá trị.
        corr44(pos+(1:11))=double(single([k(1,[2 3 4 7 8 11 12]),k(2,[3 7 11 12])]));
        pos=pos+11;
    end
else
    % NHÁNH SẤY 4
    % Ước lượng pha trên 20 đoạn. unwrap bỏ các bước nhảy pha do quấn góc.
    win=.5-.5*cos(2*pi*(0:199)'/200);
    v=win.'*reshape(w.*x(:,1),200,20);i=win.'*reshape(w.*x(:,2),200,20);
    a=unwrap(angle(v));
    % Khi dòng cơ bản đủ lớn theo ngưỡng ADC, dùng thêm chênh pha dòng và áp.
    if abs(q.I(1))>250
        a=a+angle(exp(1i*(angle(i.*conj(v))-angle(q.I(1)))));
    end
    % Nội suy từ tâm các đoạn đến từng mẫu. Giữ pha ở hai đầu ngoài miền nội suy.
    p=interp1(100:200:3900,a,min(3900,max(100,(0:3999)')),'linear');
    w=w.*exp(-1i*p);
    % Tạo trọng số giảm dần ở hai mép, giữ vùng giữa phẳng và chuẩn hóa tổng về 1.
    b=.5-.5*cos(2*pi*(0:159)'/160);
    wt=[b(1:80);ones(3840,1);b(81:160)];wt=wt/sum(wt);
    % Ma trận A gồm cột hằng và hai thành phần vuông pha ở tần số cơ bản.
    A=[ones(4000,1),real(w),imag(w)];D=A.'.*wt.';
    % Khớp bình phương tối thiểu có trọng số. res là phần tín hiệu còn lại.
    fit=(D*A)\(D*x);res=x-A*fit;
    % Xác định mốc theo áp cơ bản và chọn phần dư kênh dòng để tính phổ.
    u=(fit(2,:)+1i*fit(3,:))/sqrt(2);ref=exp(-1i*angle(u(1)));
    r=res(:,2).*wt*sqrt(2);
    z=w*ref;p=z;
    % Chiếu phần dư lên 19 bậc rồi trả lại thành phần cơ bản ở bậc 1.
    % edge là dãy hệ số phức của dòng, không phải số lần chuyển trạng thái.
    for n=1:19,edge(n)=p.'*r;p=p.*z;end
    edge(1)=edge(1)+u(2)*ref;
end
end
