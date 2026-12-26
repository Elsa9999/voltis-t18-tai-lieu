function run_t18(sets)
% MATLAB · Phân tích tín hiệu   /   run_t18.m
% Mục đích · Đọc tín hiệu theo lịch và xuất một hàng CSV cho từng lượt mới. Giữ bộ nhớ trong một nhóm rồi
% đặt lại khi chuyển nhóm.
% Đầu vào · Lịch các nhóm mẫu, bộ hệ số MAT và tệp tín hiệu đã ghi trên tủ.
% Đầu ra · Bảng dự đoán theo từng lượt. Đây là hàm khởi chạy để phát lại số đo trong MATLAB.
% Bắt đầu từ tệp này. MATLAB phát lại tín hiệu thu từ tủ, các bước chấm nhãn đặt được tách riêng.
% PHÁT LẠI DỮ LIỆU ĐO ĐỂ KIỂM TRA T18 TRÊN MÁY TÍNH
% Mỗi lượt dài 2 giây. Đầu vào chỉ gồm mẫu ADC, lịch phát lại và hệ số.
% Nhãn thiết bị được giữ riêng đến bước chấm điểm bằng compare_mat.py.
%
% Cách chạy trên bản sao đã chuẩn bị bằng matlab/export_mat.py
%   run_t18              chạy cả ba cách đánh giá
%   run_t18({'site'})    chỉ chạy phép tách nơi đo
% Kết quả ghi vào check/mat/mat_<tên phép thử>.csv, thay nội dung cũ.
% Run without labels. Only benchmark/reset schedules select the model outside t18_predict.
% ref dùng bộ hệ số A–G, site tách nơi đo, session tách đợt đo.
% Mỗi cấu hình đọc lại cùng 8.249 lượt. Không cộng ba lần thành số lượt mới.
if nargin<1,sets={'ref','site','session'};end
% Đi từ đường dẫn của hàm lên hai cấp để tìm thư mục gốc của bộ mã.
% Nhờ vậy việc đọc tệp không phụ thuộc vào thư mục hiện tại của MATLAB.
root=fileparts(fileparts(mfilename('fullpath')));
D=fullfile(root,'check','mat');
% Đọc riêng từng lịch để thay hệ số và đặt lại bộ nhớ đúng ranh giới.
for c=1:numel(sets)
    k=sets{c};
    % Mỗi dòng trong lịch có tên bộ hệ số và số lượt liên tiếp dùng bộ đó.
    % Ví dụ schedule{1}{group} là tên tệp chưa có đuôi .mat.
    file=fopen(fullfile(D,[k '.txt']),'r');
    schedule=textscan(file,'%s %f');fclose(file);
    % Mở lại từ byte đầu cho mỗi cấu hình. Dữ liệu lưu byte thấp trước.
    adc=fopen(fullfile(root,'samples','signal.bin'),'rb','ieee-le');
    % Ký hiệu 'w' tạo CSV mới. Phép kiểm sau đó phát hiện lỗi mở tệp.
    out=fopen(fullfile(D,['mat_' k '.csv']),'w');
    assert(adc~=-1 && out~=-1)
    % i là chỉ số gốc, reason là cờ chất lượng, d là chế độ máy sấy.
    % g4c, n17 và t18 lần lượt là mã ban đầu, trung gian và cuối.
    % forced phục vụ phân tích cả lượt bị ẩn. Khi chấm phải dùng cột t18.
    % neg, pos, extra mô tả lịch sử. f là tần số lưới và u là tỷ số áp.
    % x, lamp, pc là điểm quạt, đèn, sạc. p là điểm phụ cho sấy 4 và 5.
    fprintf(out,'i,reason,d,g4c,n17,t18,forced,neg,pos,extra,f,u,x,lamp,pc,p\n');
    % Chỉ số CSV bắt đầu ở 0. MATLAB đánh số phần tử mảng từ 1.
    ix=0;tic;
    for group=1:numel(schedule{1})
        % Nạp hệ số một lần khi vào nhóm. s rỗng tương ứng khởi động lạnh.
        % Trong cùng nhóm phải truyền s từ lượt trước sang lượt sau.
        w=load(fullfile(D,[schedule{1}{group} '.mat']));s=[];
        for i=1:schedule{2}(group)
            % Ba giá trị int16 mỗi thời điểm là độ lệch thời gian (µs), áp và dòng.
            % Áp và dòng ở đây là số đếm ADC. Một lượt chiếm 3 × 4.000 × 2 byte.
            % Đọc 3 hàng rồi chuyển vị để raw có 4.000 hàng và 3 cột.
            % Đọc ba hàng, 4.000 cột rồi chuyển vị thành 4.000 hàng, mỗi hàng giữ đúng một bộ ba số có
            % dấu.
            raw=fread(adc,[3,4000],'*int16').';
            % a chứa quyết định hiện tại. s nhận lại bộ nhớ đã cập nhật.
            % Dữ liệu gốc ở đây phải là lượt mới, khác lần gọi lặp có chủ đích bên dưới.
            [a,s]=t18_predict(raw,w,s);assert(~a.duplicate)
            % Gửi lại ba lượt đầu và lượt cuối nhóm để kiểm tra chống tính trùng.
            % Cùng tín hiệu phải trả cùng mã và cờ lỗi, không cộng thêm phiếu lịch sử.
            if i<=3 || i==schedule{2}(group)
                [b,s]=t18_predict(raw,w,s);
                % Đưa lại cùng một lượt. Mã và lý do phải giữ nguyên nhưng chương trình cần báo đây là
                % lượt lặp.
                assert(b.duplicate && a.t18==b.t18 && a.reason==b.reason)
            end
            % Ghi đúng một hàng cho mỗi lượt gốc. Giữ 17 chữ số có nghĩa khi
            % xuất số thực để so sai lệch nhỏ với chương trình Python.
            fprintf(out,'%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n',...
             ix,a.reason,a.d,a.g4c,a.n17,a.t18,a.forced,a.neg,a.pos,a.extra,a.f,a.u,a.x,a.lamp,a.pc,a.p);
            ix=ix+1;
        end
        % In tên phép thử, nhóm, số lượt tích lũy và thời gian chạy tính bằng giây.
        fprintf('%s %d %d %.2f s\n',k,group,ix,toc);
    end
    % Đọc thử thêm một giá trị để phát hiện dữ liệu dư ngoài lịch.
    % Đồng thời yêu cầu đủ 8.249 lượt trước khi đóng hai tệp.
    assert(isempty(fread(adc,1,'*int16'))&&ix==8249)
    fclose(adc);fclose(out);
end
end
