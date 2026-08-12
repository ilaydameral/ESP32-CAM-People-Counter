#include "esp_camera.h"
#include <WiFi.h>
#include "img_converters.h" 
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_http_server.h"

// ===========================
// NETWORK SETTINGS
// ===========================
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* serverIP = "YOUR_PC_IP";
const int serverPort = 6000;

WiFiClient client;

// ===========================
// PIN DEFINITIONS
// ===========================
#define PIR_PIN 13
#define IR1_PIN 14
#define IR2_PIN 15

// AI THINKER MODEL PIN MAPPING
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Global Variables
int lastPirState = LOW;
bool lastIr1State = false;
bool lastIr2State = false;
unsigned long ir1_time = 0;
unsigned long ir2_time = 0;
unsigned long lastDirectionTime = 0;
const unsigned long DIRECTION_COOLDOWN = 1500;
const unsigned long TIMEOUT_DURATION = 3000;

httpd_handle_t camera_httpd = NULL;

// ===========================
// SNAPSHOT HANDLER (/capture)
// ===========================
static esp_err_t capture_handler(httpd_req_t *req) {
    camera_fb_t * fb = NULL;
    esp_err_t res = ESP_OK;
    
    // Acquire a frame
    fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("[ERROR] Camera capture failed");
        return ESP_FAIL;
    }

    uint8_t * out_buf = NULL;
    size_t out_len = 0;
    bool converted = false;

    // Convert RGB565 to JPEG
    if(fb->format == PIXFORMAT_RGB565){
        converted = frame2jpg(fb, 30, &out_buf, &out_len); // Quality: 30
        esp_camera_fb_return(fb);
    } else {
        out_len = fb->len;
        out_buf = fb->buf;
        converted = true; // Already JPEG
    }

    if(!converted){
        Serial.println("[ERROR] JPEG compression failed");
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    // Send the image
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    res = httpd_resp_send(req, (const char *)out_buf, out_len);

    // Memory Cleanup
    if(fb && !converted) esp_camera_fb_return(fb); 
    if(out_buf && converted && fb->format == PIXFORMAT_RGB565) free(out_buf);

    return res;
}

void startCameraServer() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80; // Standard HTTP port

    httpd_uri_t capture_uri = {
        .uri       = "/capture",
        .method    = HTTP_GET,
        .handler   = capture_handler,
        .user_ctx  = NULL
    };

    if (httpd_start(&camera_httpd, &config) == ESP_OK) {
        httpd_register_uri_handler(camera_httpd, &capture_uri);
    }
}

// Precision Read Function (Debouncing)
bool precisionRead(int pin) {
    for(int i=0; i<15; i++){
        if(digitalRead(pin) == LOW) return true;
    }
    return false;
}

void setup() {
    WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Disable brownout detector
    Serial.begin(115200);

    // Sensor Initialization
    pinMode(PIR_PIN, INPUT);
    pinMode(IR1_PIN, INPUT);
    pinMode(IR2_PIN, INPUT);

    // Camera Configuration
    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;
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

    // Specific Settings for Stability
    config.xclk_freq_hz = 10000000;
    config.pixel_format = PIXFORMAT_RGB565;
    config.frame_size = FRAMESIZE_QQVGA; 
    config.jpeg_quality = 30; 
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY; 

    if (esp_camera_init(&config) != ESP_OK) {
        Serial.println("[FATAL] Camera init failed");
        return;
    }

    // WiFi Connection
    WiFi.begin(ssid, password);
    Serial.print("Connecting to WiFi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\n[INFO] WiFi Connected");
    
    startCameraServer();
    Serial.print("[INFO] Camera Ready at: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/capture");
}

void loop() {
    // Reconnect to Python Server if disconnected
    if (!client.connected()) {
        client.connect(serverIP, serverPort);
        delay(100);
        return;
    }

    int pir = digitalRead(PIR_PIN);
    bool ir1_now = precisionRead(IR1_PIN);
    bool ir2_now = precisionRead(IR2_PIN);

    // PIR Sensor Logic
    if (pir == HIGH && lastPirState == LOW) {
        client.println("START");
        Serial.println("[PIR] Motion Detected -> START");
    } else if (pir == LOW && lastPirState == HIGH) {
        client.println("STOP");
        Serial.println("[PIR] Motion Ended -> STOP");
    }
    lastPirState = pir;

    // IR Sensor 1 (Trigger)
    if (ir1_now && !lastIr1State) {
        if (ir1_time == 0) ir1_time = millis();
    }
    lastIr1State = ir1_now;

    // IR Sensor 2 (Trigger)
    if (ir2_now && !lastIr2State) {
        if (ir2_time == 0) ir2_time = millis();
    }
    lastIr2State = ir2_now;

    // Direction Logic (Entry/Exit)
    if (ir1_time > 0 && ir2_time > 0) {
        if (millis() - lastDirectionTime > DIRECTION_COOLDOWN) {
            if (ir1_time < ir2_time) {
                client.println("DIR:IN");
                Serial.println("[DIR] Entry Detected");
            } else {
                client.println("DIR:OUT");
                Serial.println("[DIR] Exit Detected");
            }
            lastDirectionTime = millis();
        }
        ir1_time = 0;
        ir2_time = 0;
    }

    // Timeout Reset
    if (ir1_time > 0 && (millis() - ir1_time > TIMEOUT_DURATION)) ir1_time = 0;
    if (ir2_time > 0 && (millis() - ir2_time > TIMEOUT_DURATION)) ir2_time = 0;

    delay(20);
}
