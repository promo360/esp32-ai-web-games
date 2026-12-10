# ESP32 AI Web Games

![Vibe Coded with DeepSeek V4.1 Flash Free](https://img.shields.io/badge/Vibe%20Coded%20with-DeepSeek%20V4.1%20Flash%20Free-blue)

Браузерная 3D-аркада на Three.js, которой управляет клавиатура или BLE-джойстик на ESP32-C3 + MPU6050: прошивка читает акселерометр и гироскоп и отдаёт данные по Bluetooth Low Energy.

Онлайн-демо: <https://promo360.github.io/esp32-ai-web-games/sky-runner/>

Видео: https://www.youtube.com/shorts/t9Ux8jzhE0o

![](./sky-runner/screenshots/game.jpeg)

## Джойстик

![](./sky-runner/screenshots/joystick.jpg)

## Процесс сборки

![](./sky-runner/screenshots/photos.gif)

## Компоненты

- ESP32-C3 SuperMini
- Акселерометр и гироскоп GY-521 на базе MPU-6050
- Аккумулятор 18650 3.7v
- Макетная плата
- 2 кнопки

## Подключение

![](./sky-runner/screenshots/schema.jpg)

| Компонент | Вывод | Куда |
|-----------|-------|------|
| MPU6050 (GY-521) | VCC | 3.3V |
| | GND | GND |
| | SDA | GPIO8 |
| | SCL | GPIO9 |
| | AD0 | GND |
| Кнопка «петля» | между GPIO3 и GND | `INPUT_PULLUP` |
| Кнопка «турбо» | между GPIO2 и GND | `INPUT_PULLUP` |

> **GPIO2 — strapping-пин.** Не удерживайте кнопку «турбо» нажатой в момент старта/сброса/прошивки — иначе плата может не загрузиться. В обычной работе это не проблема.

## Структура проекта

```
├── platformio.ini   # конфигурация PlatformIO
├── src/main.cpp     # прошивка ESP32-C3
├── index.html       # 3D-игра на Three.js
```

## Прошивка

Нужен [PlatformIO Core](https://platformio.org/install/cli) 6.x

```bash
pio run -t upload
```


## Веб-страницы

Web Bluetooth работает только по `http://localhost` или по HTTPS.

```bash
python3 -m http.server 8000
```

- Игра: <http://localhost:8000>

Требования:

- Chrome или Edge (десктоп или Android). Safari/iOS Web Bluetooth не поддерживают.
- `index.html` подгружает Three.js с CDN, поэтому нужен интернет.
- Bluetooth на устройстве должен быть включён; в диалоге выбора появится `SkyRunner`.
