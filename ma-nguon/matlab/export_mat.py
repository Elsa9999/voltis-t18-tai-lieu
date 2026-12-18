"""Only convert the frozen numeric tables. No predictions or classes are exported to .mat."""
from pathlib import Path
import numpy as np,scipy.io as io,hashlib,json,csv
R=Path(__file__).resolve().parents[1]
def run():
    a=R/'samples'/'signal.bin'
    if not a.exists():np.load(a.with_name('ADC-A-H.npz'))['adc'].astype('<i2').tofile(a)
    lock=json.loads((R/'LOCK-T18.json').read_text('utf-8'))
    assert lock['adc_sha256']==hashlib.sha256(a.read_bytes()).hexdigest()
    out=R/'check'/'mat';out.mkdir(exist_ok=True,parents=True)
    for p in [R/'T18',*sorted((R/'samples/folds').glob('*'))]:
        w=dict(np.load(p/'weights.npz',allow_pickle=False));w['bridge']=np.load(p/'transfer.npz')['centers']
        name='ABCDEFG'if p.name=='T18'else p.name
        io.savemat(out/(name+'.mat'),w,oned_as='row',do_compression=True)
        v=io.loadmat(out/(name+'.mat'))
        for k,x in w.items():assert np.array_equal(np.atleast_2d(x),v[k])
    # Group boundaries and weight choices are evaluation metadata, separate from MATLAB input.
    for t in ['ref','site','session']:
        a=list(csv.DictReader((R/'check'/('oracle_'+t+'.csv')).open(encoding='utf-8-sig')))
        with (out/(t+'.txt')).open('w',encoding='ascii')as f:
            for e in 'ABCDEFGH':
                b=[r['src']for r in a if r['ep']==e];assert len(set(b))==1
                f.write(b[0]+' '+str(len(b))+'\n')
if __name__=='__main__':run()
