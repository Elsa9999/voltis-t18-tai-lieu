function [out,state] = t18_predict(raw,w,state)
% NHẬN DẠNG MỘT LƯỢT. raw là 4.000 × 3 số int16, w là hệ số đã học.
% Khởi đầu với state = []. Sau đó truyền lại state của lượt trước trong cùng nhóm.
if nargin<3 || isempty(state)  % Khởi tạo bộ nhớ vòng, tối đa 512 vị trí.
    state=struct('last',[],'prev',[],'slot',0,'valid',false(512,1),...
      'fp',zeros(512,12),'votes',zeros(512,8));  % Mỗi vị trí có 12 tọa độ phổ áp và 8 giá trị để xét lịch sử.
end
assert(isequal(size(raw),[4000 3]) && isa(raw,'int16'));  % Kiểm tra kích thước và kiểu dữ liệu ADC.
if isequal(raw,state.last),out=state.prev;out.duplicate=true;return;end  % Không bỏ phiếu hai lần cho cùng một lượt.
q=t18_spectrum(raw);  % Kiểm tra tín hiệu và tính phổ áp, dòng.
q.u=real(q.V(1))/2200; q.s=max(.5,q.u);  % Mốc 2.200 tính bằng số đếm ADC. Giới hạn mẫu số từ 0,5.
q.J=q.I; q.J(1)=q.I(1)*exp(-1i*pi/180*.35*(q.f-50));  % Bù pha bậc một theo độ lệch tần số.
[~,k]=min(sum((w.centers-abs(q.J(1:2)).*[1 3]/q.s).^2,2)); d=k-1;  % Chọn tâm gần nhất, tăng trọng số hài 2. d từ 0 đến 6.
[c,edge]=t18_features(raw,q,d);  % c dùng cho sấy 6, edge dùng cho sấy 4.
if ismember(d,[1,3,4,5])  % Chọn nhánh theo chế độ sấy vừa ước lượng.
    z=half(q,d,w,edge);  % Nhánh có đặc trưng nửa chu kỳ.
else
    z=general(q,d,w,c);  % Nhánh tắt sấy, sấy 2 hoặc sấy 6.
end
% MATLAB · Phân tích tín hiệu   /   t18_predict.m
% Mục đích · Điều phối bốn bước tính phổ, chọn chế độ, tính điểm và xét lịch sử. Tra dòng 10–19 theo Phụ
% lục D.4.
% Đầu vào · Ma trận của một lượt, hệ số và trạng thái chuyển từ lần gọi trước.
% Đầu ra · Kết quả nhận dạng và bộ nhớ mới. Tệp chạy trên MATLAB với tín hiệu đã thu.
% Kiểm bộ nhớ đi vào và đi ra, nhất là điều kiện một lượt lặp lại không được bỏ phiếu hai lần.
% z gồm ba điểm liên tục của quạt, đèn và sạc. Đây không phải xác suất.
assert(all(isfinite(z)));
% Hai ngưỡng 0,335 và 0,835 cho ba mức quạt. Đèn, sạc dùng ngưỡng 0,5.
% Mã G4C là 28F + 14L + 7T + D. Ví dụ 32 tương ứng 1004, quạt 1 và sấy 4.
h=28*((z(1)>=.335)+(z(1)>=(1+.67)/2))+14*(z(2)>=.5)+7*(z(3)>=.5)+d;
% Lưu mã giả định để chẩn đoán. Cờ lỗi buộc mã hiển thị thành −1 (ẩn).
forced=h;
if q.reason,h=-1;end
p=0;
% Chỉ tính thêm điểm chuyển đổi p cho lượt hợp lệ ở chế độ 4 hoặc 5.
if h>=0 && (d==4||d==5)
    p=trans(q,d,w,z);
end
% history có thể đổi nấc quạt. a(1) là N17, a(2) là T18.
[a,state]=history(q,h,z(1),w,p,state);
if a(2)>=0,forced=a(2);end
% Nếu lượt hợp lệ, forced dùng mã cuối. Nếu bị ẩn, forced chỉ để phân tích.
out=struct('reason',q.reason,'d',d,'g4c',h,'n17',a(1),'t18',a(2),'forced',forced,...
 'neg',a(3),'pos',a(4),'extra',a(5),'f',q.f,'u',q.u,'x',z(1),'lamp',z(2),'pc',z(3),'p',p,'duplicate',false);
% Ghi nhớ đúng ma trận vừa xử lý và kết quả để nhận biết lần gửi lặp.
state.last=raw;state.prev=out;
end

% Đưa các thành phần thực và ảo về dạng số thực theo thứ tự mà các hệ số đã học sử dụng.
function x=rv(z)
% Ghép toàn bộ phần thực rồi toàn bộ phần ảo theo đúng thứ tự khi học.
x=[real(z) imag(z)];
end
% Chuẩn hóa hoặc lấy điểm theo quy tắc phân biệt của nhánh. Kết quả trung gian được dùng cùng điều kiện
% của chế độ sấy.
function y=canonical(a,q)
% Chuẩn hóa chiều theo dấu phần thực bậc 2. Đảo các hài chẵn cùng lúc
% nhằm đưa hai chiều cắm về cùng quy ước trước khi chia theo biên độ áp.
if real(a(2))>0,a(2:2:end)=-a(2:2:end);end
y=a/q.s;
end
function y=sinn(x)
% Giá trị của sin(πx)/(πx) tại 0 theo giới hạn là 1. Chỉ chia khi x khác 0.
y=ones(size(x));m=x~=0;y(m)=sin(pi*x(m))./(pi*x(m));
end
% Tính điểm bằng phép chiếu đặc trưng lên hướng đã học. Dấu và ngưỡng của điểm quyết định phía nào được
% chọn.
function y=proj(j,k,h2,cut)
% Chọn mốc pha bằng bậc 2 hoặc bậc cơ bản. Xoay hài n một góc gấp n lần.
if h2, ang=.5*angle(-j(2)/k(1));else,ang=angle(j(1));end
a=j.*exp(-1i*ang*(1:19));
% Tách 10 hài lẻ và 9 hài chẵn. k là bộ hệ số hiệu chỉnh phần chẵn.
o=a(1:2:end);e=a(2:2:end)./k;
u=(1:2:19).';v=2:2:18;
% Chiếu phổ lên các bậc chẵn. conj đưa cả phần tần số âm vào phép chiếu.
if cut==1
    y=o*sinn((u-v)/2)+conj(o)*sinn((u+v)/2)+e;
else
    % Với đoạn ngắn hơn, loại đóng góp trung bình trên đoạn bằng các tích sinc.
    c=cut/2;avg=sinn(u*c)*sinn(v*c);
    y=o*(sinn((u-v)*c)-avg)+conj(o)*(sinn((u+v)*c)-avg);
    avg=sinn(v.'*c)*sinn(v*c);
    y=y+e*(sinn((v.'-v)*c)-avg)+conj(e)*(sinn((v.'+v)*c)-avg);
end
end
function x=angular(j)
% Giữ hài lẻ, quy chiếu pha về dòng cơ bản rồi giảm trọng số còn 0,15.
x=.15*rv(j(1:2:end).*exp(-1i*angle(j(1))*(1:2:19)));
end
% Xét thành phần trong bán kỳ được chọn để phần dòng của tải nhỏ dễ phân biệt hơn khi máy sấy chiếm phần
% lớn tín hiệu.
function z=half(q,d,w,edge)
% PHÂN LOẠI KHI SẤY 1, 3, 4 HOẶC 5
% Chỉ số MATLAB bắt đầu từ 1 nên hàng trọng số ứng với d là d + 1.
k=d+1;j=canonical(q.J,q);
% x0 ưu tiên mốc hài 2. x1 dùng pha cơ bản với phần cửa sổ ngắn hơn.
x0=[rv(proj(j,w.h0k(k,:),true,1)) .15*rv(j(1:2:end))];
x1=rv(proj(j,w.h1k(k,:),false,.7));
% Tính điểm quạt và đèn, sau đó dùng hai cờ sơ bộ để chọn hệ số chặn của sạc.
f=x0*w.h0B(k,:).'+w.h0c(k); l=x1*w.h1B(k,:).'+w.h1c(k);
lamp=l>=.5; on=f>=.335;
% Hạng cuối bù ảnh hưởng của đèn theo mức điện áp chuẩn hóa.
t=x0*w.tc(k,:).'+w.ti(k,1+2*lamp+on)-.75*lamp*((w.tu/q.s)^2-1);
if d==4
    % Riêng sấy 4, dùng thêm phổ edge đã khớp lại từ tín hiệu gốc.
    edge(1)=edge(1)*exp(-1i*pi/180*.35*(q.f-50));j=canonical(edge,q);
    y=j.*exp(-1i*pi/180*4./(1:19));
    x=[rv(proj(y,w.ek,false,1)) angular(j) sqrt(8)*rv(j(2:2:end))];
    % Đèn và sạc tạo bốn nhóm. v là điểm quạt từ nhóm tương ứng.
    g=1+2*lamp+(t>=.5);v=x*w.ew(g,:).'+w.eb(g);
    % Chỉ thay cờ quạt sơ bộ khi độ lớn a vượt 2. Giới hạn ảnh hưởng của sp.
    a=[l t f v 1]*w.ga4(:);if abs(a)>2,on=a>=0;end
    sp=[l t f-v 1]*w.sp4(:);
    % Khi kết luận quạt tắt, chặn điểm dưới 0,335. Khi bật, giữ từ 0,335 trở lên.
    if on,r=max(.335,v+.25*max(-.12,min(.12,sp)));else,r=min(.334,f);end
    if r>=.335&&lamp&&t<.5&&(r>=.67||f>=1),r=max(f,r);end
    f=r;
elseif on
    % Các chế độ còn lại trong nhánh này chỉ ước lượng lại nấc khi quạt đã bật.
    x=[rv(proj(j,w.h0k(k,:),false,1)) angular(j)];
    % Chọn bộ tham số theo chế độ sấy, đèn, sạc rồi phối hợp hai điểm quạt.
    g=1+4*floor((d-1)/2)+2*lamp+(t>=.5);
    m=(x*w.mc(g,:).'+w.mi(g))*(w.mu/q.s)^.75;
    f=max(.335,.5*(m+f));
end
z=[f,l,t];
end

% Lấy chênh lệch so với trạng thái sấy tắt rồi xây thành phần ước tính theo hướng pha. Các trường trả về
% dùng chung cho nhiều nhánh.
function m=linear(q,d,w)
% MÔ HÌNH THÀNH PHẦN DÒNG PHỤ THUỘC ĐIỆN ÁP
% Lấy chênh lệch tâm so với tắt sấy để ước lượng hệ số phức theo từng hài.
a=w.inv(d+1,1)-w.inv(1,1);
m.u=q.s;m.g=abs(a)/2200;m.G=m.g*exp(1i*angle(a)./(1:2:19));
% J và V là phần lẻ của dòng và áp. E chứa các hài áp chẵn đã chuẩn hóa.
m.J=q.J(1:2:end)/q.s;m.V=q.V(1:2:end)/q.s;m.E=q.V(2:2:end)/q.s;
% S là dòng lẻ còn lại sau khi trừ G nhân V. U chứa độ lệch mức áp và tần số.
m.S=m.J-m.G.*m.V;m.U=[(q.s-1)*2200,(q.f-50)*100];
end
function y=fisher(x,u,w,mu,B,K,power,pair)
% ĐIỂM PHÂN BIỆT QUẠT
% Trừ tâm mu, chiếu lên các trục B rồi điều chỉnh theo điện áp.
a=(u./w.u0).^power;
s=(x-mu)*B.*a;b=diag(K).'.*(a.^2);
% Khi chỉ cần kiểm tra bật, lấy điểm theo trục thứ ba với mẫu số có mức sàn.
if ~pair,y=s(3)/max(1e-9,b(3));return;end
% Trước tiên xét vùng tắt và nấc 1. Khi điểm đủ lớn mới phân biệt hai nấc.
r=s(2)/max(1e-9,b(2));
if r<.68,y=.67*r;return;end
% Dùng ma trận Gram K để chuẩn hóa khoảng cách giữa hai hướng chiếu.
t=s-.5*b;
v=(t(3)-t(2))/max(1e-9,b(3)+b(2)-2*K(2,3)*a(2)*a(3))+.5;
y=.67+.33*v;
end
% Tính điểm các thiết bị theo hệ số của chế độ sấy d. MATLAB đánh số từ 1 nên hàng cần tra là d cộng 1.
function y=general(q,d,w,c)
% PHÂN LOẠI KHI SẤY TẮT, Ở CHẾ ĐỘ 2 HOẶC 6
k=d+1;m=linear(q,d,w);
% Tính điểm đèn từ phần thực, phần ảo và biên độ của dòng dư bậc 3, 5, 7.
v=m.S(2:4);l=[rv(v) abs(v)]*w.lamp_w(k,:).'+w.lamp_b(k);
L=l>=.5;
% Chọn cách chấm điểm sạc riêng theo chế độ sấy và cờ đèn L.
if d==0
    r=w.offT(L+1,:);t=(real(q.J(1))*q.u-r(1))/r(2);
elseif d==2
    r=w.lamp2;t=(real(m.J(1))-L*r(1)/q.s^2-r(2))/(r(3)-r(2));
else
    % Khi sấy 6, ghép các đại lượng phổ với 44 đặc trưng đã chia theo thang học.
    x=[rv([m.S(1)*.2 m.S(2)]) rv(m.E)*m.g*.02 m.U*.1];
    t=[x*.15 c./w.stdT]*w.pc_w(k,:).'+w.pc_b(k);
end
T=t>=.5;
% Sau khi xác định cờ sạc T, dùng tổ hợp L, T để chọn nhánh quạt.
if d==0
    g=1+2*L+T;
    f=fisher(rv(m.J),q.s,w,w.f0_center(g,:),squeeze(w.f0_scores(g,:,:)),squeeze(w.f0_gram(g,:,:)),.7,true);
elseif d==2
    % Sấy 2 dùng dòng lẻ khi có sạc, dòng dư khi không sạc. Ghép thêm hài áp chẵn.
    if T,x=[rv(m.J) .1*m.U];else,x=[rv(m.S) m.U];end
    x=[x .1*rv(m.E) .1*abs(m.E)];
    if T,mu=w.fan2_t1_mu;B=w.fan2_t1_B;K=w.fan2_t1_K;
    else,mu=w.fan2_t0_mu;B=w.fan2_t0_B;K=w.fan2_t0_K;end
    % Ước lượng ban đầu bằng Fisher, sau đó kiểm tra bật và nấc bằng nac2.
    r=fisher(x,q.s,w,mu(L+1,:),squeeze(B(L+1,:,:)),squeeze(K(L+1,:,:)),1.5,true);
    f=nac2(m,w,L,T,r);
else
    % Sấy 6 có sạc dùng Fisher để xét bật. Nếu không có sạc, nac6 tự tính cờ này.
    gate=0;
    if T
        x=[rv([m.J(1:4) zeros(1,6)]) m.U*.15 rv(m.E(2:3)) .1*abs(m.E)];
        gate=fisher(x,q.s,w,w.fan6_t1_mu(L+1,:),squeeze(w.fan6_t1_B(L+1,:,:)),squeeze(w.fan6_t1_K(L+1,:,:)),1,false);
    end
    f=nac6(q,w,L,T,gate,false);
end
y=[f,l,t];
end
% Tính điểm cho nhánh máy sấy tương ứng. Những mức sấy này có nền dòng khác nhau nên cần dữ liệu tham
% chiếu thích hợp.
function f=nac2(m,w,L,T,prior)
% TINH CHỈNH QUẠT KHI SẤY 2
% Khởi đầu bằng điểm Fisher. Hai lần tính dùng hai nhóm hệ số khác nhau.
r=[prior,prior];
for i=1:2
    % Tên trường trong w được ghép theo trạng thái sạc T và chỉ số lần tính i.
    key=sprintf('s2%d%d_',T,i);
    a=m.S;if T&&i==2,a=m.J;end
    % Giữ bốn hài lẻ đầu, chèn số 0 để khớp số cột của bộ trọng số.
    x=rv([a(1:4) zeros(1,6)]);
    if T
        if i==1,h=.075;g=.15;else,h=.1;g=.25;end
        x=[x h*m.U .4*rv(m.E) .4*abs(m.E) g*rv(m.V(2:4))];
    else,x=[x .1*m.U];end
    % K là hướng chiếu, b là hệ số chặn theo đèn, gap xác định mốc hai nấc.
    K=w.([key 'K']);b=w.([key 'b']);gap=w.([key 'gap']);
    ex=1+.5*(T~=(i==2));
    v=x*K(:)+b(L+1);a=(m.u./w.u0(2:3)).^ex.*gap;
    % Chỉ nội suy khi hai mốc đủ tách biệt. Nếu không, giữ điểm ban đầu.
    if diff(a)>1e-6,r(i)=max(.335,.835+.33*(v-mean(a))/diff(a));end
end
% speed phân biệt nấc. gate quyết định có cho phép báo quạt bật hay không.
speed=mean(r);gate=prior;
if ~T
    % Không sạc thì dùng thêm trục dòng cơ bản sau khi bù ảnh hưởng của đèn.
    a=w.axis2;re=real(m.J(1)-w.inv(3,1))-L*w.lamp2(1)/m.u^2;
    v=(-imag(m.J(1))+.125*re)/m.u^.75;
    gate=gate+a(4)*(.67*(v-a(1))/(a(2)-a(1))-gate);
    speed=speed+a(5)*(.67+.33*(v-a(2))/(a(3)-a(2))-speed);
end
if gate>=.335,f=max(.335,speed);else,f=gate;end
end

% Xét riêng khi sấy ở chế độ 6. Chia mức của các bậc 3 và 5 cho biên độ cơ bản có chặn dưới để giữ thông
% tin tương đối khi tải sấy lớn.
function y=nac6(q,w,L,T,gate,bridge)
% TINH CHỈNH QUẠT KHI SẤY 6
% Dùng tỷ số dòng bậc 3 và 5 so với cơ bản để mô tả hình dạng phổ.
m=linear(q,6,w);r=.5*abs(q.J([3 5]))/max(1,abs(q.J(1)));
% Có sạc thì thêm tỷ số hài áp. Không sạc thì dùng mức áp để chọn điểm gần.
if T
    fp=[r abs(q.V([3 5]))/max(1,abs(q.V(1)))];anchors=w.anchors6_1;
else
    fp=[.25*q.u r];anchors=w.anchors6_0;
end
% dist là khoảng cách bình phương nhỏ nhất tới mẫu mốc cùng nhóm.
gap=w.fraction6(1);dist=min(sum((anchors-fp).^2,2));
as=norm(q.V(2:2:18))/max(1,abs(q.V(1)));
% trust giảm khi phổ khác xa mẫu mốc hoặc tỷ lệ hài áp chẵn lớn.
% Đây là trọng số phối hợp hai cách đọc điểm, không phải xác suất dự đoán đúng.
trust=exp(-.5*(dist/gap^2)^2)/(1+(as/((2-T)*gap))^2);
old=gate;
if ~T
    % Không sạc thì tính hai điểm từ dòng dư và hài áp, trộn theo trust.
    a=[rv(m.S) imag(m.V(2:4)) abs(m.E) 1];
    K=squeeze(w.read6_0_0(:,L+1,:));
    f=(m.u/w.u0(3))^1.5*w.fan(3,:);
    g=(K*a.')./max(1e-9,K(:,1:20)*f.');
    gate=g(1)+trust*(g(2)-g(1));old=g(1);
    % Khi được gọi từ trans, nhánh không sạc chỉ cần trả điểm này.
    if bridge,y=gate;return;end
end
% Trong đường nhận dạng thường, nếu quạt tắt thì dừng trước bước phân nấc.
if ~bridge&&gate<.335,y=gate;return;end
if T
    % Có sạc thì ước lượng phần hiệu chỉnh delta từ các hài áp chẵn.
    delta=m.G.*([rv(m.E) abs(m.E)]*w.s612_B);
    v=m.J-delta;
    x=[rv([v(1:4) zeros(1,6)]) .15*m.U rv(m.E(2:3)) .1*abs(m.E) .15*rv(m.V(2:4))];
    K=squeeze(w.read6_1_1(:,L+1,:));
    % F là các mẫu quạt theo mức áp. Chỉ giữ bốn hài lẻ đầu ở mỗi nửa vectơ.
    F=(m.u./w.u0(:)).^2.*w.fan+squeeze(w.s612_fc(:,1,:))+m.U(1)*squeeze(w.s612_fc(:,2,:));
    F(:,[5:10,15:20])=0;
    if ~bridge
        % Tính điểm dự phòng khi phép so hai nấc có đủ khoảng cách.
        b=w.s612_K(L+1,:);s=x*b.'+w.s612_b(L+1);t=F(2:3,:)*b(1:20).';
        if diff(t)>1e-6,old=max(.335,.835+.33*(s-mean(t))/diff(t));end
    end
else
    % Không sạc thì dùng biên độ hài chẵn để hiệu chỉnh dòng dư.
    delta=m.G.*(abs(m.E)*w.s602_B);
    x=[rv(m.S-delta) imag(m.V(2:4)) abs(m.E)];
    K=squeeze(w.read6_0_1(:,L+1,:));
    F=(m.u./w.u0(:)).*w.fan;
end
% Chiếu các mẫu quạt nấc 1 và 2 cùng dữ liệu hiện tại lên cùng trục.
b=K(:,1:20)*F(2:3,:).';dif=b(:,2)-b(:,1);v=K*[x 1].';
r=.835+.33*(v-mean(b,2))./max(1e-6,dif);
% Nếu hai mốc gần trùng nhau, dùng giá trị dự phòng thay vì chia cho số nhỏ.
if bridge,r(dif<=1e-6)=.835;else,r=max(.335,r);r(dif<=1e-6)=old;end
% Trộn hai điểm theo độ gần mẫu mốc đã tính ở đầu hàm.
y=r(1)+trust*(r(2)-r(1));
end
% Xét biến thiên của tín hiệu khi chuyển chế độ và suy ra phần hiệu chỉnh tương ứng.
function k=slope(w,d)
% Hệ số dịch ngưỡng thay đổi theo độ lệch của tâm sấy so với tắt sấy.
v=abs(w.inv(:,1)-w.inv(1,1));k=0;
% Sấy 4 và 5 có dấu ngược với sấy 2 và 6 theo quy tắc đã chốt.
if d==4||d==5,k=-.25*(v(d+1)/v(5))^.8;
elseif d==2||d==6,k=(v(d+1)/v(7))^.8;end
end
% Đổi điểm đèn và sạc thành trạng thái theo mốc 0,5. Phần chỉ mục 14 nhân trạng thái đèn cộng 7 nhân
% trạng thái sạc chọn đúng nhóm.
function p=trans(q,d,w,z)
% QUY ĐỔI SẤY 4 HOẶC 5 SANG MỐC THAM CHIẾU SẤY 6
% L và T chọn nhóm nền. C chứa ba tâm điểm quạt tắt, nấc 1, nấc 2.
L=z(2)>=.5;T=z(3)>=.5;g=14*L+7*T;C=[0,.67,1];
% r là tỷ số chênh lệch tâm dùng khi chuyển phần dư giữa hai chế độ.
r=(w.bridge(7,1)-w.bridge(1,1))/(w.bridge(d+1,1)-w.bridge(1,1));
v=zeros(1,3);
for k=1:3
    % Thử từng giả thiết về quạt, trừ phổ nền và mẫu quạt tương ứng.
    fan=(w.fan(k,1:10)+1i*w.fan(k,11:20))*(q.u/w.u0(k))^(1.5-.5*T);
    s=q.J(1:2:19)/q.s-w.bridge(d+1+g,:)-fan;
    % Dựng phổ tương đương ở sấy 6 rồi gọi nac6 với cờ bridge để lấy điểm phụ.
    a=q;a.J(:)=0;a.J(1:2:19)=q.u*(w.bridge(7+g,:)+r*s);
    a.I=a.J;a.I(1)=a.I(1)*exp(1i*pi/180*.35*(q.f-50));
    v(k)=nac6(a,w,L,T,0,true);
end
% Nội suy giữa hai mốc lân cận để lấy p. Đây là bằng chứng cho history.
m=C+slope(w,d)*v;j=1+(z(1)>=m(2));
p=v(j)+(z(1)-m(j))/max(.1,m(j+1)-m(j))*(v(j+1)-v(j));
end
% Đối chiếu phổ áp với những lượt trước thỏa điều kiện. Đếm các phiếu theo từng chiều rồi mới xét điều
% chỉnh quyết định quạt.
function [a,s]=history(q,h,x,w,p,s)
% HIỆU CHỈNH NGƯỠNG QUẠT THEO LỊCH SỬ
% Tiến một ô trong bộ nhớ vòng 512 vị trí và vô hiệu hóa nội dung cũ.
s.slot=mod(s.slot,512)+1;j=s.slot;s.valid(j)=false;
% Lấy lại d và cờ sạc từ mã. Lượt ẩn hoặc ngoài các chế độ cần xét thì trả ngay.
d=mod(h,7);t=mod(floor(h/7),2);
a=[h h 0 0 0];if h<0||~ismember(d,[2 4 5 6]),return;end
% Chuẩn hóa các hài áp 2–7 và giảm một nửa các bậc chẵn 2, 4, 6.
z=2200*q.V(2:7)/max(1,real(q.V(1)));z(1:2:5)=.5*z(1:2:5);
% Tách thành 12 tọa độ. Ghi lượt hiện tại trước khi tìm nhóm tương tự.
fp=rv(z);s.fp(j,:)=fp;s.valid(j)=true;
% Các mốc u và v ở đây dùng phát hiện điểm quạt lệch xa hai đầu.
u=.335;v=.165;
if d==6,u=.67;if t,u=.5;end,v=.5;elseif d==2&&t,u=.5025;end
% neg và pos ghi hướng lệch, không phải số lần quạt tắt và bật.
neg=-x/u>=1;pos=(x-1)/v>=1;
% Đổi chiều quy ước cho sấy 4 và 5 để có thể cộng phiếu giữa các chế độ.
if d==4||d==5,aux=neg;neg=pos;pos=aux;end
% elig đánh dấu lượt có thể xét bằng chứng phụ. wit dùng thêm điều kiện p.
elig=d==5||(d==4&&~t);wit=elig&&p<=-.6&&~pos;
% opp đánh dấu bằng chứng ngược ở sấy 2 và 6.
opp=(d==6&&x>.5)||(d==2&&x>.95);
% Ước lượng độ dịch ngưỡng theo chế độ sấy và trạng thái sạc.
k=slope(w,d);shift=-.835*k;
if d==6,shift=shift*(1+.075*(1-2*t));end
% sig đặt thang so sánh. r là sai khác tới ba tâm điểm quạt.
if d==6,sig=.16;elseif d==4,sig=.11;else,sig=.078;end
sig=sig*(1+.35*t);r=x-[0,.67,1];
% So hai giả thiết giữ nguyên và dịch tâm. Giới hạn đóng góp từng lượt trong ±2.
val=max(-2,min(2,log((sig^2+min(r.^2))/(sig^2+min((r-shift).^2)))));
% Mỗi hàng lưu 8 trường bằng chứng. Chỉ cộng những hàng hợp lệ có
% khoảng cách phổ áp nhỏ hơn 44, bao gồm lượt hiện tại nếu đủ điều kiện.
s.votes(j,:)=[neg pos elig wit opp neg||wit val*elig val];
m=s.valid&sum((s.fp-fp).^2,2)<44^2;
b=sum(s.votes(m,:),1);a(3:4)=b(1:2);
% Quy tắc cơ bản cần ít nhất 2 dấu âm và ít hơn 2 dấu dương.
basic=b(1)>=2&&b(2)<2;
% Quy tắc bổ sung xét cả bằng chứng phụ, tỷ lệ ủng hộ và dấu ngược.
extra=b(6)>=2&&b(2)<2&&2*b(4)>=b(3)&&b(5)<1&&b(7)>1e-7&&b(8)>1e-7;
% a(5) cho biết chỉ quy tắc bổ sung được kích hoạt.
a(5)=extra&&~basic;
if ~basic&&~extra,return;end
% Không đủ bằng chứng thì đã trả mã cũ. Nếu đủ, tính lại hai ngưỡng quạt.
lo=.335;hi=.835+max(-.165,min(.165,shift));
if d==2||d==6
    lo=.335+shift;if d==6&&t,lo=.335+.825*shift;end
    hi=.835+shift;
end
% N17 chỉ áp dụng quy tắc cơ bản. T18 còn xét điều chỉnh riêng cho sấy 4, 5.
if basic,a(1)=mod(h,28)+28*((x>=lo)+(x>=hi));end
if (d==4||d==5)&&~t
    b0=min(.165,shift);hi=.835+(b0+.5*(k*max(-1,min(0,p))-b0));
end
% mod(h,28) giữ nguyên đèn, sạc và chế độ sấy. Chỉ thay phần 28 × nấc quạt.
a(2)=mod(h,28)+28*((x>=lo)+(x>=hi));
end
