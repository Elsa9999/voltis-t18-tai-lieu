"""Kiểm tra đường xử lý T18 bằng một tín hiệu tổng hợp, không cần bo đo."""
from pathlib import Path
import sys
import hashlib
import numpy as np

root = Path(__file__).resolve().parent
sys.path.insert(0, str(root / 'T18'))
from relay18_online import Monitor, fmt


def main():
    for name in ('LOCK-T18.json', 'T18/weights.npz', 'T18/transfer.npz'):
        print(hashlib.sha256((root / name).read_bytes()).hexdigest(), name)
    # 2 giây, 2.000 mẫu/giây. Cột điện áp ở đây là mã ADC giả lập.
    adc = np.zeros((4000, 3), dtype='<i2')
    adc[:, 1] = np.rint(2200 * np.sin(2 * np.pi * 50 * np.arange(4000) / 2000))
    monitor = Monitor()
    first = monitor.push(adc)
    repeated = monitor.push(adc)
    monitor.reset()
    if first['duplicate'] or not repeated['duplicate'] or first != monitor.push(adc):
        raise RuntimeError('Lỗi khi thử bản ghi lặp hoặc khởi tạo lại bộ nhớ.')
    print('Mã T18 từ tín hiệu giả lập', fmt(first['t18']))
    print('Đạt kiểm tra đọc hệ số, nhận bản ghi lặp và khởi tạo lại.')


if __name__ == '__main__':
    main()
