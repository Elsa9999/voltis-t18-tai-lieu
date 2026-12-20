# Công cụ · Tạo gói và tài liệu   /   Bản 19/12   /   bundle.py
# Đọc thư mục ui, thay biểu tượng, ghép CSS và đóng gói thành assets.mjs. Khi sửa giao diện, chỉnh tệp nguồn và tạo lại gói trên bản làm việc.
# Khi tạo lại đầu ra, cần đúng thư mục đầu vào và phiên bản tương ứng. Không trộn tệp sinh tự động với dữ liệu đo gốc.
"""Đóng gói tài nguyên tại chỗ. Chạy với Python 3.10 trở lên."""
from pathlib import Path
import base64, hashlib, json, re
# Tạo base từ các thành phần Path.
base = Path(__file__).resolve().parent
ui = base / 'ui'
files = {}
# Đọc tên biểu tượng hiện có trước khi thay chỗ dành sẵn trong HTML. Báo lỗi sớm nếu giao diện tham chiếu biểu tượng không tồn tại.
symbols = set(re.findall(r'id="([^"]+)"', (ui/'icons.svg').read_text('utf8')))
def icon(m):
    k = m[1]
    if k not in symbols: raise ValueError('Chưa có biểu tượng '+k)
    return f'<svg class="ico" aria-hidden="true"><use href="/icons.svg#{k}"/></svg>'
# Ảnh và phông chữ phải giữ đúng từng byte nên dùng Base64. Văn bản có thể đóng gói trực tiếp ở UTF-8.
for f in sorted(ui.iterdir()):
    if not f.is_file() or f.name=='inside.css': continue
    if f.suffix in ('.woff2','.webp','.png'):
        text = base64.b64encode(f.read_bytes()).decode('ascii')
    elif f.suffix in ('.js','.css','.svg','.html','.txt'):
        # inside.css được ghép vào style.css để trình duyệt không phải tải hai tệp riêng. assets.mjs là kết quả sinh ra từ nguồn trong ui.
        text = f.read_text('utf8')
        if f.suffix=='.html': text = re.sub(r'\{\{([a-z0-9-]+)\}\}',icon,text)
        if f.name=='style.css': text += '\n'+(ui/'inside.css').read_text('utf8')
    else:
        raise ValueError(f.name)
    files['/'+f.name] = text
(base/'assets.mjs').write_bytes(('export const files='+json.dumps(files,ensure_ascii=False,separators=(',',':'))+';\n').encode('utf8'))
# Mỗi vòng cập nhật code theo thứ tự của tập đầu vào.
for code in ['worker.mjs','dryer.mjs','notify.mjs','archive.mjs','mqtt.mjs']:
    local=base/code
    if b'\r' in local.read_bytes(): local.write_bytes(local.read_text('utf8').encode('utf8'))
hashes={f:hashlib.sha256((base/f).read_bytes()).hexdigest() for f in ('worker.mjs','dryer.mjs','notify.mjs','archive.mjs','mqtt.mjs','assets.mjs')}
(base/'module_hash.json').write_bytes((json.dumps(hashes,indent=2)+'\n').encode('utf8'))
print(len(files),'files',sum((base/f).stat().st_size for f in hashes),'bytes')
