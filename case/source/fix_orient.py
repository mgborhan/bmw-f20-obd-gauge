import sys, numpy as np
from scipy import sparse
from scipy.sparse import csgraph
sys.path.insert(0,'.')
from chk_stl import load
import mesh
def fix(T):
    T=T.astype(np.float32)
    v=T.reshape(-1,3); u,inv=np.unique(v,axis=0,return_inverse=True); F=inv.reshape(-1,3); n=len(F)
    # yönlü kenarlar: (a,b) yüz f
    E=np.concatenate([F[:,[0,1]],F[:,[1,2]],F[:,[2,0]]]); fid=np.tile(np.arange(n),3)
    und=np.sort(E,1); key=und[:,0].astype(np.int64)*len(u)+und[:,1]
    o=np.argsort(key,kind='stable'); key=key[o]; E=E[o]; fid=fid[o]
    # her kenar tam 2 yüz
    first=np.nonzero(np.r_[True,key[1:]!=key[:-1]])[0]
    assert len(first)*2==len(key), 'kenar 2 yüz değil'
    i0=first; i1=first+1
    f0,f1=fid[i0],fid[i1]
    same=(E[i0,0]==E[i1,0])          # aynı yönde dolaşılıyorsa biri çevrilmeli
    A=sparse.coo_matrix((np.r_[same+1,same+1],(np.r_[f0,f1],np.r_[f1,f0])),shape=(n,n)).tocsr()
    flip=np.zeros(n,bool); seen=np.zeros(n,bool)
    comps=0
    for s0 in range(n):
        if seen[s0]: continue
        comps+=1
        order,pred=csgraph.breadth_first_order(A,s0,directed=False,return_predecessors=True)
        seen[order]=True
        ind=A.indptr; dat=A.data; col=A.indices
        for c in order[1:]:
            p=pred[c]
            row=slice(ind[c],ind[c+1]); k=np.nonzero(col[row]==p)[0][0]
            flip[c]=flip[p]^bool(dat[row][k]-1)
    F2=F.copy(); F2[flip]=F2[flip][:,[0,2,1]]
    # parça hacmi (pozitif olmalı)
    P=u.astype(np.float64)
    vol=np.einsum('ij,ij->i',P[F2[:,0]],np.cross(P[F2[:,1]],P[F2[:,2]])).sum()/6
    if vol<0: F2=F2[:,[0,2,1]]; vol=-vol
    print('bileşen',comps,'çevrilen yüz',int(flip.sum()),'hacim',round(vol,1))
    return u[F2]
if __name__=='__main__':
    for p in sys.argv[1:]:
        T=load(p); T2=fix(T); mesh.write_stl(p,T2.astype(np.float64)); print(p.split('/')[-1],'yeniden yazıldı')
