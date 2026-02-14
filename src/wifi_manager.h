#pragma once

#include <WiFi.h>
#include <WebServer.h>
#include <FS.h>
#include <SD.h>
#include <SPIFFS.h>
#include <M5Unified.h>

#define WIFI_SSID "PaperS3-ZuoTi"
#define WIFI_PASSWORD "papers3zuoti"

class WiFiManager {
public:
    WiFiManager();
    ~WiFiManager();
    
    bool start();
    void stop();
    bool isRunning() const;
    void handleClient();
    
    const char* getSSID() const;
    const char* getPassword() const;
    String getIPAddress() const;
    int getConnectedClients() const;
    bool isUploadInProgress() const;
    
    friend class WebApiHandler;
    
private:
    WebServer* webServer;
    bool running;
    String currentSSID;
    String currentPassword;
    volatile bool uploadInProgress;
    
    void handleRoot();
    void handleFileList();
    void handleFileUpload();
    void handleFileUploadPost();
    void handleFileDelete();
    void handleFileDownload();
    void handleNotFound();
    void handleQuestionUpload();
    void handleCsvConvert();
    
    String formatFileSize(size_t bytes);
    String getContentType(String filename);
    String generateWebPage();
    String generateUploadForm();
};

extern WiFiManager* g_wifi_manager;

void wifi_manager_init();
void wifi_manager_cleanup();
