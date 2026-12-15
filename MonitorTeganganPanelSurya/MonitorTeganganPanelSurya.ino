/*
 * Video YouTube (Short): https://youtube.com/shorts/PGtTjh4DapE
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

/*
 * Monitor Tegangan Panel Surya — ESP32 + Pembagi Tegangan + OLED SSD1306
 *
 * Menampilkan tegangan panel surya di layar OLED 128x64, lengkap dengan
 * status RENDAH / BAIK / PENUH dan lampu indikator LED merah + hijau.
 * Panel surya TIDAK BOLEH langsung masuk ke pin ADC ESP32 (maks 3,3 V),
 * jadi tegangannya diturunkan dulu oleh pembagi tegangan dua resistor.
 *
 * Pembagi tegangan (hitungannya):
 *   R1 = 30 kOhm (atas, ke panel), R2 = 5,6 kOhm (bawah, ke GND)
 *   Rasio = R2 / (R1 + R2) = 5,6 / 35,6 = 0,1573
 *   Vout  = Vin x 0,1573
 *   Vin maks = 3,3 / 0,1573 = 21,0 V  (Voc panel surya 12 V sekitar 21 V)
 *   Contoh: panel 12,0 V -> titik tengah 1,89 V (aman untuk ADC)
 *           panel 18,0 V -> titik tengah 2,83 V (masih di bawah 3,3 V)
 *
 * Wiring:
 *   Panel surya (+) -> R1 30 kOhm -> titik tengah -> GPIO34 (ADC)
 *   Titik tengah    -> R2 5,6 kOhm -> GND
 *   Panel surya (-) -> GND ESP32
 *   OLED SSD1306 VCC -> 3V3 ESP32
 *   OLED SSD1306 GND -> GND ESP32
 *   OLED SSD1306 SDA -> GPIO21 (SDA I2C)
 *   OLED SSD1306 SCL -> GPIO22 (SCL I2C)
 *   LED merah anoda  -> GPIO25 via resistor 220 ohm (aktif HIGH)
 *   LED merah katoda -> GND
 *   LED hijau anoda  -> GPIO26 via resistor 220 ohm (aktif HIGH)
 *   LED hijau katoda -> GND
 *   ESP32 VIN        -> catu USB 5 V
 *
 * Status tegangan panel:
 *   di bawah 12,0 V        -> RENDAH (LED merah menyala)
 *   12,0 V sampai 17,0 V   -> BAIK   (LED hijau menyala)
 *   di atas 17,0 V         -> PENUH  (LED hijau menyala)
 *
 * Library yang dipakai:
 *   Adafruit SSD1306 (2.5.17), Adafruit GFX Library (1.13.0),
 *   Adafruit BusIO, Adafruit Unified Sensor (1.1.15)
 *
 * Catatan: ADC ESP32 hanya perkiraan (toleransi pabrik +-10%); alat ini
 * untuk memantau, bukan alat ukur presisi. Kalibrasi dengan multimeter
 * bila perlu angka yang lebih tepat.
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------------------------------------------------------------------
// Konfigurasi
// ---------------------------------------------------------------------------

// Pin ADC panel (GPIO34 = ADC1 channel 6, hanya input)
const uint8_t PIN_ADC_PANEL = 34;

// Pin I2C (bawaan ESP32)
const uint8_t PIN_SDA = 21;
const uint8_t PIN_SCL = 22;

// Pin lampu indikator (aktif HIGH, via resistor 220 ohm)
const uint8_t PIN_LED_MERAH = 25;
const uint8_t PIN_LED_HIJAU = 26;

// Alamat I2C dan ukuran layar OLED
const uint8_t ALAMAT_OLED = 0x3C;
const uint8_t LEBAR_OLED = 128;
const uint8_t TINGGI_OLED = 64;

// Pembagi tegangan (ohm). Rasio dihitung dari kedua nilai ini,
// jangan tulis angka rasio mentah tanpa nama.
const float RESISTOR_ATAS_OHM = 30000.0;   // R1, panel ke titik tengah
const float RESISTOR_BAWAH_OHM = 5600.0;   // R2, titik tengah ke GND
const float RASIO_PEMBAGI =
    RESISTOR_BAWAH_OHM / (RESISTOR_ATAS_OHM + RESISTOR_BAWAH_OHM);

// Tegangan panel maksimum yang masih aman dibaca (volt)
const float TEGANGAN_PANEL_MAKSIMUM_V = 21.0;

// ADC ESP32 12-bit (0-4095) dengan tegangan acuan 3,3 V
const uint16_t ADC_MAKSIMAL = 4095;
const float TEGANGAN_ACUAN_ADC_V = 3.3;

// Ambang status tegangan panel (volt)
const float AMBANG_RENDAH_V = 12.0;  // di bawah ini: RENDAH
const float AMBANG_PENUH_V = 17.0;   // di atas ini: PENUH

// Pembacaan ADC: jumlah sampel yang dirata-rata + jeda antar baca
const uint8_t JUMLAH_SAMPEL_ADC = 10;
const unsigned long INTERVAL_BACA_MS = 500;

// Lebar bar tegangan di OLED (piksel, dari total lebar 128)
const uint8_t LEBAR_BAR_PIKSEL = 100;

// ---------------------------------------------------------------------------
// Objek perangkat
// ---------------------------------------------------------------------------
Adafruit_SSD1306 layarOled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);

// Status tegangan panel saat ini
enum StatusPanel { STATUS_RENDAH, STATUS_BAIK, STATUS_PENUH };

// ---------------------------------------------------------------------------
// Baca tegangan panel: rata-rata 10 sampel ADC, lalu kembalikan ke volt panel
// ---------------------------------------------------------------------------
float bacaTeganganPanel() {
  uint32_t jumlahADC = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL_ADC; i++) {
    jumlahADC += analogRead(PIN_ADC_PANEL);
    delay(5);
  }
  float rataADC = (float)jumlahADC / JUMLAH_SAMPEL_ADC;
  float teganganTitikTengahV =
      rataADC / ADC_MAKSIMAL * TEGANGAN_ACUAN_ADC_V;
  return teganganTitikTengahV / RASIO_PEMBAGI;
}

// ---------------------------------------------------------------------------
// Tentukan status dari tegangan panel
// ---------------------------------------------------------------------------
StatusPanel tentukanStatus(float teganganPanelV) {
  if (teganganPanelV < AMBANG_RENDAH_V) {
    return STATUS_RENDAH;
  }
  if (teganganPanelV > AMBANG_PENUH_V) {
    return STATUS_PENUH;
  }
  return STATUS_BAIK;
}

const char* namaStatus(StatusPanel status) {
  switch (status) {
    case STATUS_RENDAH: return "RENDAH";
    case STATUS_PENUH: return "PENUH";
    default: return "BAIK";
  }
}

// ---------------------------------------------------------------------------
// Lampu indikator: merah untuk RENDAH, hijau untuk BAIK dan PENUH
// ---------------------------------------------------------------------------
void perbaruiIndikator(StatusPanel status) {
  digitalWrite(PIN_LED_MERAH, status == STATUS_RENDAH ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, status == STATUS_RENDAH ? LOW : HIGH);
}

// ---------------------------------------------------------------------------
// Tampilkan tegangan + bar + status di OLED
// ---------------------------------------------------------------------------
void tampilkanOled(float teganganPanelV, StatusPanel status) {
  char teksTegangan[8];
  dtostrf(teganganPanelV, 4, 2, teksTegangan);

  layarOled.clearDisplay();
  layarOled.setTextColor(SSD1306_WHITE);

  layarOled.setTextSize(1);
  layarOled.setCursor(0, 0);
  layarOled.print("PANEL SURYA");

  layarOled.setTextSize(3);
  layarOled.setCursor(0, 14);
  layarOled.print(teksTegangan);
  layarOled.setTextSize(2);
  layarOled.print(" V");

  // Bar tegangan: penuh saat panel mencapai 21,0 V
  uint8_t lebarIsi = (uint8_t)(teganganPanelV / TEGANGAN_PANEL_MAKSIMUM_V *
                               LEBAR_BAR_PIKSEL);
  if (lebarIsi > LEBAR_BAR_PIKSEL) {
    lebarIsi = LEBAR_BAR_PIKSEL;
  }
  layarOled.drawRect(0, 44, LEBAR_BAR_PIKSEL + 4, 10, SSD1306_WHITE);
  layarOled.fillRect(2, 46, lebarIsi, 6, SSD1306_WHITE);

  layarOled.setTextSize(1);
  layarOled.setCursor(0, 57);
  layarOled.print("Status: ");
  layarOled.print(namaStatus(status));

  layarOled.display();
}

// ---------------------------------------------------------------------------
// Setup: pin, ADC, I2C, OLED
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("Monitor Tegangan Panel Surya mulai.");

  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  digitalWrite(PIN_LED_MERAH, LOW);
  digitalWrite(PIN_LED_HIJAU, LOW);

  analogReadResolution(12);  // ADC 12-bit: 0-4095 untuk 0-3,3 V
  analogSetAttenuation(ADC_11db);  // rentang penuh 0-3,3 V di GPIO34

  Wire.begin(PIN_SDA, PIN_SCL);

  if (!layarOled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan di alamat 0x3C, cek kabel SDA/SCL.");
    while (true) {
      delay(1000);
    }
  }
  layarOled.clearDisplay();
  layarOled.setTextSize(2);
  layarOled.setTextColor(SSD1306_WHITE);
  layarOled.setCursor(0, 20);
  layarOled.print("PANEL");
  layarOled.setCursor(0, 40);
  layarOled.print("SURYA");
  layarOled.display();
  delay(1500);
}

// ---------------------------------------------------------------------------
// Loop: baca tiap 500 ms, tampilkan di OLED + Serial + lampu indikator
// ---------------------------------------------------------------------------
void loop() {
  static unsigned long waktuBacaTerakhir = 0;
  unsigned long sekarang = millis();
  if (sekarang - waktuBacaTerakhir < INTERVAL_BACA_MS) {
    return;
  }
  waktuBacaTerakhir = sekarang;

  float teganganPanelV = bacaTeganganPanel();
  StatusPanel status = tentukanStatus(teganganPanelV);

  tampilkanOled(teganganPanelV, status);
  perbaruiIndikator(status);

  Serial.print("Tegangan panel: ");
  Serial.print(teganganPanelV, 2);
  Serial.print(" V  Status: ");
  Serial.println(namaStatus(status));
}
