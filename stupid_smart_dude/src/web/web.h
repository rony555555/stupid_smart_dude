#pragma once
#include <Arduino.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

struct WebRequest {
    char path[32]{};
    char body[257]{};
    bool post = false;
    uint32_t receivedAt = 0;
    const char* status = "200 OK";
    String response;
};

String jsonString(const String& value);
void webError(WebRequest& request, const char* status, const String& message);

class WebApp {
public:
    using Handler = void (*)(WebRequest&);
    bool begin(const char* key, Handler handler);
    void loop();
private:
    httpd_handle_t server = nullptr;
    QueueHandle_t requests = nullptr;
    SemaphoreHandle_t completed = nullptr;
    const char* accessKey = nullptr;
    Handler handler = nullptr;
    static esp_err_t serveAsset(httpd_req_t* request);
    static esp_err_t serveApi(httpd_req_t* request);
};

extern WebApp Web;
