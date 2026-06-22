/* ESP32 RC Car Receiver */
#include <esp_now.h>
#include <WiFi.h>
#include <ESP32Servo.h>  

// Motor Driver Pin Definitions
#define DIR1 25  
#define PWM1 26  
#define DIR2 33  
#define PWM2 27  

#define SERVO1_PIN 14 
#define SERVO2_PIN 13 

Servo servoLeft;   
Servo servoRight;  

typedef struct struct_message {
  int xAxis;      
  int yAxis;      
  int speedLevel; 
  bool button;    
} struct_message;

struct_message incomingData;

unsigned long lastReceiveTime = 0;
const unsigned long timeout = 1000; 

void controlMotors(int xAxis, int yAxis, int speedLevel);
void stopMotors();
void setMotor1(int speed);
void setMotor2(int speed);

void OnDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingDataByte, int len) {
  memcpy(&incomingData, incomingDataByte, sizeof(incomingData));
  lastReceiveTime = millis();
  
  controlMotors(incomingData.xAxis, incomingData.yAxis, incomingData.speedLevel);
}

void setup() {
  Serial.begin(115200);
  
  pinMode(DIR1, OUTPUT);
  pinMode(PWM1, OUTPUT);
  pinMode(DIR2, OUTPUT);
  pinMode(PWM2, OUTPUT);
  
  servoLeft.attach(SERVO1_PIN);
  servoRight.attach(SERVO2_PIN);
  servoLeft.write(90);  // Center
  servoRight.write(90); // Center
  
  stopMotors();
  WiFi.mode(WIFI_STA);
  
  Serial.print("ESP32 MAC Address: ");
  Serial.println(WiFi.macAddress());
  
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  
  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("Receiver Ready!");
}

void loop() {
  if (millis() - lastReceiveTime > timeout) {
    stopMotors();
    servoLeft.write(90); 
    servoRight.write(90); 
  }
  delay(10);
}

void controlMotors(int xAxis, int yAxis, int speedLevel) {
  
  int angleNormal = map(xAxis, -100, 100, 45, 135);
  
  servoLeft.write(angleNormal);
  servoRight.write(angleNormal);
  
  int baseSpeed = 255; 
  
  int leftMotorSpeed = map(yAxis, -100, 100, -baseSpeed, baseSpeed);
  int rightMotorSpeed = map(yAxis, -100, 100, baseSpeed, -baseSpeed);
  
  float turnMultiplier = 1.0 - (abs(xAxis) / 100.0);
  
  if (xAxis > 0) {
    leftMotorSpeed = leftMotorSpeed * turnMultiplier;
  } else if (xAxis < 0) {
    rightMotorSpeed = rightMotorSpeed * turnMultiplier;
  }
  
  leftMotorSpeed = constrain(leftMotorSpeed, -255, 255);
  rightMotorSpeed = constrain(rightMotorSpeed, -255, 255);
  
  setMotor1(leftMotorSpeed);
  setMotor2(rightMotorSpeed);
}

void setMotor1(int speed) {
  if (speed > 0) {
    digitalWrite(DIR1, HIGH);  
    analogWrite(PWM1, speed);
  } else if (speed < 0) {
    digitalWrite(DIR1, LOW);   
    analogWrite(PWM1, abs(speed));
  } else {
    analogWrite(PWM1, 0);      
  }
}

void setMotor2(int speed) {
  if (speed > 0) {
    digitalWrite(DIR2, HIGH);  
    analogWrite(PWM2, speed);
  } else if (speed < 0) {
    digitalWrite(DIR2, LOW);   
    analogWrite(PWM2, abs(speed));
  } else {
    analogWrite(PWM2, 0);
  }
}

void stopMotors() {
  analogWrite(PWM1, 0);
  analogWrite(PWM2, 0);
}
