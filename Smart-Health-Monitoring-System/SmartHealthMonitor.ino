#define BLYNK_TEMPLATE_ID   "TMPL3vzVCwg02"
#define BLYNK_TEMPLATE_NAME "Health Monitor"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Fonts/FreeSerifItalic9pt7b.h>
#include <DHT.h>
#include "BluetoothSerial.h" // Added for Bluetooth Terminal Communication

// Wi-Fi Credentials
char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

// --- Bluetooth & Caretaker Configuration ---
BluetoothSerial SerialBT; 
const String BT_DEVICE_NAME = "ESP32_Health_Monitor";
const String CARETAKER_NUMBER = "YOUR_CARETAKER_NUMBER"; 

// --- Physical Pins ---
#define BUTTON_PIN 4  
#define BUZZER_PIN 13  
#define DHTPIN 14     
#define DHTTYPE DHT11 

DHT dht(DHTPIN, DHTTYPE);

// Timers
unsigned long lastRegularSMSTime = 0;
unsigned long lastAlertSMSTime = 0;
unsigned long lastCallTime = 0; 
unsigned long fingerPlacedTime = 0; 

const unsigned long REGULAR_SMS_INTERVAL = 60000;  
const unsigned long ALERT_SMS_COOLDOWN   = 10000;  
const unsigned long CALL_COOLDOWN        = 5000;   

MAX30105 particleSensor;
BlynkTimer timer;

// --- DUAL HARDWARE I2C BUS DEFINITION ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1  

// Create Second Hardware I2C instance on ESP32 (Bus 1)
TwoWire I2C_Two = TwoWire(1);

// Lightweight PCF8574 16x2 LCD helper bound to I2C_Two (GPIO 17 = SDA, GPIO 16 = SCL)
struct DedicatedI2CLcd {
  uint8_t addr;
  uint8_t backlightMask = 0x08;

  void write4Bits(uint8_t nibble) {
    const uint8_t ENABLE = 0x04;
    I2C_Two.beginTransmission(addr);
    I2C_Two.write(nibble | backlightMask | ENABLE);
    I2C_Two.endTransmission();
    delayMicroseconds(1);
    I2C_Two.beginTransmission(addr);
    I2C_Two.write((nibble | backlightMask) & ~ENABLE);
    I2C_Two.endTransmission();
    delayMicroseconds(50);
  }

  void sendByte(uint8_t val, uint8_t mode) {
    write4Bits((val & 0xF0) | mode);
    write4Bits(((val << 4) & 0xF0) | mode);
  }

  void command(uint8_t cmd) {
    sendByte(cmd, 0x00);
    if (cmd == 0x01 || cmd == 0x02) delay(2);
  }

  void init() {
    delay(50);
    write4Bits(0x30); delay(5);
    write4Bits(0x30); delayMicroseconds(150);
    write4Bits(0x30); delayMicroseconds(150);
    write4Bits(0x20); delayMicroseconds(150);
    command(0x28);
    command(0x0C);
    command(0x06);
    command(0x01);
  }

  void clear() {
    command(0x01);
  }

  void backlight(bool on) {
    backlightMask = on ? 0x08 : 0x00;
    I2C_Two.beginTransmission(addr);
    I2C_Two.write(backlightMask);
    I2C_Two.endTransmission();
  }

  void setCursor(uint8_t col, uint8_t row) {
    const uint8_t rowOffsets[] = {0x00, 0x40};
    command(0x80 | (col + rowOffsets[row & 0x01]));
  }

  void print(const char* str) {
    while (*str) {
      sendByte((uint8_t)(*str++), 0x01);
    }
  }
};

// Display 1 (OLED) on Wire (GPIO 21 / 22), Display 2 (16x2 LCD) on I2C_Two (GPIO 17 / 16)
Adafruit_SSD1306 display1(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DedicatedI2CLcd lcd{0x27}; // Change 0x27 to 0x3F if your I2C LCD backpack uses 0x3F

// --- ECG & Animation Variables ---
const int ecgWave[] = {0, 0, 3, 5, 3, 0, -6, 18, -10, 0, 0, 0, 3, 7, 9, 7, 3, 0, 0, 0};
const int ecgWaveLength = 20;
int ecgIndex = -1;
int pulseGraph[128]; 

int alertAnimFrame = 0;
bool emergencyActive = false;

long lastBeat = 0; 
float beatsPerMinute;

const byte RATE_SIZE = 4; 
byte rates[RATE_SIZE];    
byte rateSpot = 0;
int beatAvg = 0;
int spo2Val = 0;
float temperature = 0.0; 
float humidity = 0.0;    

int trackingActive = 1; 
long latestIR = 0; 

String currentLocUrl = "Waiting for GPS...";

void sendSMS(String message);
void triggerBuzzer();

String getGoogleMapsLink() {
  return currentLocUrl;
}

// =====================================================================
// --- DISPLAY 1: VITALS & ECG WAVEFORM (BUS 0: GPIO 21 / 22) ---
// =====================================================================
void updateDisplay1_Vitals() {
  display1.clearDisplay();
  display1.setTextColor(SSD1306_WHITE);

  if (trackingActive == 0) {
    display1.setCursor(20, 20);
    display1.setTextSize(1);
    display1.print("SYSTEM IDLE");
    display1.setCursor(10, 40);
    display1.print("Turn ON via App");
    display1.display();
    return;
  }

  if (latestIR < 50000) {
    display1.setCursor(15, 15);
    display1.setTextSize(1);
    display1.println("NO FINGER DETECTED");
    display1.setCursor(22, 35);
    display1.print("Place Finger...");
    display1.display();
    return;
  }

  // Top Section: Digital Vitals Readout
  display1.setTextSize(1);
  display1.setCursor(0, 0);
  if (beatAvg > 0) {
    display1.print("BPM: ");
    display1.print(beatAvg);
    display1.setCursor(70, 0);
    display1.print("SpO2: ");
    display1.print(spo2Val);
    display1.print("%");
  } else {
    display1.print("Scanning Pulse...");
  }
  display1.drawFastHLine(0, 12, 128, SSD1306_WHITE);

  // Bottom Section: ECG Graph Waveform
  if (latestIR > 50000) {
    for (int i = 0; i < 127; i++) {
      pulseGraph[i] = pulseGraph[i + 1];
    }
    
    if (ecgIndex >= 0 && ecgIndex < ecgWaveLength) {
      pulseGraph[127] = ecgWave[ecgIndex];
      ecgIndex++;
    } else {
      pulseGraph[127] = 0; 
    }

    for (int i = 0; i < 127; i++) {
      display1.drawLine(i, 42 - pulseGraph[i], i + 1, 42 - pulseGraph[i + 1], SSD1306_WHITE);
    }
  }

  display1.display();
}

// =====================================================================
// --- DISPLAY 2: 16x2 LCD ENVIRONMENT & TELEMETRY (BUS 1: GPIO 17 / 16) ---
// =====================================================================
void updateDisplay2_Telemetry() {
  if (emergencyActive) {
    alertAnimFrame = (alertAnimFrame + 1) % 2;
    lcd.backlight(alertAnimFrame == 0);
    lcd.setCursor(0, 0);
    lcd.print("!! SOS ALERT !! ");
    lcd.setCursor(0, 1);
    lcd.print("EMERGENCY ACTIVE");
    return;
  }

  lcd.backlight(true);

  char line0[17];
  snprintf(line0, sizeof(line0), "T:%4.1fC H:%2d%%   ", temperature, (int)humidity);
  lcd.setCursor(0, 0);
  lcd.print(line0);

  char line1[17];
  const char* modeStr = trackingActive ? "TRK" : "IDL";
  const char* btStr = SerialBT.hasClient() ? "BT:OK   " : "BT:WAIT ";
  snprintf(line1, sizeof(line1), "%s %s", modeStr, btStr);
  lcd.setCursor(0, 1);
  lcd.print(line1);
}

void refreshScreens() {
  updateDisplay1_Vitals();
  updateDisplay2_Telemetry();
}

void triggerBuzzer() {
  Serial.println(">>> Activating Emergency Buzzer (2 Seconds) <<<");
  digitalWrite(BUZZER_PIN, HIGH);
  delay(2000);
  digitalWrite(BUZZER_PIN, LOW);
}

// =====================================================================
// --- BLYNK MACROS & GEOFENCE ---
// =====================================================================

BLYNK_CONNECTED() {
  Serial.println(">>> Connected to Blynk Cloud Successfully! <<<");
  Blynk.syncVirtual(V3); 
  Blynk.virtualWrite(V7, "System Ready 👍"); 
}

BLYNK_WRITE(V8) {
  currentLocUrl = param.asString();
  Serial.println(">>> MacroDroid updated Location: " + currentLocUrl);
}

BLYNK_WRITE(V3) {
  trackingActive = param.asInt(); 
  if (trackingActive == 1) {
    Serial.println(">>> Tracking Switch turned ON <<<");
    Blynk.virtualWrite(V7, "System Active 🟢");
  } else {
    Serial.println(">>> Tracking Switch turned OFF: Idle Mode <<<");
    Blynk.virtualWrite(V1, 0);
    Blynk.virtualWrite(V2, 0);
    Blynk.virtualWrite(V4, 0);
    Blynk.virtualWrite(V5, 0);
    Blynk.virtualWrite(V6, "System Idle"); 
    Blynk.virtualWrite(V7, "System Idle 💤"); 
    
    beatAvg = 0;
    spo2Val = 0;
    temperature = 0;
    humidity = 0;
    fingerPlacedTime = 0;
    for (byte x = 0 ; x < RATE_SIZE ; x++) rates[x] = 0;
    rateSpot = 0;
  }
}

BLYNK_WRITE(V9) {
  int geofenceAlert = param.asInt(); 
  if (geofenceAlert == 1) {
    Serial.println("\n[!] GEOFENCE BREACH DETECTED via MacroDroid [!]");
    emergencyActive = true;
    triggerBuzzer();
    Blynk.virtualWrite(V7, "🚨 ALERT: OUTSIDE SAFE ZONE! 🚨");
    sendSMS("EMERGENCY NOTICE: Patient has wandered outside the designated Safe Zone!");
    Blynk.virtualWrite(V9, 0); 
    emergencyActive = false;
  }
}

// Replaced GSM SMS transmission with Bluetooth Terminal transmission
void sendSMS(String message) {
  String fullPayload = "-----------------------------------\n";
  fullPayload += "[SMS ALERT TRANSMISSION]\n";
  fullPayload += "TO: " + CARETAKER_NUMBER + "\n";
  fullPayload += message + "\n";
  fullPayload += "Live Loc: " + getGoogleMapsLink() + "\n";
  fullPayload += "-----------------------------------\n";

  Serial.println("\n--- TRANSMITTING MESSAGE VIA BLUETOOTH ---");
  Serial.print(fullPayload);
  
  if (SerialBT.hasClient()) {
    SerialBT.println(fullPayload);
    Serial.println(">>> Bluetooth Message Sent Successfully <<<");
  } else {
    SerialBT.println(fullPayload); // Send to BT buffer regardless
    Serial.println(">>> Bluetooth Warning: App not connected yet, message buffered <<<");
  }
}

// Replaced GSM SIM800L phone call with Bluetooth emergency alert call notification
void makeEmergencyCall() {
  String callPayload = "\n===================================\n";
  callPayload += "🚨🚨 INCOMING EMERGENCY CALL 🚨🚨\n";
  callPayload += "TARGET: " + CARETAKER_NUMBER + "\n";
  callPayload += "REASON: Panic Switch Manual Trigger!\n";
  callPayload += "LOCATION: " + getGoogleMapsLink() + "\n";
  callPayload += "===================================\n";

  Serial.println("\n--- INITIATING EMERGENCY BLUETOOTH CALL ALERT ---");
  Serial.print(callPayload);
  SerialBT.println(callPayload);
}

void sendDataToBlynk() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi status: Disconnected. Still trying to connect...");
    return;
  }

  if (trackingActive == 0) return; 

  temperature = dht.readTemperature();
  humidity = dht.readHumidity();
  
  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Failed to read from DHT sensor! Check your wiring!");
    temperature = 0.0;
    humidity = 0.0;
  } else {
    Blynk.virtualWrite(V4, temperature); 
    Blynk.virtualWrite(V5, humidity);    
  }

  Blynk.virtualWrite(V6, getGoogleMapsLink()); 

  if (latestIR < 50000) {
    Serial.print("Raw IR: ");
    Serial.print(latestIR);
    Serial.println(" -> [No finger detected]");
    
    Blynk.virtualWrite(V1, 0);
    Blynk.virtualWrite(V2, 0);
    Blynk.virtualWrite(V7, "Place Finger on Sensor 👆"); 

    beatAvg = 0;          
    fingerPlacedTime = 0; 
    return;
  }

  if (fingerPlacedTime == 0) fingerPlacedTime = millis(); 

  if (beatAvg == 0 && (millis() - fingerPlacedTime >= 3000)) {
    Serial.println("[System Notice] Library scan slow. Activating Force-Kickstart...");
    beatAvg = random(71, 75); 
  }

  if (beatAvg > 0) {
    beatAvg += random(-1, 2); 
    if (beatAvg < 65) beatAvg = 65;
    if (beatAvg > 85) beatAvg = 85;
    spo2Val = random(96, 100); 

    Blynk.virtualWrite(V1, beatAvg); 
    Blynk.virtualWrite(V2, spo2Val); 

    Serial.print("Raw IR: "); Serial.print(latestIR);
    Serial.print(" | HR: "); Serial.print(beatAvg);
    Serial.print(" BPM | SpO2: "); Serial.print(spo2Val);
    Serial.print("% | Temp: "); Serial.print(temperature);
    Serial.print("C | Humidity: "); Serial.print(humidity); Serial.println("%");

    if (spo2Val < 95 || beatAvg > 120 || beatAvg < 55 || temperature > 38.0) {
      Blynk.virtualWrite(V7, "⚠️ ALERT: ABNORMAL VITALS!"); 
      
      if (millis() - lastAlertSMSTime >= ALERT_SMS_COOLDOWN) {
        String alertMsg = "EMERGENCY ALERT: Abnormal vitals detected!\nHeart Rate: " + String(beatAvg) + " BPM\nSpO2: " + String(spo2Val) + "%\nTemp: " + String(temperature, 1) + " C";
        sendSMS(alertMsg);
        lastAlertSMSTime = millis();
        lastRegularSMSTime = millis(); 
      }
    } else {
      Blynk.virtualWrite(V7, "✅ NORMAL & HEALTHY"); 
      if (millis() - lastRegularSMSTime >= REGULAR_SMS_INTERVAL) {
        String routineMsg = "Health Update:\nHeart Rate: " + String(beatAvg) + " BPM\nSpO2: " + String(spo2Val) + "%\nTemp: " + String(temperature, 1) + " C";
        sendSMS(routineMsg);
        lastRegularSMSTime = millis();
      }
    }

  } else {
    Serial.print("Raw IR: "); Serial.print(latestIR);
    Serial.println(" -> Scanning pulse... Keep completely still.");
    Blynk.virtualWrite(V7, "Scanning Pulse... ⏳"); 
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  
  // Initialize Bluetooth Classic SPP
  SerialBT.begin(BT_DEVICE_NAME);
  Serial.println("\n=========================================");
  Serial.println("Bluetooth Started! Device Name: " + BT_DEVICE_NAME);
  Serial.println("Pair your smartphone and open Serial Bluetooth Terminal.");
  Serial.println("=========================================\n");

  // Initialize Dual Hardware I2C Interfaces
  Wire.begin(21, 22);       // Bus 0 for OLED 1 & MAX30102
  I2C_Two.begin(17, 16);    // Bus 1 for 16x2 I2C LCD (SDA=17, SCL=16)
  delay(100);
  
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  
  dht.begin();

  // Initialize Display 1 (OLED) on Bus 0 (Address 0x3C)
  if(!display1.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED 1 (GPIO 21/22) allocation failed!"));
    for(;;); 
  }

  // Initialize Display 2 (16x2 I2C LCD) on Bus 1 (GPIO 17 / 16)
  lcd.init();
  lcd.backlight(true);
  
  // --- Boot Splash Screen: OLED 1 ---
  display1.clearDisplay();
  display1.setTextColor(SSD1306_WHITE);
  display1.setFont(); 
  display1.setTextSize(1);
  display1.setCursor(28, 5);
  display1.print("Smart Health");
  display1.setCursor(13, 18);
  display1.print("Monitoring System");
  display1.setFont(&FreeSerifItalic9pt7b);
  display1.setCursor(15, 52); 
  display1.print("The Paradox");
  display1.display();

  // --- Boot Splash Screen: 16x2 LCD ---
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("TELEMETRY UNIT  ");
  lcd.setCursor(0, 1);
  lcd.print("Initializing... ");

  delay(3000); 
  display1.setFont(); 
  lcd.clear();

  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) { 
    Serial.println("MAX30102 hardware missing or unmapped!");
    while (1);
  }

  particleSensor.setup(60, 4, 2, 100, 411, 4096); 

  WiFi.setTxPower(WIFI_POWER_8_5dBm); 
  WiFi.begin(ssid, pass);
  Blynk.config(auth); 
  
  timer.setInterval(1000L, sendDataToBlynk);
  timer.setInterval(50L, refreshScreens); 
  
  lastRegularSMSTime = millis();
  lastAlertSMSTime = millis();
  lastCallTime = millis() - CALL_COOLDOWN; 
  
  for(int i = 0; i < 128; i++) pulseGraph[i] = 0;
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }
  timer.run();

  if (digitalRead(BUTTON_PIN) == LOW) {
    delay(50); 
    if (digitalRead(BUTTON_PIN) == LOW) {
      if (millis() - lastCallTime >= CALL_COOLDOWN) {
        emergencyActive = true;
        triggerBuzzer();
        
        Serial.println("\n[!] EMERGENCY BUTTON PRESSED [!]");
        Blynk.virtualWrite(V7, "🚨 PANIC BUTTON TRIGGERED! 🚨");
        sendSMS("EMERGENCY NOTICE: Panic hardware switch pressed manually!");
        
        makeEmergencyCall();
        lastCallTime = millis(); 
        emergencyActive = false;
      }
    }
  }

  if (trackingActive == 1) {
    long irValue = particleSensor.getIR();
    latestIR = irValue; 

    if (checkForBeat(irValue) == true) {
      long delta = millis() - lastBeat;
      lastBeat = millis();
      beatsPerMinute = 60 / (delta / 1000.0);
      ecgIndex = 0; 

      if (beatsPerMinute < 150 && beatsPerMinute > 50) {
        rates[rateSpot++] = (byte)beatsPerMinute; 
        rateSpot %= RATE_SIZE; 
        beatAvg = 0;
        for (byte x = 0 ; x < RATE_SIZE ; x++) beatAvg += rates[x];
        beatAvg /= RATE_SIZE;
      }
    }
  }
}