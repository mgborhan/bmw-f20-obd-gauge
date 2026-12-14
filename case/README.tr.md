[English](README.md) | **Türkçe**

# Kasa (v4)

STL dosyaları: **Releases → `kasa_v4_STL.zip`**
- `1_on_govde_v4.stl`: ön gövde (yaklaşık 65 MB)
- `2_arka_kapak_usb_a_tek_parca_v4.stl`: USB-A tutucusu ile tek parça arka kapak (yaklaşık 52 MB)

Görseller `images/` içinde. **Basıldı ve yapımcının aracında sorunsuz kullanılıyor** (kapak tırnak oturması, buton pimi Ø4,0, USB-C yuva yüksekliği ±0,5 mm). Bu tek yazıcı ve tek araçtır: kendi yazıcı ayarlarınla deneme montajı yap. Eski v3 kasa (üç parça) repo geçmişinde / önceki Release'te.

## Ana ölçüler
- Ekran yuvası: Ø38,8 mm, ön çerçeve açıklığı Ø34,0 mm
- Kapak tırnaklı (vidasız), tutucu kapağa geçer
- Üst yüzde 3 adet dikdörtgen havalandırma yarığı (6,4 × 2,2 mm)

## Baskı notları
- **Malzeme:** PLA güneşte kalan sıcak bir arabada yumuşayabilir. PETG ya da ASA daha güvenlidir. Kasa belirli bir sıcaklık, alev geciktirme ya da çarpışma güvenliği için derecelendirilmemiştir.
- Havalandırma yarıklarını açık tut. Bitmiş cihazı görüşünü ya da kumandaları engelleyecek yere veya hava yastığı bölgesine koyma.
- Garanti verilmez, bkz. [ana README](../README.tr.md#sorumluluk-ve-sınırlar).
- FDM ile basıldı (ön yüz tablaya bakacak şekilde). Reçine baskıya da uygundur, ancak reçine ile denenmedi.
- Yüzey işlemi yaptırıyorsan **ekran yuvasına, ön açıklığa ve kapak oturma yüzeylerine uygulatma**, ölçü değişir.
- Kapak tırnak yuvaları baskıda dar çıkabilir, gerekirse törpüyle aç.

## Kaynak
`source/` klasöründe gövdeyi üreten Python (SDF + marching tetrahedra) kodu var. `model_v3.py` temel gövdeyi, `model_usba.py` kapak ve tutucuyu, `model_v4.py` v4 değişikliklerini tanımlar. Yeniden üretmek için `python3 build_v4.py shell` ve `python3 build_v4.py cover` (numpy gerekir). STL dosyaları `out/` klasörüne yazılır.
