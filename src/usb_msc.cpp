#include "usb_msc.h"
#include "papers3.h"
#include <Arduino.h>
#include <SD.h>
#include <USB.h>
#include <USBMSC.h>

static USBMSC msc;
static bool g_active = false;
static volatile int g_pending_writes = 0;

static int32_t onWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
    g_pending_writes++;
    int32_t result = -1;
    
    uint32_t numSectors = bufsize / 512;
    bool success = true;
    
    for (uint32_t i = 0; i < numSectors; i++) {
        if (!SD.writeRAW(buffer + (i * 512), lba + i)) {
            success = false;
            break;
        }
    }
    
    if (success) {
        result = (int32_t)bufsize;
    }
    
    g_pending_writes--;
    return result;
}

static int32_t onRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
    uint32_t numSectors = bufsize / 512;
    uint8_t *buf = (uint8_t*)buffer;
    
    for (uint32_t i = 0; i < numSectors; i++) {
        if (!SD.readRAW(buf + (i * 512), lba + i)) {
            return -1;
        }
    }
    
    return bufsize;
}

static bool onStartStop(uint8_t power_condition, bool start, bool load_eject) {
    Serial.printf("[USB_MSC] StartStop: power=%d start=%d eject=%d\n", 
                  power_condition, start, load_eject);
    
    if (load_eject) {
        Serial.println("[USB_MSC] Host ejected drive");
        msc.mediaPresent(false);
        
        auto eject_waiter = [](void* /*param*/) {
            const int timeout_ms = 3000;
            int waited = 0;
            while (g_pending_writes > 0 && waited < timeout_ms) {
                vTaskDelay(pdMS_TO_TICKS(100));
                waited += 100;
            }
            Serial.printf("[USB_MSC] Eject complete, pending_writes=%d\n", g_pending_writes);
            usb_msc_stop();
            vTaskDelete(NULL);
        };
        
        xTaskCreate(
            (TaskFunction_t)eject_waiter,
            "msc_eject",
            4096,
            NULL,
            tskIDLE_PRIORITY + 1,
            NULL
        );
    }
    return true;
}

bool usb_msc_init() {
    return true;
}

bool usb_msc_start() {
    if (g_active) return true;
    
    Serial.println("[USB_MSC] Starting USB Mass Storage...");
    
    uint64_t totalBytes = SD.totalBytes();
    uint64_t sectorCount = totalBytes / 512;
    
    if (sectorCount == 0) {
        Serial.println("[USB_MSC] ERROR: SD card not detected or invalid size");
        return false;
    }
    
    Serial.printf("[USB_MSC] SD Card Size: %llu MB, Sectors: %llu\n", 
                  totalBytes / (1024 * 1024), sectorCount);
    
    USB.begin();
    
    msc.vendorID("M5Stack");
    msc.productID("PaperS3-ZuoTi");
    msc.productRevision("1.0");
    msc.onRead(onRead);
    msc.onWrite(onWrite);
    msc.onStartStop(onStartStop);
    msc.mediaPresent(true);
    msc.begin(sectorCount, 512);
    
    g_active = true;
    Serial.println("[USB_MSC] USB MSC started successfully");
    
    return true;
}

void usb_msc_stop() {
    Serial.println("[USB_MSC] Stopping USB MSC...");
    delay(200);
    ESP.restart();
}

void usb_msc_poll() {
}

bool usb_msc_is_active() {
    return g_active;
}
