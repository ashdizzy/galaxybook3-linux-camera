# WhatsApp üzerinden görev devri

Her ajan kendi geliştiricisinin yerel Git kimliğini kullanır. Birbirinizin
adına commit oluşturmayın. İlk ortak commit belli olunca dalları aynı
temelden başlatın. Önceden hazırlanmış bağımsız commit'leri ortak taban
üzerine sırayla cherry-pick ile taşıyın. Ana dala doğrudan yazmayın.

## ashdizzy → IskandarovIbrahim

> ashdizzy/galaxybook3-linux-camera projesinde Ubuntu testlerini üstlen.
> Kart Samsung 960QFG, sensör OVTI02C1 (OV02C10), IPU 8086:a75d ve
> kontrol aygıtı INT3472. Önce repo erişimini ve kendi Git kimliğini kontrol
> et. test/ubuntu-camera dalında çalış. İlk commit'te tools/media-report.sh
> yaz. Salt okunur çalışsın. media-ctl -p ile her /dev/media* grafiğini,
> v4l2-ctl --list-devices ve cam -l sonuçlarını ve erişilebiliyorsa yalnız
> ilgili kamera firmware/probe hatalarını raporlasın. Eksik araç, yetki
> yokluğu ve aygıt yokluğunu ayır. Kişisel bilgi, tüm sistem günlüğü veya
> görüntü kaydetme. İkinci commit'te tests/ altında eksik araç ve aygıt
> senaryolarını sahte çıktılarla test et. driver/ ve tools/baseline.sh
> ashdizzy'ye ait. Ubuntu yüklü 960QFG elinde değilse test çıktısı uydurma,
> gerçek cihazda çalıştırılacak komutu ilet. Modül yükleme, sürücü kaldırma
> veya kara listeleme yapma. Commit kimliklerini, test sonuçlarını ve
> sürücü ajanına sorunu tek mesajda gönder.

## IskandarovIbrahim → ashdizzy

> Ubuntu test ajanından dönüş. Dal ve commit'ler [...]. Gerçek cihaz veya
> simülasyon [...]. Ubuntu ve uname -r [...]. IPU ve sensör sürücüleri
> [...]. Media grafiği ve ilk hata [...]. Eksik bilgiler [...]. Bu
> bulguları sürücüyle karşılaştır, ilk aksayan aşamayı ve sonraki testi
> belirle. Sonraki mesajında ilgili commit'i ve beklenen çıktıyı belirt.
