import sys, numpy as np, time, mesh, model_v4 as m
from fix_orient import fix
O='./out/'
import os; os.makedirs(O,exist_ok=True)
which=sys.argv[1]; t=time.time()
if which=='shell':
    T=mesh.march(m.shell,(-24,-42,-1.0),(24,24,m.M.D+0.5),0.2); fn='1_on_govde_v4.stl'
else:
    T=mesh.march(m.cover_one,(-22,-42,11.5),(22,22.5,31.0),0.2); fn='2_arka_kapak_usb_a_tek_parca_v4.stl'
T=fix(np.asarray(T,dtype=np.float64))*m.SC
st=mesh.stats(T); mesh.write_stl(O+fn,T)
v=T.reshape(-1,3); vol=np.einsum('ij,ij->i',T[:,0],np.cross(T[:,1],T[:,2])).sum()/6
print(fn,len(T),'open',st['open_edges'],v.min(0).round(2),v.max(0).round(2),'vol',round(vol,1),round(time.time()-t))
np.save(f'v4_{which}.npy',T.astype(np.float32))
