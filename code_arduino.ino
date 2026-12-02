#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <math.h>

const char* WIFI_SSID     = "NAMA_WIFI_KAMU";
const char* WIFI_PASSWORD = "PASSWORD_WIFI_KAMU";

const char* AP_SSID     = "HidungAmba-ESP32";
const char* AP_PASSWORD = "BAUSEKALI";

const uint16_t TCP_PORT = 8888;
WiFiServer server(TCP_PORT);

const int PIN_MQ135 = 34;                
const int PIN_DHT   = 15;                 
const int PIN_SDA   = 21;                
const int PIN_SCL   = 22;                

DHT dht(PIN_DHT, DHT11);                 

const int LEBAR_OLED  = 128;            
const int TINGGI_OLED = 64;              
const int ALAMAT_OLED = 0x3C;            
Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);  
bool oledAda = false;                    

const float ADC_UDARA_BERSIH = 700.0;

const unsigned long WAKTU_PEMANASAN_MS = 180000UL;

const bool MODE_SIMULASI = false;

const bool DEBUG_SERIAL = true;

float dataSimulasiGas[]    = {1.05, 1.30, 1.12, 1.75, 2.20, 1.40};
float dataSimulasiSuhu[]   = {29.0, 30.5, 28.4, 31.2, 27.9, 29.8};
float dataSimulasiLembab[] = {58.0, 62.0, 55.0, 47.0, 66.0, 51.0};
int indeksSimulasi = 0;

float adcMentah = 0;
float indeksGas = NAN;
float suhu      = NAN;
float lembab    = NAN;
bool  sensorOK  = false;

unsigned long waktuBacaTerakhir = 0;
String teksIP = "-";

bool pemanasanSelesai() {
  return MODE_SIMULASI || millis() >= WAKTU_PEMANASAN_MS;
}

void bacaSensor() {
  if (MODE_SIMULASI) {
    int n = sizeof(dataSimulasiGas) / sizeof(dataSimulasiGas[0]);  
    indeksGas = dataSimulasiGas[indeksSimulasi];                   
    suhu      = dataSimulasiSuhu[indeksSimulasi];
    lembab    = dataSimulasiLembab[indeksSimulasi];
    adcMentah = indeksGas * ADC_UDARA_BERSIH;                     
    indeksSimulasi++;                                              
    if (indeksSimulasi >= n) {                                   
      indeksSimulasi = 0;                                          
    }
    sensorOK = true;
    return;
  }

  long total = 0;
  for (int i = 0; i < 10; i++) {
    total += analogRead(PIN_MQ135);
    delay(5);
  }
  adcMentah = total / 10.0;
  indeksGas = adcMentah / ADC_UDARA_BERSIH;   

  suhu   = dht.readTemperature();
  lembab = dht.readHumidity();

  sensorOK = isfinite(suhu) && isfinite(lembab) && isfinite(indeksGas) && ADC_UDARA_BERSIH > 0;
}

void tampilkanOLED() {
  if (!oledAda) return;                     

  oled.clearDisplay();                       
  oled.setTextSize(1);                       
  oled.setTextColor(SSD1306_WHITE);          

  oled.setCursor(0, 0);
  oled.println("MONITOR UDARA FMIPA");       

  if (!pemanasanSelesai()) {                  
    unsigned long sisaDetik = (WAKTU_PEMANASAN_MS - millis()) / 1000;
    oled.setCursor(0, 16);
    oled.println("Pemanasan MQ-135...");
    oled.setCursor(0, 28);
    oled.print("Sisa: ");
    oled.print(sisaDetik);
    oled.println(" dtk");
  } else if (!sensorOK) {                     
    oled.setCursor(0, 16);
    oled.println("Sensor gagal baca!");
    oled.setCursor(0, 28);
    oled.println("Cek kabel DHT11/MQ135");
  } else {                                    
    oled.setCursor(0, 12);
    oled.print("Gas   : ");
    oled.println(indeksGas, 2);
    oled.setCursor(0, 22);
    oled.print("Suhu  : ");
    oled.print(suhu, 1);
    oled.println(" C");
    oled.setCursor(0, 32);
    oled.print("Lembab: ");
    oled.print(lembab, 1);
    oled.println(" %");
    oled.setCursor(0, 42);
    oled.print("ADC   : ");
    oled.println((int)adcMentah);
  }

  oled.setCursor(0, 56);
  oled.println(teksIP);

  oled.display();
}

void tampilPesan(String pesan) {
  if (!oledAda) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("MONITOR UDARA FMIPA");
  oled.setCursor(0, 20);
  oled.println(pesan);
  oled.display();
}

String jawabPerintah(String perintah) {
  perintah.trim();                           

  if (perintah == "GET_DATA") {
    if (!pemanasanSelesai()) {
      return "ERROR:PEMANASAN";
    }
    if (!sensorOK) {
      return "ERROR:SENSOR";
    }
   
    return "DATA:" + String(indeksGas, 2) + "," + String(suhu, 1) + "," + String(lembab, 1);
  }

  return "ERROR:PERINTAH";
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("Memulai ESP32 Sensor Udara...");

  Wire.begin(PIN_SDA, PIN_SCL);               
  oledAda = oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED);  
  if (!oledAda) {
    Serial.println("OLED tidak ketemu (cek kabel SDA/SCL). Lanjut tanpa layar.");
  }

  dht.begin();                                
  analogSetPinAttenuation(PIN_MQ135, ADC_11db);   

  tampilPesan("Menghubungkan WiFi...");
  Serial.println("Menghubungkan ke Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long waktuMulai = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - waktuMulai < 20000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    teksIP = WiFi.localIP().toString();
    Serial.println("\nWi-Fi berhasil terhubung.");
    Serial.print("IP ESP32 (isi ini di program laptop): ");
    Serial.println(teksIP);
  } else {
    Serial.println("\nWi-Fi utama gagal. Membuat hotspot ESP32...");

    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
      teksIP = WiFi.softAPIP().toString();
      Serial.println("Hotspot berhasil dibuat.");
      Serial.print("Nama Wi-Fi : ");
      Serial.println(AP_SSID);
      Serial.print("Password   : ");
      Serial.println(AP_PASSWORD);
      Serial.print("IP ESP32 (isi ini di program laptop): ");
      Serial.println(teksIP);
    } else {
      Serial.println("Gagal membuat hotspot. Periksa pengaturan Wi-Fi.");
    }
  }

  server.begin();
  Serial.print("Server aktif di port ");
  Serial.println(TCP_PORT);
  Serial.println("Siap. Lewat USB: ketik GET_DATA terus Enter.");

  bacaSensor();                              
  tampilkanOLED();                           
}

String perintahSerial = "";              

void loop() {
  if (millis() - waktuBacaTerakhir >= 2000) {
    waktuBacaTerakhir = millis();
    bacaSensor();
    tampilkanOLED();

    if (DEBUG_SERIAL) {
      Serial.print("[SENSOR] ADC=");
      Serial.print(adcMentah, 0);
      Serial.print(" Gas=");
      Serial.print(indeksGas, 2);
      Serial.print(" Suhu=");
      Serial.print(suhu, 1);
      Serial.print(" Lembab=");
      Serial.println(lembab, 1);
    }
  }

  WiFiClient client = server.available();

  if (client) {
    String perintah = "";
    unsigned long mulai = millis();

    while (client.connected() && millis() - mulai < 2000) {
      if (client.available()) {
        char c = client.read();
        if (c == '\n') break;               
        if (c != '\r') perintah += c;
      } else {
        delay(1);
      }
    }

    client.println(jawabPerintah(perintah));  
    client.stop();                          
  }

  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n') {                       
      perintahSerial.trim();
      if (perintahSerial.length() > 0) {
        Serial.println(jawabPerintah(perintahSerial));
      }
      perintahSerial = "";
    } else if (c != '\r') {
      perintahSerial += c;
    }
  }
}