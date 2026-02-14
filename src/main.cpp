#include <M5Unified.h>
#include <SPIFFS.h>
#include <SD.h>
#include "papers3.h"
#include "question_manager.h"
#include "ui_manager.h"
#include "wifi_manager.h"
#include "usb_msc.h"

static unsigned long lastTouchTime = 0;
static const unsigned long TOUCH_DEBOUNCE_MS = 300;

static int touchStartX = -1;
static int touchStartY = -1;
static unsigned long touchStartTime = 0;
static bool isTrackingSwipe = false;

static const int SWIPE_THRESHOLD = 150;
static const unsigned long DOUBLE_TAP_INTERVAL = 400;
static unsigned long lastTapTime = 0;

static AppState stateBeforeLock = AppState::MAIN_MENU;

void initSDCard() {
    SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
    
    const uint32_t freqs[] = {25000000u, 8000000u, 4000000u};
    bool sd_ok = false;
    
    for (size_t fi = 0; fi < sizeof(freqs) / sizeof(freqs[0]); ++fi) {
        Serial.printf("[MAIN] 尝试 SPI 频率: %u Hz\n", freqs[fi]);
        if (SD.begin(SD_SPI_CS_PIN, SPI, freqs[fi])) {
            sd_ok = true;
            Serial.println("[MAIN] SD卡初始化成功");
            break;
        }
    }
    
    if (!sd_ok) {
        Serial.println("[MAIN] SD卡初始化失败");
        M5.Display.println("SD卡初始化失败!");
        return;
    }
    
    uint8_t cardType = SD.cardType();
    if (cardType == CARD_NONE) {
        Serial.println("[MAIN] 未检测到SD卡");
        M5.Display.println("未检测到SD卡!");
        return;
    }
    
    Serial.printf("[MAIN] SD卡类型: ");
    switch (cardType) {
        case CARD_MMC: Serial.println("MMC"); break;
        case CARD_SD: Serial.println("SD"); break;
        case CARD_SDHC: Serial.println("SDHC"); break;
        default: Serial.println("未知"); break;
    }
    Serial.printf("[MAIN] SD卡大小: %llu MB\n", SD.cardSize() / (1024 * 1024));
}

void initSPIFFS() {
    if (!SPIFFS.begin(true)) {
        Serial.println("[MAIN] SPIFFS初始化失败");
    } else {
        Serial.println("[MAIN] SPIFFS初始化成功");
        Serial.printf("[MAIN] SPIFFS大小: %llu bytes\n", SPIFFS.totalBytes());
    }
}

int loadDefaultQuestions() {
    if (g_questionManager.loadFromSD("/questions.txt")) {
        Serial.println("[MAIN] 从SD卡加载题目成功");
        return 1; // SD卡
    }
    
    if (g_questionManager.loadFromSPIFFS("/questions.txt")) {
        Serial.println("[MAIN] 从SPIFFS加载题目成功");
        return 2; // SPIFFS
    }
    
    Serial.println("[MAIN] 未找到题目文件");
    return 0; // 失败
}

void handleMainMenuTouch(TouchArea area) {
    switch (area) {
        case TouchArea::OPTION_A:
            if (g_questionManager.getQuestionCount() > 0) {
                g_questionManager.exitFavoriteMode();
                g_uiManager.setState(AppState::QUESTION_DISPLAY);
                g_uiManager.setShowResult(false);
                Question* q = g_questionManager.getCurrentQuestion();
                if (q) {
                    g_uiManager.displayQuestion(q, 
                        g_questionManager.getCurrentIndex(), 
                        g_questionManager.getQuestionCount(),
                        g_questionManager.isFavorited(g_questionManager.getCurrentIndex()));
                }
            }
            break;
            
        case TouchArea::FAVORITE_BUTTON:
            g_uiManager.displayFavoriteList();
            break;
            
        case TouchArea::OPTION_B:
            g_uiManager.setState(AppState::FILE_SELECT);
            g_uiManager.displayFileSelect();
            break;
            
        case TouchArea::OPTION_C:
            g_questionManager.resetProgress();
            g_uiManager.displayMainMenu();
            break;
            
        case TouchArea::OPTION_D:
            if (g_wifi_manager && g_wifi_manager->isRunning()) {
                g_wifi_manager->stop();
                Serial.println("[MAIN] WiFi热点已停止");
            } else {
                wifi_manager_init();
                if (g_wifi_manager && g_wifi_manager->start()) {
                    Serial.println("[MAIN] WiFi热点启动成功");
                } else {
                    Serial.println("[MAIN] WiFi热点启动失败");
                }
            }
            g_uiManager.displayMainMenu();
            break;
            
        case TouchArea::OPTION_E:
            Serial.println("[MAIN] 启动USB MSC模式...");
            if (usb_msc_start()) {
                Serial.println("[MAIN] USB MSC已启动，设备将作为U盘运行");
            } else {
                Serial.println("[MAIN] USB MSC启动失败");
            }
            break;
            
        default:
            break;
    }
}

void handleQuestionTouch(TouchArea area) {
    Question* q = g_questionManager.getCurrentQuestion();
    if (!q) return;
    
    switch (area) {
        case TouchArea::OPTION_A:
        case TouchArea::OPTION_B:
        case TouchArea::OPTION_C:
        case TouchArea::OPTION_D:
            {
                int optIndex = (int)area - (int)TouchArea::OPTION_A;
                if (optIndex < q->optionCount) {
                    if (!q->answered) {
                        g_questionManager.answerQuestion(optIndex);
                        g_uiManager.displayResult(q);
                        g_uiManager.setShowResult(true);
                    }
                }
            }
            break;
            
        case TouchArea::FAVORITE_BUTTON:
            g_questionManager.toggleFavorite(g_questionManager.getCurrentIndex());
            g_uiManager.displayQuestion(q,
                g_questionManager.getCurrentIndex(),
                g_questionManager.getQuestionCount(),
                g_questionManager.isFavorited(g_questionManager.getCurrentIndex()));
            if (g_uiManager.isShowingResult()) {
                g_uiManager.displayResult(q);
            }
            break;
            
        case TouchArea::PREV_BUTTON:
            {
                bool moved = g_questionManager.isInFavoriteMode() 
                    ? g_questionManager.prevFavorite() 
                    : g_questionManager.prevQuestion();
                if (moved) {
                    g_uiManager.setShowResult(false);
                    q = g_questionManager.getCurrentQuestion();
                    if (q) {
                        g_uiManager.displayQuestion(q,
                            g_questionManager.getCurrentIndex(),
                            g_questionManager.getQuestionCount(),
                            g_questionManager.isFavorited(g_questionManager.getCurrentIndex()));
                    }
                }
            }
            break;
            
        case TouchArea::NEXT_BUTTON:
            {
                bool moved = g_questionManager.isInFavoriteMode() 
                    ? g_questionManager.nextFavorite() 
                    : g_questionManager.nextQuestion();
                if (moved) {
                    g_uiManager.setShowResult(false);
                    q = g_questionManager.getCurrentQuestion();
                    if (q) {
                        g_uiManager.displayQuestion(q,
                            g_questionManager.getCurrentIndex(),
                            g_questionManager.getQuestionCount(),
                            g_questionManager.isFavorited(g_questionManager.getCurrentIndex()));
                    }
                }
            }
            break;
            
        case TouchArea::MENU_BUTTON:
            g_uiManager.setState(AppState::MAIN_MENU);
            g_uiManager.displayMainMenu();
            break;
            
        default:
            break;
    }
}

void handleTouch() {
    if (!M5.Touch.isEnabled()) return;
    
    unsigned long now = millis();
    auto touch = M5.Touch.getDetail();
    
    if (g_uiManager.getCurrentState() == AppState::LOCK_SCREEN) {
        if (touch.isPressed() && touch.wasPressed()) {
            if (now - lastTapTime < DOUBLE_TAP_INTERVAL) {
                Serial.println("[TOUCH] 双击解锁");
                g_uiManager.setState(stateBeforeLock);
                if (stateBeforeLock == AppState::MAIN_MENU) {
                    g_uiManager.displayMainMenu();
                } else if (stateBeforeLock == AppState::QUESTION_DISPLAY) {
                    Question* q = g_questionManager.getCurrentQuestion();
                    if (q) {
                        g_uiManager.displayQuestion(q,
                            g_questionManager.getCurrentIndex(),
                            g_questionManager.getQuestionCount(),
                            g_questionManager.isFavorited(g_questionManager.getCurrentIndex()));
                        if (g_uiManager.isShowingResult()) {
                            g_uiManager.displayResult(q);
                        }
                    }
                } else if (stateBeforeLock == AppState::FAVORITE_LIST) {
                    g_uiManager.displayFavoriteList();
                } else {
                    g_uiManager.displayMainMenu();
                }
                lastTapTime = 0;
                return;
            }
            lastTapTime = now;
        }
        return;
    }
    
    if (touch.isPressed() && touch.wasPressed()) {
        if (!isTrackingSwipe) {
            touchStartX = touch.x;
            touchStartY = touch.y;
            touchStartTime = now;
            isTrackingSwipe = true;
        }
    }
    
    if (touch.wasReleased() && isTrackingSwipe) {
        int endX = touch.x;
        int endY = touch.y;
        int deltaX = endX - touchStartX;
        int deltaY = endY - touchStartY;
        
        if (deltaY > SWIPE_THRESHOLD && abs(deltaY) > abs(deltaX) && touchStartY < 100) {
            Serial.println("[TOUCH] 检测到下滑手势，进入锁屏");
            stateBeforeLock = g_uiManager.getCurrentState();
            g_uiManager.displayLockScreen();
            isTrackingSwipe = false;
            touchStartX = -1;
            touchStartY = -1;
            return;
        }
        
        isTrackingSwipe = false;
        touchStartX = -1;
        touchStartY = -1;
    }
    
    if (now - lastTouchTime < TOUCH_DEBOUNCE_MS) return;
    
    if (touch.isPressed() && touch.wasPressed()) {
        lastTouchTime = now;
        
        int x = touch.x;
        int y = touch.y;
        
        Serial.printf("[TOUCH] x=%d, y=%d\n", x, y);
        
        TouchArea area = g_uiManager.getTouchArea(x, y);
        
        switch (g_uiManager.getCurrentState()) {
            case AppState::MAIN_MENU:
                handleMainMenuTouch(area);
                break;
                
            case AppState::QUESTION_DISPLAY:
                handleQuestionTouch(area);
                break;
                
            case AppState::FILE_SELECT:
                g_uiManager.setState(AppState::MAIN_MENU);
                g_uiManager.displayMainMenu();
                break;
                
            case AppState::FAVORITE_LIST:
                if (area == TouchArea::MENU_BUTTON) {
                    g_uiManager.setState(AppState::MAIN_MENU);
                    g_uiManager.displayMainMenu();
                } else if (area == TouchArea::FAVORITE_ITEM) {
                    int favoriteCount = g_questionManager.getFavoriteCount();
                    int itemY = MARGIN_TOP + 50;
                    int itemHeight = 80;
                    
                    for (int i = 0; i < favoriteCount && i < 8; i++) {
                        if (y >= itemY && y <= itemY + itemHeight - 5) {
                            int qIdx = g_questionManager.getFavoriteIndex(i);
                            if (qIdx >= 0) {
                                g_questionManager.goToQuestion(qIdx);
                                g_questionManager.enterFavoriteMode();
                                Question* q = g_questionManager.getCurrentQuestion();
                                if (q) {
                                    g_uiManager.setState(AppState::QUESTION_DISPLAY);
                                    g_uiManager.setShowResult(q->answered);
                                    g_uiManager.displayQuestion(q,
                                        qIdx,
                                        g_questionManager.getQuestionCount(),
                                        true);
                                    if (q->answered) {
                                        g_uiManager.displayResult(q);
                                    }
                                }
                            }
                            break;
                        }
                        itemY += itemHeight;
                    }
                }
                break;
                
            default:
                break;
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    
    Serial.println("========================================");
    Serial.println("[SETUP] PaperS3 选择题练习系统启动");
    Serial.println("========================================");
    
    auto cfg = M5.config();
    cfg.clear_display = true;
    M5.begin(cfg);
    
    M5.Display.setRotation(1);
    M5.Display.setFont(&fonts::efontCN_24);
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_BLACK, TFT_WHITE);
    
    M5.Display.setCursor(20, 30);
    M5.Display.println("PaperS3 选择题系统启动中...");
    
    delay(100);
    
    Serial.printf("[SETUP] PSRAM: %u bytes, Free: %u bytes\n", 
                  ESP.getPsramSize(), ESP.getFreePsram());
    
    M5.Display.setCursor(20, 60);
    M5.Display.println("初始化SPIFFS...");
    initSPIFFS();
    M5.Display.println("SPIFFS OK");
    
    M5.Display.setCursor(20, 90);
    M5.Display.println("初始化SD卡...");
    initSDCard();
    M5.Display.println("SD卡 OK");
    
    g_uiManager.init();
    
    M5.Display.setCursor(20, 120);
    M5.Display.println("加载题目...");
    
    int loadResult = loadDefaultQuestions();
    
    M5.Display.setCursor(20, 150);
    int qCount = g_questionManager.getQuestionCount();
    if (loadResult == 1) {
        M5.Display.printf("从SD卡加载 %d 道题目", qCount);
    } else if (loadResult == 2) {
        M5.Display.printf("从SPIFFS加载 %d 道题目", qCount);
    } else {
        M5.Display.println("题目加载失败!");
    }
    
    delay(1500);
    
    g_uiManager.displayMainMenu();
    
    Serial.println("[SETUP] 初始化完成");
}

void loop() {
    M5.update();
    
    handleTouch();
    
    if (g_wifi_manager && g_wifi_manager->isRunning()) {
        g_wifi_manager->handleClient();
    }
    
    delay(10);
}
