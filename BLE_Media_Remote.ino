#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include "BLE2902.h"
#include "BLEHIDDevice.h"

#define BOOT_BTN_PIN 0
#define LED_PIN 2

// HID Report IDs
#define REPORT_ID_KEYBOARD 1
#define REPORT_ID_MEDIA    2

// Consumer Control Usage Codes (16-bit)
#define MEDIA_PLAY_PAUSE 0x00CD
#define MEDIA_NEXT_TRACK 0x00B5
#define MEDIA_PREV_TRACK 0x00B6
#define MEDIA_MUTE       0x00E2
#define MEDIA_VOL_UP     0x00E9
#define MEDIA_VOL_DOWN   0x00EA

// Keyboard Modifiers
#define MOD_LEFT_GUI     0x08

static const uint8_t HID_REPORT_MAP[] = {
  // Report ID 1: Standard Keyboard (8 bytes)
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x06,        // Usage (Keyboard)
  0xA1, 0x01,        // Collection (Application)
  0x85, REPORT_ID_KEYBOARD,
  0x05, 0x07,        //   Usage Page (Key Codes)
  0x19, 0xE0,        //   Usage Minimum (224)
  0x29, 0xE7,        //   Usage Maximum (231)
  0x15, 0x00,        //   Logical Minimum (0)
  0x25, 0x01,        //   Logical Maximum (1)
  0x75, 0x01,        //   Report Size (1)
  0x95, 0x08,        //   Report Count (8)
  0x81, 0x02,        //   Input (Data, Variable, Absolute) - Modifier byte
  0x95, 0x01,        //   Report Count (1)
  0x75, 0x08,        //   Report Size (8)
  0x81, 0x01,        //   Input (Constant) - Reserved byte
  0x95, 0x06,        //   Report Count (6)
  0x75, 0x08,        //   Report Size (8)
  0x15, 0x00,        //   Logical Minimum (0)
  0x25, 0x65,        //   Logical Maximum (101)
  0x05, 0x07,        //   Usage Page (Key Codes)
  0x19, 0x00,        //   Usage Minimum (0)
  0x29, 0x65,        //   Usage Maximum (101)
  0x81, 0x00,        //   Input (Data, Array) - Key arrays (6 bytes)
  0xC0,              // End Collection

  // Report ID 2: Consumer Control / Media Keys (2 bytes)
  0x05, 0x0C,        // Usage Page (Consumer Devices)
  0x09, 0x01,        // Usage (Consumer Control)
  0xA1, 0x01,        // Collection (Application)
  0x85, REPORT_ID_MEDIA,
  0x19, 0x00,        //   Usage Minimum (0)
  0x2A, 0x9C, 0x02,  //   Usage Maximum (0x029C)
  0x15, 0x00,        //   Logical Minimum (0)
  0x26, 0x9C, 0x02,  //   Logical Maximum (0x029C)
  0x75, 0x10,        //   Report Size (16)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x00,        //   Input (Data, Array, Absolute)
  0xC0               // End Collection
};

BLEHIDDevice* hid;
BLECharacteristic* inputKeyboard;
BLECharacteristic* inputMedia;
BLEServer* pServer;
volatile bool isConnected = false;

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* server) override {
    isConnected = true;
    Serial.println("[BLE] Connected");
  }
  void onDisconnect(BLEServer* server) override {
    isConnected = false;
    Serial.println("[BLE] Disconnected - restarting advertising");
    server->getAdvertising()->start();
  }
};

void blinkLed(int times, int ms = 60) {
  for (int i = 0; i < times; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(ms);
    digitalWrite(LED_PIN, LOW);
    if (i < times - 1) delay(ms);
  }
}

void sendMediaKey(uint16_t usageCode) {
  if (!isConnected) {
    Serial.println("[WARN] Not connected via BLE");
    return;
  }
  uint8_t press[2]   = { (uint8_t)(usageCode & 0xFF), (uint8_t)(usageCode >> 8) };
  uint8_t release[2] = { 0x00, 0x00 };

  inputMedia->setValue(press, 2);
  inputMedia->notify();
  delay(25);
  inputMedia->setValue(release, 2);
  inputMedia->notify();
}

void sendKeyCombo(uint8_t modifiers, uint8_t keycode) {
  if (!isConnected) {
    Serial.println("[WARN] Not connected via BLE");
    return;
  }
  uint8_t press[8]   = { modifiers, 0x00, keycode, 0, 0, 0, 0, 0 };
  uint8_t release[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

  inputKeyboard->setValue(press, 8);
  inputKeyboard->notify();
  delay(30);
  inputKeyboard->setValue(release, 8);
  inputKeyboard->notify();
}

// Button state machine for BOOT (GPIO 0, active LOW)
int lastBtnState = HIGH;
unsigned long pressStartTime = 0;
unsigned long lastReleaseTime = 0;
int clickCount = 0;
bool longPressHandled = false;

void handleButton() {
  int state = digitalRead(BOOT_BTN_PIN);
  unsigned long now = millis();

  if (state == LOW && lastBtnState == HIGH) {
    // Button pressed
    delay(20); // debounce
    if (digitalRead(BOOT_BTN_PIN) == LOW) {
      pressStartTime = now;
      longPressHandled = false;
    }
  } else if (state == LOW && lastBtnState == LOW) {
    // Holding
    if (!longPressHandled && (now - pressStartTime >= 750)) {
      longPressHandled = true;
      clickCount = 0;
      Serial.println("[BTN] Long press -> Mute/Unmute");
      sendMediaKey(MEDIA_MUTE);
      blinkLed(3, 50);
    }
  } else if (state == HIGH && lastBtnState == LOW) {
    // Button released
    delay(20); // debounce
    if (!longPressHandled) {
      clickCount++;
      lastReleaseTime = now;
    }
  }

  // Multi-click timeout (350ms)
  if (clickCount > 0 && (now - lastReleaseTime > 350) && state == HIGH) {
    if (clickCount == 1) {
      Serial.println("[BTN] 1x Click -> Play/Pause");
      sendMediaKey(MEDIA_PLAY_PAUSE);
      blinkLed(1, 80);
    } else if (clickCount == 2) {
      Serial.println("[BTN] 2x Click -> Next Track");
      sendMediaKey(MEDIA_NEXT_TRACK);
      blinkLed(2, 60);
    } else if (clickCount >= 3) {
      Serial.println("[BTN] 3x Click -> Previous Track");
      sendMediaKey(MEDIA_PREV_TRACK);
      blinkLed(3, 60);
    }
    clickCount = 0;
  }

  lastBtnState = state;
}

void handleSerial() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "play") {
    sendMediaKey(MEDIA_PLAY_PAUSE);
    Serial.println("[CMD] Play/Pause");
  } else if (cmd == "next") {
    sendMediaKey(MEDIA_NEXT_TRACK);
    Serial.println("[CMD] Next");
  } else if (cmd == "prev") {
    sendMediaKey(MEDIA_PREV_TRACK);
    Serial.println("[CMD] Prev");
  } else if (cmd == "mute") {
    sendMediaKey(MEDIA_MUTE);
    Serial.println("[CMD] Mute");
  } else if (cmd == "volup") {
    sendMediaKey(MEDIA_VOL_UP);
    Serial.println("[CMD] Vol+");
  } else if (cmd == "voldown") {
    sendMediaKey(MEDIA_VOL_DOWN);
    Serial.println("[CMD] Vol-");
  } else if (cmd == "lock") {
    // Win + L (HID keycode for 'l' is 0x0F)
    sendKeyCombo(MOD_LEFT_GUI, 0x0F);
    Serial.println("[CMD] Lock Screen (Win+L)");
  } else if (cmd == "status") {
    Serial.printf("[STATUS] BLE %s\n", isConnected ? "CONNECTED" : "ADVERTISING");
  } else {
    Serial.println("[HELP] Commands: play, next, prev, mute, volup, voldown, lock, status");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.println("\nStarting ESP32 BLE Media Remote...");

  BLEDevice::init("ESP32-Remote");
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  hid = new BLEHIDDevice(pServer);
  inputKeyboard = hid->inputReport(REPORT_ID_KEYBOARD);
  inputMedia    = hid->inputReport(REPORT_ID_MEDIA);

  hid->manufacturer()->setValue("Espressif");
  hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
  hid->hidInfo(0x00, 0x01);

  BLESecurity* pSecurity = new BLESecurity();
  pSecurity->setAuthenticationMode(ESP_LE_AUTH_BOND);

  hid->reportMap((uint8_t*)HID_REPORT_MAP, sizeof(HID_REPORT_MAP));
  hid->startServices();

  BLEAdvertising* pAdvertising = pServer->getAdvertising();
  pAdvertising->setAppearance(HID_KEYBOARD);
  pAdvertising->addServiceUUID(hid->hidService()->getUUID());
  pAdvertising->start();

  hid->setBatteryLevel(100);
  Serial.println("[BLE] Advertising as 'ESP32-Remote'. Pair from Windows or Phone!");
}

unsigned long lastBlink = 0;
void loop() {
  handleButton();
  handleSerial();

  // Status LED: slow blink when waiting for connection, off when idle & connected
  if (!isConnected) {
    if (millis() - lastBlink > 800) {
      lastBlink = millis();
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    }
  } else {
    // Keep LED off while connected unless blinking on action
    if (digitalRead(LED_PIN) == HIGH && millis() - lastBlink > 1000) {
      digitalWrite(LED_PIN, LOW);
    }
  }

  delay(5);
}
