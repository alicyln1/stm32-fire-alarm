# Yangın Algılama ve Alarm Kontrol Sistemi (STM32)

[![CI](https://github.com/alicyln1/stm32-fire-alarm/actions/workflows/ci.yml/badge.svg)](https://github.com/alicyln1/stm32-fire-alarm/actions/workflows/ci.yml)

STM32C031C6 (NUCLEO-C031C6) üzerinde çalışan bir yangın algılama ve alarm kontrol yazılımı. Sistem analog duman (MQ-2) ve sıcaklık (NTC) sensörlerini saniyede bir okuyor ve **Normal / Alarm / Hata** durumlarını belirliyor. Alarmı LED ve buzzer ile bildiriyor, sensör değerlerini UART'tan gönderiyor. Alarm harici bir butonla sıfırlanıyor.

* **Dil / Kütüphane:** C11, STM32CubeC0 HAL
* **Derleme:** PlatformIO (VS Code)
* **Simülasyon:** Wokwi (donanım gerekmez)
* **Test:** Unity ile 56 birim/entegrasyon testi + gerçek firmware üzerinde Wokwi uçtan uca senaryo testi, GitHub Actions CI

Detaylı teknik açıklama için: **[docs/TASARIM.md](docs/TASARIM.md)**

---

## Özellikler

| Gereksinim | Uygulama |
|------------|----------|
| ADC ile analog okuma | ADC1, PA0 (duman) ve PA1 (sıcaklık), 12 bit, kalibrasyon, 8 örnek ortalaması |
| 1 sn periyot | TIM3 update kesmesi (1 Hz) |
| Eşik değerlendirme | Kanal başına alarm ve reset (histerezis) eşikleri |
| Normal / Alarm / Hata | Durum makinesi, öncelik ALARM > FAULT > NORMAL |
| Yanlış alarm önleme | Eşik **art arda 3 ölçümde** aşılırsa alarm |
| LED + buzzer | GPIO. Kırmızı LED 2 Hz yanıp söner, buzzer ISO 8201 temporal-3 deseninde çalar |
| Sensör arızası | Açık devre / kısa devre / ADC hatası tespiti, filtreli arıza onayı ve iyileşme |
| UART raporlama | USART2 115200 8N1, saniyede bir durum satırı + olay mesajları |
| Buton ile reset | PA8 EXTI + debounce. Koşul sürüyorsa reset reddedilir, sistem alarmda kalır |

Ek olarak: IWDG watchdog, `__WFI` ile düşük güç bekleme (gerçek donanımda), ADC'den bağımsız senaryo simülatörü ve donanımdan bağımsız, host'ta test edilen çekirdek kütüphane.

---

## Simülasyon Görüntüleri

Aşağıdaki görüntüler, derlenen firmware'in (`pio run -e wokwi`) Wokwi simülatöründe çalıştırılmasıyla alındı. Üst kısımda devre, alt kısımda UART çıktısı görünüyor. Duman seviyesi potansiyometre ile değiştiriliyor (bkz. [simülasyon notu](#wokwi-simülasyonu)).

| | |
|:---:|:---:|
| **1. Normal:** Yeşil LED yanıyor, ölçümler saniyede bir raporlanıyor. | **2. Alarm:** Duman eşiği art arda 3 ölçümde aşıldı (1/3 → 2/3 → 3/3). Kırmızı LED yanıp sönüyor, buzzer çalıyor. |
| <img src="docs/images/sim_1_normal.jpg" width="400"> | <img src="docs/images/sim_2_alarm.jpg" width="400"> |
| **3. Reset reddedildi:** Duman hâlâ yüksekken butona basıldı. Sistem alarmda kalıyor. | **4. Reset kabul edildi:** Duman düştü ama sistem butona basılana kadar alarmda kaldı (mandallı alarm). Reset sonrası normale döndü. |
| <img src="docs/images/sim_3_reset_rejected.jpg" width="400"> | <img src="docs/images/sim_4_reset_accepted.jpg" width="400"> |
| **5. Sensör arızası:** Duman hattı 0 V'a düştü (kablo kopması). Sarı LED yanıp sönüyor, durum `FAULT`. | |
| <img src="docs/images/sim_5_fault.jpg" width="400"> | |

---

## Donanım

| Bileşen | Bağlantı |
|---------|----------|
| NUCLEO-C031C6 | STM32C031C6T6, 48 MHz |
| MQ-2 duman sensörü (AOUT) | PA0, 10k/20k bölücü + 47k pull-down |
| 10 kΩ NTC (B=3950) | PA1, VDDA'ya 10 kΩ seri direnç |
| Yeşil / Kırmızı / Sarı LED | PB3 / PB4 / PB5 (330 Ω) |
| Buzzer | PA7 (NPN transistör ile) |
| Alarm reset butonu | PA8 → GND (dahili pull-up) |
| UART | PA2/PA3, ST-LINK sanal COM port |

Sensör seçim gerekçeleri ve devre detayları: [TASARIM.md §2](docs/TASARIM.md#2-donanım-seçimi)

---

## Proje Yapısı

```
├── src/
│   ├── main.c                 # giriş noktası, Error_Handler
│   ├── app/                   # uygulama akışı, sensör veri kaynağı
│   └── bsp/                   # HAL tabanlı sürücüler: clock, adc, timer, gpio, uart, iwdg, ISR
├── lib/fire_core/             # donanımdan bağımsız çekirdek (host'ta test edilir)
│   ├── include/fa_config.h    # tüm eşikler ve sayaçlar
│   └── src/                   # fa_sensor, fa_alarm, fa_indicator, fa_telemetry, fa_sim
├── include/stm32c0xx_hal_conf.h
├── test/                      # Unity testleri (sensor, alarm, output, scenario)
│   └── wokwi/                 # Wokwi uçtan uca senaryo testi (gerçek firmware)
├── tools/gen_ntc_table.py     # NTC lookup tablosu üreteci
├── docs/TASARIM.md            # teknik tasarım dokümanı
├── diagram.json, wokwi.toml   # Wokwi simülasyon devresi
└── platformio.ini
```

---

## Derleme ve Çalıştırma

### Gereksinimler

* VS Code + **PlatformIO IDE** eklentisi
* VS Code + **Wokwi Simulator** eklentisi (ücretsiz lisans: `F1 → Wokwi: Request a New License`)

### Derleme ortamları

| Ortam | Amaç |
|-------|------|
| `wokwi` (varsayılan) | Wokwi simülasyonu: ADC sensörleri, buzzer için 2 kHz ton, IWDG kapalı |
| `nucleo_c031c6` | Gerçek donanım: ADC sensörleri, aktif buzzer, IWDG açık |
| `nucleo_c031c6_demo` | Sensörsüz NUCLEO kartı: sensör verileri senaryo simülatöründen gelir |
| `native` | Bilgisayarda birim testleri |

```bash
pio run -e wokwi            # firmware'i derle
pio test -e native          # birim testlerini çalıştır
pio run -e nucleo_c031c6 -t upload   # gerçek karta yükle
pio device monitor          # UART çıktısını izle (115200)
```

### Wokwi simülasyonu

1. `pio run -e wokwi` ile derle (VS Code: `Cmd+Shift+B`).
2. `diagram.json` dosyasını aç, `F1 → Wokwi: Start Simulator`.
3. Simülasyonda dene:
   * **Normal:** Yeşil LED yanar, saniyede bir durum satırı gelir.
   * **Duman alarmı:** Duman potansiyometresini (MQ-2 analog çıkışını temsil eder) yukarı çevir. 3 ölçüm sonra kırmızı LED yanıp söner ve buzzer çalar.
   * **Sıcaklık alarmı:** NTC'ye tıkla, sıcaklığı 57 °C üstüne çıkar.
   * **Yanlış alarm reddi:** Değeri eşik üstüne çıkarıp 3 saniye dolmadan geri indir. Alarm oluşmaz.
   * **Reset:** **ALARM RESET** butonuna bas (ya da `R` tuşu). Değer hâlâ yüksekse reset reddedilir, düşükse sistem normale döner.
   * **Sensör arızası:** Duman potansiyometresini en alta (0 V) getir. Bu, kablosu kopmuş ve pull-down ile 0 V'a çekilmiş hattı temsil eder. Sarı LED yanıp söner, durum `FAULT` olur.

> **Simülasyon notu:** Wokwi'nin MQ-2 modeli komut satırından çalıştırıldığında ppm değerinden bağımsız sabit bir gerilim veriyor. Ayrıca Wokwi'deki anahtarlar analog sinyali iletmiyor. Bu yüzden simülasyonda MQ-2'nin analog çıkışı bir potansiyometre ile temsil ediliyor. Firmware açısından fark yok: iki durumda da PA0'da 0–3.3 V analog gerilim okunuyor.

### Uçtan uca simülasyon testi (wokwi-cli)

`test/wokwi/alarm_reset.test.yaml`, **gerçek firmware'i** Wokwi'de çalıştırıp sırasıyla şunları doğruluyor: yanlış alarm reddi, 3 ölçümde alarm, koşul sürerken reset reddi, alarmın mandallı kalması, reset kabulü ve sensör arızası.

```bash
export WOKWI_CLI_TOKEN=...      # https://wokwi.com/dashboard/ci
pio run -e wokwi
wokwi-cli --scenario test/wokwi/alarm_reset.test.yaml --timeout 40000 .
```

---

## Örnek UART Çıktısı

Wokwi simülasyonundan alınan gerçek çıktı. Duman eşik üstüne çıkarılıyor, koşul sürerken reset'e basılıyor, sonra duman düşürülüp tekrar reset'e basılıyor:

```
========================================================
 Fire Detection & Alarm Controller  fw 1.0.0
 MCU: STM32C031C6 @ 48 MHz
========================================================
 Sensor source : ADC (PA0 smoke, PA1 temperature)
 Smoke  alarm  : >= 1500 mV (reset < 1300 mV, open < 50 mV)
 Temp   alarm  : >= 57.0 C (reset < 52.0 C)
 Confirmation  : 3 consecutive samples, period 1000 ms
 Watchdog      : disabled
--------------------------------------------------------
[    1] NORMAL | SMOKE  613 mV raw= 761 OK      0/3 | TEMP  24.0 C raw=2093 OK      0/3
[    2] NORMAL | SMOKE  613 mV raw= 761 OK      0/3 | TEMP  24.0 C raw=2093 OK      0/3
[    3] NORMAL | SMOKE 2640 mV raw=3276 OK      1/3 | TEMP  24.0 C raw=2093 OK      0/3
[    4] NORMAL | SMOKE 2640 mV raw=3276 OK      2/3 | TEMP  24.0 C raw=2093 OK      0/3
[    5] ALARM  | SMOKE 2640 mV raw=3276 OK      3/3 | TEMP  24.0 C raw=2093 OK      0/3
[    5] >> ALARM RAISED (cause: SMOKE)
[    5] >> STATE -> ALARM
[    6] ALARM  | SMOKE 2640 mV raw=3276 OK      3/3 | TEMP  24.0 C raw=2093 OK      0/3
[    6] >> RESET BUTTON: REJECTED (condition still active)
[    7] ALARM  | SMOKE  660 mV raw= 819 OK      0/3 | TEMP  24.0 C raw=2093 OK      0/3
[    7] >> RESET BUTTON: ACCEPTED
[    7] >> STATE -> NORMAL
[    8] NORMAL | SMOKE  660 mV raw= 819 OK      0/3 | TEMP  24.0 C raw=2093 OK      0/3
```
