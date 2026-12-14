import numpy as np
# 6 tetrahedra per cube around diagonal 0-6 ; cube corners:
C=np.array([[0,0,0],[1,0,0],[1,1,0],[0,1,0],[0,0,1],[1,0,1],[1,1,1],[0,1,1]])
TET=[(0,1,2,6),(0,2,3,6),(0,3,7,6),(0,7,4,6),(0,4,5,6),(0,5,1,6)]
def march(f,lo,hi,h):
    xs=np.arange(lo[0],hi[0]+h/2,h); ys=np.arange(lo[1],hi[1]+h/2,h); zs=np.arange(lo[2],hi[2]+h/2,h)
    X,Y,Z=np.meshgrid(xs,ys,zs,indexing='ij')
    V=f(X,Y,Z).astype(np.float64)
    V=np.where(np.abs(V)<1e-7,1e-7,V)
    nx,ny,nz=V.shape
    idx=np.arange(nx*ny*nz).reshape(nx,ny,nz)
    # aktif küpler: köşe işaretleri karışık
    inside=V<0
    s=np.zeros((nx-1,ny-1,nz-1),int)
    for c in C: s+=inside[c[0]:nx-1+c[0],c[1]:ny-1+c[1],c[2]:nz-1+c[2]]
    ai,aj,ak=np.nonzero((s>0)&(s<8))
    tris=[]
    P=np.stack([X,Y,Z],-1)
    for t in TET:
        ids=[];vals=[];pos=[]
        for c in t:
            o=C[c]; ii,jj,kk=ai+o[0],aj+o[1],ak+o[2]
            ids.append(idx[ii,jj,kk]); vals.append(V[ii,jj,kk]); pos.append(P[ii,jj,kk])
        ids=np.stack(ids,1); vals=np.stack(vals,1); pos=np.stack(pos,1)   # (n,4),(n,4),(n,4,3)
        ins=vals<0; cnt=ins.sum(1)
        def interp(a,b,sel):
            ia,ib=ids[sel,a],ids[sel,b]
            sw=ia>ib
            a2=np.where(sw,b,a); b2=np.where(sw,a,b)
            r=np.arange(sel.size)
            va=vals[sel,a2] if False else None
            return None
        # edge interpolation helper with canonical ordering
        def E(sel,a,b):
            sa=np.where(ids[sel,a]<ids[sel,b],a,b); sb=np.where(ids[sel,a]<ids[sel,b],b,a)
            r=np.arange(len(sel))
            va=vals[sel,:][r,sa]; vb=vals[sel,:][r,sb]
            pa=pos[sel,:,:][r,sa]; pb=pos[sel,:,:][r,sb]
            tt=np.clip(va/(va-vb),0.02,0.98)[:,None]
            return pa+tt*(pb-pa)
        for k in (1,2,3):
            if k==1 or k==3:
                sel=np.nonzero(cnt==k)[0]
                if len(sel)==0: continue
                # tek köşe (içeride k==1) ya da tek dışarıda (k==3)
                key=ins[sel]
                lone=(key if k==1 else ~key)
                li=np.argmax(lone,1)
                others=np.array([[j for j in range(4) if j!=l] for l in range(4)])[li]
                p=[]
                for q in range(3):
                    # her seçili eleman için kenar (li, others[q])
                    sa=li; sb=others[:,q]
                    r=np.arange(len(sel))
                    ia=ids[sel][r,sa]; ib=ids[sel][r,sb]
                    lo_=np.where(ia<ib,sa,sb); hi_=np.where(ia<ib,sb,sa)
                    va=vals[sel][r,lo_]; vb=vals[sel][r,hi_]
                    pa=pos[sel][r,lo_]; pb=pos[sel][r,hi_]
                    p.append(pa+np.clip(va/(va-vb),0.02,0.98)[:,None]*(pb-pa))
                tris.append(np.stack(p,1))
            else:
                sel=np.nonzero(cnt==2)[0]
                if len(sel)==0: continue
                key=ins[sel]
                r=np.arange(len(sel))
                order=np.argsort(~key,1,kind='stable')   # önce içeridekiler
                a,b=order[:,0],order[:,1]; c_,d_=order[:,2],order[:,3]
                def edge(sa,sb):
                    ia=ids[sel][r,sa]; ib=ids[sel][r,sb]
                    lo_=np.where(ia<ib,sa,sb); hi_=np.where(ia<ib,sb,sa)
                    va=vals[sel][r,lo_]; vb=vals[sel][r,hi_]
                    pa=pos[sel][r,lo_]; pb=pos[sel][r,hi_]
                    return pa+np.clip(va/(va-vb),0.02,0.98)[:,None]*(pb-pa)
                p_ac,p_ad,p_bc,p_bd=edge(a,c_),edge(a,d_),edge(b,c_),edge(b,d_)
                tris.append(np.stack([p_ac,p_ad,p_bd],1)); tris.append(np.stack([p_ac,p_bd,p_bc],1))
    T=np.concatenate(tris,0)
    # yön: normal artan SDF yönüne baksın
    n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); ln=np.linalg.norm(n,axis=1)
    ok=ln>1e-12; T=T[ok]; n=n[ok]/ln[ok,None]
    c=T.mean(1); e=0.05
    fp=f(*(c+e*n).T); fm=f(*(c-e*n).T)
    flip=fp<fm
    T[flip]=T[flip][:,[0,2,1]]
    return T
def write_stl(path,T):
    n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); n/= (np.linalg.norm(n,axis=1,keepdims=True)+1e-20)
    dt=np.dtype([('n','<f4',3),('v','<f4',(3,3)),('a','<u2')])
    a=np.zeros(len(T),dt); a['n']=n; a['v']=T; 
    with open(path,'wb') as fh:
        fh.write(b'F20 gosterge kutusu'.ljust(80,b' ')); fh.write(np.uint32(len(T)).tobytes()); fh.write(a.tobytes())
def stats(T):
    v=T.reshape(-1,3); q=np.round(v/1e-6).astype(np.int64)
    u,inv=np.unique(q,axis=0,return_inverse=True); inv=inv.reshape(-1,3)
    e=np.concatenate([inv[:,[0,1]],inv[:,[1,2]],inv[:,[2,0]]]); 
    key=np.sort(e,1); ek,cnt=np.unique(key,axis=0,return_counts=True)
    vol=np.einsum('ij,ij->i',T[:,0],np.cross(T[:,1],T[:,2])).sum()/6
    return dict(tris=len(T),verts=len(u),open_edges=int((cnt==1).sum()),nonmanifold=int((cnt>2).sum()),volume_mm3=float(vol),bbox=(T.reshape(-1,3).min(0).round(2).tolist(),T.reshape(-1,3).max(0).round(2).tolist()))
