"""v4: v3 gövde + (1) orta üst yarık -> 6x6 tact buton deliği+yuvası, (2) eğimli yüzeye USB-C yuvası, (3) arka kapak + USB-A tutucu TEK PARÇA.
Yeni özellikler 'son ölçü' (ölçeklenmiş) uzayında tanımlanır: dışa aktarımda tüm model SC ile büyütülür, bu yüzden F() sarmalayıcısı kullanılır."""
import numpy as np
import model_v3 as M
import model_usba as U
SC=M.SC
def F(g): return lambda x,y,z: g(SC*x,SC*y,SC*z)/SC
# --- 1) orta yarığı kaldır (yan iki yarık kalır) ---
M.TOPV_X=[-8.0,8.0]
# buton (son ölçü, mm): 6x6x6 tact; gövde 6.0x6.0, sap Ø3.5 (tipik)
BZ=9.8; PK=3.1; TW_X=1.0; TW_Z=0.45; YC=19.71; YB=15.7; HOLE_R=2.0
def btn_tube(X,Y,Z): return np.maximum(np.maximum(np.abs(X)-(PK+TW_X),np.abs(Z-BZ)-(PK+TW_Z)),np.maximum(YB-Y,Y-(YC+0.4)))
def btn_pocket(X,Y,Z): return np.maximum(np.maximum(np.abs(X)-PK,np.abs(Z-BZ)-PK),np.maximum(YB-0.5-Y,Y-YC))
def btn_hole(X,Y,Z): return np.maximum(np.hypot(X,Z-BZ)-HOLE_R,np.maximum(YC-0.2-Y,Y-25.0))
# --- 2) USB-C yuvası (eğimli yüzey, yüzey normali boyunca) ---
UC_W=8.94+0.2; UC_H=3.26+0.2
UC_Z=8.3
def usbc_cut(X,Y,Z):   # horizontal (y-axis) prism through sloped wall
    st=M.box(X,Z,0.0,UC_Z,UC_W/2,UC_H/2,UC_H/2)
    return np.maximum(st,np.maximum(-46.0-Y,Y-(-27.0)))
def shell(x,y,z):
    s=M.shell(x,y,z)
    s=M.uni(s,F(btn_tube)(x,y,z))
    s=M.sub(s,F(btn_pocket)(x,y,z))
    s=M.sub(s,F(btn_hole)(x,y,z))
    s=M.sub(s,F(usbc_cut)(x,y,z))
    return s
# --- 3) tek parça kapak: usba kapağı (kancalı kollar dahil) + tutucu, tırnak/vida arayüzü YOK ---
def _wire_only(x,y,z):
    return np.maximum(np.maximum(np.abs(x)-U.W_HX,np.abs(y-(U.Y_P-0.3))-1.6),np.maximum(13.3-z,z-17.0))
U.cover_cut=_wire_only
def cover_one(x,y,z):
    c=U.cover(x,y,z)
    body=np.maximum(U._prism(x,y,z),(U.D+U.COVER)-z)
    flange=np.maximum(np.maximum(np.abs(x)-U.H_HX,np.maximum(-27.4-y,y+21.0)),np.maximum((U.D+U.COVER)-z,z-17.8))
    h=np.minimum(body,flange)
    u,v=U.hold_uv(y,z)
    pocket=np.maximum(np.maximum(np.abs(x)-U.P_HX,np.abs(v)-U.P_HV),np.maximum(1.0-u,u-(U.H_U1+40)))
    pocket=np.maximum(pocket,15.95-z)                       # cep yalnız kapak dış yüzünün üstünde (plaka kesilmez)
    wire=np.maximum(np.maximum(np.abs(x)-U.W_HX,np.abs(y-(U.Y_P-0.3))-1.6),np.maximum(13.3-z,z-18.0))
    return np.maximum(np.minimum(c,h),-np.minimum(pocket,wire))
