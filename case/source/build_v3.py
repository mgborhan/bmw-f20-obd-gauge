import numpy as np, time, model_v3 as m, mesh
t=time.time()
T=mesh.march(m.shell,(-24,-42,-1.0),(24,24,m.D+0.5),0.2); print('shell',mesh.stats(T)['open_edges'],len(T),time.time()-t)
np.save('shell_v3_raw.npy',T.astype(np.float32))
