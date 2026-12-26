"""Offline Python-only test. Needs numpy. No hardware or network access.

python demo.py                      # replay known H, reset and duplicate checks
python demo.py input.npy             # print decisions without reading any labels
python demo.py input.npz --out predictions.jsonl   # create once, with digest
"""
import argparse, hashlib, json, sys
from pathlib import Path
import numpy as np
from relay18_online import Monitor,fmt
HERE=Path(__file__).resolve().parent
KEYS=('g4c','n17','t18','t18r3','forced')
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1<<20),b''):h.update(b)
    return h.hexdigest()
def verify():
    manifest=HERE/'sha256.json'
    known=json.loads(manifest.read_text(encoding='utf8'))
    for name,digest in known.items():
        p=(HERE/name).resolve()
        if HERE not in p.parents or sha(p)!=digest:raise ValueError('Modified file '+name)
    return sha(manifest),len(known)
def check(b):
    if not b:raise AssertionError('inconsistent prediction')
def predict(m,data):
    for v in data:yield m.push(v)
def demo(n):
    with np.load(HERE/'adc_H.npz',allow_pickle=False)as a:data=a['adc']
    m=Monitor()
    # This routine reads reference answers only after both replays.
    rows=[]
    for key,b in [('recorded',data),('reverse',data[::-1])]:
        m.reset();r=list(predict(m,b))
        check(not any(t['duplicate']for t in r))
        A=np.array([[z[k] for k in KEYS]+[z['reason']]for z in r])
        rows.append((key,A))
    m.reset()
    with np.load(HERE/'expected_H.npz',allow_pickle=False)as ref:
        count=[]
        for key,A in rows:
            check(np.array_equal(A,ref[key]))
            y=ref['truth'] if key=='recorded' else ref['truth'][::-1]
            count.append((key,{k:int((A[:,i]==y).sum())for i,k in enumerate(KEYS)}))
    # The stream API must ignore an adjacent retransmission and support reset.
    for j in range(32):
        a=m.push(data[j]);b=m.push(data[j])
        check(b==dict(a,duplicate=True))
        check([a[k]for k in KEYS]==list(rows[0][1][j,:-1]))
    m.reset()
    check(m.push(data[0])['t18']==rows[0][1][0,2])
    c=data[0].copy();c[10:21,1]=32767
    r=m.push(c)
    check(r['reason'] and all(r[k]<0 for k in KEYS[:4]))
    try:m.push(c[:-1])
    except ValueError:pass
    else:raise AssertionError('short ADC input was not rejected')
    print('Known H replay | {} checksums | n={} per direction'.format(n,len(data)))
    for key,n0 in count:print(key,n0)
    print('Test passed | replay, duplicate, reset, clipping, size')
    print('Development data only. The classifier needs prior electrical evidence.')
def dump(adc,out,digest):
    src=Path(adc)
    if src.suffix.lower()=='.npy':
        d=np.load(src,allow_pickle=False,mmap_mode='r')
    elif src.suffix.lower()=='.npz':
        with np.load(src,allow_pickle=False)as f:d=f['adc']
    else:raise ValueError('Expected .npy or .npz with key adc')
    if d.shape==(4000,3):d=d[None]
    if d.ndim!=3 or d.shape[1:]!=(4000,3)or len(d)==0 or d.dtype.kind!='i':
        raise ValueError('Expected signed integers, shape (N,4000,3)')
    handle=Path(out).open('x',encoding='utf8',newline='\n')if out else sys.stdout
    try:
        print(json.dumps(dict(model_sha256=digest,adc_sha256=sha(src),n=len(d))),file=handle)
        m=Monitor()
        for j,r in enumerate(predict(m,d)):
            v={k:(fmt(s) if k in KEYS else s)for k,s in r.items()}
            print(json.dumps(dict(row=j,**v),ensure_ascii=True,sort_keys=True),file=handle,flush=True)
    finally:
        if out:handle.close()
    if out:print('SHA256',sha(Path(out)),file=sys.stderr)
if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('adc',nargs='?')
    a.add_argument('--out')
    args=a.parse_args()
    digest,n=verify()
    if args.adc:dump(args.adc,args.out,digest)
    elif args.out:a.error('provide a file of ADC samples')
    else:demo(n)
