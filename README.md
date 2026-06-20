# ESP32-CAM Stream for PlatformIO

Проект поднимает веб-сервер на `ESP32-CAM` и позволяет смотреть изображение с камеры в браузере.

Доступные маршруты:

- `/` - страница предпросмотра с live-stream
- `/stream` - MJPEG-поток
- `/capture` - одиночный JPEG-снимок

## Что умеет прошивка

- Подключается к Wi-Fi в режиме станции
- Если домашняя сеть не найдена, поднимает свою точку доступа
- Показывает IP-адрес в Serial Monitor
- Отдаёт изображение с камеры через браузер

## Настройка

Проверьте параметры сети в [src/main.cpp](C:\Users\USER\Documents\PlatformIO\Projects\ESP32_CAM_Server\src\main.cpp:9):

```cpp
constexpr char WIFI_SSID[] = "TP-LINK_FC7F";
constexpr char WIFI_PASSWORD[] = "********";
constexpr char FALLBACK_AP_SSID[] = "ESP32-CAM-Setup";
constexpr char FALLBACK_AP_PASSWORD[] = "12345678";
```

## Загрузка и запуск

1. Соберите и загрузите прошивку через PlatformIO.
2. Откройте Serial Monitor на скорости `115200`.
3. Нажмите `RST`/`EN`, если плата не вывела лог сразу после старта.

## Что будет в мониторе порта

Если ESP32 подключилась к вашему Wi-Fi:

```text
ESP32-CAM streaming server starting...
PSRAM detected: yes
Wi-Fi connected.
Camera page: http://192.168.x.x
MJPEG stream: http://192.168.x.x/stream
```

Если домашняя сеть не найдена, ESP32 поднимет свою точку доступа:

```text
Station connection failed. Fallback AP started.
AP SSID: ESP32-CAM-Setup
AP password: 12345678
Camera page: http://192.168.4.1
MJPEG stream: http://192.168.4.1/stream
```

## Как открыть трансляцию

- Если ESP32 подключилась к роутеру: откройте адрес вида `http://192.168.x.x`
- Если ESP32 работает в режиме точки доступа: подключитесь к сети `ESP32-CAM-Setup` и откройте `http://192.168.4.1`

## Если изображение не появилось

- Убедитесь, что ваша сеть работает в `2.4 GHz`, а не только в `5 GHz`
- Проверьте имя сети и пароль в `src/main.cpp`
- Если камера не стартует, проверьте шлейф камеры
- Если страница открывается, но поток пустой, нажмите `RST` один раз
- Если плата не видит домашнюю сеть, используйте fallback AP режим

## Screenshots

### Web interface
![Web interface](photos/photo_2026-06-20_23-59-43.jpg)

### Stream
![Stream](photos/photo_2026-06-21_00-03-27.jpg)
