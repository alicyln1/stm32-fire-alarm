# Yangın Algılama ve Alarm Kontrol Sistemi – Teknik Tasarım Dokümanı

| | |
|---|---|
| **Hedef** | STM32C031C6T6 (NUCLEO-C031C6), Cortex-M0+, 48 MHz, 32 KB Flash / 12 KB RAM |
| **Yazılım** | C11, STM32CubeC0 HAL, bare-metal (RTOS yok) |
| **Derleme** | PlatformIO (GCC 14 arm-none-eabi) |
| **Simülasyon** | Wokwi (VS Code eklentisi) |
| **Sürüm** | 1.0.0 |

---

## 1. Gereksinim İzlenebilirlik Tablosu

| # | Gereksinim | Çözüm | Kod | Test |
|---|------------|-------|-----|------|
| G1 | Duman ve sıcaklık analog verilerinin ADC ile okunması | ADC1, PA0 (IN0) duman, PA1 (IN1) sıcaklık, 12 bit, okuma başına 8 örnek ortalaması | `src/bsp/bsp_adc.c` | Wokwi |
| G2 | Timer ile 1 sn'de bir güncelleme | TIM3 güncelleme kesmesi (PSC 47999, ARR 999 → 1 Hz) bayrak kaldırır, işlem ana döngüde yapılır | `src/bsp/bsp_timer.c`, `src/app/app.c` | Wokwi (zaman damgaları) |
| G3 | Eşik değerlerine göre değerlendirme | Kanal başına alarm ve reset (histerezis) eşikleri | `lib/fire_core/src/fa_alarm.c`, `fa_config.h` | `test_alarm` |
| G4 | Normal / Alarm / Hata durumları | 3 durumlu durum makinesi, öncelik ALARM > FAULT > NORMAL | `fa_alarm.c` | `test_alarm`, `test_scenario` |
| G5 | Eşik art arda 3 ölçümde aşılırsa alarm | Kanal başına ardışık aşım sayacı; geçersiz ölçüm diziyi bozar | `fa_alarm.c` `update_over_counter()` | `test_alarm_requires_three_consecutive_samples`, `test_two_sample_spike_is_rejected` |
| G6 | Alarmda LED ve buzzer'ın GPIO ile sürülmesi | Kırmızı LED 2 Hz yanıp söner, buzzer ISO 8201 temporal-3 deseninde çalar | `fa_indicator.c`, `bsp_gpio.c` | `test_output` |
| G7 | Sensör kopukluğu / geçersiz veri → Hata | ADC ray bantları (açık/kısa devre), ADC sürücü hatası, 2 ardışık geçersiz ölçümde hata onayı | `fa_sensor.c`, `fa_alarm.c` | `test_sensor`, `test_alarm` |
| G8 | Sensör değerleri ve durumun UART'tan gönderilmesi | USART2, 115200 8N1, saniyede bir durum satırı + olay satırları | `fa_telemetry.c`, `bsp_uart.c` | `test_output` |
| G9 | Alarmın harici butonla sıfırlanması, koşul sürüyorsa alarmda kalınması | PA8 EXTI + yazılımsal debounce; reset yalnızca tüm geçerli sensörler reset eşiğinin altındaysa kabul edilir | `bsp_gpio.c`, `fa_alarm_request_reset()` | `test_reset_*`, `test_scenario` |

---

## 2. Donanım Seçimi

### 2.1 Mikrodenetleyici – NUCLEO-C031C6

* Görev için gereken her çevre birimi var: ADC, genel amaçlı timer, USART, EXTI, IWDG.
* Wokwi STM32C031'de ADC, timer, USART ve EXTI'yi simüle ediyor. Böylece donanım olmadan da **gerçek HAL firmware'i** (aynı `.elf`) çalıştırılabiliyor.
* ST-LINK sanal COM portu USART2'ye (PA2/PA3) bağlı, gerçek kartta UART için ek dönüştürücü gerekmiyor.
* Düşük maliyetli bir Cortex-M0+. Kaynak kullanımı: Flash ~%44, RAM ~%9 (release build).

### 2.2 Duman Sensörü – MQ-2 (analog çıkış)

* Duman ve yanıcı gazlara duyarlı, analog çıkışı (AOUT) yoğunlukla birlikte artan yaygın bir modül.
* Modül 5 V ile çalışıyor (ısıtıcı). Çıkış STM32'nin 3.3 V ADC girişine **10 kΩ / 20 kΩ gerilim bölücü** ile uyarlanıyor (5 V → 3.33 V).
* Bölücü çıkışında MCU tarafına **47 kΩ pull-down** konuyor. Kablo koptuğunda giriş 0 V'a çekiliyor, çalışan bir MQ-2 ise temiz havada da sıfırdan büyük bir taban gerilimi veriyor. 50 mV altı okumalar bu sayede **açık devre** olarak ayırt edilebiliyor.
* **Simülasyonda:** Wokwi'nin MQ-2 modeli komut satırında ppm değerinden bağımsız sabit gerilim verdiği için, MQ-2'nin analog çıkışı Wokwi devresinde bir **potansiyometre** ile temsil ediliyor. Firmware açısından fark yok, PA0'da 0–3.3 V okunuyor.
* Not: Ticari yangın dedektörleri genelde fotoelektrik (optik saçılma) ölçüm kullanır. Görev analog sensör istediği için MQ-2 seçildi. Yazılım, analog çıkış veren herhangi bir duman sensörüyle yalnızca eşik değiştirilerek kullanılabilir.

### 2.3 Sıcaklık Sensörü – 10 kΩ NTC (B = 3950)

```
VDDA (3.3 V)
   │
  [10 kΩ]  seri direnç (kart üzerinde)
   │
   ├──────► PA1 (ADC1_IN1)
   │
  [NTC 10 kΩ @25 °C]  (sensör kablosu)
   │
  GND
```

* NTC, LM35 gibi aktif sensörlere göre **arıza teşhisine daha uygun**: devre ayrıntıları aşağıda.
  * NTC kopuk ise seri direnç girişi VDDA'ya çeker → ADC ≈ 4095 → **OPEN**.
  * Hat GND'ye kısa devre ise ADC ≈ 0 → **SHORT**.
  * LM35'te kopukluk 0 V (= 0 °C) verir, geçerli bir ölçümden ayırt edilemez.
* Beta denklemi Cortex-M0+'da (FPU yok) `log()` gerektirdiği için, `tools/gen_ntc_table.py` ile **-40…+125 °C aralığında 5 °C adımlı bir lookup tablosu** üretiliyor. Firmware tablo üzerinde doğrusal interpolasyon yapıyor: sadece tam sayı aritmetiği, deterministik süre, `libm` yok.

### 2.4 Çıkışlar ve Buton

| Sinyal | Pin | Donanım |
|--------|-----|---------|
| Yeşil LED (NORMAL) | PB3 | 330 Ω seri direnç |
| Kırmızı LED (ALARM) | PB4 | 330 Ω seri direnç |
| Sarı LED (FAULT) | PB5 | 330 Ω seri direnç |
| Heartbeat | PA5 | Kart üstü LD4, her ölçümde toggle (1 sn timer'ın canlı göstergesi) |
| Buzzer | PA7 | NPN transistör (ör. BC547) + flyback diyot ile low-side sürülen 5 V aktif buzzer |
| Reset butonu | PA8 | GND'ye bağlanan buton, dahili pull-up, düşen kenar EXTI |

### 2.5 Pin Haritası Özeti

| Pin | Fonksiyon | Mod |
|-----|-----------|-----|
| PA0 | Duman AIN | Analog, ADC1_IN0 |
| PA1 | Sıcaklık AIN | Analog, ADC1_IN1 |
| PA2 | USART2_TX | AF1, push-pull |
| PA3 | USART2_RX | AF1, pull-up |
| PA5 | LD4 heartbeat | Çıkış PP |
| PA7 | Buzzer | Çıkış PP |
| PA8 | Reset butonu | Giriş pull-up, EXTI8 düşen kenar |
| PB3/PB4/PB5 | LED'ler | Çıkış PP |

---

## 3. Çevre Birimi Konfigürasyonları

### 3.1 Saat (RCC)

| Parametre | Değer |
|-----------|-------|
| Kaynak | HSI48, bölücü /1 (reset sonrası /4 = 12 MHz'dir) |
| SYSCLK / HCLK / PCLK | 48 MHz / 48 MHz / 48 MHz |
| Flash gecikmesi | 1 wait state |
| SysTick | 1 kHz (HAL tick), en düşük öncelik |

### 3.2 ADC1

| Parametre | Değer | Gerekçe |
|-----------|-------|---------|
| Saat | PCLK/2 = 24 MHz, senkron | C0 için maksimum 35 MHz |
| Çözünürlük | 12 bit, sağa hizalı | |
| Sequencer | Sabit (CHSELR bit maskesi), aynı anda tek kanal | Okumadan önce önceki kanal çıkarılıp yenisi ekleniyor |
| Tetik | Yazılım, tekli dönüşüm | Zamanlama TIM3'ten geliyor |
| Örnekleme süresi | 160.5 ADC cycle (~6.7 µs) | NTC bölücünün ~5 kΩ kaynak empedansı için yeterli şarj süresi |
| Kalibrasyon | Açılışta `HAL_ADCEx_Calibration_Start` | Ofset hatasını giderir |
| Oversampling | Yazılımsal, 8 örnek ortalaması | Gürültü filtresi (~3 bit) |
| Okuma yöntemi | Polling, 5 ms timeout | 2 kanal × 8 örnek < 1 ms, DMA gereksiz karmaşıklık olurdu |

### 3.3 TIM3 – Ölçüm Zaman Tabanı

| Parametre | Değer |
|-----------|-------|
| Giriş saati | 48 MHz |
| Prescaler | 47999 → 1 kHz sayaç |
| Auto-reload | 999 → **1 Hz** update olayı |
| Kesme | TIM3_IRQn, öncelik 2 |
| ISR | Yalnızca bayrağı temizler ve `s_tick_pending` sayacını artırır |

ISR'ler kısa tutuldu: ADC okuma, karar ve UART gönderimi ana döngüde yapılıyor. Ana döngü bir periyodu kaçırırsa `bsp_timer_overruns()` sayacı bunu raporluyor.

### 3.4 TIM14 – Buzzer Tonu (yalnızca `FA_CFG_BUZZER_PASSIVE=1`)

Wokwi'deki buzzer yalnızca kare dalga ile ses çıkarıyor. Wokwi build'inde TIM14 4 kHz kesme üretiyor ve PA7 GPIO'su toggle edilerek **2 kHz** ton elde ediliyor. Gerçek donanım build'inde aktif buzzer kullanıldığı için PA7 statik seviye ile sürülüyor. İki durumda da buzzer **GPIO üzerinden** kontrol ediliyor.

### 3.5 USART2

| Parametre | Değer |
|-----------|-------|
| Pinler | PA2 TX / PA3 RX (AF1), ST-LINK VCP |
| Format | 115200 baud, 8N1, akış kontrolü yok |
| Gönderim | Bloklayan, uzunluğa bağlı timeout (UART takılsa bile kontrol döngüsü devam eder) |

### 3.6 GPIO / EXTI

* Çıkışlar, glitch olmaması için **önce pasif seviyeye yazılıp sonra** çıkış moduna alınıyor.
* Buton: `GPIO_MODE_IT_FALLING` + pull-up, EXTI4_15_IRQn (öncelik 2).
* **Debounce:** ISR sadece kenarın zamanını kaydediyor. Ana döngü 40 ms sonra pin hâlâ LOW ise basışı kabul ediyor. İki basış arasında bırakma şartı var (basılı tutmak tekrar tetiklemez).

### 3.7 IWDG (yalnızca gerçek donanım)

* LSI 32 kHz / 64, reload 1000 → **~2 s** timeout. Ana döngünün her turunda yenileniyor.
* Açılışta reset nedeni okunuyor; watchdog reset'i UART başlık mesajında raporlanıyor.
* Wokwi, STM32C0'da IWDG'yi modellemediği için `wokwi` ortamında kapalı.

### 3.8 Kesme Öncelikleri

| Kaynak | Öncelik |
|--------|---------|
| TIM14 (ton) | 1 |
| TIM3 (1 Hz tick) | 2 |
| EXTI4_15 (buton) | 2 |
| SysTick | 3 |

---

## 4. Yazılım Mimarisi

```
┌───────────────────────────────────────────────────────────┐
│ src/app            app.c  sensor_source.c                 │  uygulama: akış, raporlama
├───────────────────────────────────────────────────────────┤
│ lib/fire_core      fa_sensor  fa_alarm  fa_indicator      │  donanımdan bağımsız iş
│                    fa_telemetry  fa_sim                   │  mantığı (host'ta test edilir)
├───────────────────────────────────────────────────────────┤
│ src/bsp            adc  timer  gpio  uart  iwdg  clock    │  donanım soyutlama (HAL)
├───────────────────────────────────────────────────────────┤
│ STM32CubeC0 HAL / CMSIS                                   │
└───────────────────────────────────────────────────────────┘
```

* **`lib/fire_core`** HAL'e hiç bağımlı değil, yalnızca sayılarla çalışıyor. Bu sayede karar mantığının tamamı bilgisayarda **Unity** ile test ediliyor (`pio test -e native`).
* **`sensor_source`** soyutlaması veriyi ADC'den ya da senaryo simülatöründen (`fa_sim`) alıyor. Uygulamanın geri kalanı farkı bilmiyor.
* Eşikler ve sayaçlar `fa_config.h` içinde, derleme bayraklarıyla (`-DFA_TEMP_ALARM_DC=600` gibi) kod değiştirmeden ayarlanabiliyor. Tutarsız konfigürasyon (`CLEAR >= ALARM`) derlemede `#error` ile yakalanıyor.

### 4.1 Çalışma Modeli

```
TIM3 IRQ (1 Hz)  ──► tick bayrağı ─┐
EXTI8 IRQ        ──► kenar bayrağı ┼──► app_poll()  (süper döngü)
SysTick (1 kHz)  ──► HAL tick ─────┘      ├─ tick varsa   : sensörleri oku → durum makinesi → UART
                                          ├─ basış varsa  : reset talebi
                                          ├─ her turda    : LED/buzzer desenini güncelle, IWDG'yi yenile
                                          └─ __WFI()      : bir sonraki kesmeye kadar uyku
```

### 4.2 Bir Ölçüm Döngüsü

1. `sensor_source_read()`: her kanal için 8 ADC örneği alınıp ortalaması hesaplanır.
2. `fa_smoke_evaluate()` / `fa_temp_evaluate()`: ham değer mV'a veya 0.1 °C'ye çevrilir, örnek bazında geçerlilik kontrolü yapılır.
3. `fa_alarm_process()`:
   * Hata filtresi: 2 ardışık geçersiz ölçümde arıza, 3 ardışık geçerli ölçümde iyileşme.
   * Aşım sayacı: geçerli ve `değer ≥ alarm eşiği` ise artar, aksi halde sıfırlanır.
   * Sayaç 3'e ulaşırsa alarm **mandallanır** (latch).
4. Durum satırı ve (varsa) olay satırları UART'tan gönderilir.

---

## 5. Durum Makinesi

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> ALARM : bir sensör 3 ardışık ölçümde eşiği aştı
    FAULT  --> ALARM : diğer (sağlam) sensör 3 ardışık ölçümde eşiği aştı
    NORMAL --> FAULT : sensör 2 ardışık geçersiz ölçüm verdi
    FAULT  --> NORMAL : arızalı sensör 3 ardışık geçerli ölçüm verdi
    ALARM  --> ALARM : reset butonu ve koşul hâlâ aktif (reddedildi)
    ALARM  --> NORMAL : reset butonu, koşul yok, arıza yok
    ALARM  --> FAULT  : reset butonu, koşul yok, sensör arızalı
```

### 5.1 Tasarım Kararları

| Karar | Gerekçe |
|-------|---------|
| **ALARM mandallı (latching)** | Yangın panellerinde alarm, operatör onaylayana kadar sürer. Kısa süreli bir yangın sinyali kaybolsa bile kimse görmeden sessizce kapanmaz. |
| **Öncelik ALARM > FAULT** | Bir sensörün arızası, diğer sensörün algıladığı yangını maskelememeli. |
| **Arızalı sensör alarm üretemez** | Kısa devre olmuş bir NTC "aşırı sıcak" gibi görünür. Geçersiz örnekler aşım sayacını sıfırlar, böylece kablo arızası yanlış alarm üretmez (`test_shorted_ntc_cannot_raise_alarm`). |
| **Geçersiz örnek "ardışık" diziyi bozar** | "Art arda 3 ölçüm" şartı geçerli ölçümler için sağlanmalı. |
| **Reset histerezisi** | Reset için değer, alarm eşiğinin biraz altındaki *reset eşiğine* inmeli. Eşik sınırında salınan bir sinyalle alarm/reset döngüsüne girilmez. |
| **Reset sonrası 3 yeni ölçüm** | Reset aşım sayaçlarını sıfırlar. Yeni bir alarm yine 3 ardışık ölçüm gerektirir. |
| **Duman için üst arıza sınırı yok** | Çok yoğun duman girişi raya (3.3 V) götürebilir. Bunu arıza saymak gerçek bir yangını bastırırdı. |
| **Arıza onayı 2 ölçüm, iyileşme 3 ölçüm** | Tek bir parazit arıza üretmez, temassız bir konnektör de arıza/normal arasında hızla gidip gelmez. |

---

## 6. Eşik Değerleri

| Parametre | Değer | Gerekçe |
|-----------|-------|---------|
| Sıcaklık alarm | **57.0 °C** | EN 54-5 A1 sınıfı ısı dedektörlerinin tipik statik tepki sıcaklığı |
| Sıcaklık reset | 52.0 °C | 5 °C histerezis |
| Sıcaklık OPEN | ADC > 4030 (~ -45 °C altı) | NTC kopuk, seri direnç girişi VDDA'ya çekiyor |
| Sıcaklık SHORT | ADC < 110 (~ +135 °C üstü) | İç ortam sensörü için fiziksel olarak anlamsız. Alarm çok daha önce tetiklenmiş olur. |
| Duman alarm | **1500 mV** | ADC aralığının ~%45'i. Temiz hava tabanının (birkaç yüz mV) belirgin şekilde üstünde. |
| Duman reset | 1300 mV | Histerezis |
| Duman OPEN | < 50 mV | Pull-down nedeniyle kopuk hat ~0 V okunur |
| Alarm onayı | 3 ardışık ölçüm | Görev şartı |

> MQ-2'nin mutlak ppm değeri sensöre ve ortama göre kalibrasyon ister (R0 ölçümü). Bu nedenle sistem kalibrasyon gerektirmeyen **gerilim eşiğiyle** çalışıyor. Sahada eşik, devreye alma sırasında `FA_SMOKE_ALARM_MV` ile ayarlanır.

---

## 7. UART Çıktısı

Açılış başlığı aktif konfigürasyonu gösteriyor. Ardından saniyede bir durum satırı geliyor:

```
[   12] NORMAL | SMOKE  612 mV raw= 760 OK      0/3 | TEMP  24.0 C raw=2140 OK      0/3
[   13] NORMAL | SMOKE 1720 mV raw=2135 OK      1/3 | TEMP  24.0 C raw=2140 OK      0/3
[   14] NORMAL | SMOKE 1730 mV raw=2147 OK      2/3 | TEMP  24.0 C raw=2140 OK      0/3
[   15] ALARM  | SMOKE 1730 mV raw=2147 OK      3/3 | TEMP  24.0 C raw=2140 OK      0/3
[   15] >> ALARM RAISED (cause: SMOKE)
[   15] >> STATE -> ALARM
[   21] >> RESET BUTTON: REJECTED (condition still active)
```

| Alan | Anlamı |
|------|--------|
| `[   12]` | Açılıştan beri saniye (ölçüm sayısı) |
| `NORMAL/ALARM/FAULT` | Sistem durumu |
| `612 mV`, `24.0 C` | Mühendislik birimi |
| `raw=` | Ortalaması alınmış ADC değeri |
| `OK/OPEN/SHORT/ADC_ERR/FAULT` | Örnek durumu (`FAULT` = onaylanmış arıza) |
| `1/3` | Ardışık aşım sayacı / onay için gereken sayı |
| `>> ...` | Olay satırı (alarm, arıza, iyileşme, reset sonucu, durum değişimi) |

Format yalnızca tam sayı aritmetiği kullanıyor (`printf` float desteği gerekmiyor) ve satır tabanlı olduğu için bir PC aracıyla kolayca parse edilebiliyor.

---

## 8. Doğrulama

### 8.1 Birim ve Entegrasyon Testleri (host)

```bash
pio test -e native
```

| Test paketi | Kapsam | Test sayısı |
|-------------|--------|-------------|
| `test_sensor` | ADC→mV, NTC tablosu (tablo noktaları, interpolasyon, monotonluk, ters dönüşüm), açık/kısa devre bantları | 17 |
| `test_alarm` | 3 ölçüm onayı, spike reddi, latch, reset kabul/ret, histerezis, arıza onayı/iyileşme, öncelikler, NULL güvenliği | 22 |
| `test_output` | LED desenleri, temporal-3 buzzer, telemetri formatı, buffer taşması güvenliği | 14 |
| `test_scenario` | 120 sn'lik senaryonun tamamı saniye saniye. Ölçüm hattı ve durum makinesi firmware'deki gibi bağlı. | 3 |

Testler GitHub Actions'ta her push'ta çalışıyor ve üç firmware varyantı da derleniyor (`.github/workflows/ci.yml`). Wokwi senaryo testi kişisel bir API token'ı gerektirdiği için yerelde `wokwi-cli` ile çalıştırılıyor (bkz. README).

### 8.2 Simülasyon (Wokwi)

`diagram.json` devresi:

* **Duman potansiyometresi**: MQ-2 analog çıkışını temsil eder. En alta (0 V) çekmek, kopuk ve pull-down ile 0 V'a çekilmiş hattı simüle eder (arıza testi).
* **NTC sıcaklık sensörü**: Wokwi'nin 10 kΩ / B=3950 modeli. Simülasyonda ayarlanan 24 °C ve 70 °C değerleri firmware'de birebir 24.0 °C ve 70.0 °C olarak okundu, lookup tablosu doğrulandı.
* 3 LED, buzzer ve **ALARM RESET** butonu (klavyede `R` tuşu). Butonda Wokwi'nin bounce simülasyonu açık, yazılımsal debounce'u da test ediyor.

**Uçtan uca senaryo testi.** `test/wokwi/alarm_reset.test.yaml` derlenmiş `firmware.elf`'i Wokwi'de çalıştırıp seri çıktıyı adım adım doğruluyor: yanlış alarm reddi, 3 ölçümde alarm, koşul sürerken reset reddi, mandallı alarm, reset kabulü, sensör arızası.

```bash
wokwi-cli --scenario test/wokwi/alarm_reset.test.yaml --timeout 40000 .
```

**Simülasyonda bulunan ve düzeltilen konular:**

| Bulgu | Çözüm |
|-------|-------|
| `__WFI` sonrası çekirdek Wokwi'de uyanmıyor | `FA_CFG_USE_WFI` bayrağı eklendi, `wokwi` ortamında kapalı, gerçek donanımda açık |
| C0 ADC "tam konfigüre edilebilir" sequencer modunda kanallar karışıyor | Sabit sequencer moduna (CHSELR bit maskesi) geçildi, her okumada tek kanal etkin |
| Olay satırında aynı buffer hem kaynak hem hedef olarak kullanılıyordu (çakışan `snprintf`) | Olay metni ayrı buffer'da hazırlanıyor |
| UART gönderim timeout'u sınırda | Nominal sürenin 2 katı + 20 ms pay |

### 8.3 Senaryo Modu (sensörsüz kart)

`nucleo_c031c6_demo` ortamı ADC yerine `fa_sim` senaryosunu kullanıyor. Sensör bağlı olmayan çıplak bir NUCLEO kartında bütün durumlar (spike reddi, duman alarmı, NTC kopukluğu, sıcaklık alarmı) sırayla gözlenebiliyor.

---

## 9. Kısıtlar ve Geliştirme Önerileri

* **Sıcaklık artış hızı (rate-of-rise, EN 54-5 A1R):** Mevcut tasarım statik eşik kullanıyor. dT/dt tabanlı ikinci bir kriter eklenebilir.
* **Duman kalibrasyonu:** Açılışta temiz hava tabanı öğrenilip eşik buna göre (ör. taban + ΔV) dinamik ayarlanabilir. Sensör yaşlanma/kirlenme takibi yapılabilir.
* **UART:** Daha yüksek veri hızlarında interrupt/DMA tabanlı ring buffer'a geçilebilir.
* **Kalıcı olay kaydı:** Alarm/arıza olayları zaman damgasıyla Flash'a yazılabilir.
* **Arıza bildirimi:** Arıza durumunda periyodik kısa buzzer sinyali (panel standartlarındaki "fault sounder") eklenebilir.
