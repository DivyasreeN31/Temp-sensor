#include <WiFi.h>
#include <HTTPClient.h>
#include "DHT.h"
#include "time.h"

// ---------------- WiFi & NTP ----------------
const char* ssid = "arun";
const char* password = "qwaszx12";
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 19800; // IST +5:30
const int daylightOffset_sec = 0;

// ---------------- ntfy Topic ----------------
const String ntfyTopic = "https://ntfy.sh/home_safety_alerts";

// ---------------- Pins ----------------
#define MQ2_PIN 34
#define FLAME_PIN 35
#define DHTPIN 4
#define DHTTYPE DHT11
#define BUZZER 27
#define LED 26

// ---------------- Thresholds ----------------
#define GAS_THRESHOLD 300
#define TEMP_THRESHOLD 35.0
#define FLAME_THRESHOLD 5
#define TEMP_SUDDEN_RISE 5.0

// ---------------- Globals ----------------
DHT dht(DHTPIN, DHTTYPE);
unsigned long lastNtfyTime = 0;
float lastTemperature = 0.0;
bool gasBuzzerActive = false;
String lastValidTime = "Time Sync Pending";

// ---------------- Functions ----------------
void sendNtfy(String message) {
HTTPClient http;
http.begin(ntfyTopic);
http.addHeader("Title", "🌡️ Home Safety Update");
http.addHeader("Content-Type", "text/plain");
int code = http.POST(message);
Serial.printf("[ntfy] HTTP %d\n", code);
http.end();
}

String getTimestamp() {
struct tm timeinfo;
if (getLocalTime(&timeinfo)) {
char buffer[25];
strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
lastValidTime = String(buffer);
}
return lastValidTime;
}

// ---------------- Setup ----------------
void setup() {
Serial.begin(115200);
delay(500);
Serial.println("\n[BOOT] ESP32 Home Safety System Initializing...");

pinMode(MQ2_PIN, INPUT);
pinMode(FLAME_PIN, INPUT);
pinMode(BUZZER, OUTPUT);
pinMode(LED, OUTPUT);
digitalWrite(BUZZER, LOW);
digitalWrite(LED, LOW);

dht.begin();

Serial.printf("[WiFi] Connecting to %s\n", ssid);
WiFi.begin(ssid, password);
unsigned long start = millis();
while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) { delay(500); Serial.print("."); }

if (WiFi.status() == WL_CONNECTED) {
Serial.println("\n[WiFi] Connected!");
Serial.printf("[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());
configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
} else {
Serial.println("\n[WiFi] Connection failed. Continuing offline...");
}
Serial.println("-----------------------------------------");
}

// ---------------- Loop ----------------
void loop() {
int gasValue = analogRead(MQ2_PIN);
int flameValue = analogRead(FLAME_PIN);
float temperature = dht.readTemperature();
float humidity = dht.readHumidity();
String currentTime = getTimestamp();

Serial.printf("[%s] Gas: %d | Flame: %d | Temp: %.2f°C | Humidity: %.2f%%\n", 
currentTime.c_str(), gasValue, flameValue, temperature, humidity);

bool danger = false;
String alertMsg = "";

if (gasValue > GAS_THRESHOLD) {
danger = true;
alertMsg += "🚨 Gas Level High: " + String(gasValue) + "\n";
gasBuzzerActive = true;
} else {
gasBuzzerActive = false;
}

if (flameValue < FLAME_THRESHOLD) {
danger = true;
alertMsg += "🔥 Flame Detected!\n";
}

if (temperature > TEMP_THRESHOLD) {
danger = true;
alertMsg += "🌡️ High Temp: " + String(temperature) + "°C\n";
}

if ((temperature - lastTemperature) >= TEMP_SUDDEN_RISE) {
danger = true;
alertMsg += "⚠️ Sudden Temp Rise!\n";
}
lastTemperature = temperature;

digitalWrite(LED, danger ? HIGH : LOW);
digitalWrite(BUZZER, gasBuzzerActive ? HIGH : LOW);

if (WiFi.status() == WL_CONNECTED && millis() - lastNtfyTime >= (danger ? 5000 : 20000)) {
sendNtfy(danger ? alertMsg : 
String("Time: ") + currentTime + "\nTemp: " + temperature + "°C\nHumidity: " + humidity + "%\nGas: " + gasValue + "\nFlame: " + flameValue);
lastNtfyTime = millis();
}

delay(500);
}
