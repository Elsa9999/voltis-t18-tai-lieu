# Đọc 8.249 bản ghi ADC

[Tải ADC-A-H.npz, 122.544.463 byte](https://github.com/Elsa9999/voltis-t18-tai-lieu/releases/download/t18-hs-2026-12-26/ADC-A-H.npz) · [Nhãn và mã kiểm tra](labels.csv) · [Thứ tự đợt](chronology.csv)

Tên mảng là **adc**, kích thước 8249 × 4000 × 3, số nguyên có dấu 16 bit. Mỗi bản ghi gồm 4.000 cặp áp–dòng trong hai giây danh định. Ba cột lần lượt là thông tin thời gian lấy mẫu (µs), mã ADC điện áp, mã ADC dòng điện. Đơn vị của hai cột tín hiệu là số đếm ADC.

Ví dụ kiểm tra Hình 2.1 từ thư mục samples.

~~~python
import csv
import numpy as np
with open("labels.csv", encoding="utf-8-sig", newline="") as f:
    labels = list(csv.DictReader(f))
with np.load("ADC-A-H.npz", allow_pickle=False) as f:
    a = f["adc"]
for i in (6833, 6755):
    assert int(labels[i]["i"]) == i
    print(i, labels[i]["ep"], labels[i]["fltd"], a[i].shape)
    print(a[i, :5, 2])  # Năm mẫu đầu của kênh dòng, đơn vị đếm ADC
~~~

Kết quả lần lượt là đợt D, mã 2000 và đợt D, mã 0100. Để kiểm tra cả tệp trước khi tính toán, đối chiếu SHA-256 với giá trị sau.

~~~
98d326ab994e529ac5f4fbeaca76869794c7ebaa69b18b16bcfc9b20f269bacc
~~~
