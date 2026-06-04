#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>

// === 1. KONFIGURASI HOTSPOT HP ===
const char* ssid = "OPPO A60";
const char* password = "1234567890";

// === 2. KONFIGURASI SERVER HTTPS & API KEY ===
const char* server_url = "https://teguhprasetyo.cloud/api/telemetry";
const char* device_key = "device-secret-salatiga-2026";

TinyGPSPlus gps;
HardwareSerial serial_gps(2); // GPS di Pin 16 (RX), 17 (TX)

unsigned long waktuSebelumnya = 0;
const long intervalKirim = 60000; // DIUBAH: Jeda pengiriman menjadi 60000 ms (1 menit)

// Deklarasi fungsi agar tidak error saat dipanggil
void kirimDataWiFiSecure(float latitude, float longitude);

void setup() {
  Serial.begin(115200);
  serial_gps.begin(115200, SERIAL_8N1, 16, 17);
  delay(2000);

  Serial.println("\n=== GPS IOT (Mode Wi-Fi HTTPS) ===");
  
  // Memulai koneksi awal Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Menghubungkan ke Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); 
    Serial.print(".");
  }
  Serial.println("\n[Wi-Fi] Terhubung! IP: " + WiFi.localIP().toString());
  Serial.println("Menunggu GPS lock satelit...");
}

void loop() {
  // 1. Ambil data dari modul GPS terus-menerus (Wajib ditaruh paling atas)
  while (serial_gps.available() > 0) {
    gps.encode(serial_gps.read());
  }

  // 2. SISTEM RECONNECT OTOMATIS (AGRESIF)
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\n[Wi-Fi] Koneksi terputus! Mencoba auto-reconnect...");
    WiFi.begin(ssid, password);
    
    // Beri jeda 2 detik agar ESP32 tidak nge-hang karena membombardir modul Wi-Fi
    delay(2000); 
    return; // Keluar dari loop() saat ini agar tidak mengeksekusi pengiriman data yang gagal
  }

  // 3. TIMER PENGIRIMAN DATA VIA HTTPS (Tiap 1 Menit)
  if (millis() - waktuSebelumnya >= intervalKirim) {
    waktuSebelumnya = millis();

    if (gps.location.isValid()) {
      float lat = gps.location.lat();
      float lng = gps.location.lng();
      
      Serial.print("\n[GPS] Koordinat Terkunci: ");
      Serial.print(lat, 6); Serial.print(", "); Serial.println(lng, 6);
      
      // Jalankan fungsi pengiriman data
      kirimDataWiFiSecure(lat, lng);
    } else {
      Serial.println("[GPS] Belum lock satelit... Mencari posisi (Bawa ke area terbuka)...");
    }
  }
}

// Fungsi Pengiriman Data HTTPS Secure
void kirimDataWiFiSecure(float latitude, float longitude) {
  WiFiClientSecure client;
  HTTPClient http;
  
  // Mengabaikan validasi sertifikat SSL agar koneksi HTTPS berjalan lancar tanpa fingerprint
  client.setInsecure();

  http.begin(client, server_url);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Key", device_key); // Header autentikasi API

  // PERBAIKAN: Menyusun struktur payload JSON dengan benar dan menutupnya dengan tanda '}'
  String jsonBody = "{\"vehicle_id\":\"123\","
                    "\"latitude\":" + String(latitude, 6) + ","
                    "\"longitude\":" + String(longitude, 6) + "}";

  Serial.println("[HTTPS] Mengirim data telemetry ke server...");
  Serial.println("Payload: " + jsonBody);

  // Eksekusi HTTP POST
  int code = http.POST(jsonBody);

  // Evaluasi respon balik dari server cloud
  if (code > 0) {
    Serial.println("[HTTPS] Response " + String(code) + ": " + http.getString());
  } else {
    Serial.println("[HTTPS] Error kirim: " + http.errorToString(code));
  }

  http.end(); // Akhiri sesi koneksi HTTP
  Serial.println("-> Selesai.");
}