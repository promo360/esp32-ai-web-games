#include <Arduino.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BusIO_Register.h>
#include <Adafruit_I2CDevice.h>
#include <Wire.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#define final
#include <Adafruit_MPU6050.h>
#undef final

class MPU6050Clone : public Adafruit_MPU6050 {
public:
  bool begin(uint8_t addr = MPU6050_I2CADDR_DEFAULT, TwoWire *wire = &Wire) {
    if (i2c_dev) {
      delete i2c_dev;
      i2c_dev = nullptr;
    }
    i2c_dev = new Adafruit_I2CDevice(addr, wire);
    bool found = false;
    for (uint8_t i = 0; i < 5; i++) {
      found = i2c_dev->begin();
      if (found) break;
      delay(10);
    }
    if (!found) return false;
    return _init(0);
  }
};

MPU6050Clone mpu;

// Укажите здесь пины, к которым подключили SDA и SCL
#define I2C_SDA 8
#define I2C_SCL 9

#define BUTTON_PIN 3
#define TURBO_PIN 2
#define BUTTON_DEBOUNCE_MS 30

#define BLE_SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

bool buttonStable = true;
bool buttonLastRead = true;
uint32_t buttonLastChangeMs = 0;
uint8_t buttonPressCount = 0;
bool buttonDown = false;

bool turboStable = true;
bool turboLastRead = true;
uint32_t turboLastChangeMs = 0;
bool turboDown = false;

BLEServer *pServer = nullptr;
BLECharacteristic *pImuCharacteristic = nullptr;
bool deviceConnected = false;

class ImuServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override {
    deviceConnected = true;
    Serial.println("BLE: клиент подключен");
  }

  void onDisconnect(BLEServer *server) override {
    deviceConnected = false;
    Serial.println("BLE: клиент отключен, перезапуск рекламы");
    server->startAdvertising();
  }
};

int16_t toInt16(float value) {
  if (value > 32767.0f) return 32767;
  if (value < -32768.0f) return -32768;
  return (int16_t)lroundf(value);
}

void setupBLE() {
  BLEDevice::init("SkyRunner");
  BLEDevice::setMTU(185);

  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ImuServerCallbacks());

  BLEService *service = pServer->createService(BLE_SERVICE_UUID);
  pImuCharacteristic = service->createCharacteristic(
      BLE_CHARACTERISTIC_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pImuCharacteristic->addDescriptor(new BLE2902());
  service->start();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLE_SERVICE_UUID);
  advertising->setScanResponse(true);
  advertising->setMinPreferred(0x06);
  advertising->setMinPreferred(0x12);
  BLEDevice::startAdvertising();

  Serial.println("BLE: SkyRunner запущен");
}

void sendImuPacket(float ax, float ay, float az, float gx, float gy,
                   float gz) {
  int16_t data[6];
  data[0] = toInt16(ax * 100.0f);
  data[1] = toInt16(ay * 100.0f);
  data[2] = toInt16(az * 100.0f);
  data[3] = toInt16(gx * 10.0f);
  data[4] = toInt16(gy * 10.0f);
  data[5] = toInt16(gz * 10.0f);

  uint8_t packet[14];
  memcpy(packet, data, sizeof(data));
  packet[12] = (buttonDown ? 0x01 : 0x00) | (turboDown ? 0x02 : 0x00);
  packet[13] = buttonPressCount;

  pImuCharacteristic->setValue(packet, sizeof(packet));
  pImuCharacteristic->notify();
}

void updateButton(uint32_t now) {
  bool raw = digitalRead(BUTTON_PIN);
  if (raw != buttonLastRead) {
    buttonLastRead = raw;
    buttonLastChangeMs = now;
  }
  if (now - buttonLastChangeMs >= BUTTON_DEBOUNCE_MS && raw != buttonStable) {
    buttonStable = raw;
    buttonDown = !buttonStable;
    if (buttonDown) {
      buttonPressCount++;
      Serial.printf("Кнопка: нажатие #%u\n", buttonPressCount);
    }
  }
}

void updateTurbo(uint32_t now) {
  bool raw = digitalRead(TURBO_PIN);
  if (raw != turboLastRead) {
    turboLastRead = raw;
    turboLastChangeMs = now;
  }
  if (now - turboLastChangeMs >= BUTTON_DEBOUNCE_MS && raw != turboStable) {
    turboStable = raw;
    turboDown = !turboStable;
    Serial.printf("Турбо: %s\n", turboDown ? "вкл" : "выкл");
  }
}

void scanI2C() {
  Serial.println("Сканирование I2C-шины...");
  uint8_t found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("  Найдено устройство по адресу 0x");
      if (addr < 0x10) Serial.print("0");
      Serial.println(addr, HEX);
      found++;
    }
  }
  if (found == 0) {
    Serial.println("  Устройства не найдены");
  }
}

uint8_t readWhoAmI(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x75);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return 0;
  return Wire.read();
}

void setup(void) {
  Serial.begin(115200);
  // Инициализируем I2C на указанных пинах
  Wire.begin(I2C_SDA, I2C_SCL);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  buttonLastRead = digitalRead(BUTTON_PIN);
  buttonStable = buttonLastRead;
  buttonDown = !buttonStable;
  buttonLastChangeMs = millis();

  pinMode(TURBO_PIN, INPUT_PULLUP);
  turboLastRead = digitalRead(TURBO_PIN);
  turboStable = turboLastRead;
  turboDown = !turboStable;
  turboLastChangeMs = millis();

  scanI2C();

  Serial.print("WHO_AM_I (0x75) по адресу 0x68: 0x");
  Serial.println(readWhoAmI(0x68), HEX);

  Serial.println("Поиск MPU6050...");
  // Адрес 0x68, если AD0 подключен к GND
  if (!mpu.begin(0x68, &Wire)) {
    Serial.println("Не удалось найти MPU6050! Проверьте подключение.");
    while (1) {
      delay(10);
    }
  }
  Serial.println("MPU6050 успешно подключен!");

  // Настройка диапазонов (можно изменить при необходимости)
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  delay(100);

  setupBLE();
}

void loop() {
  uint32_t now = millis();
  static uint32_t lastImu = 0;

  if (now - lastImu >= 20) {
    lastImu = now;

    updateButton(now);
    updateTurbo(now);

    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float ax = a.acceleration.x;
    float ay = a.acceleration.y;
    float az = a.acceleration.z;

    float gx = g.gyro.x * RAD_TO_DEG;
    float gy = g.gyro.y * RAD_TO_DEG;
    float gz = g.gyro.z * RAD_TO_DEG;

    if (deviceConnected) {
      sendImuPacket(ax, ay, az, gx, gy, gz);
    }
  }
}
