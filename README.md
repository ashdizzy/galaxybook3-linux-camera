# Galaxy Book3 Pro 360 • Ubuntu kamera sürücüsü

Hedef, Samsung 960QFG'nin dahili kamerasından Ubuntu'da ilk kareyi almak
ve kamerayı masaüstü uygulamalarında kullanmak. Sıfırdan yazılan bölüm
OV02C10 I²C / V4L2 sensör sürücüsü. Görüntüyü belleğe taşımak için
Linux'un Intel IPU6 ISYS altyapısını kullanıyoruz.

## Donanım

Bu bilgisayarda Windows aygıt kayıtlarından doğrulanan bilgiler

| Bileşen | Kimlik |
|---|---|
| Samsung model kodu | 960QFG |
| OmniVision OV02C10 | ACPI `OVTI02C1` |
| Intel IPU6EP RPL-P | PCI `8086:a75d`, alt sistem `144d:c1ca` |
| Intel Control Logic | ACPI `INT3472` |

Ubuntu sürümü, çekirdek yapılandırması, sensörün bağlandığı sürücü ve
CSI-2 hat sayısı henüz doğrulanmadı. Windows'taki aygıt durumu Linux'taki
arızanın nedenini göstermiyor.

## İlk ölçüm

Bu Galaxy Book'u doğrudan Ubuntu ile başlatın. Sürücü yüklemeden önce
proje dizininde şu komutu çalıştırın.

```sh
sh tools/baseline.sh
```

Komut root izni istemez, görüntü almaz ve sistem ayarlarını değiştirmez.
Çıktıyı iki geliştirici arasında paylaşın. Bir video düğümünün varlığı
tek başına dahili kameranın çalıştığını göstermez.

## Deneysel modülü derleme

İlk sürüm, tek parametreli I²C probe API'sini kullanan Linux 6.8 ve
sonrası için tasarlandı. Hedef Ubuntu çekirdeğinde henüz derlenmedi.
Çalışan çekirdeğin başlıkları, make ve C derleyicisi kuruluysa

```sh
make -C driver
```

Beklenen dosya `driver/gb3_ov02c10.ko`. Derleme modülü yüklemez.
Yüklenirse yalnızca 960QFG üzerindeki boşta olan OVTI02C1 aygıtına
bağlanmayı dener. 19,2 MHz saat, besleme hatları ve varsa reset GPIO
üzerinden sensörü açar. 0x300a adresinden 0x5602 bekler ve okumanın
ardından gücü kapatır. Kimlik doğrulanırsa modül aygıta bağlı kalır.
Bu aşamada V4L2 kaydı veya görüntü akışı yoktur. Otomatik yükleme için
ACPI modül takma adı eklenmedi. İlk ölçüm için mevcut sürücüyü kaldırmayın.

## İş planı

| Aşama | ashdizzy · sürücü | IskandarovIbrahim · Ubuntu ve test |
|---|---|---|
| 1 | Kart kimlikleri, I²C üzerinden sensör kimliğini okuma | Çekirdek, sürücü bağlantıları, firmware ve media grafiği raporu |
| 2 | V4L2 alt aygıtı, CSI-2 endpoint ve biçim doğrulama | Hedef çekirdekte modül derleme testi, sistem sürücüsüyle karşılaştırma |
| 3 | Güç yönetimi, pozlama ve akış kontrolü | İlk RAW kare, ardışık kareler, uyku sonrası test |
| 4 | Ölçümlerin gösterdiği kart uyumluluğu sorunlarını giderme | libcamera, PipeWire ve masaüstü uygulama testi |

İlk karşılaştırma için Linux'taki [OV02C10 sürücüsünü](https://github.com/torvalds/linux/blob/v6.18/drivers/media/i2c/ov02c10.c)
ve [IPU köprüsünü](https://github.com/torvalds/linux/blob/master/drivers/media/pci/intel/ipu-bridge.c)
referans alıyoruz. [PCI tablosu](https://github.com/torvalds/linux/blob/master/include/media/ipu6-pci-table.h)
denetleyiciyi tanımlar. [IPU6 ISYS belgesi](https://docs.kernel.org/admin-guide/media/ipu6-isys.html)
grafik ve ham kare yakalama adımlarını açıklar. Ubuntu'nun kurulu
çekirdeğindeki destek ayrıca kontrol edilmeli.

[İki ajan için görev ve devir metinleri](docs/handoff.md)
