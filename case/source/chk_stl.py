import sys, numpy as np
def load(p):
    with open(p,'rb') as f:
        f.read(80); n=int(np.frombuffer(f.read(4),'<u4')[0])
        dt=np.dtype([('n','<f4',3),('v','<f4',(3,3)),('a','<u2')])
        a=np.frombuffer(f.read(n*50),dt)
    return a['v'].astype(np.float32)
def analyze(p):
    T=load(p); n=len(T)
    v=T.reshape(-1,3)
    # float32 birebir kaynak (slicer'ların yaptığı gibi)
    u,inv=np.unique(v,axis=0,return_inverse=True); inv=inv.reshape(-1,3)
    deg=(inv[:,0]==inv[:,1])|(inv[:,1]==inv[:,2])|(inv[:,0]==inv[:,2])
    A=np.linalg.norm(np.cross(T[:,1].astype(np.float64)-T[:,0],T[:,2].astype(np.float64)-T[:,0]),axis=1)/2
    # yönlü kenarlar
    ie=np.concatenate([inv[:,[0,1]],inv[:,[1,2]],inv[:,[2,0]]])
    ok=~np.tile(deg,3)
    ie=ie[ok]
    key=ie[:,0].astype(np.int64)*len(u)+ie[:,1]
    rk=ie[:,1].astype(np.int64)*len(u)+ie[:,0]
    uk,cn=np.unique(key,return_counts=True)
    dup_dir=int((cn>1).sum())                 # aynı yönlü kenar birden fazla = yön tutarsızlığı / çakışık yüz
    und=np.minimum(key,rk); ue,uc=np.unique(und,return_counts=True)
    open_e=int((uc==1).sum()); nm=int((uc>2).sum())
    print(p.split('/')[-1],'üçgen',n,'tepe',len(u),'dejenere(float32)',int(deg.sum()),'alan<1e-6mm2',int((A<1e-6).sum()),'alan<1e-4',int((A<1e-4).sum()),
          'açık kenar',open_e,'3+yüzlü kenar',nm,'yön çakışması',dup_dir)
    vol=np.einsum('ij,ij->i',T[:,0].astype(np.float64),np.cross(T[:,1].astype(np.float64),T[:,2].astype(np.float64))).sum()/6
    print('  hacim',round(vol,1),'min alan',float(A.min()))
    return T,u,inv
if __name__=='__main__':
    for p in sys.argv[1:]: analyze(p)
