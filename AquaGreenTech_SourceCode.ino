
#define BLYNK_TEMPLATE_ID "TMPL6-UrWbC5W"
#define BLYNK_TEMPLATE_NAME "AquaGreenTechFinal"
#define BLYNK_AUTH_TOKEN "CkR7lDJbgot26t17rWsw5n3aVqdWIaVr"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ESP32Servo.h>

// WiFi Credentials
char auth[] = BLYNK_AUTH_TOKEN;
const char* ssid = "PEACH";
const char* password = "1234567890";

// Sensor Pins
const int turbidityPin = 35;
#define DS18B20 4
OneWire oneWire(DS18B20);
DallasTemperature tempSensor(&oneWire);

// pH Sensor Variables
float calibration_value = 21.34 - 0.7;
int buffer_arr[10], temp;
float ph_act;

// Water Level Sensor & Pump
#define FLOAT_SENSOR_PIN 23
#define RELAY_PIN 22
bool pumpState = false;
bool lastSensorState = HIGH;

// Servo (Fish Feeder)
Servo servo;
const int servoPin = 13;
const int servoMinAngle = 0;
const int servoMaxAngle = 25;
const unsigned long moveTime = 400; // 400ms total movement
bool hasMoved = false;

BlynkTimer timer;

void setup() {
  Serial.begin(9600);
  Blynk.begin(auth, ssid, password);

  tempSensor.begin();
  pinMode(turbidityPin, INPUT);

  servo.attach(servoPin);
  servo.write(servoMinAngle);

  pinMode(FLOAT_SENSOR_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH); // Pump OFF initially

  timer.setInterval(100L, sendPHData);
  timer.setInterval(100L, sendTemperatureData);
  timer.setInterval(100L, sendTurbidityData);
  timer.setInterval(100L, checkWaterLevel);
}

void loop() {
  Blynk.run();
  timer.run();
}

// pH Sensor Function
void sendPHData() {
  for (int i = 0; i < 10; i++) {
    buffer_arr[i] = analogRead(34);
    delay(30);
  }
  for (int i = 0; i < 9; i++) {
    for (int j = i + 1; j < 10; j++) {
      if (buffer_arr[i] > buffer_arr[j]) {
        temp = buffer_arr[i];
        buffer_arr[i] = buffer_arr[j];
        buffer_arr[j] = temp;
      }
    }
  }

  float avgval = 0;
  for (int i = 2; i < 8; i++) avgval += buffer_arr[i];

  float volt = (float)avgval * 3.3 / 4095 / 6;
  ph_act = -5.70 * volt + calibration_value + 0.5;

  Serial.print("pH Value: ");
  Serial.println(ph_act);
  Blynk.virtualWrite(V0, ph_act);

  if (ph_act < 7.0 || ph_act > 8.6)
    Blynk.logEvent("abnormal_ph_level", "Warning: pH level out of range!");
}

// Temperature Sensor Function
void sendTemperatureData() {
  tempSensor.requestTemperatures();
  float tempF = tempSensor.getTempFByIndex(0);

  Serial.print("Temperature: ");
  Serial.println(tempF);
  Blynk.virtualWrite(V1, tempF);

  if (tempF < 75 || tempF > 85)
    Blynk.logEvent("abnormal_water_temp", "Warning: Water temperature out of range!");
}

// Turbidity Sensor Function
void sendTurbidityData() {
  int turbidityValue = analogRead(turbidityPin);
  Serial.print("Turbidity Value: ");
  Serial.println(turbidityValue);
  Blynk.virtualWrite(V2, turbidityValue);

  if (turbidityValue >= 1401 && turbidityValue <= 1800)
    Blynk.logEvent("abnormal_turbidity", "Warning: Water is Dirty!");
  else if (turbidityValue >= 0 && turbidityValue <= 1400)
    Blynk.logEvent("abnormal_turbidity", "Alert: Water is Very Dirty!");
}

// Water Level Monitoring + Pump Control
void checkWaterLevel() {
  int sensorState = digitalRead(FLOAT_SENSOR_PIN);

  if (sensorState == LOW) { // Water low
    if (!pumpState) {
      Serial.println("Water level is LOW! Turning ON the pump.");
      digitalWrite(RELAY_PIN, LOW);
      pumpState = true;
      if (lastSensorState != LOW) {
        Blynk.logEvent("liquid_level", "Water level is LOW! Pump turned on.");
        lastSensorState = LOW;
      }
    }
  } else { // Water sufficient
    if (pumpState) {
      Serial.println("Water level is SUFFICIENT. Turning OFF the pump.");
      digitalWrite(RELAY_PIN, HIGH);
      pumpState = false;
    }
    lastSensorState = HIGH;
  }
}

// Fish Feeding Button (V4)
BLYNK_WRITE(V4) {
  if (param.asInt() == 1) {
    Serial.println("Feeding the fish...");
    servo.write(0);
    delay(500);
    servo.write(24);
    delay(350);
    servo.write(0);
  }
}

// Servo Movement (V5) - 25° back & forth in 400ms
BLYNK_WRITE(V5) {
  if (param.asInt() == 1 && !hasMoved) {
    hasMoved = true;
    moveServoBackAndForth();
  } else if (param.asInt() == 0) {
    hasMoved = false;
  }
  Blynk.logEvent("manual_fish_feeding_notif", "Fish fed. Please refill feeder.");
}

void moveServoBackAndForth() {
  int stepDelay = moveTime / (servoMaxAngle * 2);

  for (int pos = servoMinAngle; pos <= servoMaxAngle; pos++) {
    servo.write(pos);
    delay(stepDelay);
  }

  for (int pos = servoMaxAngle; pos >= servoMinAngle; pos--) {
    servo.write(pos);
    delay(stepDelay);
  }
}
