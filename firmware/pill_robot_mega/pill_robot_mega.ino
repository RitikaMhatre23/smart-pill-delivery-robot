/*
 * Smart Pill Delivery Robot - Arduino Mega 2560 navigation firmware
 *
 *  Step 1  Task initiation : nurse scans the room's RFID card at the nurse
 *                            station (or the Pi sends "GO:<room>:<medId>")
 *  Step 2  Corridor loop   : 5-sensor IR array + PID line following,
 *                            3 x HC-SR04 (front/left/right) -> Raspberry Pi
 *                            SVM classifies obstacle as static or dynamic
 *  Step 3  Endpoint match  : MFRC522 reads the room-door tag -> stop,
 *                            buzzer + LCD "Delivery for Room X"
 *
 * Serial to Pi (115200):  Mega -> Pi  "D:<front>,<left>,<right>" @ 20 Hz
 *                                     "REQ:CLASSIFY", "ARRIVED:<room>", ...
 *                         Pi -> Mega  "C:S" | "C:D" | "GO:<room>[:<medId>]"
 *
 * Libraries: MFRC522, LiquidCrystal_I2C
 */
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------- Pins ----------------
// L298N differential drive
const int ENA = 5, IN1 = 22, IN2 = 23;      // left motor
const int ENB = 6, IN3 = 24, IN4 = 25;      // right motor
// 5-sensor IR line array (15 mm pitch), left -> right
const int IR_PINS[5] = {30, 31, 32, 33, 34};
// HC-SR04 x3
const int TRIG_F = 36, ECHO_F = 37;
const int TRIG_L = 38, ECHO_L = 39;
const int TRIG_R = 40, ECHO_R = 41;
// MFRC522 (SPI on Mega: MISO 50, MOSI 51, SCK 52)
const int RFID_SS = 53, RFID_RST = 49;
// UI
const int BUZZER = 42, BTN_CONFIRM = 43;

// ---------------- Tuning ----------------
const int   BASE_SPEED = 140;
float       Kp = 35.0, Ki = 0.0, Kd = 18.0;   // PID on line position error
const int   OBSTACLE_CM = 30;                 // front stop distance
const int   SIDE_CM     = 12;                 // side clearance in 800 mm doors
const unsigned long DYNAMIC_WAIT_MS = 8000;

// Room door tags: index 0 = nurse station, 1..n = rooms (replace with your UIDs)
const byte NUM_TAGS = 4;
byte TAGS[NUM_TAGS][4] = {
  {0xDE, 0xAD, 0xBE, 0x00},   // 0 nurse station
  {0xDE, 0xAD, 0xBE, 0x01},   // room 1
  {0xDE, 0xAD, 0xBE, 0x02},   // room 2
  {0xDE, 0xAD, 0xBE, 0x03},   // room 3
};

enum State { IDLE, FOLLOW_LINE, OBSTACLE, WAIT_DYNAMIC, BLOCKED, AT_ROOM, RETURN };
State state = IDLE, resumeState = FOLLOW_LINE;

MFRC522 rfid(RFID_SS, RFID_RST);
LiquidCrystal_I2C lcd(0x27, 16, 2);

int targetRoom = -1;
String medId = "";
char obstacleClass = '?';
float lastError = 0, integral = 0;
unsigned long stateTimer = 0, lastSend = 0;
String rx;

// ---------------- Helpers ----------------
void drive(int left, int right) {
  digitalWrite(IN1, left >= 0);  digitalWrite(IN2, left < 0);
  digitalWrite(IN3, right >= 0); digitalWrite(IN4, right < 0);
  analogWrite(ENA, constrain(abs(left), 0, 255));
  analogWrite(ENB, constrain(abs(right), 0, 255));
}
void stopMotors() { drive(0, 0); }

long readCm(int trig, int echo) {
  digitalWrite(trig, LOW);  delayMicroseconds(2);
  digitalWrite(trig, HIGH); delayMicroseconds(10);
  digitalWrite(trig, LOW);
  long d = pulseIn(echo, HIGH, 25000);
  return d == 0 ? 400 : d / 58;
}

void lcdShow(const String &a, const String &b) {
  lcd.clear(); lcd.setCursor(0, 0); lcd.print(a); lcd.setCursor(0, 1); lcd.print(b);
}

void beep(int n) {
  for (int i = 0; i < n; i++) { digitalWrite(BUZZER, HIGH); delay(120); digitalWrite(BUZZER, LOW); delay(120); }
}

// Weighted line position: -2 (far left) .. +2 (far right); NAN if line lost
float linePosition() {
  const int w[5] = {-2, -1, 0, 1, 2};
  int sum = 0, count = 0;
  for (int i = 0; i < 5; i++) {
    if (digitalRead(IR_PINS[i]) == LOW) { sum += w[i]; count++; }   // LOW = black tape
  }
  return count ? (float)sum / count : NAN;
}

void followLinePID() {
  float pos = linePosition();
  if (isnan(pos)) {                       // line lost: turn toward last known side
    drive(lastError > 0 ? 110 : -60, lastError > 0 ? -60 : 110);
    return;
  }
  float error = pos;
  integral = constrain(integral + error, -50, 50);
  float correction = Kp * error + Ki * integral + Kd * (error - lastError);
  lastError = error;
  drive(BASE_SPEED + correction, BASE_SPEED - correction);
}

int readTag() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return -1;
  int found = -1;
  for (byte t = 0; t < NUM_TAGS; t++)
    if (memcmp(rfid.uid.uidByte, TAGS[t], 4) == 0) { found = t; break; }
  rfid.PICC_HaltA();
  return found;
}

void startDelivery(int room, const String &med) {
  targetRoom = room; medId = med;
  integral = 0; lastError = 0;
  lcdShow("Delivering to", "Room " + String(room) + (med.length() ? " M:" + med : ""));
  Serial.print("ACK:GO:"); Serial.println(room);
  state = FOLLOW_LINE;
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') { if (rx.length() < 40) rx += c; continue; }
    rx.trim();
    if (rx.startsWith("GO:") && state == IDLE) {          // GO:<room>[:<medId>]
      int sep = rx.indexOf(':', 3);
      int room = (sep < 0 ? rx.substring(3) : rx.substring(3, sep)).toInt();
      String med = sep < 0 ? "" : rx.substring(sep + 1);
      if (room > 0 && room < NUM_TAGS) startDelivery(room, med);
    } else if (rx.startsWith("C:")) {
      obstacleClass = rx.charAt(2);                        // 'S' static | 'D' dynamic
    }
    rx = "";
  }
}

void setup() {
  Serial.begin(115200);
  int outs[] = {ENA, IN1, IN2, ENB, IN3, IN4, TRIG_F, TRIG_L, TRIG_R, BUZZER};
  for (int p : outs) pinMode(p, OUTPUT);
  int ins[] = {ECHO_F, ECHO_L, ECHO_R};
  for (int p : ins) pinMode(p, INPUT);
  for (int p : IR_PINS) pinMode(p, INPUT);
  pinMode(BTN_CONFIRM, INPUT_PULLUP);
  SPI.begin(); rfid.PCD_Init();
  lcd.init(); lcd.backlight();
  lcdShow("Pill Delivery", "Scan room card");
  stopMotors();
  Serial.println("READY");
}

void loop() {
  handleSerial();

  long dF = readCm(TRIG_F, ECHO_F);
  long dL = readCm(TRIG_L, ECHO_L);
  long dR = readCm(TRIG_R, ECHO_R);
  if (millis() - lastSend > 50) {                          // 20 Hz stream for the SVM
    Serial.print("D:"); Serial.print(dF); Serial.print(',');
    Serial.print(dL); Serial.print(','); Serial.println(dR);
    lastSend = millis();
  }

  switch (state) {
    case IDLE: {                                           // Step 1: task initiation
      stopMotors();
      int tag = readTag();
      if (tag > 0) { beep(1); startDelivery(tag, ""); }    // nurse taps the room's card
      break;
    }

    case FOLLOW_LINE:
    case RETURN: {                                         // Step 2: corridor loop
      if (dF < OBSTACLE_CM || dL < SIDE_CM || dR < SIDE_CM) {
        stopMotors();
        resumeState = state; obstacleClass = '?';
        Serial.println("REQ:CLASSIFY");
        stateTimer = millis();
        state = OBSTACLE;
        break;
      }
      followLinePID();
      int tag = readTag();
      if (state == FOLLOW_LINE && tag == targetRoom) {     // Step 3: endpoint match
        stopMotors(); beep(2);
        lcdShow("Delivery for", "Room " + String(targetRoom));
        Serial.print("ARRIVED:"); Serial.println(targetRoom);
        state = AT_ROOM;
      } else if (state == RETURN && tag == 0) {
        stopMotors(); beep(1);
        lcdShow("Back at station", "Scan room card");
        Serial.println("HOME");
        state = IDLE;
      }
      break;
    }

    case OBSTACLE:
      stopMotors();
      if (dF >= OBSTACLE_CM && dL >= SIDE_CM && dR >= SIDE_CM) { state = resumeState; break; }
      if (obstacleClass == 'D') {                          // person: pause and hold
        lcdShow("Person ahead", "Waiting...");
        stateTimer = millis(); state = WAIT_DYNAMIC;
      } else if (obstacleClass == 'S' || millis() - stateTimer > 3000) {
        beep(3); lcdShow("Path blocked", "Please clear");
        Serial.println("ALERT:BLOCKED"); state = BLOCKED;
      }
      break;

    case WAIT_DYNAMIC:
      stopMotors();
      if (dF >= OBSTACLE_CM) state = resumeState;
      else if (millis() - stateTimer > DYNAMIC_WAIT_MS) { beep(3); state = BLOCKED; }
      break;

    case BLOCKED:                                          // static: halt until cleared
      stopMotors();
      if (dF >= OBSTACLE_CM) state = resumeState;
      break;

    case AT_ROOM:
      stopMotors();
      if (digitalRead(BTN_CONFIRM) == LOW) {               // nurse confirms pickup
        Serial.println("DELIVERED");
        lcdShow("Delivered", "Returning...");
        beep(1); delay(500);
        state = RETURN;
      }
      break;
  }
}
