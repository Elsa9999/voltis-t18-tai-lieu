# Mô hình · Nhận dạng tải   /   fit_kernel.py
# Mục đích · Ước lượng các hệ số trên dữ liệu học. Khi kiểm chứng tách nơi, dữ liệu nơi được giữ lại chỉ
# được dùng sau bước khớp hệ số.
# Đầu vào · Đặc trưng từ bản ghi, nhãn tải đã đặt và nhóm dữ liệu được phép dùng để khớp.
# Đầu ra · Ma trận và hệ số chấm điểm. Chỗ dùng nhãn trong tệp này thuộc giai đoạn huấn luyện trên máy
# tính.
# Ở cấu hình cố định, hệ số được khớp từ A đến G. Đợt H đã được xem xét khi chọn quy tắc.
"""Fit the released T18 profile (A through G). No experiment search, disk cache or labels at prediction time.
Original function names are prefixed by the research module to resolve name collisions.
A, B, C are site 0, D and E site 1, F and G site 2.
The function support6_train returns the 72 numeric arrays of the G4C backend.
The 84 complex templates for transfer are calculated in refit.py.
"""
import dataclasses as dc
from functools import lru_cache
import numpy as np

# Các chuỗi cấu hình đã chọn cho bộ hệ số A–G. Không chọn lại cấu hình theo kết quả đợt đang kiểm tra.
BASE = ['base_b6_1.0_speed_0.25_0.0_5.0_21', '0.0-4-V_linear_2.0_all_1.0_0.25_5.0_2']
CHOICE = {(2, 0): (1, 2), (2, 1): (1, 2), (6, 0): (2,), (6, 1): (2,)}
CUT = np.array([0.0, 0.67, 1.0],dtype='float64')
D2 = (('1.0-4-0.1-0.0-0.0_1.0_4.0_5.0_21', '1.0-4-0.1-0.0-0.0_1.5_4.0_5.0_21', '1.0-4-1.0-0.0-0.0_1.5_1.0_2.0_21', '1.0-4-0.5-0.1-0.0_1.5_4.0_20.0_21'), ('1.0-4-0.075-0.4-0.15_1.5_4.0_5.0_21', '0.0-4-0.1-0.4-0.25_1.0_4.0_5.0_21', '1.0-4-0.1-0.1-0.15_1.5_16.0_2.0_2', '0.0-10-0.1-0.1-0.0_1.5_16.0_5.0_2'))
DSET = np.array([1, 3, 5],dtype='int64')
EVEN = np.array([2.0, 4.0, 6.0, 8.0, 10.0, 12.0, 14.0, 16.0, 18.0],dtype='float64')
H = np.array([1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 17.0, 18.0, 19.0],dtype='float64')
HF = [1, 3, 4, 5]
HFZ = np.array([False, True, False, True, True, True, False],dtype='bool')
ODD = np.array([1.0, 3.0, 5.0, 7.0, 9.0, 11.0, 13.0, 15.0, 17.0, 19.0],dtype='float64')
OPTIONS = {2: [5, 5], 6: [3, 3]}
SET = [('abs', '46', 2500.0, True, 'all', 0.5), ('combined', '46', 100.0, False, 'all', 0.5)]
cfg = {0: ('i', 0.7, 0.0, 0.0, 0.0, 4.0, 0.0, 'pair'), 2: ('sU', 1.5, 0.0, 0.1, 0.0, 0.3, 0.0, 'pair'), 6: ('sU', 1.5, 0.8, 0.0, 0.0, 200.0, 0.0, 'direct')}


# Ở asymmetry_exponent, đầu vào gồm pc. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def asymmetry_exponent(pc):
    return 1.0 if pc else 1.5


# Tạo các cột của ma trận đầu vào. Khi chuyển sang dự đoán cần ghép cùng đặc trưng, đúng thứ tự và cùng
# cách chuẩn hóa.
def asymmetry_feature(x, pc):
    return np.c_[loworder_feature(x, pc), abs(x[2]) * (0.1 if pc else 1.0)]


# Ước lượng đặc điểm bất đối xứng trên phần dữ liệu học. Khi đánh giá tách nơi, không được dùng nhãn nơi
# giữ lại để điều chỉnh bước này.
def asymmetry_train(q, y, e, corr):
    w = conditional_heater_train(q, y, e, corr)
    a = y % 7 == 6
    m = physical_linearize(q.take(a), y[a] % 7, w['inv'])
    u = m[7]
    for pc in [0, 1]:
        X = asymmetry_feature(m, pc)
        fan = w['fan'].copy()
        if pc:
            fan[:, 4:10] = 0.0
            fan[:, 14:] = 0.0
        mu, C, n = heater_stats(X, u, y[a], e[a], fan, w['u0'], asymmetry_exponent(pc))
        B, K = heater_glm(heater_mix(C, n, 'T'), fan, 5.0)
        key = f'fan6_t{pc}_'
        w[key + 'mu'] = mu[pc::2]
        w[key + 'B'] = B[pc::2]
        w[key + 'K'] = K[pc::2]
    return w


# Ước lượng và trừ phần dòng liên quan đến tải sinh nhiệt, sau đó ghép các biến dùng phân biệt quạt ở
# nhánh sấy 2.
def axis2_basic_design(m, config):
    kind, n, alpha, beta, gamma = config
    J, V, E, S, G, U, g, u, p = m
    Y = J - kind * G * V
    X = lab_rv(Y)
    X[:, n:10] = 0.0
    X[:, 10 + n:] = 0.0
    if alpha:
        X = np.c_[X, alpha * U]
    if beta:
        X = np.c_[X, lab_rv(E) * beta, abs(E) * beta]
    if gamma:
        X = np.c_[X, lab_rv(V[:, 1:4]) * gamma]
    return X


# Ước lượng tham số của nhánh từ tập học. Giữ các lượt dùng để đánh giá ở bên ngoài phần khớp hệ số này.
def branch9_train(q, y, e, c):
    return inner_bank_fit_bank(q, y, e, c, CHOICE)


# Biến đổi Fourier cho tín hiệu thực.
def bridge_foldodd(z, n=128, linear=False):
    a = np.zeros((len(z), 20), complex)
    a[:, 1::2] = z[:, ::2]
    zt = np.fft.irfft(a, n=n)
    if linear:
        zt = zt * np.sign(np.cos(2 * np.pi * np.arange(n) / n))[None]
    else:
        zt = abs(zt)
    return np.fft.rfft(zt, axis=1)[:, 2:20:2]


# Tìm hệ số giúp so phần phổ ở các chế độ sấy khác nhau. Hệ số này thuộc giai đoạn học, không được tính
# lại trên tủ mỗi lần đo.
def bridge_learn_k(z, b, y, e, method='head', p=1.0):
    A = z[:, 1::2]
    c = np.ones((7, 9), complex)
    # Xử lý lần lượt di theo HF.
    for di in HF:
        idx = np.flatnonzero(y == di)
        lab_check(len(idx) > 0, 'missing dryer-only reference')
        w = lab_mass(y[idx], e[idx])
        a = -(w @ A[idx])
        t = w @ b[idx]
        k = a[0] / t[0]
        if method == 'head':
            c[di] = k
        elif method == 'angle':
            c[di] = abs(k) * np.exp(1j * np.angle(k) * H[1::2] / 2)
        elif method == 'mag':
            c[di] = abs(k)
        elif method == 'inv':
            c[di] = abs(k) * np.exp(1j * np.angle(k) * 2 / H[1::2])
        elif method == 'ls':
            val = a * t.conj() / np.maximum(abs(t) ** 2, 0.01)
            weight = abs(t) ** 2 / (abs(t) ** 2 + (t[0] * p / 10).__abs__() ** 2)
            c[di] = k + (val - k) * weight
        elif method == 'raw':
            c[di] = a * t.conj() / np.maximum(abs(t) ** 2, 0.01)
        else:
            raise ValueError(method)
    return c


# Tính thành phần đối xứng hoặc hiệu chỉnh của đặc trưng trung gian trước khi ghép vào bộ hệ số.
def bridge_numerator(j, deg, n=128):
    z = bridge_rotor_deform(j, deg)
    b = bridge_foldodd(z, n)
    return (z, b)


# Ước lượng góc từ thành phần bậc hai. Chia góc cho hai để quy về mốc góc của thành phần cơ bản, sau đó
# xoay dãy hài theo lựa chọn.
def bridge_rectify(z, b, d, k, which='H2'):
    a = z[:, 1::2]
    ang = 0.5 * np.angle(-a[:, 0] / k[d, 0])
    if which == 'V':
        ang *= 0.0
    if which == 'J':
        ang = np.angle(z[:, 0])
    if which == 'M':
        ang = 0.5 * np.angle(-a[:, 0])
    x = (a / k[d] + b) * np.exp(-1j * H[1::2] * ang[:, None])
    return x


# Tính hàm mũ · đổi độ sang radian.
def bridge_rotor_deform(j, k=0.0, alpha=0.0):
    return j * np.exp(-1j * np.deg2rad(k / H + alpha * H))


# Tạo tín hiệu đối chiếu cho bộ sạc. Mức công suất sạc thay đổi giữa các lần thu nên cần xem cùng đặc
# trưng dạng sóng.
def charge2_lamp_power(q, y, e, policy='all'):
    ix = (y % 7 == 0) & (y // 7 % 2 == 0)
    if policy == 'alone':
        ix &= y < 28
    if policy == 'F1':
        ix &= y < 56
    L = y[ix] // 14 % 2
    w = lab_mass(y[ix], e[ix])
    X = q.J()[ix, 0].real * q.u[ix]
    m, p = heads_means(X[:, None], w, L, 2)
    lab_check((p > 0).all())
    return m[1, 0] - m[0, 0]


def charge2_response(q, lt, plaw, powv=2.0, u0=1.0):
    return charge2_va(q) - lt * plaw / u0 ** 2 * (u0 / np.maximum(0.5, q.u)) ** powv


def charge2_va(q):
    return q.J()[:, 0].real / np.maximum(0.5, q.u)


# Nhân theo biểu thức q.J()[:, 0].real * q.u.
def charger0_energy(q):
    return q.J()[:, 0].real * q.u


# Lập mốc sạc khi sấy tắt. Cần tách ảnh hưởng của đèn để thành phần của đèn không bị quy thành sạc.
def charger0_fit_off(q, y, e):
    k = y % 7 == 0
    g = y[k] // 7 % 4
    r = charger0_energy(q.take(k))
    w = lab_mass(y[k], e[k])
    m, n = heads_means(r[:, None], w, g, 4)
    lab_check((n > 0).all())
    # Tổ chức lại dãy số thành mảng. Các chiều mới phải khớp cách sắp xếp của nguồn ban đầu.
    center = m[:, 0].reshape(2, 2)
    gap = np.diff(center, axis=1).ravel()
    lab_check((gap > 0.0).all(), 'positive laptop contribution')
    return np.c_[center[:, 0], gap * (2.0 / 3.0)]


# Khởi tạo từ bộ hệ số liên quan đến tính bất đối xứng. Thay các khóa dành riêng cho bước cũ trước khi
# lưu hệ số phục vụ trường hợp sạc.
def charger0_train(q, y, e, corr):
    w = asymmetry_train(q, y, e, corr)
    for tag in ('motion_w', 'motion_b'):
        del w[tag]
    w['offT'] = charger0_fit_off(q, y, e)
    return w


def chargeterms_feature(j, d, k):
    return demirror_getvars(j, None, d, k, 'H2', 1.0, 0.0, 'even', j, 'odd')


# Đưa đầu vào về mảng NumPy.
def chargeterms_fit(X, y, e, u, blend=0.0625, reg=40.0, ratio=0.75):
    w = lab_mass(y, e)
    d = y % 7
    u0 = w @ u
    obj = y // 7 % 2 + chargeterms_power_shift(u, u0, y // 14 % 2, ratio)
    g = hflt_group_values(y, 'LF')
    terms = light4_moments(X, w, g, obj[:, None])
    P, b, S = light4_solve(*terms, blend, 1.0, reg)
    n = np.arange(7) * 6
    K = np.zeros((7, X.shape[1]))
    K[HFZ] = P[S[n[HFZ]], :, 0]
    offs = b[n[:, None] + np.arange(4)[None, :], 0]
    for k in range(4):
        lab_check(np.all(S[n[HFZ] + k] == S[n[HFZ]]))
    return dict(tc=K, ti=offs, tu=np.asarray(u0))


# Nhân theo biểu thức ratio * lamp * ((u0 / np.maximum(0.5, u)) ** 2 - 1.0).
def chargeterms_power_shift(u, u0, lamp, ratio=0.75):
    return ratio * lamp * ((u0 / np.maximum(0.5, u)) ** 2 - 1.0)


# Phần conditional_heater_options xét riêng máy sấy. Theo nhánh được chọn và giá trị trả về để biết thành
# phần nào của kết quả thay đổi.
def conditional_heater_options(di, t):
    if di == 2:
        if not t:
            return (('std', 1.0, 0.1, 0.0, 'amp'), None, 5.0, 'pair')
        return (('none', 0.1, 0.1, 0.0, 'amp'), None, 0.3, 'pair')
    if di == 6:
        return (('std', 1.0, 0.5, 0.5, 'amp'), 'mean' if t else 'weighted', 2.0 if t else 250.0, 'direct')
    raise KeyError(di)


# Tách các điều kiện hoạt động của máy sấy vì một quan hệ tuyến tính duy nhất khó bao quát mọi chế độ.
def conditional_heater_train(q, y, e, corr):
    w = counterfactual_train(q, y, e, corr)
    d = y % 7
    m = physical_linearize(q, d, w['inv'])
    u = m[7]
    r = np.array([np.mean(m[6][d == k]) for k in range(7)])
    for di in [2, 6]:
        for key in ['_center', '_scores', '_gram']:
            del w[f'f{di}' + key]
        for t in [0, 1]:
            mode, how, reg, method = conditional_heater_options(di, t)
            x = heater_pool_full_cov(m, r, mode)
            M, C, n = heater_pool_cov_by_d(x, u, y, e, w['fan'], w['u0'], 1.5)
            if how is None:
                cov = heater_mix(C[di], n[di], 'T')
            else:
                S, T = heater_pool_share(C, n, 1.0, r, '26', 'T', how)
                sc = np.ones(x.shape[-1])
                sc[:20] = max(0.05, r[di])
                cov = 0.65 * S[di] + 0.35 * T * sc[None, None, :] * sc[None, :, None]
            B, K = heater_glm(cov, w['fan'], reg)
            k = f'fan{di}_t{t}_'
            w[k + 'mu'] = M[di][t::2]
            w[k + 'B'] = B[t::2]
            w[k + 'K'] = K[t::2]
    return w


# Chuẩn bị thành phần cho tình huống máy sấy ở mức 6. Dòng máy sấy lớn nên cần xem những sai khác nhỏ
# giữa các cấu hình tải đi kèm.
def contrast6_codebook(m, fit, order, pow0):
    a, U, K = fit
    u = m[7]
    P = (u / U) ** pow0
    x = P[:, :, None] * a[None]
    if K is not None:
        V = lab_rv(m[1][:, 1:4])
        x += np.einsum('ij,kjl->ikl', np.c_[np.ones(len(u)), (u - 1.0) * 2200, V][:, :K.shape[1]], K)
    x[:, :, order:10] = 0
    x[:, :, 10 + order:] = 0
    return x


def contrast6_mat(n, B, W, weight, lshare, reg):
    C = B + (weight - 1.0) * W
    a = np.average(C, axis=0, weights=n)
    return C * lshare + (1.0 - lshare) * a[None] + reg * np.eye(C.shape[1])


# Đưa đầu vào về mảng NumPy · giải hệ tuyến tính. Trả theo thứ tự (A, U, K).
def contrast6_sig(q, y, e, w, prior, k):
    A = np.asarray(w['fan'])
    U = w['u0']
    if prior == 'b6':
        return (A, U, None)
    h = y % 28 == 0
    u = q.u[h]
    f = y[h] // 28
    j = heads_signal(q.take(h), y[h] % 7)[0][:, ::2]
    V = lab_rv(q.V[h][:, 2:7:2] / u[:, None])
    states = []
    for kf in range(3):
        a = f == kf
        wt = lab_mass(y[h][a], e[h][a])
        x = (u[a, None] - 1.0) * 2200
        if prior == 'spectral':
            x = np.c_[x, V[a]]
        v = lab_rv(j[a]) - (u[a, None] / U[kf]) ** k * A[kf]
        mx = wt @ x
        my = wt @ v
        z = x - mx
        # Giải hệ tuyến tính và lưu kết quả vào B.
        B = np.linalg.solve(z.T * wt @ z + np.eye(z.shape[1]) * 30 ** 2, z.T * wt @ (v - my))
        states.append(np.r_[(my - mx @ B)[None], B])
    K = np.array(states)
    K = K - K[:1]
    return (A, U, K)


# Chọn theo điều kiện trên mảng. Trả theo thứ tự (mu, n, B, W).
def contrast6_terms(x, f, y, e, mode, pc):
    a = y // 28
    l = y // 14 % 2
    if mode == 'all':
        p = np.ones(len(y), bool)
    else:
        p = a > 0
    x = x[p]
    f = f[p]
    y = y[p]
    e = e[p]
    l = l[p]
    a = a[p]
    w = lab_mass(y, e)
    if mode == 'down':
        w *= np.where(a == 0, 0.25, 1.0)
        w /= w.sum()
    r = x.copy()
    r[:, :20] -= f[np.arange(len(x)), a]
    mu, n = heads_means(r, w, l, 2)
    b = r - mu[l]
    per, ne = heads_means(b, w, 3 * l + a + 6 * e, 42)
    within = b - per[3 * l + a + 6 * e]
    B = np.zeros((2, x.shape[1], x.shape[1]))
    W = np.zeros_like(B)
    for h in [0, 1]:
        ids = l == h
        B[h] = b[ids].T * (w[ids] / n[h]) @ b[ids]
        W[h] = within[ids].T * (w[ids] / n[h]) @ within[ids]
    return (mu, n, B, W)


# Khởi tạo bộ hệ số từ các thành phần đã tách rồi xét thêm trường hợp thay đổi giả định. Biến y là nhãn
# đặt của dữ liệu dùng để tính hệ số.
def counterfactual_train(q, y, e, corr):
    w = isolate_train(q, y, e, corr)
    d = y % 7
    j, v, u, s = heads_signal(q, d)
    a = np.flatnonzero(~HFZ[d])
    templ, U = pseudo_basefan(j, u, a, y, e)
    w['fan'] = templ
    w['u0'] = U
    m = physical_linearize(q, d, w['inv'])
    for di, (key, p, split, blend, prior, alpha, direction, method) in cfg.items():
        X = pseudo_matrix(m, key)
        mu, (B, H) = pseudo_model(X, templ, U, p, y, e, u, a, alpha, split, blend, prior, direction)
        w[f'f{di}_center'] = mu[di::7]
        w[f'f{di}_scores'] = B[di::7]
        w[f'f{di}_gram'] = H[di::7]
    for p in ['f0', 'f2', 'f6']:
        for suff in ['_w', '_b']:
            del w[p + suff]
    return w


# Lấy góc pha của số phức · đổi độ sang radian · tính hàm mũ.
def demirror_fixed(z, b, d, k, frame='M', cut=1.0, shift=0.0, mode='even'):
    a = z[:, 1::2]
    ang = 0.5 * np.angle(-a[:, 0])
    if frame == 'H2':
        ang = 0.5 * np.angle(-a[:, 0] / k[d, 0])
    if frame == 'J':
        ang = np.angle(z[:, 0])
    if frame == 'blend':
        ang = 0.25 * np.angle(-a[:, 0]) + 0.5 * np.angle(z[:, 0])
    if frame == 'V':
        ang *= 0.0
    ang += np.deg2rad(shift)
    o = z[:, ::2] * np.exp(-1j * ang[:, None] * ODD[None, :])
    e = a / k[d] * np.exp(-1j * ang[:, None] * EVEN[None, :])
    if cut == 0:
        return bridge_rectify(z, b, d, k, frame)
    if mode == 'even':
        A, B = demirror_signs(cut)
        x = o @ A + o.conj() @ B
        if cut == 1.0:
            return x + e
        X, Y = demirror_restr(cut)
        return x + e @ X + e.conj() @ Y
    if mode == 'time':
        theta = np.linspace(-0.5 * np.pi * cut, 0.5 * np.pi * cut, 32)
        y = (e @ np.exp(1j * EVEN[:, None] * theta[None, :]) + o @ np.exp(1j * ODD[:, None] * theta[None, :])).real
        return (y - y.mean(1, keepdims=True)) / 4.0
    raise ValueError(mode)


# Lấy biến sau bước quy về cùng chiều và đưa số phức về dạng đặc trưng thực để ghép với các cột khác.
def demirror_getvars(z, b, d, k, frame, cut, shift, mode, j, version):
    x = demirror_fixed(z, b, d, k, frame, cut, shift, mode)
    if np.iscomplexobj(x):
        x = lab_rv(x)
    impulse = lab_rv(j[:, ::2])
    amp = abs(j[:, ::2])
    if version == 'core':
        return x
    if version == 'small':
        return np.c_[x[:, :4], x[:, 9:13]]
    if version == 'odd':
        return np.c_[x, 0.15 * impulse]
    if version == 'io':
        return np.c_[x, 0.035 * impulse]
    if version == 'amp':
        return np.c_[x, 0.15 * impulse, 0.1 * amp]
    if version == 'slow':
        return np.c_[x, 0.05 * impulse, 0.05 * amp]
    if version == 'cl':
        return np.c_[x, lab_rv(bridge_rectify(z, b, d, k, frame))]
    raise ValueError(version)


# Ở demirror_restr, đầu vào gồm cut. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
@lru_cache(maxsize=16)
def demirror_restr(cut):
    h = EVEN[None, :]
    n = EVEN[:, None]
    avg = np.sinc(h * cut / 2) * np.sinc(n * cut / 2)
    return ((np.sinc((h - n) * cut / 2) - avg).T, (np.sinc((h + n) * cut / 2) - avg).T)


# Ở demirror_signs, đầu vào gồm cut. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
@lru_cache(maxsize=32)
def demirror_signs(cut):
    h = ODD[None, :]
    n = EVEN[:, None]
    c = np.sinc((h - n) * cut / 2)
    d = np.sinc((h + n) * cut / 2)
    if cut != 1:
        avg = np.sinc(h * cut / 2) * np.sinc(n * cut / 2)
        c -= avg
        d -= avg
    return (c.T, d.T)


# Tính hàm mũ · lấy góc pha của số phức.
def edge4_edge_design(j, d, coef):
    z = bridge_rotor_deform(j, 4.0)
    h = lab_rv(demirror_fixed(z, None, d, coef, 'J', 1.0))
    co = lab_rv((j * np.exp(-1j * np.angle(j[:, :1]) * H[None, :]))[:, ::2])
    return np.c_[h, 0.15 * co]


# Chọn theo điều kiện trên mảng · nhân và cộng theo các trục được chỉ định · giải hệ tuyến tính.
def edge4_fit_aux(q, t, e, c, pool=0.25, share=0.1, reg=5.0):
    d = t % 7
    j = edge4_unpack(q, d, c)
    z, b = bridge_numerator(j, 4.0)
    coef = bridge_learn_k(z, b, t, e, 'inv')
    x = edge4_edge_design(j, d, coef)
    mu, Z, n = pool4_stats(x, t, e, 'g', 'speed')
    k = np.arange(28)
    D = np.empty((4, x.shape[1]))
    inter = np.empty(4)
    for r in range(4):
        weights0 = np.where(k // 4 == 4, 1.0, pool) * np.where(k % 4 == r, 1.0, share)
        lab_check(n[r + 16] > 0 and weights0 @ n > 0, 'insufficient source support')
        weights0 /= weights0 @ n
        C = np.einsum('n,nij->ij', weights0, Z)
        D[r] = np.linalg.solve(C[:-1, :-1] + reg * np.eye(C.shape[0] - 1), C[:-1, -1])
        inter[r] = mu[r, -1] - mu[r, :-1] @ D[r]
    return dict(ek=coef[4], ew=D, eb=inter)


# Nhánh riêng cho sấy 4 học cách dùng phổ đã xử lý lại. Khi phát lại cần đúng thứ tự đặc trưng như lúc
# tính trọng số.
def edge4_train(q, y, e, corr):
    lab_check(corr.shape[1] == 82)
    w = charger0_train(q, y, e, corr[:, :44])
    a = HFZ[y % 7]
    w.update(edge4_fit_aux(q.take(a), y[a], e[a], corr[a]))
    return w


# Tổ chức mẫu hoặc tham số phục vụ phép tính của nhánh này. Theo chỗ gọi trong bước khớp để biết cấu hình
# dữ liệu nào được chọn.
def edge4_unpack(q, d, c):
    i = c[:, 44:63] + 1j * c[:, 63:82]
    i[:, 0] *= np.exp(-1j * np.deg2rad(0.35 * (q.f - 50.0)))
    return heads_canonical(i, d)[0] / np.maximum(0.5, q.u[:, None])


# Tạo vectơ cho đèn và sạc sau khi quy đổi tín hiệu. Giảm trọng số một thành phần trước khi ghép các phần
# thực và ảo.
def electronic_elements(q, d, ref):
    j, v, ev, S, G, U, g, u, p = physical_linearize(q, d, ref)
    S[:, 0] *= 0.2
    l = np.c_[lab_rv(S[:, 1:4]), abs(S[:, 1:4])]
    t = np.c_[lab_rv(S[:, :2]), lab_rv(ev) * g * 0.02, U * 0.1]
    dy = np.c_[q.fast * 15, q.vpc * 4, np.log1p(q.step), np.log1p(1000.0 * q.cv)]
    return (l, t, dy)


# Chọn các mẫu nằm ngoài nhóm có dòng bất đối xứng theo nửa chu kỳ. Gán trọng số từng lượt trước khi học
# dấu hiệu của tải điện tử.
def electronic_fit_sym(q, y, e, corr, ref):
    ii = np.flatnonzero(~HFZ[y % 7])
    d = y[ii] % 7
    Q = q.take(ii)
    W = lab_mass(y[ii], e[ii])
    L, T, D = electronic_elements(Q, d, ref)
    out = {}
    m, s = heads_means(corr[ii], W, d)
    std = np.sqrt(np.maximum(1e-06, W @ (corr[ii] - m[d]) ** 2))
    out['stdT'] = std
    Z = np.c_[T * 0.15, corr[ii] / std]
    for name, x, t, g, p in [('lamp', L, 1, 500.0, 0.65), ('pc', Z, 2, 0.1, 0.65), ('motion', D, 2, 20.0, 0.0)]:
        B, b = heads_linfit(x, heads_target(y[ii])[:, t:t + 1], W, d, g, scale='raw', pool=p)
        out[name + '_w'] = B[:, :, 0]
        out[name + '_b'] = b[:, 0]
    return out


# Đếm tần suất chỉ số nguyên.
def excite17_weights(y, e, kind='site'):
    a = y + 84 * e
    w = 1.0 / np.bincount(a)[a]
    group = np.array([0, 0, 0, 1, 1, 2, 2, 1])[e] if kind == 'site' else e
    # Đếm số lần từng mã xuất hiện. Vị trí trong mảng đếm tương ứng với mã nguyên của nhóm.
    w = w / np.bincount(group, w)[group]
    return w / w.sum()


# Nối mảng theo trục đã chọn.
def factors6_designs(m, pc, version):
    J, V, E, S, G, U, g, u, p = m
    if version == 'base':
        return asymmetry_feature(m, pc)
    filt, order, context = version
    h = J - G * filt * V
    a = lab_rv(h)
    a[:, order:10] = 0.0
    a[:, 10 + order:] = 0.0
    feats = [a, U * 0.15, lab_rv(E[:, 1:3]), abs(E) * 0.1]
    if context in ('V', 'VE'):
        feats += [lab_rv(V[:, 1:4]) * 0.15]
    if context == 'VI':
        feats += [V[:, 1:4].imag]
    if context == 'VE':
        feats += [abs(V[:, 1:4]) * 0.15]
    # Ghép các dãy theo trục đã chọn, giữ thứ tự các phần đầu vào để đối chiếu được khi tách lại.
    return np.concatenate(feats, 1)


def factors6_signatures(w, order):
    F = w['fan'].copy()
    F[:, order:10] = 0.0
    F[:, 10 + order:] = 0.0
    return F


# Chọn theo điều kiện trên mảng. Trả theo thứ tự (j, s).
def heads_canonical(J, d):
    j = J.copy()
    s = np.where(HFZ[d] & (J[:, 1].real > 0), -1.0, 1.0)
    j[:, 1::2] *= s[:, None]
    return (j, s)


# Ở heads_dlearn, đầu vào gồm X, y. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def heads_dlearn(X, y, e):
    w = lab_mass(y, e)
    return heads_means(X, w, y % 7)[0]


# Ở heads_dx, đầu vào gồm q. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def heads_dx(q):
    return abs(q.J()[:, :2]) / np.maximum(q.u[:, None], 0.5) * [1.0, 3.0]


# Cộng các phần tử theo trục · giải hệ tuyến tính · nhân và cộng theo các trục được chỉ định.
def heads_linfit(X, Y, w, d, gamma=1.0, groups=7, scale='std', pool=0.0):
    """Per-D intercept. Slopes may be common or separate. weights sum to 1.
    X,Y already in training fold only. groups=7 permits missing groups."""
    assert X.ndim == 2 and Y.ndim == 2 and (len(d) == len(X) == len(Y) == len(w))
    w = w / np.sum(w)
    mu, s = heads_means(X, w, d, groups)
    v, _ = heads_means(Y, w, d, groups)
    z = X - mu[d]
    t = Y - v[d]

    # Cộng các phần tử theo trục · giải hệ tuyến tính.
    def solve(z, t, w):
        w = w / np.sum(w)
        A = z.T * w
        C = A @ z
        R = A @ t
        reg = np.ones(len(C))
        if scale == 'std':
            reg = np.maximum(1e-10, np.diag(C))
        elif scale == 'semi':
            reg = np.maximum(1e-10, np.diag(C)) ** 0.5
        elif scale == 'raw':
            pass
        else:
            reg = np.array(scale, dtype=float)
        return np.linalg.solve(C + np.diag(gamma * reg), R)
    if pool == 1:
        B = np.broadcast_to(solve(z, t, w), (groups, z.shape[1], t.shape[1]))
    else:
        B = np.zeros((groups, z.shape[1], t.shape[1]))
        if pool:
            shared = solve(z, t, w)
            B += shared
            t -= z @ shared
            gamma *= pool / (1 - pool)
        for g in range(groups):
            k = d == g
            if k.any():
                B[g] += solve(z[k], t[k], w[k])
    return (B, v - np.einsum('gi,gij->gj', mu, B))


# Hàm heads_means rút các giá trị về đại lượng cần so. Chú ý miền dữ liệu và trường hợp số quan sát bằng
# 0.
def heads_means(x, w, g, count=7):
    z = np.zeros((count, x.shape[1]))
    s = np.bincount(g, w, minlength=count)
    np.add.at(z, g, w[:, None] * x)
    return (z / np.maximum(s[:, None], 1e-20), s)


# Ở heads_signal, đầu vào gồm q, d. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def heads_signal(q, d):
    u = np.maximum(q.u[:, None], 0.5)
    V = q.V / u
    J, s = heads_canonical(q.J(), d)
    return (J / u, V, u, s)


# Ở heads_target, đầu vào gồm y. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def heads_target(y):
    t = lab_id4(y)[:, :3].astype(float)
    t[:, 0] = CUT[y // 28]
    return t


# Tính chuẩn của vectơ hoặc ma trận · nối mảng theo trục đã chọn.
def heater_alternatives(m, kind='std', uweight=0.2, even=0.0, odd=0.0, typ='amp', z=None, ex=None, coef=1.0):
    J, V, E, S, G, U, g, u, p = m
    g0 = heater_ideal(m, kind)
    if z is not None:
        J = z[:, :19:2, 1]
        V = z[:, :19:2, 0]
        E = z[:, 1:19:2, 0]
    St = lab_rv(J - g0 * V)
    c = [St]
    if uweight:
        c.append(U * uweight)
    if even:
        e = lab_rv(E)
        if typ in ('amp', 'both', 'low'):
            e = np.c_[e, abs(E)]
        if typ == 'low':
            e = e.reshape(len(e), 3, -1)[:, :, :3].reshape(len(e), -1)
        if typ == 'norm':
            e = np.c_[np.linalg.norm(e, axis=1), np.linalg.norm(e[:, :2], axis=1)]
        if typ == 'abs':
            e = abs(E)
        if typ == 'both':
            B = E[:, 0:1] / np.maximum(1.0, abs(E[:, 0:1]))
            e = np.c_[e, lab_rv(E * B.conj() ** np.arange(1, 10)), lab_rv(E * B.conj())]
        c.append(e * even)
    if odd:
        c.append(lab_rv(V[:, 1:]) * odd)
    if ex is not None:
        c.append(ex * coef)
    return np.concatenate(c, axis=1)


# Giải hệ tuyến tính · nhân và cộng theo các trục được chỉ định.
def heater_glm(C, templ, alpha=1.0, extra=None):
    dim = C.shape[-1]
    temp = np.zeros((3, dim))
    temp[:, :20] = templ
    M = C + np.eye(dim)[None] * alpha
    if extra is not None:
        M += extra
    # Giải hệ tuyến tính và lưu kết quả vào vectors.
    vectors = np.linalg.solve(M, np.broadcast_to(temp.T, (4, dim, 3)))
    return (vectors, np.einsum('fk,gki->gfi', temp, vectors))


# Tạo biểu diễn của phần sinh nhiệt ứng với lựa chọn trong cấu hình. Đó là mốc để phân tích phần tín hiệu
# còn lại.
def heater_ideal(m, style='imp'):
    J, V, E, S, G, U, g, u, p = m
    if style == 'std':
        return G
    if style == 'imp':
        return g * (np.cos(p) + 1j * np.sin(p) / H[::2])
    if style == 'mod':
        return g * (np.cos(p) + 1j * np.sin(p) / H[::2]) / (1.0 - 0.006j * (H[::2] - 1.0))
    if style == 'diff':
        return g * (np.cos(p) + 1j * np.sin(p) / H[::2]) / (1.0 + 0.006j * (H[::2] - 1.0))
    if style == 'phase':
        return g * np.exp(1j * p)
    if style == 'flat':
        return g.astype(complex)
    if style == 'none':
        return g * 0.0
    raise Exception(style)


# Kết hợp các ma trận phân tán theo trọng số số mẫu. Tùy cấu hình, một nhóm có thể dùng mức chung hoặc
# mức tách theo sạc.
def heater_mix(C, n, split):
    avg = np.average(C, axis=0, weights=n)
    if split == 'T':
        return np.tile(np.stack([np.average(C[k::2], axis=0, weights=n[k::2]) for k in range(2)]), (2, 1, 1))
    if split == 'L':
        # Ghép các mảng có cùng kích thước trên một trục mới, giữ thứ tự đối tượng theo đầu vào.
        return np.repeat(np.stack([np.average(C[k:k + 2], axis=0, weights=n[k:k + 2]) for k in [0, 2]]), 2, axis=0)
    return avg[None] + float(split) * (C - avg[None])


# Tính mức trung tâm và độ phân tán của phần dư ở một chế độ sấy. Tách theo trạng thái đèn và sạc để hai
# tải này không làm lệch mốc của nhau.
def heater_stats(x, u, y, e, templ, U, power, massmode='site', center=1.0):
    """One D only. Residual cohort conditional on L and T."""
    w = lab_mass(y, e, massmode)
    g = y // 7 % 4
    z = x.copy()
    z[:, :20] -= templ[y // 28] * (u / U[y // 28, None]) ** power
    mu, n = heads_means(z, w, g, 4)
    r = z - mu[g]
    if center != 1.0:
        E, _ = heads_means(z, w, g + 4 * e, 28)
        r -= (1.0 - center) * (E[g + 4 * e] - mu[g])
    C = np.zeros((4, z.shape[1], z.shape[1]))
    for k in range(4):
        h = g == k
        C[k] = r[h].T * w[h] @ r[h] / max(n[k], 1e-20)
    lab_check((n > 0).all())
    return (mu, C, n)


# Xếp trung bình, hiệp phương sai và số mẫu theo 7 trạng thái sấy và 4 tổ hợp đèn, sạc. Hai trục cuối của
# ma trận mô tả quan hệ giữa các đặc trưng.
def heater_pool_cov_by_d(x, u, y, e, templ, U, power, center=1.0, mode='site', sub=None):
    dim = x.shape[1]
    M = np.zeros((7, 4, dim))
    C = np.zeros((7, 4, dim, dim))
    N = np.zeros((7, 4))
    for k in range(7):
        a = y % 7 == k
        M[k], C[k], N[k] = heater_stats(x[a], u[a], y[a], e[a], templ, U, power, mode, center)
    return (M, C, N)


# Tách phần tín hiệu gắn với chế độ máy sấy để tính tham số đại diện cho nhóm tương ứng.
def heater_pool_full_cov(m, ratio, mode):
    J, V, E, S, G, U, g, u, p = m
    kind, q, ev, odd, typ = mode
    a = heater_alternatives(m, kind, q, ev, odd, typ)
    return a


# Xếp mảng theo trục mới · nhân và cộng theo các trục được chỉ định. Trả theo thứ tự (S, T).
def heater_pool_share(C, n, p, ratio, plan, split='T', how='weighted'):
    lo = np.maximum(0.05, ratio) ** p
    dim = C.shape[-1]
    S = np.stack([heater_mix(c, v, split) for c, v in zip(C, n)])
    z = np.ones((7, dim))
    z[:, :20] = 1.0 / lo[:, None]
    alpha = np.array([int(i) for i in plan])
    w = np.zeros(7)
    w[alpha] = 1.0 / len(alpha)
    if how == 'weighted':
        w *= lo ** 2
        w /= w.sum()
    T = np.einsum('k,kaij,ki,kj->aij', w, S, z, z, optimize=True)
    return (S, T)


# Ở hflt_group_values, đầu vào gồm y, mode. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def hflt_group_values(y, mode):
    return y % 7 * 6 + hflt_subs(y, mode)


# Tách nhãn bốn tải thành nhóm con cần xét. Chia nguyên rồi lấy dư cho biết quạt ở nấc nào hoặc đèn đang
# bật hay tắt.
def hflt_subs(y, mode):
    l = y // 14 % 2
    f = y // 28
    if mode == 'LED':
        return l
    if mode == 'OFF':
        return np.zeros_like(l)
    if mode == 'LF':
        return l * 2 + (f > 0)
    if mode == 'F':
        return (f > 0).astype(int)
    if mode == 'S':
        return f
    if mode == 'LS':
        return l * 3 + f
    raise KeyError(mode)


# Chọn theo điều kiện trên mảng · nhân và cộng theo các trục được chỉ định · giải hệ tuyến tính. Trả theo
# thứ tự (B, c, u0).
def hfspeed_speed_fit(stats, weight, share, reg, modes=DSET, check_full=True):
    mu, m0, C, u0 = stats
    a = np.arange(28)[None]
    h = (modes[:, None] * 4 + np.arange(4)).ravel()
    # Chọn phần tử theo điều kiện trên từng vị trí. Các mảng đầu vào phải ứng với cùng nhóm quan sát.
    w = np.where(a // 4 == h[:, None] // 4, 1.0, weight) * np.where(a % 4 == h[:, None] % 4, 1.0, share)
    if check_full:
        lab_check((m0[h] > 0).all())
    w /= np.maximum((w @ m0)[:, None], 1e-15)
    n = C.shape[1]
    W = np.einsum('jk,kxy->jxy', w, C)
    # Giải hệ phương trình để suy ra các hệ số còn thiếu. Thứ tự hàng và cột tương ứng với cùng thứ tự
    # biến trong vế phải.
    B = np.linalg.solve(W[:, :, :n] + reg * np.eye(n), W[:, :, n:])
    c = mu[h, n:] - np.einsum('jt,jth->jh', mu[h, :n], B)
    return (B, c, u0)


# Liệt kê các giá trị phân biệt. Trả theo thứ tự (mu, m0, C, u0).
def hfspeed_speed_terms(x, y, e, u, powers):
    F = y // 28
    w = lab_mass(y, e) * (F > 0)
    w /= w.sum()
    u0 = u @ w
    a = (u[:, None] / u0) ** powers[None, :]
    targets = CUT[F, None] * a
    group = y % 7 * 4 + y // 7 % 4
    H = np.c_[x, targets]
    mu, m0 = heads_means(H, w, group, 28)
    R = H - mu[group]
    n = x.shape[1]
    C = np.zeros((28, n, H.shape[1]))
    # Tìm các giá trị khác nhau để tách nhóm hoặc phát hiện phần tử trùng lặp.
    for g in np.unique(group):
        k = group == g
        C[g] = R[k, :n].T * w[k] @ R[k]
    return (mu, m0, C, u0)


# Chỉ dùng những lượt đặt máy sấy chế độ 2 và sạc đúng trạng thái pc để khớp nhánh tương ứng.
def inner_bank_fit2(q, y, e, w, pc, spec):
    cfg, p, ww, reg, ct = inner_bank_parse(spec)
    k = (y % 7 == 2) & (y // 7 % 2 == pc)
    m = physical_linearize(q.take(k), y[k] % 7, w['inv'])
    X = axis2_basic_design(m, cfg)
    F = factors6_signatures(w, cfg[1])
    U = w['u0']
    ff = contrast6_codebook(m, (F, U, None), cfg[1], p)
    mu, n, B, W = contrast6_terms(X, ff, y[k], e[k], 'all', pc)
    M = contrast6_mat(n, B, W, ww, 0.0, reg)
    c = F[2] if ct == '2' else F[2] - F[1]
    K = np.linalg.solve(M, np.pad(c, (0, X.shape[1] - 20)))[0]
    b = -mu @ K
    gap = F[1:] @ K[:20]
    return dict(K=K, b=b, gap=gap)


# Từ bộ hệ số ban đầu, lần lượt khớp các phương án con cho sấy 2 và 6, tách riêng hai trạng thái sạc.
def inner_bank_fit_bank(q, y, e, c, keep=None):
    w = edge4_train(q, y, e, c)
    for d in [2, 6]:
        for pc in range(2):
            for n in range(1, OPTIONS[d][pc]):
                if keep is not None and n not in keep[d, pc]:
                    continue
                if d == 2:
                    S = inner_bank_fit2(q, y, e, w, pc, D2[pc][n - 1])
                elif n == 1:
                    S = speed_shift_fitone(q, y, e, w, pc, BASE[pc])
                else:
                    S = witness6_fit(q, y, e, w, pc)
                w.update({f's{d}{pc}{n}_' + k: v for k, v in S.items()})
    return w


# Ở inner_bank_parse, đầu vào gồm s. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def inner_bank_parse(s):
    x, p, ww, reg, ct = s.split('_')
    k, n, a, b, c = x.split('-')
    return ((float(k), int(n), float(a), float(b), float(c)), float(p), float(ww), float(reg), ct)


# Chọn cách xử lý theo việc có nhãn y hay chưa. Có nhãn thì khớp hệ số, khi dự đoán chỉ dùng tham số đã
# có.
def isolate_halfheads(q, d, w, y=None, e=None):
    training = y is not None
    j, _, _, _ = heads_signal(q, d)
    plan = [(0.0, 'inv', 'H2', 1.0, 'odd', 2.0, 0.5), (0.0, 'head', 'J', 0.7, 'core', 5.0, 1.0), (10.0, 'head', 'M', 0.7, 'odd', 5.0, 1.0)]
    out = np.zeros((len(d), 3))
    for k, (deg, km, frame, cut, version, reg, pool) in enumerate(plan):
        tag = 'h' + str(k)
        z, b = bridge_numerator(j, deg)
        if training:
            w[tag + 'k'] = bridge_learn_k(z, b, y, e, km)
        x = demirror_getvars(z, b, d, w[tag + 'k'], frame, cut, 0.0, 'even', j, version)
        if training:
            B, c = heads_linfit(x, heads_target(y)[:, k:k + 1], lab_mass(y, e), d, reg, scale='raw', pool=pool)
            w[tag + 'B'] = B[:, :, 0]
            w[tag + 'c'] = c[:, 0]
        out[:, k] = np.einsum('bi,bi->b', x, w[tag + 'B'][d]) + w[tag + 'c'][d]
    return out


# Từ nhãn đặt, lấy chế độ sấy bằng phép chia dư cho 7. Học mốc của máy sấy rồi dùng mốc này để xử lý tín
# hiệu còn lại.
def isolate_train(q, y, e, corr):
    d = y % 7
    ref = physical_params(q, y, e)
    w = dict(centers=heads_dlearn(heads_dx(q), y, e), inv=ref)
    w.update(electronic_fit_sym(q, y, e, corr, ref))
    a = HFZ[d]
    isolate_halfheads(q.take(a), d[a], w, y[a], e[a])
    m = physical_linearize(q, d, ref)
    z = screen_features(q, d)
    for name, X, pool, reg, mode, t, sel in [('f0', z['odd'], 0.0, 5.0, 'raw', 0, np.ones(len(y), bool)), ('f2', physical_maps(m, 'S3'), 0.0, 2.0, 'raw', 0, ~a), ('f6', physical_maps(m, 'S3'), 0.0, 200.0, 'raw', 0, ~a), ('t2', z['pqfast'], 1.0, 0.05, 'std', 2, np.ones(len(y), bool))]:
        B, c = heads_linfit(X[sel], heads_target(y[sel])[:, t:t + 1], lab_mass(y[sel], e[sel]), d[sel], reg, scale=mode, pool=pool)
        w[name + '_w'] = B[:, :, 0]
        w[name + '_b'] = c[:, 0]
    return w


# Hàm joint11_classify_half gom các phần có chung điều kiện. Xem khóa nhóm để tránh cộng lẫn hai lần đo
# hoặc hai cách chấm.
def joint11_classify_half(q, d, w):
    j = heads_signal(q, d)[0]
    x0 = np.c_[lab_rv(demirror_fixed(j, None, d, w['h0k'], 'H2', 1.0)), 0.15 * lab_rv(j[:, ::2])]
    x1 = lab_rv(demirror_fixed(j, None, d, w['h1k'], 'J', 0.7))
    z = np.empty((len(d), 3))
    z[:, 0] = np.einsum('ij,ij->i', x0, w['h0B'][d]) + w['h0c'][d]
    z[:, 1] = np.einsum('ij,ij->i', x1, w['h1B'][d]) + w['h1c'][d]
    lamp = (z[:, 1] >= 0.5).astype(int)
    present = z[:, 0] >= 0.335
    cond = 2 * lamp + present
    z[:, 2] = np.einsum('ij,ij->i', x0, w['tc'][d]) + w['ti'][d, cond] - chargeterms_power_shift(q.u, w['tu'], lamp)
    ix = present & (d != 4)
    if ix.any():
        X = joint11_motor_inputs(j[ix], d[ix], w['h0k'])
        g = 4 * ((d[ix] - 1) // 2) + 2 * lamp[ix] + (z[ix, 2] >= 0.5)
        aux = (np.einsum('ij,ij->i', X, w['mc'][g]) + w['mi'][g]) * (w['mu'] / np.maximum(0.5, q.u[ix])) ** 0.75
        z[ix, 0] = np.maximum(0.335, 0.5 * (z[ix, 0] + aux))
    return z


# Tạo thêm biến dùng cho tải điện tử từ dòng và chế độ sấy. Phần dư giúp kiểm tra thành phần tín hiệu các
# hệ số trước chưa giải thích.
def joint11_fit_extra(q, y, e, w):
    d = y % 7
    j = heads_signal(q, d)[0]
    X = chargeterms_feature(j, d, w['h0k'])
    res = chargeterms_fit(X, y, e, q.u)
    X = joint11_motor_inputs(j, d, w['h0k'])
    sta = hfspeed_speed_terms(X, y, e, q.u, np.array([0.75]))
    B, off, u0 = hfspeed_speed_fit(sta, 0.1, 0.05, 10.0)
    res.update(mc=B[:, :, 0], mi=off[:, 0], mu=np.asarray(u0))
    return res


def joint11_motor_inputs(j, d, k):
    current = lab_rv(demirror_fixed(j, None, d, k, 'J', 1.0))
    # Lấy góc của số phức theo radian, dùng làm mốc pha khi so hoặc xoay các thành phần phổ.
    co = lab_rv((j * np.exp(-1j * np.angle(j[:, :1]) * H))[:, ::2])
    return np.c_[current, 0.15 * co]


# Khớp phần cơ sở trước, bổ sung hệ số riêng cho nhóm được chọn bởi mặt nạ HFZ để khi dự đoán có thể dùng
# đúng nhánh.
def joint11_train(q, y, e, c):
    w = phase4_train(q, y, e, c)
    hf = HFZ[y % 7]
    w.update(joint11_fit_extra(q.take(hf), y[hf], e[hf], w))
    for tag in ['h2B', 'h2k', 'h2c']:
        w.pop(tag)
    return w


def lab_check(t, msg='requirement failed'):
    if not t:
        raise ValueError(msg)


# Đưa đầu vào về mảng NumPy · xếp mảng theo trục mới.
def lab_id4(y):
    x = np.asarray(y, dtype=int)
    return np.stack([x // 28, x // 14 % 2, x // 7 % 2, x % 7], axis=-1)


# Tính trọng số cho từng bản ghi. Nhánh flat cho mỗi lượt cùng trọng số. Nhánh phân nhóm xét cả nơi thu,
# để nơi có nhiều lượt không tự chiếm phần lớn phép khớp.
def lab_mass(y, e, mode='site'):
    if mode == 'flat':
        return np.ones(len(y)) / len(y)
    site = np.array([0, 0, 0, 1, 1, 2, 2])[e]
    c = y + 84 * e
    w = 1.0 / np.bincount(c)[c]
    if mode == 'session':
        w /= np.bincount(e, w)[e]
    if mode == 'site':
        w /= np.bincount(site, w)[site]
    if mode == 'site_session':
        w /= np.bincount(e, w)[e]
        w /= np.bincount(site, w)[site]
    return w / w.sum()


# Ở lab_rv, đầu vào gồm q. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def lab_rv(q):
    return np.concatenate((q.real, q.imag), axis=-1)


# Ở lab_trim, đầu vào gồm p. Biểu thức trả về bên dưới được dùng trực tiếp tại nơi gọi.
def lab_trim(p):
    return np.nan_to_num(np.asarray(p), nan=0.0, posinf=0.0, neginf=0.0)


# Liệt kê các giá trị phân biệt. Trả theo thứ tự (mu, p, C).
def light4_moments(X, W, G, Z):
    dim = X.shape[1]
    O = np.c_[X, Z]
    mu, p = heads_means(O, W, G, 42)
    A = O - mu[G]
    C = np.zeros((42, dim, O.shape[1]))
    for i in np.unique(G):
        ix = G == i
        C[i] = A[ix, :dim].T * W[ix] @ A[ix]
    return (mu, p, C)


# Chọn chỉ số thỏa mặt nạ · chọn theo điều kiện trên mảng · liệt kê các giá trị phân biệt. Trả theo thứ
# tự (P, b, S).
def light4_solve(mu, p, C, blend, share, reg):
    H = C.shape[1]
    group = np.flatnonzero(p > 0)
    k = group[:, None]
    j = np.arange(len(p))[None, :]
    power = np.where(k // 6 == j // 6, 1.0, blend) * np.where(k % 6 == j % 6, 1.0, share)
    power /= (power @ p)[:, None]
    U, ix = np.unique(power, axis=0, return_inverse=True)
    B = np.einsum('js,skb->jkb', U, C)
    A = B[:, :, :H] + reg * np.eye(H)
    # Giải hệ tuyến tính và lưu kết quả vào P.
    P = np.linalg.solve(A, B[:, :, H:])
    S = np.full(42, -1, dtype=int)
    S[group] = ix
    b = mu[:, H:] - np.einsum('jp,jps->js', mu[:, :H], P[S])
    return (P, b, S)


# Tạo biến từ các bậc hài thấp. Các cột đặt về 0 được bỏ qua theo điều kiện sạc, các vị trí khác vẫn giữ
# thứ tự.
def loworder_feature(x, pc):
    j, v, ev, S, G, U, g, u, p = x
    if pc:
        a = lab_rv(j)
        a[:, 4:10] = 0.0
        a[:, 14:] = 0.0
        return np.c_[a, U * 0.15, lab_rv(ev[:, 1:3])]
    return np.c_[lab_rv(S), v[:, 1:4].imag]


def phase4_enriched(j, d, coef):
    return np.c_[edge4_edge_design(j, d, coef), np.sqrt(8.0) * lab_rv(j[:, 1::2])]


# Tính hệ số phụ từ đặc trưng đã chọn và quan hệ pha giữa các thành phần hài. Giữ cùng quy ước góc khi
# dùng hệ số lúc dự đoán.
def phase4_fit_aux(q, t, e, c, pool=0.25, share=0.1, reg=5.0):
    d = t % 7
    j = edge4_unpack(q, d, c)
    z, b = bridge_numerator(j, 4.0)
    coef = bridge_learn_k(z, b, t, e, 'inv')
    x = phase4_enriched(j, d, coef)
    mu, Z, n = pool4_stats(x, t, e, 'g', 'speed')
    k = np.arange(28)
    D = np.empty((4, x.shape[1]))
    inter = np.empty(4)
    for r in range(4):
        weights0 = np.where(k // 4 == 4, 1.0, pool) * np.where(k % 4 == r, 1.0, share)
        lab_check(n[r + 16] > 0 and weights0 @ n > 0, 'insufficient source support')
        weights0 /= weights0 @ n
        C = np.einsum('n,nij->ij', weights0, Z)
        D[r] = np.linalg.solve(C[:-1, :-1] + reg * np.eye(C.shape[0] - 1), C[:-1, -1])
        inter[r] = mu[r, -1] - mu[r, :-1] @ D[r]
    return dict(ek=coef[4], ew=D, eb=inter)


def phase4_train(q, y, e, c):
    w = branch9_train(q, y, e, c)
    a = HFZ[y % 7]
    w.update(phase4_fit_aux(q.take(a), y[a], e[a], c[a]))
    return w


# Lấy góc pha của số phức · tính hàm mũ. Trả theo thứ tự (J1, V1, E, S, G, U, g, u, p).
def physical_linearize(q, d, coef):
    J, V, u, s = heads_signal(q, d)
    H0 = H[::2]
    a = abs(coef[:, 0] - coef[0, 0]) / 2200.0
    phase = np.angle(coef[:, 0] - coef[0, 0])
    p = phase[d, None]
    g = a[d, None]
    G = g * np.exp(1j * p / H0[None, :])
    J1 = J[:, ::2]
    V1 = V[:, ::2]
    E = V[:, 1::2]
    S = J1 - G * V1
    U = np.c_[(u - 1) * 2200.0, (q.f - 50) * 100.0]
    return (J1, V1, E, S, G, U, g, u, p)


# Xếp mảng theo trục mới · biến đổi Fourier cho tín hiệu thực.
def physical_maps(fields, k):
    J, V, E, S, G, U, g, u, p = fields
    if k == 'V':
        return lab_rv(V[:, 1:])
    if k == 'odd':
        return lab_rv(J)
    if k == 'S':
        return lab_rv(S)
    if k == 'A':
        return np.c_[lab_rv(S), abs(S)]
    if k == 'S1':
        return np.c_[lab_rv(S), U * g]
    if k == 'S2':
        return np.c_[lab_rv(S), lab_rv(E) * g, U * g]
    if k == 'S3':
        return np.c_[lab_rv(S), lab_rv(E) * g, abs(E) * g, U * g]
    if k == 'S4':
        return np.c_[lab_rv(S), lab_rv(E) * g, abs(E) * g, lab_rv(V[:, 1:]) * g, U * g]
    if k == 'S5':
        return np.c_[lab_rv(S), lab_rv(E) * g, abs(E) * g, lab_rv(V[:, 1:]) * g, U * g, abs(S), U * 0.1]
    if k == 'S6':
        return np.c_[lab_rv(S), lab_rv(E) * g, abs(E) * g, lab_rv(V[:, 1:]) * g, U * g, lab_rv(V[:, 1:]) * 0.1, U * 0.1]
    if k == 'S7':
        return np.c_[lab_rv(S), lab_rv(E) * g * 0.15, abs(E) * g * 0.15, lab_rv(V[:, 1:]) * g * 0.15, U * g * 0.15]
    if k == 'S8':
        return np.c_[lab_rv(S), lab_rv(E) * g * 0.05, abs(E) * g * 0.05, lab_rv(V[:, 1:]) * g * 0.05, U * g * 0.05]
    if k == 'S9':
        return np.c_[lab_rv(S), lab_rv(E) * g, abs(E) * g, lab_rv(V[:, 1:]) * g, U * g, abs(V[:, 1:]) * g, abs(S), U * 0.1]
    if k == 'S10':
        return np.c_[lab_rv(S), abs(E) * g, abs(V[:, 1:]) * g, U * g, abs(S)]
    if k == 'S11':
        return np.c_[lab_rv(S), lab_rv(E) * g, lab_rv(V[:, 1:]) * g, U * g]
    if k == 'S12':
        return np.c_[lab_rv(S), abs(E) * g, lab_rv(V[:, 1:]) * g, U * g]
    if k == 'S13':
        return np.c_[lab_rv(S), 0.25 * lab_rv(E) * g, 0.25 * abs(E) * g, 0.25 * lab_rv(V[:, 1:]) * g, 0.25 * U * g, 0.03 * lab_rv(E), 0.03 * lab_rv(V[:, 1:])]
    if k.startswith('half'):
        n = 128
        time = np.fft.irfft(np.c_[np.zeros(len(S)), np.stack([V, np.c_[E, np.zeros(len(E))]], 2).reshape(len(V), 20)], n=n)
        odd = 0.5 * (time[:, :n // 2] - time[:, n // 2:])
        ev = 0.5 * (time[:, :n // 2] + time[:, n // 2:])
        x1 = np.c_[odd + abs(ev), -odd - abs(ev)]
        x2 = np.c_[odd - abs(ev), -odd + abs(ev)]
        # Chuyển giữa miền mẫu và miền tần số. Đọc cùng độ dài cửa sổ và cách chuẩn hóa hệ số.
        m = np.fft.rfft(x1, axis=1)[:, 1:20:2]
        l = np.fft.rfft(x2, axis=1)[:, 1:20:2]
        b = lab_rv(m - l) * g
        return np.c_[lab_rv(S), b, lab_rv(E) * g, U * g] if k == 'half1' else np.c_[lab_rv(S), b, lab_rv(V[:, 1:]) * g, U * g]
    raise ValueError(k)


# Chọn những mã chỉ thay đổi phần máy sấy để ước lượng thành phần tham chiếu của tải này. Mã số nội bộ
# dưới 7 giữ quạt, đèn và sạc ở trạng thái tắt.
def physical_params(q, y, e):
    J, V, u, s = heads_signal(q, y % 7)
    base = y < 7
    w = lab_mass(y[base], e[base])
    n = np.bincount(y[base], w, minlength=7)
    ref = np.eye(7)[y[base]].T * w @ J[base] / np.maximum(1e-10, n[:, None])
    lab_check((n > 0).all(), 'missing dryer reference')
    return ref


def pool4_group(y, mode):
    g = y // 7 % 4
    return dict(d=g * 0, t=g % 2, l=g // 2, g=g)[mode]


# Liệt kê các giá trị phân biệt. Trả theo thứ tự (m, Z, n).
def pool4_stats(X, y, e, mg, goal='direct'):
    F = y // 28
    t = CUT[F]
    w = lab_mass(y, e)
    if goal == 'speed':
        w = w * (F > 0)
        w /= w.sum()
    d = y % 7
    k = pool4_group(y, mg)
    cat = d * 4 + k
    c, n = heads_means(np.c_[X, t], w, cat, 28)
    m = c[16:20]
    R = np.c_[X, t] - c[cat]
    Z = np.zeros((28, R.shape[1], R.shape[1]))
    for gi in np.unique(cat):
        ix = cat == gi
        Z[gi] = R[ix].T * w[ix] @ R[ix]
    return (m, Z, n)


# Phần pseudo_basefan xét riêng quạt. Theo nhánh được chọn và giá trị trả về để biết thành phần nào của
# kết quả thay đổi.
def pseudo_basefan(j, u, a, y, e):
    k = a[y[a] % 28 == 0]
    b = y[k] // 28
    w = lab_mass(y[k], e[k])
    z = lab_rv(j[k, ::2])
    m, s = heads_means(z, w, b, 3)
    lab_check((s > 0).all())
    U = np.array([np.average(u[k][b == v, 0], weights=w[b == v]) for v in range(3)])
    v = m - m[0]
    return (v, U)


# Trộn hai ước lượng hiệp phương sai theo hệ số prior rồi gộp các nhóm phù hợp. Mục đích là hạn chế phụ
# thuộc vào nhóm ít quan sát.
def pseudo_combine(cov, n, prior, split, blend):
    C = cov[0] + prior * (cov[1] - cov[0])
    Cm = np.stack([np.average(C[k::7], axis=0, weights=n[k::7]) if n[k::7].sum() > 0 else C[k] for k in range(7)])
    glob = np.average(C, axis=0, weights=n)
    C = Cm[np.arange(28) % 7] + split * (C - Cm[np.arange(28) % 7])
    return C * (1.0 - blend) + blend * glob


# Đặt mẫu mục tiêu vào những chiều được chọn. Cộng hệ số điều hòa lên đường chéo giúp bài toán ổn định
# hơn khi các biến có thông tin gần trùng nhau.
def pseudo_constrained(C, mu, templ, dim, alpha, method='gls', direction=0.0):
    temp = np.zeros((3, dim))
    temp[:, :20] = templ
    A = C + np.eye(dim)[None] * alpha
    if direction:
        wind = np.zeros(dim)
        wind[0] = 0.9
        wind[10] = -0.435
        A += direction ** 2 * np.outer(wind, wind)[None]
    vectors = np.linalg.solve(A, np.broadcast_to(temp.T, (28, dim, 3)))
    return (vectors, np.einsum('fk,gki->gfi', temp, vectors))


# Ghép các khối đặc trưng theo chiều cột. Mỗi hàng theo một lượt. Cấu hình chọn các khối cần ghép và giữ
# đúng thứ tự này khi tính điểm.
def pseudo_matrix(m, v):
    J, V, E, S, G, U, g, u, p = m

    # Ghép mảng cùng quy ước thành một ma trận. Thứ tự ghép phải thống nhất với phần dùng hệ số để dự
    # đoán.
    def stack(parts):
        return np.concatenate(parts, axis=1)
    if v == 'i':
        return lab_rv(J)
    if v == 's':
        return lab_rv(S)
    if v == 'iU':
        return np.c_[lab_rv(J), U]
    if v == 'sU':
        return np.c_[lab_rv(S), U]
    if v == 'sEven':
        return np.c_[lab_rv(S), U * g, lab_rv(E) * g * 0.25, abs(E) * g * 0.25]
    if v == 'sOdd':
        return np.c_[lab_rv(S), U * g, lab_rv(V[:, 1:]) * g * 0.25]
    if v == 'sAll':
        return np.c_[lab_rv(S), U * g, lab_rv(E) * g * 0.25, abs(E) * g * 0.25, lab_rv(V[:, 1:]) * g * 0.25]
    if v == 'sMix':
        return np.c_[lab_rv(S), U * g, lab_rv(E) * g * 0.1, abs(E) * g * 0.1, lab_rv(V[:, 1:]) * g * 0.1, U * 0.1]
    if v == 'iAll':
        return np.c_[lab_rv(J), U, lab_rv(E), abs(E), lab_rv(V[:, 1:])]
    if v == 'iEven':
        return np.c_[lab_rv(J), U, lab_rv(E), abs(E)]
    if v == 'iOdd':
        return np.c_[lab_rv(J), U, lab_rv(V[:, 1:])]
    if v == 'sFit':
        return np.c_[lab_rv(S), U * g, lab_rv(E) * g, abs(E) * g, lab_rv(V[:, 1:]) * g]
    raise ValueError(v)


# Phần pseudo_model xét riêng chế độ vận hành. Theo nhánh được chọn và giá trị trả về để biết thành phần
# nào của kết quả thay đổi.
def pseudo_model(X, templ, U, power, y, e, u, fit, alpha, split=0.1, blend=0.0, prior=0.0, direction=0.0):
    a = fit
    t = y[a]
    offsets = pseudo_signature(u[a], templ, U, power, X.shape[1])[np.arange(len(a)), t // 28]
    mu, C, n = pseudo_stats(X[a] - offsets, t % 28, e[a], lab_mass(t, e[a]))
    cov = pseudo_combine(C, n, prior, split, blend)
    BB = pseudo_constrained(cov, mu, templ, X.shape[1], alpha, direction=direction)
    return (mu, BB)


# Ở pseudo_signature, đầu vào gồm u, templ, U, power. Biểu thức trả về bên dưới được dùng trực tiếp tại
# nơi gọi.
def pseudo_signature(u, templ, U, power, dim):
    f = np.zeros((len(u), 3, dim))
    f[:, :, :20] = templ[None, :, :] * (u / U[None, :])[:, :, None] ** power
    return f


# Liệt kê các giá trị phân biệt. Trả theo thứ tự (mu, cov, n).
def pseudo_stats(res, g, e, w, center=False):
    mu, n = heads_means(res, w, g, 28)
    r = res - mu[g]
    E, _ = heads_means(res, w, g + e * 28, 28 * 7)
    z = res - E[g + e * 28]
    cov = np.zeros((2, 28, res.shape[1], res.shape[1]))
    for t in np.unique(g):
        k = g == t
        cov[0, t] = r[k].T * w[k] @ r[k] / n[t]
        cov[1, t] = z[k].T * w[k] @ z[k] / n[t]
    return (mu, cov, n)


# Chọn theo điều kiện trên mảng · giải hệ tuyến tính.
def readvariant_compact_gate(x, y, e, inner, mix=0.15, reg=0.5):
    t = y // 28
    v = lab_mass(y, e) * np.where(inner, mix, 1.0 - mix)
    v /= v.sum()
    mu, n = heads_means(x, v, t, 3)
    lab_check(np.all(n > 0.0))
    r = x - mu[t]
    C = sum((r[t == k].T * v[t == k] @ r[t == k] / n[k] for k in [0, 1])) * 0.5
    # Giải hệ tuyến tính và lưu kết quả vào M.
    M = np.linalg.solve(C + reg * np.diag(np.maximum(1e-06, C.diagonal())), mu[1] - mu[0])
    W = M[:4].copy()
    W[2] += M[4] + 0.5 * M[5]
    W[3] += -M[4] + 0.5 * M[5]
    return np.r_[W, -0.5 * M @ (mu[0] + mu[1])]


# Chọn chỉ số thỏa mặt nạ · nối mảng theo trục đã chọn.
def readvariant_fitrows(q, y, e, c, w):
    idx = np.flatnonzero(y % 7 == 4)
    X = []
    j = []
    t = q.take(idx)
    r = c[idx]
    for g, p, v in reread4_quadrature(len(idx)):
        u, h = reread4_perturb(t, r, g, p, v)
        X.append(reread4_axes4(u, h, w))
        j.append(idx)
    j = np.concatenate(j)
    return (np.concatenate(X), y[j], e[j])


# Lấy riêng mẫu quạt đang bật. So điểm hiện có với mốc của nấc đã đặt để ước lượng lượng dịch cần thiết.
def readvariant_learn_limit(z, y, e):
    t = y // 28
    k = t > 0
    X = readvariant_speed_x(z[k])
    r = CUT[t[k]] - z[k, 3]
    w = lab_mass(y, e)[k]
    w /= w.sum()
    center = w @ X
    C = X - center
    S = C.T * w @ C
    B = np.linalg.solve(S + 3.0 * np.diag(np.maximum(1e-05, S.diagonal())), C.T * w @ r)
    return np.r_[B, w @ r - center @ B]


# Đưa mẫu đầu vào về đúng kiểu và chiều của mảng. Kiểm thứ tự kênh trước khi thực hiện phép tính tiếp
# theo.
def readvariant_speed_x(z):
    return np.c_[z[:, :2], z[:, 2] - z[:, 3]]


# Khớp các tầng trước rồi tạo tập đầu vào cho bước đọc lại điểm. Cần giữ thứ tự ghép giữa đặc trưng, mã
# thật và đợt thu.
def readvariant_train(q, y, e, c):
    w = sensor12_train(q, y, e, c)
    fitted = readvariant_fitrows(q, y, e, c, w)
    x, y0, e0 = fitted
    w['sp4'] = readvariant_learn_limit(x, y0, e0)
    if len(np.unique(e)) > 1:
        other = reread4_samples(q, y, e, c, -1)
        pooled = [np.concatenate(v) for v in zip(fitted, other)]
        inner = np.arange(len(pooled[0])) >= len(x)
        w['ga4'] = readvariant_compact_gate(*pooled, inner)
    else:
        w['ga4'] = readvariant_compact_gate(x, y0, e0, np.zeros(len(x), bool))
    return w


# Nhân và cộng theo các trục được chỉ định.
def reread4_axes4(q, c, w):
    d = np.full(len(q.f), 4, dtype=int)
    z = joint11_classify_half(q, d, w)
    gate = z[:, 0]
    j = edge4_unpack(q, d, c)
    x = phase4_enriched(j, d, np.broadcast_to(w['ek'], (7, 9)))
    g = (z[:, 1] >= 0.5).astype(int) * 2 + (z[:, 2] >= 0.5)
    speed = np.einsum('ki,ki->k', x, w['ew'][g]) + w['eb'][g]
    return np.c_[z[:, 1:], gate, speed, gate - speed, 0.5 * (gate + speed)]


def reread4_perturb(q, c, g, p, v):
    k = np.exp((g + v)[:, None] * 0.01 - 1j * np.deg2rad(p[:, None]) * q.f[:, None] / 50.0 * np.arange(1, 20))
    t = dc.replace(q, I=q.I * k, V=q.V * np.exp(0.01 * v[:, None]))
    return (t, np.c_[c[:, :44], lab_rv((c[:, 44:63] + 1j * c[:, 63:]) * k)])


# Lấy căn bậc hai. Kết quả được trả lần lượt qua yield.
def reread4_quadrature(n, gmax=3.2, pmax=1.25):
    Z = np.zeros(n)
    G = np.full(n, gmax / np.sqrt(3))
    P = np.full(n, pmax / np.sqrt(3))
    yield (Z, Z, Z)
    yield (Z, Z, Z)
    for s in [1, -1]:
        yield (s * G, Z, Z)
        yield (s * G, Z, -s * G)
        yield (Z, s * P, Z)
        for t in [1, -1]:
            yield (s * G, t * P, Z)


# Liệt kê các giá trị phân biệt · tạo bộ sinh số ngẫu nhiên · chọn chỉ số thỏa mặt nạ.
def reread4_samples(q, y, e, c, seed=3881, nrep=12, gmax=3.2, pmax=1.25):
    eps = np.unique(e)
    lab_check(len(eps) > 1, 'need more than one source session')
    rng = np.random.default_rng(seed if seed >= 0 else 0)
    data = []
    ii = []
    for ep in eps:
        test = np.flatnonzero((e == ep) & (y % 7 == 4))
        train = e != ep
        if not len(test):
            continue
        w = reread4_subset(q.take(train), y[train], e[train], c[train])
        a, b = (q.take(test), c[test])
        it = reread4_scenario(rng, len(test), nrep, gmax, pmax) if seed >= 0 else reread4_quadrature(len(test), gmax, pmax)
        for g, p, v in it:
            r, t = reread4_perturb(a, b, g, p, v)
            data.append(reread4_axes4(r, t, w))
            ii.append(test)
    idx = np.concatenate(ii)
    return (np.concatenate(data), y[idx], e[idx])


# Chọn theo điều kiện trên mảng. Kết quả được trả lần lượt qua yield.
def reread4_scenario(rng, n, nrep=12, gmax=3.2, pmax=1.25):
    for j in range(nrep):
        mode = rng.choice(5, n) if j >= 2 else np.zeros(n)
        g = rng.uniform(-gmax, gmax, n) * (mode != 0) if j >= 2 else np.zeros(n)
        p = rng.uniform(-pmax, pmax, n) * (mode != 1) * (mode != 2) if j >= 2 else np.zeros(n)
        v = np.where(mode == 1, -g, np.where(mode == 4, rng.uniform(-1.0, 1.0, n), 0.0)) if j >= 2 else np.zeros(n)
        yield (g, p, v)


# Giữ cùng một bộ chỉ mục khi tách tín hiệu, nhãn và đợt đo cho nhóm có dạng dẫn bất đối xứng.
def reread4_subset(q, y, e, c):
    a = HFZ[y % 7]
    q = q.take(a)
    y = y[a]
    e = e[a]
    w = {}
    isolate_halfheads(q, y % 7, w, y, e)
    w.update(joint11_fit_extra(q, y, e, w))
    w.update(phase4_fit_aux(q, y, e, c[a]))
    return w


# Lấy góc pha của số phức · tính hàm mũ · tính chuẩn của vectơ hoặc ma trận.
def screen_features(q, d):
    j, v, u, s = heads_signal(q, d)
    extras = np.c_[q.f - 50, u - 1, q.fast, q.vpc, np.log1p(q.step), np.log1p(1000.0 * q.cv)]
    a = j[:, ::2]
    b = v[:, ::2]
    c = v[:, 1::2]
    r = j[:, 1::2]
    p1 = np.angle(j[:, 0])
    ucf = np.c_[2200 * (u - 1), 100 * (q.f - 50)]
    cur = lab_rv(a)
    volt = np.c_[lab_rv(b), lab_rv(c), abs(c), ucf]
    x = lab_rv(j)
    a0 = a * np.exp(-1j * H[None, ::2] * p1[:, None])
    g = np.array([0, 0.13, 0.26, 0.29, 0.98, 0.45, 1.15])[d, None]
    z = a - b * g * (1.0 - 0.4j / H[::2])
    z[:, 0] *= 0.2
    v0 = np.c_[v[:, 2::2].real, v[:, 2::2].imag]
    y0 = np.c_[lab_rv(z), 2 * abs(z)]
    ans = dict(PQ=lab_rv(a[:, :1]), power=np.c_[lab_rv(a[:, :1]), np.linalg.norm(j[:, 1:], axis=1), u, abs(j[:, 1])], odd=cur, odd3=lab_rv(a[:, :3]), allI=x, even=lab_rv(r), voltage=volt, VI=np.c_[x, volt], VIodd=np.c_[cur, volt], VIlite=np.c_[cur, v0, ucf], Iphase=lab_rv(a0), VIamp=np.c_[cur, volt, abs(a), abs(b)], Iabs=abs(j), pqfast=np.c_[lab_rv(a[:, :1]), extras], delta=y0, deltaV=np.c_[y0, volt], simple=extras, rawVI=np.c_[cur * u, volt * u])
    return {key: lab_trim(val).astype('f8') for key, val in ans.items()}


# Lấy sai phân phần tử liên tiếp.
def sensor12_blade(qa, y, e, w):
    x = sensor12_motor2(qa, y // 14 % 2, w)
    mu, n = heads_means(x[:, None], lab_mass(y, e), y // 28, 3)
    lab_check(np.all(n > 0) and np.all(np.diff(mu[:, 0]) > 1.0))
    s = span2_sv(qa, y, e, 'H')
    return np.r_[mu[:, 0], 1.0 / (1.0 + (s[1] / 50.0) ** 2), 1.0 / (1.0 + (s[2] / 18.0) ** 4)]


# Tạo biến trung gian giúp phân biệt thành phần dòng liên quan đến động cơ quạt trong hỗn hợp tải.
def sensor12_motor2(q, lp, w):
    u = np.maximum(0.5, q.u)
    j = q.J()[:, 0] / u
    residual = j.real - w['inv'][2, 0].real - lp * w['lamp2'][0] / u ** 2
    return (-j.imag + 0.125 * residual) / u ** 0.75


# Kế thừa hệ số vừa khớp, bổ sung nhánh nhận đèn và quạt khi sấy ở chế độ 2. Chỉ số lớp chia 14 dư 2 chọn
# đúng nhóm sấy 2 khi sạc tắt.
def sensor12_train(q, y, e, c):
    w = joint11_train(q, y, e, c)
    w['lamp2'] = symbench_fit2(q, y, e)
    k = y % 14 == 2
    w['axis2'] = sensor12_blade(q.take(k), y[k], e[k], w)
    return w


# Đưa phổ áp về cùng thang và chọn nhóm cột cho phép khớp. Giới hạn mẫu số tránh chia cho số quá nhỏ.
def span2_matrix(q, selector):
    u = np.maximum(0.5, q.u)
    v = q.V / u[:, None]
    if selector == 'Ve':
        return np.c_[u * 2200, lab_rv(v[:, 1:7]), abs(v[:, 1:7:2])]
    if selector == 'Vo':
        return np.c_[u * 2200, lab_rv(v[:, 2:7:2])]
    if selector == 'V':
        return np.c_[u * 2200, lab_rv(v[:, 1:7])]
    if selector == 'H':
        return np.c_[u * 2200, lab_rv(v[:, 1:4])]
    if selector == 'Xu':
        return np.c_[u * 2200, abs(v[:, 1::2])]
    if selector == 'U':
        return np.c_[u * 2200, lab_rv(v[:, 1:3]), (q.f - 50) * 100.0]
    raise ValueError(selector)


# Phân rã theo giá trị kỳ dị · lấy căn bậc hai.
def span2_sv(q, y, e, selector):
    a = span2_matrix(q, selector)
    m = lab_mass(y, e)
    return np.linalg.svd((a - m @ a) * np.sqrt(m[:, None]), compute_uv=False)


# Đọc bộ tham số và chọn đúng nhóm có cùng chế độ sấy và sạc trước khi khớp một phương án điều chỉnh điểm
# quạt.
def speed_shift_fitone(q, y, e, w, pc, config):
    ver, prior, pow0, subset, alpha, beta, lam, ct = speed_shift_unpack(config)
    k = (y % 7 == 6) & (y // 7 % 2 == pc)
    q0 = q.take(k)
    n = int(k.sum())
    m = physical_linearize(q0, np.full(n, 6), w['inv'])
    X = factors6_designs(m, pc, ver)
    order = speed_shift_order_for(ver, pc)
    book = contrast6_sig(q, y, e, w, prior, pow0)
    ff = contrast6_codebook(m, book, order, pow0)
    mu, mass0, C, W = contrast6_terms(X, ff, y[k], e[k], subset, pc)
    H = contrast6_mat(mass0, C, W, alpha, beta, lam)
    F = factors6_signatures(w, order)
    c = {'2': F[2], '1': F[1], '21': F[2] - F[1]}[ct]
    # Giải hệ tuyến tính và lưu kết quả vào K.
    K = np.linalg.solve(H, np.pad(c, (0, X.shape[1] - 20)))
    shift = -np.einsum('ij,ij->i', K, mu)
    B = book[2] if book[2] is not None else np.empty((3, 0, 20))
    return dict(K=K, b=shift, fc=B)


# Phần speed_shift_order_for xét riêng nấc quạt. Theo nhánh được chọn và giá trị trả về để biết thành
# phần nào của kết quả thay đổi.
def speed_shift_order_for(v, pc):
    return (4 if pc else 10) if v == 'base' else v[1]


# Phần speed_shift_unpack xét riêng nấc quạt. Theo nhánh được chọn và giá trị trả về để biết thành phần
# nào của kết quả thay đổi.
def speed_shift_unpack(tag):
    ver, prior, pow0, subset, mixwithin, perlamp, lam, ct = tag.split('_')
    if ver != 'base':
        s, n, c = ver.split('-')
        ver = (float(s), int(n), c)
    return (ver, prior, float(pow0), subset, float(mixwithin), float(perlamp), float(lam), ct)


# Lập hệ số bổ trợ cho nhánh sấy 6. Dùng độ chênh giữa các mẫu tham chiếu để có thang so sánh cho dấu
# hiệu nhỏ của quạt.
def support6_augment(q, y, e, w):
    out = {}
    d0 = abs(w['inv'][6, 0] - w['inv'][0, 0])
    a = np.linalg.norm(w['fan'][2] - w['fan'][1]) / max(1.0, d0)
    lab_check(a > 1e-07)
    out['fraction6'] = np.array([a])
    for pc in (0, 1):
        k = y % 14 == 6 + 7 * pc
        x = q.take(k)
        m = physical_linearize(x, y[k] % 7, w['inv'])
        wt = lab_mass(y[k], e[k])
        anchors, n = heads_means(support6_footprint6(x, pc), wt, e[k], int(e.max()) + 1)
        out['anchors6_' + str(pc)] = anchors[n > 0]
        for speed in (0, 1):
            if pc and (not speed):
                continue
            out[f'read6_{pc}_{speed}'] = support6_contrast6(m, y[k], e[k], w, pc, speed)
    return out


# Giải hệ tuyến tính · nhân và cộng theo các trục được chỉ định · nối mảng theo trục đã chọn.
def support6_contrast6(m, y, e, w, pc, speed):
    X, F, n = support6_map6(m, w, pc, speed)
    adj = X.copy()
    adj[:, :20] -= F[np.arange(len(y)), y // 28]
    k = y >= 28 if speed and (not pc) else np.ones(len(y), bool)
    l = y[k] // 14 % 2
    weight = lab_mass(y[k], e[k])
    mu, s = heads_means(adj[k], weight, l, 2)
    lab_check(np.all(s > 0))
    R = adj[k] - mu[l]
    if speed and (not pc):
        g = y[k] // 28 + 3 * l + 6 * e[k]
        R = 0.5 * (R + heads_means(R, weight, g, 6 * (1 + int(e[k].max())))[0][g])
    C = np.array([R[l == j].T * weight[l == j] @ R[l == j] / s[j] for j in [0, 1]])
    base = np.average(C, axis=0, weights=s)
    C = base[None] + (0.25 if pc and speed else 0.0) * (C - base[None])
    A = factors6_signatures(w, n)
    a = A[2] - A[1] if speed and (not pc) else A[2]
    rhs = np.pad(a, (0, C.shape[2] - 20))
    reg = np.array([5.0, 0.5 if pc else 100.0])
    M = C[None] + np.eye(C.shape[-1])[None, None] * reg[:, None, None, None]
    K = np.linalg.solve(M, np.broadcast_to(rhs[None, None, :, None], M.shape[:3] + (1,)))[:, :, :, 0]
    bias = -np.einsum('kli,li->kl', K, mu)
    return np.concatenate((K, bias[:, :, None]), axis=2)


# So độ lớn của các bậc hài đã chọn với bậc cơ bản. Dùng tỷ số để bớt phụ thuộc mức dòng tổng khi máy sấy
# chạy mạnh.
def support6_footprint6(q, pc):
    x = np.abs(q.J())
    j = x[:, [2, 4]] / np.maximum(1.0, x[:, :1])
    if not pc:
        return np.c_[0.25 * q.u, 0.5 * j]
    v = np.abs(q.V)
    return np.c_[0.5 * j, v[:, [2, 4]] / np.maximum(1.0, v[:, :1])]


# Chọn cách biến đổi đặc trưng khi xét bật/tắt và khi cần phân biệt nấc quạt trong nhánh sấy 6.
def support6_map6(m, w, pc, speed):
    if speed:
        ver, prior, pow0, *_ = speed_shift_unpack(BASE[pc])
        order = speed_shift_order_for(ver, pc)
        fc = w[f's6{pc}2_fc']
        fc = fc if fc.shape[1] else None
        m = witness6_offset(m, pc, w[f's6{pc}2_B'])
    else:
        ver, pow0, order, fc = ('base', asymmetry_exponent(pc), 4 if pc else 10, None)
    X = factors6_designs(m, pc, ver)
    F = contrast6_codebook(m, (w['fan'], w['u0'], fc), order, pow0)
    return (X, F, order)


# Tập hợp 72 mảng tham số của bước G4C. Các mẫu phức phục vụ chuyển đổi được tính riêng trong refit.py.
def support6_train(q, y, e, c):
    w = readvariant_train(q, y, e, c)
    w.update(support6_augment(q, y, e, w))
    return w


# Khớp riêng cho sấy 2 từ các mẫu có sạc bật hoặc tắt. Mức tham chiếu của đèn giúp tách phần do đèn đóng
# góp.
def symbench_fit2(q, y, e):
    L = charge2_lamp_power(q, y, e)
    i = y % 7 == 2
    v = y[i]
    T = v // 7 % 2
    x = charge2_response(q.take(i), v // 14 % 2, L)
    # Tìm phân vị theo tỷ lệ từ 0 đến 1. Mức 0,5 tương ứng với trung vị của nhóm.
    m0 = np.quantile(x[T == 0], 0.99)
    m1 = np.quantile(x[T == 1], 0.01)
    lab_check(m0 < m1)
    return np.array([L, m0, m1])


# Giải mã chỉ số lớp thành các nhóm sấy, tải điện tử và quạt trước khi xét điều chỉnh dựa trên hài chẵn.
# Các phép chia lấy phần nguyên là cách tách từng phần của nhãn.
def veven_corrections(a, w, m, y, e, K, pow0):
    n = len(a)
    d = y[a] % 7
    g = y[a] // 7 % 4
    f = y[a] // 28
    j, v, ev, S, G, U, gain, u, p = m
    F = (w['fan'][f, :10] + 1j * w['fan'][f, 10:]) * (u[:n] / w['u0'][f, None]) ** pow0
    q = S[:n] - F
    out = []
    for i in range(1, 7):
        h = d == i
        mass0 = lab_mass(y[a][h], e[a][h])
        A = q[h] / G[:n][h]
        A = np.c_[K[:n][h], lab_rv(A)]
        group = g[h]
        C = []
        for group in [group, y[a][h] // 7]:
            mu, massg = heads_means(A, mass0, group, 12)
            z = A - mu[group]
            C.append(z.T * mass0 @ z)
        out.append(C)
    return np.asarray(out)


# Tách độ lớn và hướng pha của nhóm hài chẵn. Chặn mẫu số ở mức tối thiểu giúp hạn chế khuếch đại nhiễu
# lúc thành phần tham chiếu rất nhỏ.
def veven_even_witness(m, kind):
    J, V, E, S, G, U, g, u, p = m
    mag = abs(E)
    r = E[:, :1]
    ph = r / np.maximum(1.0, abs(r))
    de = E * ph.conj() ** np.arange(1.0, 10.0)
    if kind == 'h2':
        return lab_rv(r)
    if kind == 'low':
        return lab_rv(E[:, :3])
    if kind == 'full':
        return lab_rv(E)
    if kind == 'abs':
        return mag
    if kind == 'combined':
        return np.c_[lab_rv(E), mag]
    if kind == 'phase':
        return np.c_[lab_rv(de), lab_rv(r)]
    if kind == 'lowabs':
        return np.c_[mag[:, :3], lab_rv(E[:, :3])]
    if kind == 'nonlin':
        return np.c_[lab_rv(E), mag, lab_rv(E * r.conj() / 120.0), lab_rv(r * r / 120.0)]
    if kind == 'mixed':
        return np.c_[lab_rv(E), mag, lab_rv(V[:, 1:4]), U * 0.15]
    raise ValueError(kind)


# Đưa đầu vào về mảng NumPy · giải hệ tuyến tính.
def veven_operator(C, source, lam, exact=False):
    s = np.asarray(list(map(int, source))) - 1
    cs = C[s, int(exact)]
    a = cs.mean(0)
    size = len(a) - 20
    B = np.linalg.solve(a[:size, :size] + lam * np.eye(size), a[:size, size:])
    return B[:, :10] + 1j * B[:, 10:]


# Khớp nhánh phụ cho chế độ sấy 6. Tham số pc chọn cấu hình theo trạng thái sạc, nên hai trường hợp có
# thể dùng các hệ số khác nhau.
def witness6_fit(q, y, e, w, pc):
    ver, prior, pow0, subset, alpha, beta, lam, ct = speed_shift_unpack(BASE[pc])
    kind, src, rho, ex, where, eta = SET[pc]
    train = np.arange(len(y))
    m = physical_linearize(q, y % 7, w['inv'])
    x = witness6_mediate(m, pc)
    lab_check(np.array_equal(veven_even_witness(m, kind), x))
    C = veven_corrections(train, w, m, y, e, x, pow0)
    B = veven_operator(C, src, rho, ex) * eta
    k = (y % 7 == 6) & (y // 7 % 2 == pc)
    ms = witness6_offset(tuple((h[k] for h in m)), pc, B)
    X = factors6_designs(ms, pc, ver)
    order = speed_shift_order_for(ver, pc)
    book = contrast6_sig(q, y, e, w, prior, pow0)
    ff = contrast6_codebook(ms, book, order, pow0)
    mu, mass0, C, W = contrast6_terms(X, ff, y[k], e[k], subset, pc)
    M = contrast6_mat(mass0, C, W, alpha, beta, lam)
    F = factors6_signatures(w, order)
    c = {'2': F[2], '1': F[1], '21': F[2] - F[1]}[ct]
    K = np.linalg.solve(M, np.pad(c, (0, X.shape[1] - 20)))
    shift = -np.einsum('ij,ij->i', K, mu)
    A = book[2] if book[2] is not None else np.empty((3, 0, 20))
    return dict(K=K, b=shift, fc=A, B=B)


def witness6_mediate(m, pc):
    E = m[2]
    return np.c_[lab_rv(E), abs(E)] if pc else abs(E)


def witness6_offset(m, pc, B):
    j, v, ev, S, G, U, g, u, p = m
    delta = G * (witness6_mediate(m, pc) @ B)
    return (j - delta, v, ev, S - delta, G, U, g, u, p)
