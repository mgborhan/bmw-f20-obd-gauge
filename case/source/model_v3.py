import numpy as np
# ---------- parametreler (mm) ----------
D      = 14.4      # ön gövde derinliği
COVER  = 1.6       # arka kapak kalınlığı  -> toplam 16.0
FRONT  = 1.2       # çerçeve (ön duvar) kalınlığı
GLASS  = 1.5       # TFT cam kalınlığı (datasheet 1.5)
EAR_Z  = FRONT+GLASS+0.2      # pin kulağı PCB ön yüzü (z)
R_PCB  = 19.0      # PCB yuvarlak kısım yarıçapı (Ø38)
EAR_HW = 22.92/2   # kulak yarı genişlik
PCB_BOT= -26.5     # PCB alt kenarı (merkezden)
CL     = 0.3       # PCB-boşluk
WALL   = 1.4
R_I    = R_PCB+CL            # iç yarıçap 19.3
R_O    = R_I+WALL            # dış yarıçap 20.7
SC     = 19.4/19.2   # V3: genel ölçek (yuva yarıçapı +0.2)
OPEN_R = 17.0/SC      # ön açıklık Ø34.0, camın ön yüzünde (aktif alan Ø32.4; kenar payı açıdan bakışta kesilmeyi önler)
LAND   = 0.2       # açıklıkta 0.2 mm düz kenar (cam düzleminden başlar)
CONE_T = FRONT-LAND # 45° konik genişleme derinliği (1.0 mm)
CL_TIGHT=0.2       # cam/PCB çevresi (ekran bölgesi) boşluğu
R_I_T  = R_PCB+CL_TIGHT
Z_TIGHT= 6.0       # dar yuva derinliği (cam+PCB+SMD arkası 5.7)
EAR_IN = EAR_HW+CL           # kulak iç yarı genişlik
NECK_BOT_I = PCB_BOT-CL      # iç alt
NECK_BOT_O = NECK_BOT_I-WALL # dış alt
RAB    = 1.0       # arka kapak geçme derinliği
RABOFF = 0.5
FIL_R  = 1.2       # ön dış kenar yuvarlama
PLUG_IN_SHELL=False   # USB-A tutucu arka kapakta; gövdede fiş yuvası YOK
PLUG_Z = 11.4; PLUG_W=9.4; PLUG_T=3.6
ESP_C  = (0.0, 3.0); ESP_L=22.8; ESP_W=18.2
ESP_FLAT_Z = D-RAB-1.0       # ESP32 düz yüzü (rib üstü) 12.4
VENT_W=1.8      # yarık genişliği
VENTS=[(-9.6,12.0),(-13.0,10.0)]   # en alt (3.) yarık iptal: yerine soket tutucu geldi   # ARKA KAPAK HAVA GİRİŞİ (alt bölge): (y merkezi, yarım uzunluk - uç yuvarlaklığı hariç)
# ön gövde tepesi: hava ÇIKIŞI, 2 paralel sıra x 3 kısa yarık (x yönünde uzun, z'de sıralı)
TOPV_ROWS=[9.8]; TOPV_X=[-8.0,0.0,8.0]; TOPV_L=6.4; TOPV_W=2.16   # V3: dikdörtgen, her boyut 2x (tek sıra: 2 sıra z'ye sığmıyor)
# fiş taşıyıcı: kalınlaşan zemin (pad) + raf + yan raylar
PAD_T=1.0; PAD_HW=7.8                 # zemin +1.0 mm (iç tarafa), pad yarı genişliği
SHELF_T=1.5; RAIL_I=5.9; RAIL_O=7.0   # raf kalınlığı, ray iç/dış yarı genişlik (kart ≤ 11.8 mm geniş)
RAIL_TOP=2.4; CR_L=5.0                # ray üst seviyesi (e), taşıyıcı iç uzunluğu
ZC_LO=Z_TIGHT+0.2; ZC_HI=D-RAB-0.2    # taşıyıcı z sınırları (ekran arkasına 0,5 mm kala / geçme dudağından önce)
POSTS  = []   # vidasız tırnaklı yapı: direkler kaldırıldı
POST_R = 2.0; HOLE_R=0.85; COVER_HOLE_R=1.2; POST_Z0 = 5.8
HOLE_Z0 = (D-RAB) - 0.5*((D-RAB)-POST_Z0)   # delik boyu yarıya: kapak tarafı açık, ekran tarafı kısaldı (z=9.6)

# ---------- eğimli fiş zemini ----------
TILT   = 30.0                      # fiş ekseni ile ekran düzlemi arasındaki eğim (derece)
CT     = np.cos(np.radians(TILT)); ST = np.sin(np.radians(TILT))
EXT_O  = -42.0                     # dış ense kutusu (eğim düzlemi kesecek, o yüzden uzatıldı)
EXT_I  = EXT_O+WALL
K_ROUND= 3.0                       # eğimli zeminin kenar yumuşatması
# düzlem: f(y,z) = -CT*y + ST*z ; dış normal = (0,-CT,ST) (aşağı + arkaya)
DSH   = 5.5                        # zemin düzlemi ekran çıkıntısının arkadan çıkabilmesi için y'de aşağı kaydırıldı (5 mm sınır, 0.5 pay)
C_I = -CT*NECK_BOT_I + ST*Z_TIGHT + CT*DSH
C_O = C_I + WALL
def planeI(y,z,off=0.0): return -CT*y + ST*z - (C_I+off)
def planeO(y,z,off=0.0): return -CT*y + ST*z - (C_O+off)
PLUG_ZC = PLUG_Z                   # fiş deliği merkezi (zemin orta düzlemi üzerinde, z)
PLUG_YC = (ST*PLUG_ZC-(C_I+WALL/2))/CT
# ---------- SDF yardımcıları ----------
def smin(a,b,k):
    h=np.maximum(k-np.abs(a-b),0)/k
    return np.minimum(a,b)-h*h*k/4
def circ(x,y,cx,cy,r): return np.hypot(x-cx,y-cy)-r
def box(x,y,cx,cy,hx,hy,rad=0.0):
    qx=np.abs(x-cx)-(hx-rad); qy=np.abs(y-cy)-(hy-rad)
    return np.hypot(np.maximum(qx,0),np.maximum(qy,0))+np.minimum(np.maximum(qx,qy),0)-rad
def ext(d2,z,z0,z1):
    zc=(z0+z1)/2; hh=(z1-z0)/2
    return np.maximum(d2,np.abs(z-zc)-hh)
def ext_round(d2,z,z0,z1,r):
    zc=(z0+z1)/2; hh=(z1-z0)/2
    w1=d2+r; w2=np.abs(z-zc)-hh+r
    return np.minimum(np.maximum(w1,w2),0)+np.hypot(np.maximum(w1,0),np.maximum(w2,0))-r
def smax(a,b,k): return -smin(-a,-b,k)
def sub(a,b): return np.maximum(a,-b)
def uni(a,b): return np.minimum(a,b)
def inter(a,b): return np.maximum(a,b)

def outer_lat(x,y,z):
    # eğimli zeminle yumuşatılmış yan dış mesafe alanı: gövde ve kapak AYNI alanı kullanır (birleşim tutsun)
    return smax(outer2d(x,y),planeO(y,z),K_ROUND)

def outer2d(x,y):
    head=circ(x,y,0,0,R_O)
    nh=(-10.0-EXT_O)/2
    neck=box(x,y,0,(-10.0+EXT_O)/2,EAR_IN+WALL,nh,4.0)
    return smin(head,neck,5.0)
def inner2d(x,y):
    head=circ(x,y,0,0,R_I)
    nh=(-10.0-EXT_I)/2
    neck=box(x,y,0,(-10.0+EXT_I)/2,EAR_IN,nh,2.0)
    return smin(head,neck,2.0)

def carrier(x,y,z):
    pl=planeI(y,z)                                     # <0: boşluk (iç) tarafı
    dy=y-PLUG_YC; dz=z-PLUG_ZC
    ua=-CT*dy+ST*dz; ue=ST*dy+CT*dz                    # ua: fiş ekseni (dışa +), ue: zemin düzlemi içinde
    pad=np.maximum(np.maximum(np.abs(x)-PAD_HW,pl-0.3),-PAD_T-pl)
    ua0=-0.7-PAD_T+0.3; ua1=-0.7-PAD_T-CR_L
    um=(ua0+ua1)/2; uh=(ua0-ua1)/2
    shelf=np.maximum(np.maximum(np.abs(x)-RAIL_O,np.abs(ue-(-1.8-SHELF_T/2))-SHELF_T/2),np.abs(ua-um)-uh)
    e0=-1.8-SHELF_T; e1=RAIL_TOP
    rails=np.maximum(np.maximum(np.abs(np.abs(x)-(RAIL_I+RAIL_O)/2)-(RAIL_O-RAIL_I)/2,np.abs(ue-(e0+e1)/2)-(e1-e0)/2),np.abs(ua-um)-uh)
    c=pad                                              # raf ve yan raylar (sırt) iptal: yalnız kalınlaşan zemin
    return np.maximum(c,np.maximum(ZC_LO-z,z-ZC_HI))

def topvents(x,y,z):
    v=None
    for zc in TOPV_ROWS:
        for xc in TOPV_X:
            d=box(x,z,xc,zc,TOPV_L/2,TOPV_W/2,0.0)       # x–z düzleminde yuvarlak uçlu yarık
            d=np.maximum(d,np.abs(y-18.0)-6.5)                            # y yönünde üst duvarı kesen prizma
            v=d if v is None else np.minimum(v,d)
    return v

def shell_old(x,y,z):
    o=ext_round(outer_lat(x,y,z),z,0.0,D+8.0,FIL_R)   # eğimli fiş zemini dahil dış gövde
    o=inter(o,z-D)                       # z<D
    ear_box=box(x,y,0,(-12.0+NECK_BOT_I)/2,EAR_IN,(-12.0-NECK_BOT_I)/2,0.6)   # kulak cebi köşe yarıçapı 2.0→0.6: kare PCB köşesi sığsın
    cavA=ext(circ(x,y,0,0,R_I_T),z,FRONT,Z_TIGHT)           # dar yuva: cam + PCB
    cavB=ext(ear_box,z,FRONT,Z_TIGHT)   # V3: pin kulağı zemin yükselticisi kaldırıldı (zemin ön duvar seviyesine iner)                       # pin kulağı
    cavC=inter(ext(inner2d(x,y),z,Z_TIGHT,D+2),planeI(y,z))                 # arkası: geniş iç hacim (eğimli iç taban)
    cavR=inter(ext(inner2d(x,y)-RABOFF,z,D-RAB,D+2),planeI(y,z,RABOFF))     # geçme yuvası
    s=sub(o,uni(uni(cavA,cavB),uni(cavC,cavR)))
    # ön açıklık: 0.2 mm düz kenar + 45° konik genişleme (açıdan bakışta gölge düşürmez)
    rho=np.hypot(x,y)
    rz=OPEN_R+np.maximum(FRONT-LAND-z,0.0)
    dop=np.where(z<FRONT-LAND,(rho-rz)*0.7071,rho-rz)
    s=sub(s,np.maximum(dop,z-(FRONT+0.1)))
    # montaj direkleri
    p=None
    for (px,py) in POSTS:
        c=ext(circ(x,y,px,py,POST_R),z,POST_Z0,D-RAB+0.01)
        p=c if p is None else uni(p,c)
    if p is not None: s=uni(s,inter(p,inter(ext(outer2d(x,y)+0.3,z,POST_Z0,D),planeO(y,z,-0.3))))
    # vida delikleri
    for (px,py) in POSTS:
        s=sub(s,ext(circ(x,y,px,py,HOLE_R),z,HOLE_Z0,D+1))
    if PLUG_IN_SHELL: s=uni(s,carrier(x,y,z))                              # kalınlaşan zemin + taşıyıcı
    # USB-C fiş yuvası: eğimli zemine DİK (fiş ekseni = zemin normali)
    dy=y-PLUG_YC; dz=z-PLUG_ZC
    ua=-CT*dy+ST*dz; ue=ST*dy+CT*dz
    if PLUG_IN_SHELL: s=sub(s,np.maximum(np.maximum(np.abs(x)-PLUG_W/2,np.abs(ue)-PLUG_T/2),np.abs(ua)-(WALL/2+PAD_T+3.0)))
    s=sub(s,topvents(x,y,z))                              # tepe: hava çıkışı
    return s

def cover_old(x,y,z):
    c=ext_round(outer_lat(x,y,z),z,D,D+COVER,0.5)     # gövdeyle aynı eğimli düzlem ve aynı yumuşatma
    boss=inter(ext(inner2d(x,y)-(RABOFF-0.15),z,D-RAB,D+0.01),planeI(y,z,-0.2))   # eğik yüz içeri alındı: montajda gövdenin eğik köşesine takılmasın
    c=uni(c,boss)
    # ESP32 yatağı (4 köşe bloğu)
    cx,cy=ESP_C
    for sx in (-1,1):
        for sy in (-1,1):
            bx=cx+sx*(ESP_L/2+0.6); by=cy+sy*(ESP_W/2+0.6)
            blk=np.maximum(np.maximum(np.abs(x-bx)-1.3,np.abs(y-by)-1.3),np.abs(z-(D-RAB-0.5))-0.5)
            c=uni(c,blk)
    for (px,py) in POSTS:
        c=sub(c,ext(circ(x,y,px,py,COVER_HOLE_R),z,D-RAB-1,D+COVER+1))
    for (vy,hx) in VENTS:     # üst bölümde havalandırma yarıkları (kapak + geçme çıkıntısından geçer)
        c=sub(c,ext(box(x,y,0,vy,hx+VENT_W/2,VENT_W/2,VENT_W/2),z,D-RAB-0.01,D+COVER+1))
    return c


# ================= TIRNAKLI YAPI + KAPAĞA TAŞINAN ZEMİN (AYAK) =================
Z_D0=FRONT                      # V3: pin altı zemin yükseltisi kaldırıldı (tüm yuva zemini ön duvar seviyesinde, 1.2 mm)
FOOT_ON_COVER=False                # False: zemin/fiş yuvası gövdede (ön gövde)
ZF_SHELL=6.0; ZF_FOOT=6.1          # ayak ön yüzü (gövde 6.0'da biter, 0.1 mm boşluk)
XF_SHELL=EAR_IN; XF_FOOT=EAR_IN-0.15
def foot_region(x,y,z,zf,xf):
    # eğik iç düzlemin (pad iç yüzü dahil) altında kalan, |x|<xf ve z>zf bölgesi
    return np.maximum(np.maximum(zf-z,np.abs(x)-xf),-PAD_T-planeI(y,z))
# esnek kollar: (taraf, y_serbest_uç, y_kök)
G_SLIT=1.2; T_ARM=1.6               # kol iç yarığı genişliği; kol iç yüzü q=-T_ARM
ARMS=[(+1,-5.0,10.0),(-1,-5.0,10.0)]   # yalnız üst (yan) kollar; alt kollar iptal
BH=0.7                               # tırnak yüksekliği (kancanın duvara girişi)
def hb(z,w=0.0,h=BH):
    return np.interp(z,[11.8-w,12.5,12.7,12.95+w],[0,h,h,0])
def rng(v,a,b): return np.maximum(a-v,v-b)

def shell(x,y,z):
    s=shell_old(x,y,z)
    if FOOT_ON_COVER: s=sub(s,foot_region(x,y,z,ZF_SHELL,XF_SHELL))
    q=inner2d(x,y)
    for (sx,y0,y1) in ARMS:                                  # duvarda kanal (tırnak yuvası)
        g=np.maximum(np.maximum(q-np.interp(z,[11.65,12.4,12.8,13.1],[0,BH+0.15,BH+0.15,0]),-0.05-q),
                     np.maximum(rng(y,y0,y0+4.6),rng(z,11.8,13.0)))
        g=np.maximum(g,-sx*x)
        s=sub(s,g)
    # ekran alt dayanağı arkasındaki dolu blok boşaltıldı: yalnız WALL kalınlığında ince dayanak duvarı kalır
    cavD=inter(inter(ext(inner2d(x,y),z,Z_D0,Z_TIGHT+0.01),planeI(y,z)),y-(NECK_BOT_I+0.3))   # V3: ince dayanak duvarı (rib) kaldırıldı, boşluk ekran cebine birleşir
    s=sub(s,cavD)
    return s

# ---------- USB-A tutucu (arka kapak dış yüzünde, eğik) ----------
TAU=60.0; Y_P=-19.9; Z_OFF=2.2               # eğim (kapak normalinden), eksen kapak dış yüzünü kestiği y
Y_CUT=-15.0                       # tutucu dolgusu bu y'den yukarı çıkmaz (havalandırma yarıkları açık kalsın)
H_HX=10.2; H_HV=4.3; H_U1=12.0     # H_HX 8.0->10.2: yan duvarlar 4 mm, vida pilotu icin     # tutucu dış yarı genişlik (x), yarı kalınlık (v), uzunluk (u)
P_HX=6.2; P_HV=2.45               # cep yarı ölçüleri: 12.4 x 4.9 (12.0x4.5 fişe her kenardan 0.2 mm pay)
W_HX=4.0; W_HV=1.6; W_U0=-4.0     # kablo geçidi (kapak plakasından)
def hold_uv(y,z):
    ct=np.cos(np.radians(TAU)); st=np.sin(np.radians(TAU))
    u=-(y-Y_P)*st+(z-(D+COVER+Z_OFF))*ct
    v=(y-Y_P)*ct+(z-(D+COVER+Z_OFF))*st
    return u,v
def _prism(x,y,z):
    u,v=hold_uv(y,z)
    p=np.maximum(np.maximum(np.abs(x)-H_HX,np.abs(v)-H_HV),np.maximum(-30.0-u,u-H_U1))
    return np.maximum(p,y-Y_CUT)

# ---- ayrı basılan tutucu: kapağa sıkı geçmeli düz tırnaklarla (kızak gibi) oturur; kanca YOK ----
# (x merkezi, x genişliği, y0, y1): iki alt köşe + üst orta = üçgen
TABS=[(+3.4,2.6,-25.9,-22.9),(-3.4,2.6,-25.9,-22.9),(0.0,3.0,-17.6,-15.8)]   # yan tirnaklar ice alindi (vidalara yer)
TAB_Z0=13.5                            # tırnak alt ucu (kapak iç yüzü 13.4'ün 0.1 üstü: yapıştırıcı için çukur)
FIT=0.40                               # tirnak yuvasi payi TOPLAM (0.2/taraf): GEVSEK. Tirnaklar sadece konumlar, tutan vidalar.
# M2 vida: kapagin ICERISINDEN gecer, tutucunun yan duvarina dis acarak girer (self-tapping)
SCREWS=[(+8.2,-24.4),(-8.2,-24.4)]     # (x,y) vida eksenleri (z yonunde)
PILOT_R=0.85; PILOT_Z1=23.0            # pilot delik O1.7 (M2.5 icin R=1.05), kapak dis yuzunden (z=16) 7 mm derinlik
CLR_R=1.25                             # kapakta vida gecis deligi O2.5
CB_R=2.3; CB_Z1=14.5                   # kapak ic yuzunde O4.6 havsa, kafa icin (z 13.3..14.5)
def tabs(x,y,z):
    out=None
    for (cx,w,y0,y1) in TABS:
        bx=np.maximum(np.abs(x-cx)-w/2,np.maximum(y0-y,y-y1))
        ch=np.minimum(np.minimum(y1-y,y-y0),w/2-np.abs(x-cx))
        t=np.maximum(np.maximum(bx,TAB_Z0-z),z-17.0)
        t=np.maximum(t,(TAB_Z0+0.4)-z-np.minimum(ch,0.4))
        out=t if out is None else np.minimum(out,t)
    return out
def holder(x,y,z):
    body=np.maximum(_prism(x,y,z),(D+COVER)-z)
    flange=np.maximum(np.maximum(np.abs(x)-H_HX,np.maximum(-27.4-y,y+21.0)),np.maximum((D+COVER)-z,z-17.8))
    b=np.minimum(body,flange)
    b=np.minimum(b,tabs(x,y,z))
    for (sx,sy) in SCREWS:
        b=np.maximum(b,-np.maximum(np.hypot(x-sx,y-sy)-PILOT_R,np.maximum(15.9-z,z-PILOT_Z1)))   # vida pilot deligi
    return np.maximum(b,-holder_cut(x,y,z))     # cep/kablo kesimi tırnaklara da uygulanır (fiş yuvasına tırnak girmesin)
def holder_cut(x,y,z):
    u,v=hold_uv(y,z)
    pocket=np.maximum(np.maximum(np.abs(x)-P_HX,np.abs(v)-P_HV),np.maximum(1.0-u,u-(H_U1+40)))
    wire=np.maximum(np.maximum(np.abs(x)-W_HX,np.abs(y-(Y_P-0.3))-1.6),np.maximum(13.3-z,z-18.0))
    return np.minimum(pocket,wire)
def cover_cut(x,y,z):
    wire=np.maximum(np.maximum(np.abs(x)-W_HX,np.abs(y-(Y_P-0.3))-1.6),np.maximum(13.3-z,z-17.0))
    out=wire
    for (cx,w,y0,y1) in TABS:
        sl=np.maximum(np.maximum(np.abs(x-cx)-(w+FIT)/2,np.maximum((y0-FIT/2)-y,y-(y1+FIT/2))),np.maximum(13.0-z,z-17.0))
        out=np.minimum(out,sl)
    for (sx,sy) in SCREWS:
        hole=np.maximum(np.hypot(x-sx,y-sy)-CLR_R,np.maximum(13.0-z,z-16.2))
        cb=np.maximum(np.hypot(x-sx,y-sy)-CB_R,np.maximum(13.0-z,z-CB_Z1))
        out=np.minimum(out,np.minimum(hole,cb))
    return out

def cover(x,y,z):
    c=cover_old(x,y,z)
    c=sub(c,cover_cut(x,y,z))
    if FOOT_ON_COVER:
        f=inter(shell_old(x,y,z),foot_region(x,y,z,ZF_FOOT,XF_FOOT))
        c=uni(c,f)
    q=inner2d(x,y)
    for (sx,y0,y1) in ARMS:
        side=-sx*x
        # parmak (kolun altına sarkan ince şerit) + tırnak
        finger=np.maximum(np.maximum(q+0.15,-T_ARM-q),np.maximum(rng(y,y0,y1),rng(z,11.6,13.45)))
        bump=np.maximum(np.maximum(q-(-0.15+hb(z)),-T_ARM-q),np.maximum(rng(y,y0+0.3,y0+4.3),rng(z,11.6,13.45)))
        c=uni(c,np.maximum(uni(finger,bump),side))
        # U yarığı: iç yarık (köke kadar) + serbest uç yarığı
        cutA=box(q,y,-T_ARM-G_SLIT/2,((y0-G_SLIT)+y1)/2,G_SLIT/2,(y1-(y0-G_SLIT))/2,0.35)
        cutB=box(q,y,(-T_ARM-G_SLIT+3.0)/2,y0-G_SLIT/2,(3.0-(-T_ARM-G_SLIT))/2,G_SLIT/2,0.2)
        cut=np.maximum(uni(cutA,cutB),side)
        c=sub(c,np.maximum(cut,z-30)*1.0 if False else cut)
    return c
