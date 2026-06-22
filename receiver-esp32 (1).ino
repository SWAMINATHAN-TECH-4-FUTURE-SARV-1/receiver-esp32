#include <esp_now.h>
#include <WiFi.h>
#include <ESP32Servo.h>
#include <HardwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// ----------- Motor Driver Pins -------
#define DIR1 25
#define PWM1 26
#define DIR2 33
#define PWM2 27
#define SERVO1_PIN 14
#define SERVO2_PIN 13

Servo servoLeft;
Servo servoRight;

// ------ DFPlayer Mini Setup ------
#define DFPLAYER_RX_PIN 17   
#define DFPLAYER_TX_PIN 16  

HardwareSerial dfSerial(2); 
DFRobotDFPlayerMini dfPlayer;
bool dfPlayerReady = false;

const uint8_t TRACK_BUTTON   = 1; 

bool lastButtonState = false;
volatile bool latestButtonState = false; 
const unsigned long buttonSoundCooldown = 500; // ms
unsigned long lastButtonSoundTime = 0;

// -------- ESP-NOW Data Structure --------
typedef struct struct_message {
  int xAxis;
  int yAxis;
  int speedLevel;
  bool button;
} struct_message;

struct_message incomingData;

volatile unsigned long lastReceiveTime = 0;
const unsigned long timeout = 1000;
volatile bool newData = false; // Flag for safe ISR handling

// ---------Function Prototypes ---------
void controlMotors(int xAxis, int yAxis, int speedLevel);
void stopMotors();
void setMotor1(int speed);
void setMotor2(int speed);
long readDistanceCM();
void playTrack(uint8_t trackNum);
void handleJoystickButtonSound(bool buttonPressed);

// ---------ESP-NOW Receive Callback --------
void OnDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingDataByte, int len) {
  memcpy(&incomingData, incomingDataByte, sizeof(incomingData));
  lastReceiveTime = millis();
  latestButtonState = incomingData.button;
  
  // Set flag so the main loop knows it's time to update the motors safely
  newData = true; 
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

  // ---- DFPlayer Mini ----
  dfSerial.begin(9600, SERIAL_8N1, DFPLAYER_RX_PIN, DFPLAYER_TX_PIN);
  Serial.println("Initializing DFPlayer ... (please wait)");
  if (!dfPlayer.begin(dfSerial)) {
    Serial.println("DFPlayer Mini not detected! Check wiring/SD card.");
    dfPlayerReady = false;
  } else {
    Serial.println("DFPlayer Mini online.");
    dfPlayer.volume(30); // 0-30
    dfPlayerReady = true;

    delay(500); 
    Serial.println("Playing startup test tone (Track 1)...");
    dfPlayer.play(TRACK_BUTTON); 
  }

  // ---- ESP-NOW ----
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
  // Failsafe: Stop motors if connection is lost
  if (millis() - lastReceiveTime > timeout) {
    stopMotors();
    servoLeft.write(90);
    servoRight.write(90);
  }

  // Update hardware safely outside the ISR
  if (newData) {
    controlMotors(incomingData.xAxis, incomingData.yAxis, incomingData.speedLevel);
    newData = false; // Reset flag
  }

  
  handleJoystickButtonSound(latestButtonState);

  delay(10);
}

// -----------Motor / Servo Control --------
void controlMotors(int xAxis, int yAxis, int speedLevel) {

  int angleNormal = map(xAxis, -100, 100, 45, 135);

  servoLeft.write(angleNormal);
  servoRight.write(angleNormal);
//speed 
  int baseSpeed = speedLevel; 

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

// ------- Joystick Button Sound (Track 1) -------
void handleJoystickButtonSound(bool buttonPressed) {
  unsigned long now = millis();
  bool risingEdge = (buttonPressed && !lastButtonState);

  if (risingEdge && (now - lastButtonSoundTime > buttonSoundCooldown)) {
    playTrack(TRACK_BUTTON);
    lastButtonSoundTime = now;
  }

  lastButtonState = buttonPressed;
}

// ---------------- DFPlayer Helper ----------------
void playTrack(uint8_t trackNum) {
  if (!dfPlayerReady) {
    Serial.println("DFPlayer not ready, skipping playback.");
    return;
  }
  dfPlayer.play(trackNum);
}
