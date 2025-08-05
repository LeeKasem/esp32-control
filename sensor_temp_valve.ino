#include <WiFi.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>

#include <OneWire.h>
#include <DallasTemperature.h>

// --- ตั้งค่าส่วนนี้ ---
const char* ssid = "YOUR_WIFI_SSID";         // << ใส่ชื่อ WiFi ของคุณ
const char* password = "YOUR_WIFI_PASSWORD"; // << ใส่รหัสผ่าน WiFi

const char* mqtt_server = "YOUR_RASPBERRY_PI_IP"; // << ใส่ IP ของ Raspberry Pi

const int ONE_WIRE_BUS = 4;  // Pin D4 สำหรับต่อกับเซ็นเซอร์ DS18B20
const int RELAY_PIN = 5;     // Pin D5 สำหรับต่อกับ Relay Module

// MQTT Topics
const char* TEMP_TOPIC = "iot/temperature";
const char* COMMAND_TOPIC = "iot/co2";

// Safety Threshold
const float SAFETY_TEMP = 60.0;
// ---------------------

// Global Objects
WiFiClient espClient;
PubSubClient client(espClient);

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

void setup() {
  Serial.begin(115200);
  
  // ตั้งค่า Relay Pin
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // เริ่มต้นโดยให้วาล์วปิด

  // เริ่มต้นการเชื่อมต่อ
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
  
  // เริ่มต้นเซ็นเซอร์
  sensors.begin();
  Serial.println("System Initialized.");
}

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// ฟังก์ชันนี้จะทำงานเมื่อมีข้อความเข้ามาจาก MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  Serial.println(message);

  // ตรวจสอบคำสั่งจาก Node-RED
  if (String(topic) == COMMAND_TOPIC) {
    if (message == "ON") {
      Serial.println(": Turn ON CO2 valve.");
      digitalWrite(RELAY_PIN, HIGH);
    } else if (message == "OFF") {
      Serial.println(": Turn OFF CO2 valve.");
      digitalWrite(RELAY_PIN, LOW);
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);
    
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(COMMAND_TOPIC);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
  }
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // อ่านค่าอุณหภูมิทุกๆ 5 วินาที
  static unsigned long lastTempRead = 0;
  if (millis() - lastTempRead > 5000) {
    lastTempRead = millis();

    sensors.requestTemperatures(); 
    float tempC = sensors.getTempCByIndex(0);
    
    Serial.print("Temperature: ");
    Serial.print(tempC);
    Serial.println(" °C");

    // --- ตรรกะความปลอดภัยหลัก ---
    if (tempC >= SAFETY_TEMP) {
      Serial.println("SAFETY ALERT: Temperature > 60C. Activating CO2 valve!");
      digitalWrite(RELAY_PIN, HIGH); // เปิดวาล์ว CO2 ทันที
    }

    // Publish ค่าอุณหภูมิไปยัง Node-RED
    char tempString[8];
    dtostrf(tempC, 4, 2, tempString); // แปลง float เป็น string
    client.publish(TEMP_TOPIC, tempString);
  }
}