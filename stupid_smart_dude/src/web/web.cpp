#include "web.h"
#include "ui.h"
#include <WiFi.h>
#include <esp_https_server.h>
#if __has_include("../../tls_secrets.h")
#include "../../tls_secrets.h"
#else
#error "HTTPS certificate missing: run tools/generate-tls.ps1 before building."
#endif

WebApp Web;

String jsonString(const String& value) {
    String result = "\"";
    for (size_t i = 0; i < value.length(); ++i) {
        unsigned char c = value[i];
        if (c == '"' || c == '\\') result += '\\';
        if (c < 32) {
            char escaped[7];
            snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            result += escaped;
        } else {
            result += static_cast<char>(c);
        }
    }
    return result + '"';
}

void webError(WebRequest& request, const char* status, const String& message) {
    request.status = status;
    request.response = "{\"error\":" + jsonString(message) + "}";
    Serial.printf("API %s: %s\n", request.path, message.c_str());
}

static void responseHeaders(httpd_req_t* request, const char* type) {
    httpd_resp_set_type(request, type);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(request, "Content-Security-Policy",
        "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; "
        "img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
}

static esp_err_t reject(httpd_req_t* request, const char* status, const char* message) {
    Serial.printf("HTTP rejected: %s (%s)\n", status, message);
    responseHeaders(request, "application/json");
    httpd_resp_set_status(request, status);
    httpd_resp_set_hdr(request, "Connection", "close");
    String body = "{\"error\":" + jsonString(message) + "}";
    httpd_resp_send(request, body.c_str(), body.length());
    return ESP_FAIL;  // Close without parsing an unread rejected request body.
}

static bool header(httpd_req_t* request, const char* name, char* buffer, size_t capacity) {
    size_t length = httpd_req_get_hdr_value_len(request, name);
    return length > 0 && length < capacity &&
        httpd_req_get_hdr_value_str(request, name, buffer, capacity) == ESP_OK;
}

esp_err_t WebApp::serveAsset(httpd_req_t* request) {
    const char* content;
    const char* type;
    if (strcmp(request->uri, "/") == 0) {
        content = APP_HTML;
        type = "text/html; charset=utf-8";
    } else if (strcmp(request->uri, "/app.css") == 0) {
        content = APP_CSS;
        type = "text/css; charset=utf-8";
    } else if (strcmp(request->uri, "/app.js") == 0) {
        content = APP_JS;
        type = "application/javascript; charset=utf-8";
    } else {
        return reject(request, "404 Not Found", "Not found");
    }
    responseHeaders(request, type);
    return httpd_resp_send(request, content, HTTPD_RESP_USE_STRLEN);
}

esp_err_t WebApp::serveApi(httpd_req_t* request) {
    auto* app = static_cast<WebApp*>(request->user_ctx);
    char host[80], origin[96], key[97];
    if (!header(request, "Host", host, sizeof(host))) return reject(request, "403 Forbidden", "Invalid host");
    String hostname = host;
    hostname.toLowerCase();
    // Keep the forwarded authority intact: its Origin must include port 51743.
    const bool forwardedPublic = hostname == String(TLS_PUBLIC_HOST) + ":51743";
    if (!forwardedPublic && hostname.endsWith(":443")) hostname.remove(hostname.length() - 4);
    if (hostname != WiFi.localIP().toString() && hostname != "stupid-smart-dude.local" &&
        hostname != TLS_PUBLIC_HOST && !forwardedPublic) {
        return reject(request, "403 Forbidden", "Use the configured public hostname, local hostname or device IP");
    }
    if (httpd_req_get_hdr_value_len(request, "Origin") > 0) {
        if (!header(request, "Origin", origin, sizeof(origin))) {
            return reject(request, "403 Forbidden", "Cross-origin requests are not allowed");
        }
        String expectedOrigin = "https://" + hostname;
        if (String(origin) != expectedOrigin &&
            (forwardedPublic || String(origin) != expectedOrigin + ":443")) {
            return reject(request, "403 Forbidden", "Cross-origin requests are not allowed");
        }
    }
    if (!header(request, "X-App-Key", key, sizeof(key))) return reject(request, "401 Unauthorized", "Access key required");
    size_t expected = strlen(app->accessKey);
    size_t actual = strlen(key);
    unsigned int difference = expected ^ actual;
    for (size_t i = 0; i < expected; ++i) {
        difference |= static_cast<unsigned char>(app->accessKey[i]) ^
            static_cast<unsigned char>(i < actual ? key[i] : 0);
    }
    if (difference) return reject(request, "401 Unauthorized", "Incorrect access key");
    if (strlen(request->uri) >= sizeof(WebRequest::path) || strchr(request->uri, '?')) {
        return reject(request, "404 Not Found", "Unknown API route");
    }
    if (httpd_req_get_hdr_value_len(request, "Transfer-Encoding") > 0 || request->content_len > 256) {
        return reject(request, "413 Content Too Large", "Request body limit is 256 bytes; chunked requests are not supported");
    }
    WebRequest command;
    command.post = request->method == HTTP_POST;
    strcpy(command.path, request->uri);
    if (command.post) {
        char type[64];
        if (!header(request, "Content-Type", type, sizeof(type)) ||
            strcmp(type, "application/x-www-form-urlencoded") != 0) {
            return reject(request, "415 Unsupported Media Type", "Use form-encoded fields");
        }
        size_t received = 0;
        uint32_t started = millis();
        while (received < request->content_len) {
            int bytes = httpd_req_recv(request, command.body + received, request->content_len - received);
            if (bytes <= 0 || millis() - started > 2000) return reject(request, "408 Request Timeout", "Incomplete request");
            received += static_cast<size_t>(bytes);
        }
        if (strlen(command.body) != request->content_len) return reject(request, "400 Bad Request", "Invalid body");
    } else if (request->content_len != 0) {
        return reject(request, "400 Bad Request", "GET requests cannot have a body");
    }
    command.receivedAt = millis();
    WebRequest* pointer = &command;
    if (xQueueSend(app->requests, &pointer, 0) != pdTRUE) return reject(request, "503 Service Unavailable", "Device busy");
    // The HTTP task owns this stack frame until the control loop finishes the command.
    xSemaphoreTake(app->completed, portMAX_DELAY);
    responseHeaders(request, "application/json");
    httpd_resp_set_status(request, command.status);
    return httpd_resp_send(request, command.response.c_str(), command.response.length());
}

bool WebApp::begin(const char* key, Handler callback) {
    accessKey = key;
    handler = callback;
    requests = xQueueCreate(1, sizeof(WebRequest*));
    completed = xSemaphoreCreateBinary();
    if (!requests || !completed) {
        Serial.println("Web server queue allocation failed");
        if (requests) vQueueDelete(requests);
        if (completed) vSemaphoreDelete(completed);
        requests = nullptr;
        completed = nullptr;
        return false;
    }
    httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
    config.httpd.max_uri_handlers = 5;
    config.httpd.max_open_sockets = 4;
    config.httpd.lru_purge_enable = true;
    config.httpd.recv_wait_timeout = 2;
    config.httpd.send_wait_timeout = 2;
    config.httpd.uri_match_fn = httpd_uri_match_wildcard;
    config.port_secure = 443;
    config.transport_mode = HTTPD_SSL_TRANSPORT_SECURE;
    config.tls_handshake_timeout_ms = 5000;
    config.servercert = reinterpret_cast<const uint8_t*>(TLS_SERVER_CERT);
    config.servercert_len = sizeof(TLS_SERVER_CERT);
    config.prvtkey_pem = reinterpret_cast<const uint8_t*>(TLS_SERVER_KEY);
    config.prvtkey_len = sizeof(TLS_SERVER_KEY);
    esp_err_t result = httpd_ssl_start(&server, &config);
    if (result == ESP_OK) {
        const char* assets[] = {"/", "/app.css", "/app.js"};
        for (const char* path : assets) {
            httpd_uri_t route{};
            route.uri = path;
            route.method = HTTP_GET;
            route.handler = serveAsset;
            result = httpd_register_uri_handler(server, &route);
            if (result != ESP_OK) break;
        }
        for (httpd_method_t method : {HTTP_GET, HTTP_POST}) {
            if (result != ESP_OK) break;
            httpd_uri_t route{};
            route.uri = "/api/*";
            route.method = method;
            route.handler = serveApi;
            route.user_ctx = this;
            result = httpd_register_uri_handler(server, &route);
        }
    }
    if (result != ESP_OK) {
        Serial.printf("Web server initialization failed: %s\n", esp_err_to_name(result));
        if (server) httpd_ssl_stop(server);
        server = nullptr;
        vQueueDelete(requests);
        vSemaphoreDelete(completed);
        requests = nullptr;
        completed = nullptr;
        return false;
    }
    Serial.println("Local HTTPS server ready on port 443");
    return true;
}

void WebApp::loop() {
    if (!requests) return;
    WebRequest* request;
    if (xQueueReceive(requests, &request, 0) == pdTRUE) {
        if (millis() - request->receivedAt > 2000) {
            webError(*request, "503 Service Unavailable", "Request expired; refresh device state before retrying");
        } else {
            handler(*request);
        }
        xSemaphoreGive(completed);
    }
}
