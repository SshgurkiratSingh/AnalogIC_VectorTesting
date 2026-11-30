#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>

// Wi-Fi Configuration
const char* AP_SSID = "OpAmp-Bench-Kit";
const char* AP_PASS = "analogic123";

// Hardware UART connected to Arduino Mega Serial3
// Mega TX3 (D14, 5V) -> ESP32 RX2 (GPIO16, 3.3V via level shifter)
// Mega RX3 (D15, 5V) <- ESP32 TX2 (GPIO17, 3.3V)
#define RXD2 16
#define TXD2 17
#define MEGA_BAUD 115200

// Async Web & WebSocket Server
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Heartbeat & Buffers
unsigned long last_heartbeat_ms = 0;
const unsigned long HEARTBEAT_INTERVAL_MS = 1000; // 1 Hz ping to keep Mega watchdog alive

char mega_rx_buf[256];
size_t mega_rx_idx = 0;

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *data, size_t len) {
    if (type == WS_EVT_CONNECT) {
        Serial.printf("[WS] Client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
        // Request hello on connection
        Serial2.println("{\"cmd\":\"hello\"}");
    } else if (type == WS_EVT_DISCONNECT) {
        Serial.printf("[WS] Client #%u disconnected\n", client->id());
    } else if (type == WS_EVT_DATA) {
        AwsFrameInfo *info = (AwsFrameInfo*)arg;
        if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
            data[len] = 0;
            // Forward command line to Arduino Mega
            Serial.printf("[WS->Mega] %s\n", (char*)data);
            Serial2.println((char*)data);
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[ESP32] AnalogIC VectorTesting Bridge starting...");

    // 1. Initialize Hardware UART to Mega
    Serial2.begin(MEGA_BAUD, SERIAL_8N1, RXD2, TXD2);

    // 2. Initialize LittleFS
    if (!LittleFS.begin(true)) {
        Serial.println("[ESP32] LittleFS Mount Failed");
    } else {
        Serial.println("[ESP32] LittleFS Mounted Successfully");
    }

    // 3. Start SoftAP
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    IPAddress IP = WiFi.softAPIP();
    Serial.printf("[ESP32] SoftAP SSID: %s | IP: %s\n", AP_SSID, IP.toString().c_str());

    // 4. Attach WebSocket Event Handler
    ws.onEvent(onWsEvent);
    server.addHandler(&ws);

    // 5. Serve UI from LittleFS or Fallback inline page
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (LittleFS.exists("/index.html")) {
            request->send(LittleFS, "/index.html", "text/html");
        } else {
            request->send(200, "text/html",
                "<!DOCTYPE html><html><head><title>AnalogIC Bench</title></head>"
                "<body><h2>AnalogIC Bench Bridge</h2><p>index.html not found in LittleFS. Upload LittleFS image or connect via USB WebSerial.</p></body></html>");
        }
    });

    server.begin();
    Serial.println("[ESP32] HTTP and WebSocket server running on port 80");
}

void loop() {
    unsigned long now = millis();

    // 1. Send 1 Hz ping heartbeat to Arduino Mega to prevent watchdog trip
    if (now - last_heartbeat_ms >= HEARTBEAT_INTERVAL_MS) {
        last_heartbeat_ms = now;
        Serial2.println("{\"cmd\":\"ping\"}");
    }

    // 2. Read UART lines from Mega and broadcast to all connected WebSocket clients
    while (Serial2.available()) {
        char c = (char)Serial2.read();
        if (c == '\n' || c == '\r') {
            if (mega_rx_idx > 0) {
                mega_rx_buf[mega_rx_idx] = '\0';
                // Broadcast to WebSerial/WebSocket clients
                ws.textAll(mega_rx_buf);
                mega_rx_idx = 0;
            }
        } else if (mega_rx_idx < sizeof(mega_rx_buf) - 1) {
            mega_rx_buf[mega_rx_idx++] = c;
        }
    }

    ws.cleanupClients();
}
