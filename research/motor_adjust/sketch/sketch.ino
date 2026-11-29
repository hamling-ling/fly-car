#include <Arduino_RouterBridge.h>

// STS3032 版（sts3032-swap ブランチ）。FM90 の Servo PWM をやめ、
// Serial1 (D0/D1) → URT-2 ヘッダ経由でサーボバスを駆動する。
// setMotorSpeed の引数は右、左の RPM（正が前進、負が後退、0 が停止）。
// スケッチ内で steps/s に換算して GOAL_SPEED へ SYNC WRITE する。
// 左右の ID と符号は flycar_q の motors.cpp と同じ確定値：
// 右 = ID 1（生の正が前進）、左 = ID 2（生の負が前進）。
// コンソールは Monitor（Serial はコンソールの別名なのでバスに使わない）。

static const int ID_RIGHT = 1;
static const int ID_LEFT = 2;
static const int SIGN_RIGHT = 1;
static const int SIGN_LEFT = -1;

static const uint8_t ADDR_TORQUE_ENABLE = 40;
static const uint8_t ADDR_GOAL_SPEED = 46;
static const uint8_t INST_WRITE = 0x03;
static const uint8_t INST_SYNC_WRITE = 0x83;
static const uint8_t BROADCAST_ID = 0xFE;
static const int RPM_LIMIT = 100;  // 無負荷 111 RPM @6V に対して余裕を持たせる
static const unsigned long WATCHDOG_MS = 3000;

static unsigned long lastCommandMs = 0;
static bool moving = false;

static void sendPacket(const uint8_t *params, int paramLen, uint8_t id,
                       uint8_t inst) {
    uint8_t len = (uint8_t)(paramLen + 2);
    unsigned int sum = id + len + inst;
    Serial1.write(0xFF);
    Serial1.write(0xFF);
    Serial1.write(id);
    Serial1.write(len);
    Serial1.write(inst);
    for (int i = 0; i < paramLen; i++) {
        Serial1.write(params[i]);
        sum += params[i];
    }
    Serial1.write((uint8_t)(~sum));
    Serial1.flush();
}

static uint16_t encodeSpeed(int steps) {
    if (steps < 0) {
        return (uint16_t)(0x8000 | (-steps));
    }
    return (uint16_t)steps;
}

static int rpmToSteps(int rpm) {
    // 4096 steps/回転。48 RPM -> 3277 steps/s。
    return (int)lround(rpm * 4096.0 / 60.0);
}

static void apply(int rightRpm, int leftRpm) {
    rightRpm = constrain(rightRpm, -RPM_LIMIT, RPM_LIMIT);
    leftRpm = constrain(leftRpm, -RPM_LIMIT, RPM_LIMIT);
    uint16_t r = encodeSpeed(rpmToSteps(rightRpm * SIGN_RIGHT));
    uint16_t l = encodeSpeed(rpmToSteps(leftRpm * SIGN_LEFT));
    uint8_t params[8];
    params[0] = ADDR_GOAL_SPEED;
    params[1] = 2;
    params[2] = ID_RIGHT;
    params[3] = (uint8_t)(r & 0xFF);
    params[4] = (uint8_t)(r >> 8);
    params[5] = ID_LEFT;
    params[6] = (uint8_t)(l & 0xFF);
    params[7] = (uint8_t)(l >> 8);
    sendPacket(params, 8, BROADCAST_ID, INST_SYNC_WRITE);
}

int setMotorSpeed(int rightRpm, int leftRpm) {
    apply(rightRpm, leftRpm);
    lastCommandMs = millis();
    moving = !(rightRpm == 0 && leftRpm == 0);
    Monitor.print("setMotorSpeed L:");
    Monitor.print(leftRpm);
    Monitor.print(" R:");
    Monitor.print(rightRpm);
    Monitor.println(" RPM");
    return 0;
}

void setup() {
    Monitor.begin();
    Serial1.begin(1000000);
    delay(100);
    uint8_t params[2] = {ADDR_TORQUE_ENABLE, 1};
    sendPacket(params, 2, BROADCAST_ID, INST_WRITE);
    apply(0, 0);
    lastCommandMs = millis();
    moving = false;

    Bridge.begin();
    Bridge.provide("setMotorSpeed", setMotorSpeed);

    Monitor.println("Motor ready (STS3032)");
}

void loop() {
    // Python が死んでも 3 秒で止める（保険。本来の停止は Python 側）。
    if (moving && millis() - lastCommandMs >= WATCHDOG_MS) {
        apply(0, 0);
        moving = false;
        Monitor.println("watchdog stop");
    }
}
