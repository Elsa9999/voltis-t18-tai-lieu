from pathlib import Path
import csv,json,numpy as np
C=Path(__file__).resolve().parents[1]/'check'
def calc(t):
    x=list(csv.DictReader((C/('oracle_'+t+'.csv')).open(encoding='utf-8-sig')))
    y=list(csv.DictReader((C/'mat'/('mat_'+t+'.csv')).open()))
    assert len(x)==len(y)==8249
    z={'n':len(x)}
    for k in y[0]:
        r=np.array([float(p[k])-float(q[k]) for p,q in zip(x,y)])
        assert np.isfinite(r).all()
        if k in ('x','p','pc','lamp','u','f'):z[k+'_max']=float(abs(r).max())
        else:z[k+'_different']=int(np.count_nonzero(r))
    z['right']=sum(a['y']==b['t18']for a,b in zip(x,y))
    print(t,z)
    (C/'mat'/('mat_'+t+'.json')).write_text(json.dumps(z,indent=2)+'\n','utf8')
    assert all(v==0 for k,v in z.items()if k.endswith('_different'))
    assert all(v<1e-6 for k,v in z.items()if k.endswith('_max'))
if __name__=='__main__':
    for tag in ['ref','site','session']:calc(tag)
