/*
 * Smart Pill Delivery Robot - Arduino Mega 2560 firmware
 *
 * - Line following with 3 IR sensors
 * - Ward detection with MFRC522 RFID
 * - HC-SR04 obstacle distance streamed to Raspberry Pi ("D:<cm>")
 * - Pi replies with obstacle class: "C:S" (static) or "C:D" (dynamic)
 * - L298N differential drive
 *
 * Serial (USB) to Pi: 115200 baud
 * Dispatch command from Pi / staff: "GO:<ward index>"
 */
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

// ---------------- Pins ----------------
// L298N
const int ENA = 5, IN1 = 22, IN2 = 23;   // left motor
const int ENB = 6, IN3 = 24, IN4 = 25;   // right motor
// IR line sensors (LOW = black line on most modules)
const int IR_LEFT = 30, IR_MID = 31, IR_RIGHT = 32;
// Ultrasonic
const int TRIG = 34, ECHO = 35;
// RFID (SPI on Mega: MISO 50, MOSI 51, SCK 52)
const int RFID_SS = 53, RFID_RST = 49;
// Others
const int BTN_CONFIRM = 40, BUZZER = 41, LATCH_SERVO = 9;

// ---------------- Config ----------------
const int BASE_SPEED = 150;
const int TURN_SPEED = 110;
const int OBSTACLE_CM = 25;
const unsigned long DYNAMIC_WAIT_MS = 8000;

// Tag UIDs: index 0 = pharmacy, 1..n = wards (replace with your tags)
const byte NUM_TAGS = 4;
byte WARD_TAGS[NUM_TAGS][4] = {
  {0xDE, 0xAD, 0xBE, 0x01},   // 0 pharmacy
  {0xDE, 0xAD, 0xBE, 0x02},   // 1 ward A
  {0xDE, 0xAD, 0xBE, 0x03},   // 2 ward B
  {0xDE, 0xAD, 0xBE, 0x04},   // 3 ward C
};

enum State { IDLE, FOLLOW_LINE, OBSTACLE, WAIT_DYNAMIC, BLOCKED, AT_WARD, RETURN };
State state = IDLE;
State resumeState = FOLLOW_LINE;

MFRC522 rfid(RFID_SS, RFID_RST);
Servo latch;
int targetTag = -1;
char obstacleClass = '?';
unsigned long stateTimer = 0, lastDistSend = 0;
String rx;

// ---------------- Motors ----------------
void drive(int left, int right) {
  digitalWrite(IN1, left >= 0);  digitalWrite(IN2, left < 0);
  digitalWrite(IN3, right >= 0); digitalWrite(IN4, right < 0);
  analogWrite(ENA, constrain(abs(left), 0, 255));
  analogWrite(ENB, constrain(abs(right), 0, 255));
}
void stopMotors() { drive(0, 0); }

// ---------------- Sensors ----------------
long readDistanceCm() {
  digitalWrite(TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long dur = pulseIn(ECHO, HIGH, 25000);   // ~4 m timeout
  return dur == 0 ? 400 : dur / 58;
}

void followLine() {
  bool L = digitalRead(IR_LEFT) == LOW;
  bool M = digitalRead(IR_MID) == LOW;
  bool R = digitalRead(IR_RIGHT) == LOW;
  if (M && !L && !R)      drive(BASE_SPEED, BASE_SPEED);
  else if (L && !R)       drive(-TURN_SPEED / 2, TURN_SPEED);
  else if (R && !L)       drive(TURN_SPEED, -TURN_SPEED / 2);
  else if (L && M && R)   drive(BASE_SPEED, BASE_SPEED);   // junction: go straight
  else                    drive(TURN_SPEED / 2, TURN_SPEED / 2); // line lost: creep
}

int readTag() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return -1;
  int found = -1;
  for (byte t = 0; t < NUM_TAGS; t++) {
    if (memcmp(rfid.uid.uidByte, WARD_TAGS[t], 4) == 0) { found = t; break; }
  }
  rfid.PICC_HaltA();
  return found;
}

void beep(int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER, HIGH); delay(120);
    digitalWrite(BUZZER, LOW);  delay(120);
  }
}

// ---------------- Serial ----------------
void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') { if (rx.length() < 32) rx += c; continue; }
    rx.trim();
    if (rx.startsWith("GO:") && state == IDLE) {
      targetTag = rx.substring(3).toInt();
      if (targetTag > 0 && targetTag < NUM_TAGS) {
        latch.write(0);              // lock compartment
        state = FOLLOW_LINE;
        Serial.print("ACK:GO:"); Serial.println(targetTag);
      }
    } else if (rx.startsWith("C:")) {
      obstacleClass = rx.charAt(2);  // 'S' or 'D'
    }
    rx = "";
  }
}

void setup() {
  Serial.begin(115200);
  int outs[] = {ENA, IN1, IN2, ENB, IN3, IN4, TRIG, BUZZER};
  for (int p : outs) pinMode(p, OUTPUT);
  pinMode(IR_LEFT, INPUT); pinMode(IR_MID, INPUT); pinMode(IR_RIGHT, INPUT);
  pinMode(ECHO, INPUT);
  pinMode(BTN_CONFIRM, INPUT_PULLUP);
  SPI.begin();
  rfid.PCD_Init();
  latch.attach(LATCH_SERVO);
  latch.write(0);
  stopMotors();
  Serial.println("READY");
}

void loop() {
  handleSerial();

  long dist = readDistanceCm();
  if (millis() - lastDistSend > 50) {          // 20 Hz stream for the ML model
    Serial.print("D:"); Serial.println(dist);
    lastDistSend = millis();
  }

  switch (state) {
    case IDLE:
      stopMotors();
      break;

    case FOLLOW_LINE:
    case RETURN: {
      if (dist < OBSTACLE_CM) {
        stopMotors();
        resumeState = state;
        obstacleClass = '?';
        Serial.println("REQ:CLASSIFY");
        stateTimer = millis();
        state = OBSTACLE;
        break;
      }
      followLine();
      int tag = readTag();
      if (state == FOLLOW_LINE && tag == targetTag) {
        stopMotors(); beep(2);
        latch.write(90);                       // unlock compartment
        Serial.print("ARRIVED:"); Serial.println(tag);
        state = AT_WARD;
      } else if (state == RETURN && tag == 0) {
        stopMotors(); beep(1);
        Serial.println("HOME");
        state = IDLE;
      }
      break;
    }

    case OBSTACLE:
      stopMotors();
      if (dist >= OBSTACLE_CM) { state = resumeState; break; }
      if (obstacleClass == 'D') { stateTimer = millis(); state = WAIT_DYNAMIC; }
      else if (obstacleClass == 'S' || millis() - stateTimer > 3000) {
        beep(3); Serial.println("ALERT:BLOCKED"); state = BLOCKED;
      }
      break;

    case WAIT_DYNAMIC:                         // person passing: just wait
      stopMotors();
      if (dist >= OBSTACLE_CM) state = resumeState;
      else if (millis() - stateTimer > DYNAMIC_WAIT_MS) { beep(3); state = BLOCKED; }
      break;

    case BLOCKED:                              // static obstacle: wait for staff
      stopMotors();
      if (dist >= OBSTACLE_CM) state = resumeState;
      break;

    case AT_WARD:
      stopMotors();
      if (digitalRead(BTN_CONFIRM) == LOW) {   // nurse confirms pickup
        latch.write(0);
        Serial.println("DELIVERED");
        beep(1);
        delay(500);
        state = RETURN;
      }
      break;
  }
}
