# Monitor Tegangan Panel Surya — ESP32 + Pembagi Tegangan + OLED SSD1306

Panel suryamu tegangannya turun, tapi kamu tidak pernah tahu? Alat kecil
ini menampilkan tegangan panel suryamu di layar OLED, detik demi detik.
Tegangan panel TIDAK BOLEH langsung masuk ke pin ESP32 (maks 3,3 V), jadi
dua resistor membaginya dulu: 21 volt dari panel turun jadi 3,3 volt yang
aman dibaca ADC. Layar menampilkan tegangannya besar-besar, plus status
RENDAH / BAIK / PENUH dan lampu LED merah-hijau.

Video penjelasan (60 detik):
https://youtube.com/shorts/PGtTjh4DapE

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Panel surya 12 V | Sumber yang diukur (Voc sekitar 21 V) |
| Resistor 30 kOhm | R1 pembagi tegangan (atas, panel ke titik tengah) |
| Resistor 5,6 kOhm | R2 pembagi tegangan (bawah, titik tengah ke GND) |
| OLED SSD1306 128x64 | Tampil tegangan + bar + status (bus I2C, alamat 0x3C) |
| LED hijau + resistor 220 ohm | Menyala kalau tegangan BAIK atau PENUH (GPIO25, aktif HIGH) |
| LED merah + resistor 220 ohm | Menyala kalau tegangan RENDAH (GPIO26, aktif HIGH) |
| Catu USB 5V | Catu daya ESP32 (VIN) |

## Wiring

| Dari | Ke |
|---|---|
| Panel surya (+) | R1 30 kOhm -> titik tengah |
| Titik tengah | GPIO34 ESP32 (ADC1 CH6) |
| Titik tengah | R2 5,6 kOhm -> GND |
| Panel surya (-) | GND ESP32 |
| OLED VCC | ESP32 3V3 |
| OLED GND | ESP32 GND |
| OLED SDA | ESP32 GPIO21 (SDA I2C) |
| OLED SCL | ESP32 GPIO22 (SCL I2C) |
| LED hijau anoda | ESP32 GPIO25 via resistor 220 ohm (aktif HIGH) |
| LED hijau katoda | GND |
| LED merah anoda | ESP32 GPIO26 via resistor 220 ohm (aktif HIGH) |
| LED merah katoda | GND |
| ESP32 VIN | Catu USB 5 V |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. Pembagi tegangan menurunkan tegangan panel ke level ADC: rasio =
   R2 / (R1 + R2) = 5,6 / 35,6 = 0,1573. Jadi panel 12,0 V menghasilkan
   1,89 V di titik tengah, dan panel 18,0 V menghasilkan 2,83 V — keduanya
   aman di bawah 3,3 V. Panel maksimal yang bisa dibaca adalah
   3,3 / 0,1573 = 21,0 V, pas untuk Voc panel surya 12 V.
2. ESP32 membaca pin ADC GPIO34 sebanyak 10 kali lalu merata-ratakannya,
   supaya angka yang tampil tidak goyang. Hasil rata-rata diubah kembali
   ke volt panel dengan membagi hasil ADC dengan rasio 0,1573.
3. ESP32 membaca dan memperbarui OLED tiap 500 milidetik. OLED menampilkan
   tegangan panel besar-besar, bar yang terisi sesuai tegangan (penuh saat
   21,0 V), dan statusnya.
4. Status memakai dua ambang: di bawah 12,0 V = RENDAH (LED merah menyala),
   12,0 V sampai 17,0 V = BAIK (LED hijau menyala), di atas 17,0 V = PENUH
   (LED hijau menyala, panel sedang bekerja maksimal).
5. Kalau OLED tidak menjawab di alamat I2C 0x3C, sketch berhenti di setup
   dan mencetak pesan kesalahan ke Serial Monitor — cek kabel SDA/SCL dan
   alamatnya.

Catatan: ADC ESP32 hanya perkiraan (toleransi pabrik); alat ini untuk
memantau, bukan alat ukur presisi. Kalibrasi dengan multimeter bila perlu
angka yang lebih tepat.

## Konfigurasi

Ubah ambang status di sketch bila panelmu berbeda:

```cpp
const float AMBANG_RENDAH_V = 12.0;  // di bawah ini: RENDAH
const float AMBANG_PENUH_V = 17.0;   // di atas ini: PENUH
```

Rasio pembagi dihitung otomatis dari `RESISTOR_ATAS_OHM` (30.000) dan
`RESISTOR_BAWAH_OHM` (5.600) — ganti kedua nilai itu bila memakai resistor
lain, dan pastikan panel maksimal (3,3 / rasio) tetap di atas Voc panelmu.

## Hasil compile (terverifikasi)

- Sketch: 336.257 byte (25%) dari program storage
- RAM: 24.864 byte (7%) dari dynamic memory
- Board: ESP32 DevKit, core ESP32 4.0.0, arduino-cli 1.6.0
- Library: Adafruit SSD1306 2.5.17, Adafruit GFX 1.13.0, Adafruit BusIO,
  Adafruit Unified Sensor 1.1.15
