#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "soc/rtc_cntl_reg.h"

namespace {

constexpr char WIFI_SSID[] = "TP-LINK_FC7F";
constexpr char WIFI_PASSWORD[] = "01697490";
constexpr char FALLBACK_AP_SSID[] = "ESP32-CAM-Setup";
constexpr char FALLBACK_AP_PASSWORD[] = "12345678";

constexpr gpio_num_t STATUS_LED_PIN = GPIO_NUM_33;

// AI Thinker ESP32-CAM pin map.
constexpr int PWDN_GPIO_NUM = 32;
constexpr int RESET_GPIO_NUM = -1;
constexpr int XCLK_GPIO_NUM = 0;
constexpr int SIOD_GPIO_NUM = 26;
constexpr int SIOC_GPIO_NUM = 27;

constexpr int Y9_GPIO_NUM = 35;
constexpr int Y8_GPIO_NUM = 34;
constexpr int Y7_GPIO_NUM = 39;
constexpr int Y6_GPIO_NUM = 36;
constexpr int Y5_GPIO_NUM = 21;
constexpr int Y4_GPIO_NUM = 19;
constexpr int Y3_GPIO_NUM = 18;
constexpr int Y2_GPIO_NUM = 5;
constexpr int VSYNC_GPIO_NUM = 25;
constexpr int HREF_GPIO_NUM = 23;
constexpr int PCLK_GPIO_NUM = 22;

httpd_handle_t cameraHttpd = nullptr;

void blinkStatusLed(int times, int delayMs) {
  for (int i = 0; i < times; ++i) {
    digitalWrite(STATUS_LED_PIN, LOW);
    delay(delayMs);
    digitalWrite(STATUS_LED_PIN, HIGH);
    delay(delayMs);
  }
}

void printServerUrls(IPAddress ip) {
  Serial.print("Camera page: http://");
  Serial.println(ip);
  Serial.print("MJPEG stream: http://");
  Serial.print(ip);
  Serial.println("/stream");
}

void startFallbackAccessPoint() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(FALLBACK_AP_SSID, FALLBACK_AP_PASSWORD);

  Serial.println("Station connection failed. Fallback AP started.");
  Serial.print("AP SSID: ");
  Serial.println(FALLBACK_AP_SSID);
  Serial.print("AP password: ");
  Serial.println(FALLBACK_AP_PASSWORD);
  printServerUrls(WiFi.softAPIP());
}

void connectToWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.printf("Connecting to Wi-Fi: %s", WIFI_SSID);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 60) {
    Serial.print(".");
    digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
    delay(500);
    ++attempts;
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    startFallbackAccessPoint();
    return;
  }

  digitalWrite(STATUS_LED_PIN, HIGH);
  Serial.println("Wi-Fi connected.");
  printServerUrls(WiFi.localIP());
}

bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
    config.grab_mode = CAMERA_GRAB_LATEST;
    config.fb_location = CAMERA_FB_IN_PSRAM;
  } else {
    config.frame_size = FRAMESIZE_CIF;
    config.jpeg_quality = 18;
    config.fb_count = 1;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }

  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor != nullptr) {
    sensor->set_brightness(sensor, 1);
    sensor->set_saturation(sensor, 0);
    sensor->set_vflip(sensor, 1);
  }

  return true;
}

esp_err_t indexHandler(httpd_req_t *req) {
  static const char page[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32-CAM</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #101418;
      --panel: #1a222b;
      --accent: #7dd3fc;
      --text: #e5eef5;
    }
    body {
      margin: 0;
      font-family: Arial, sans-serif;
      background: radial-gradient(circle at top, #1f2937, var(--bg) 55%);
      color: var(--text);
      min-height: 100vh;
      display: grid;
      place-items: center;
    }
    main {
      width: min(92vw, 960px);
      padding: 20px;
      background: color-mix(in srgb, var(--panel) 88%, transparent);
      border: 1px solid rgba(125, 211, 252, 0.15);
      border-radius: 18px;
      box-shadow: 0 20px 50px rgba(0, 0, 0, 0.35);
    }
    h1 {
      margin-top: 0;
      font-size: clamp(28px, 4vw, 42px);
    }
    p {
      opacity: 0.84;
    }
    img {
      width: 100%;
      border-radius: 14px;
      background: #000;
      display: block;
    }
    .actions {
      display: flex;
      gap: 12px;
      flex-wrap: wrap;
      margin: 16px 0 0;
    }
    a {
      color: #001018;
      text-decoration: none;
      background: var(--accent);
      padding: 10px 14px;
      border-radius: 999px;
      font-weight: 700;
    }
  </style>
</head>
<body>
  <main>
    <h1>ESP32-CAM Live Stream</h1>
    <p>Below is the live MJPEG stream from the camera module.</p>
    <img src="/stream" alt="ESP32-CAM stream">
    <div class="actions">
      <a href="/capture" target="_blank" rel="noopener noreferrer">Take Snapshot</a>
      <a href="/stream" target="_blank" rel="noopener noreferrer">Open Raw Stream</a>
    </div>
  </main>
</body>
</html>
)HTML";

  httpd_resp_set_type(req, "text/html; charset=utf-8");
  return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

esp_err_t captureHandler(httpd_req_t *req) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (fb == nullptr) {
    Serial.println("Camera capture failed");
    return httpd_resp_send_500(req);
  }

  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
  esp_err_t res = httpd_resp_send(req, reinterpret_cast<const char *>(fb->buf), fb->len);
  esp_camera_fb_return(fb);
  return res;
}

esp_err_t streamHandler(httpd_req_t *req) {
  static const char *STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=frame";
  static const char *STREAM_BOUNDARY = "\r\n--frame\r\n";
  static const char *STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

  httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb == nullptr) {
      Serial.println("Stream frame grab failed");
      return ESP_FAIL;
    }

    char partHeader[64];
    size_t headerLength = snprintf(partHeader, sizeof(partHeader), STREAM_PART, fb->len);

    esp_err_t res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, partHeader, headerLength);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, reinterpret_cast<const char *>(fb->buf), fb->len);
    }

    esp_camera_fb_return(fb);

    if (res != ESP_OK) {
      break;
    }
  }

  return ESP_FAIL;
}

void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;
  config.ctrl_port = 32768;
  config.max_uri_handlers = 8;

  httpd_uri_t indexUri = {
    .uri = "/",
    .method = HTTP_GET,
    .handler = indexHandler,
    .user_ctx = nullptr
  };

  httpd_uri_t captureUri = {
    .uri = "/capture",
    .method = HTTP_GET,
    .handler = captureHandler,
    .user_ctx = nullptr
  };

  httpd_uri_t streamUri = {
    .uri = "/stream",
    .method = HTTP_GET,
    .handler = streamHandler,
    .user_ctx = nullptr
  };

  if (httpd_start(&cameraHttpd, &config) == ESP_OK) {
    httpd_register_uri_handler(cameraHttpd, &indexUri);
    httpd_register_uri_handler(cameraHttpd, &captureUri);
    httpd_register_uri_handler(cameraHttpd, &streamUri);
  } else {
    Serial.println("Failed to start HTTP server");
  }
}

}  // namespace

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, HIGH);

  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("ESP32-CAM streaming server starting...");
  Serial.printf("PSRAM detected: %s\n", psramFound() ? "yes" : "no");

  if (!initCamera()) {
    Serial.println("Camera setup failed. Restarting in 5 seconds...");
    blinkStatusLed(20, 125);
    delay(5000);
    ESP.restart();
  }

  connectToWifi();
  startCameraServer();
  blinkStatusLed(3, 150);
}

void loop() {
  static unsigned long lastLog = 0;

  if (millis() - lastLog > 10000) {
    lastLog = millis();
    Serial.printf("Free heap: %u bytes | Wi-Fi RSSI: %d dBm\n", ESP.getFreeHeap(), WiFi.RSSI());
  }

  if (WiFi.getMode() == WIFI_MODE_STA && WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi lost. Restarting...");
    delay(1000);
    ESP.restart();
  }

  delay(50);
}
