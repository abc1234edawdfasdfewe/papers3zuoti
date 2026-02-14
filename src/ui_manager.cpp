#include "ui_manager.h"
#include <SD.h>
#include <SPIFFS.h>
#include "wifi_manager.h"
#include "usb_msc.h"

UIManager g_uiManager;

UIManager::UIManager() 
    : canvas(nullptr), currentState(AppState::MAIN_MENU), 
      selectedOption(-1), showResult(false), optionHeight(OPTION_HEIGHT) {
}

UIManager::~UIManager() {
    if (canvas) {
        delete canvas;
        canvas = nullptr;
    }
}

void UIManager::init() {
    canvas = new M5Canvas(&M5.Display);
    canvas->createSprite(PAPER_S3_WIDTH, PAPER_S3_HEIGHT);
    canvas->setColorDepth(4);
    
    optionY[0] = OPTION_AREA_TOP;
    optionY[1] = OPTION_AREA_TOP + OPTION_HEIGHT + OPTION_MARGIN;
    optionY[2] = optionY[1] + OPTION_HEIGHT + OPTION_MARGIN;
    optionY[3] = optionY[2] + OPTION_HEIGHT + OPTION_MARGIN;
    
    buttonY = PAPER_S3_HEIGHT - BUTTON_HEIGHT - BUTTON_MARGIN;
    
    favoriteButtonSize = 50;
    favoriteButtonX = PAPER_S3_WIDTH - MARGIN_RIGHT - favoriteButtonSize;
    favoriteButtonY = MARGIN_TOP;
    
    M5.Display.setEpdMode(epd_mode_t::epd_text);
    M5.Display.setRotation(2);
}

void UIManager::drawBackground() {
    if (!canvas) return;
    canvas->fillSprite(COLOR_WHITE);
}

void UIManager::wrapText(const char* text, int maxWidth, int textSize, int& lines) {
    lines = 1;
    int charWidth = textSize / 2;
    int currentWidth = 0;
    int len = strlen(text);
    
    for (int i = 0; i < len; i++) {
        if (text[i] == '\n') {
            lines++;
            currentWidth = 0;
            continue;
        }
        
        unsigned char c = text[i];
        int charLen = 1;
        if ((c & 0x80) != 0) {
            if ((c & 0xE0) == 0xC0) charLen = 2;
            else if ((c & 0xF0) == 0xE0) charLen = 3;
            else if ((c & 0xF8) == 0xF0) charLen = 4;
            currentWidth += charWidth;
            i += charLen - 1;
        } else {
            currentWidth += charWidth / 2;
        }
        
        if (currentWidth > maxWidth) {
            lines++;
            currentWidth = 0;
        }
    }
}

void UIManager::drawQuestion(const Question* q, int questionNum, int totalQuestions, bool favorited) {
    if (!canvas || !q) return;
    
    canvas->setTextColor(COLOR_BLACK);
    canvas->setTextSize(1);
    
    String title = "第 " + String(questionNum + 1) + " / " + String(totalQuestions) + " 题";
    canvas->setFont(&fonts::efontCN_24);
    canvas->setCursor(MARGIN_LEFT, MARGIN_TOP);
    canvas->print(title);
    canvas->setCursor(MARGIN_LEFT + 1, MARGIN_TOP);
    canvas->print(title);
    
    drawFavoriteButton(favorited);
    
    drawProgressBar(questionNum + 1, totalQuestions);
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setCursor(MARGIN_LEFT, MARGIN_TOP + 40);
    
    int maxWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT;
    String questionText = q->question;
    int textX = MARGIN_LEFT;
    int textY = MARGIN_TOP + 40;
    int lineHeight = 30;
    
    canvas->setTextWrap(true, true);
    canvas->setCursor(textX, textY);
    canvas->print(questionText);
    canvas->setCursor(textX + 1, textY);
    canvas->print(questionText);
}

void UIManager::drawFavoriteButton(bool favorited) {
    if (!canvas) return;
    
    uint16_t borderColor = favorited ? 0xFC00 : COLOR_GRAY;
    
    canvas->drawCircle(favoriteButtonX + favoriteButtonSize/2, 
                       favoriteButtonY + favoriteButtonSize/2, 
                       favoriteButtonSize/2 - 2, borderColor);
    
    canvas->setFont(&fonts::efontCN_16);
    canvas->setTextColor(COLOR_BLACK);
    int textX = favoriteButtonX + favoriteButtonSize/2 - 10;
    int textY = favoriteButtonY + favoriteButtonSize/2 - 8;
    canvas->setCursor(textX, textY);
    canvas->print(favorited ? "★" : "☆");
    canvas->setCursor(textX + 1, textY);
    canvas->print(favorited ? "★" : "☆");
}

void UIManager::drawOptions(const Question* q) {
    if (!canvas || !q) return;
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextSize(1);
    
    const char* letters = "ABCD";
    
    for (int i = 0; i < q->optionCount && i < MAX_OPTIONS; i++) {
        int y = optionY[i];
        
        uint16_t textColor = COLOR_BLACK;
        uint16_t borderColor = COLOR_GRAY;
        
        if (showResult) {
            if (i == q->correctIndex) {
                borderColor = COLOR_CORRECT;
            } else if (i == q->userAnswer && i != q->correctIndex) {
                borderColor = COLOR_WRONG;
            }
        } else if (selectedOption == i) {
            borderColor = COLOR_BLACK;
        }
        
        canvas->drawRoundRect(MARGIN_LEFT, y, 
                              PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT, 
                              optionHeight, 10, borderColor);
        
        canvas->setTextColor(textColor);
        String optText = String(letters[i]) + ". " + String(q->options[i].text);
        int textX = MARGIN_LEFT + 15;
        int textY = y + 15;
        canvas->setCursor(textX, textY);
        canvas->print(optText);
        canvas->setCursor(textX + 1, textY);
        canvas->print(optText);
    }
}

void UIManager::drawButtons() {
    if (!canvas) return;
    
    int btnWidth = (PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - BUTTON_MARGIN * 2) / 3;
    int btnY = buttonY;
    
    canvas->setFont(&fonts::efontCN_16);
    
    canvas->drawRoundRect(MARGIN_LEFT, btnY, btnWidth, BUTTON_HEIGHT, 8, COLOR_GRAY);
    canvas->setTextColor(COLOR_BLACK);
    int textX = MARGIN_LEFT + btnWidth/2 - 30;
    int textY = btnY + BUTTON_HEIGHT/2 - 10;
    canvas->setCursor(textX, textY);
    canvas->print("上一题");
    canvas->setCursor(textX + 1, textY);
    canvas->print("上一题");
    
    canvas->drawRoundRect(MARGIN_LEFT + btnWidth + BUTTON_MARGIN, btnY, btnWidth, BUTTON_HEIGHT, 8, COLOR_GRAY);
    textX = MARGIN_LEFT + btnWidth + BUTTON_MARGIN + btnWidth/2 - 30;
    canvas->setCursor(textX, textY);
    canvas->print("下一题");
    canvas->setCursor(textX + 1, textY);
    canvas->print("下一题");
    
    canvas->drawRoundRect(MARGIN_LEFT + (btnWidth + BUTTON_MARGIN) * 2, btnY, btnWidth, BUTTON_HEIGHT, 8, COLOR_GRAY);
    textX = MARGIN_LEFT + (btnWidth + BUTTON_MARGIN) * 2 + btnWidth/2 - 30;
    canvas->setCursor(textX, textY);
    canvas->print("主菜单");
    canvas->setCursor(textX + 1, textY);
    canvas->print("主菜单");
}

void UIManager::drawProgressBar(int current, int total) {
    if (!canvas) return;
    
    int barWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT;
    int barHeight = 8;
    int barY = MARGIN_TOP + 25;
    
    canvas->fillRect(MARGIN_LEFT, barY, barWidth, barHeight, COLOR_LIGHT_GRAY);
    
    float progress = (float)current / total;
    int filledWidth = (int)(barWidth * progress);
    canvas->fillRect(MARGIN_LEFT, barY, filledWidth, barHeight, COLOR_GRAY);
    
    canvas->drawRect(MARGIN_LEFT, barY, barWidth, barHeight, COLOR_GRAY);
}

void UIManager::displayQuestion(const Question* q, int questionNum, int totalQuestions, bool favorited) {
    if (!canvas) return;
    
    currentState = AppState::QUESTION_DISPLAY;
    drawBackground();
    drawQuestion(q, questionNum, totalQuestions, favorited);
    drawOptions(q);
    drawButtons();
    
    refresh();
}

void UIManager::displayResult(const Question* q) {
    if (!canvas || !q) return;
    
    showResult = true;
    drawOptions(q);
    
    String resultText;
    uint16_t resultColor;
    
    if (q->userAnswer == q->correctIndex) {
        resultText = "回答正确！";
        resultColor = COLOR_CORRECT;
    } else {
        char correctLetter = 'A' + q->correctIndex;
        resultText = "回答错误，正确答案是 ";
        resultText += correctLetter;
        resultColor = COLOR_WRONG;
    }
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(resultColor);
    int textX = MARGIN_LEFT;
    int textY = buttonY - 40;
    canvas->setCursor(textX, textY);
    canvas->print(resultText);
    canvas->setCursor(textX + 1, textY);
    canvas->print(resultText);
    
    refresh();
}

void UIManager::displayMainMenu() {
    if (!canvas) return;
    
    currentState = AppState::MAIN_MENU;
    drawBackground();
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    int titleX = PAPER_S3_WIDTH/2 - 80;
    int titleY = MARGIN_TOP + 30;
    canvas->setCursor(titleX, titleY);
    canvas->print("选择题练习");
    canvas->setCursor(titleX + 1, titleY);
    canvas->print("选择题练习");
    
    canvas->setFont(&fonts::efontCN_24);
    
    int btnWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - 100;
    int btnHeight = 45;
    int btnY = MARGIN_TOP + 80;
    int textX, textY;
    
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, COLOR_BLACK);
    canvas->setTextColor(COLOR_BLACK);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 40;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("开始练习");
    canvas->setCursor(textX + 1, textY);
    canvas->print("开始练习");
    
    btnY += btnHeight + 10;
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, 0xFC00);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 40;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->printf("收藏夹 (%d)", g_questionManager.getFavoriteCount());
    canvas->setCursor(textX + 1, textY);
    canvas->printf("收藏夹 (%d)", g_questionManager.getFavoriteCount());
    
    btnY += btnHeight + 10;
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, COLOR_GRAY);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 40;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("选择文件");
    canvas->setCursor(textX + 1, textY);
    canvas->print("选择文件");
    
    btnY += btnHeight + 10;
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, COLOR_GRAY);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 40;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("重置进度");
    canvas->setCursor(textX + 1, textY);
    canvas->print("重置进度");
    
    btnY += btnHeight + 10;
    extern WiFiManager* g_wifi_manager;
    bool wifiRunning = (g_wifi_manager && g_wifi_manager->isRunning());
    uint16_t wifiBorderColor = wifiRunning ? COLOR_CORRECT : COLOR_GRAY;
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, wifiBorderColor);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 50;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print(wifiRunning ? "关闭WiFi" : "开启WiFi");
    canvas->setCursor(textX + 1, textY);
    canvas->print(wifiRunning ? "关闭WiFi" : "开启WiFi");
    
    btnY += btnHeight + 10;
    bool usbActive = usb_msc_is_active();
    uint16_t usbBorderColor = usbActive ? COLOR_CORRECT : COLOR_GRAY;
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, usbBorderColor);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 50;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("USB连接");
    canvas->setCursor(textX + 1, textY);
    canvas->print("USB连接");
    
    int total = g_questionManager.getQuestionCount();
    int answered = g_questionManager.getAnsweredCount();
    
    canvas->setFont(&fonts::efontCN_16);
    textY = btnY + btnHeight + 20;
    canvas->setCursor(MARGIN_LEFT, textY);
    canvas->printf("题目总数: %d", total);
    canvas->setCursor(MARGIN_LEFT + 1, textY);
    canvas->printf("题目总数: %d", total);
    
    textY += 22;
    canvas->setCursor(MARGIN_LEFT, textY);
    canvas->printf("已完成: %d / %d", answered, total);
    canvas->setCursor(MARGIN_LEFT + 1, textY);
    canvas->printf("已完成: %d / %d", answered, total);
    
    textY += 22;
    canvas->setCursor(MARGIN_LEFT, textY);
    canvas->printf("正确率: %.1f%%", g_questionManager.getAccuracy());
    canvas->setCursor(MARGIN_LEFT + 1, textY);
    canvas->printf("正确率: %.1f%%", g_questionManager.getAccuracy());
    
    if (wifiRunning) {
        textY += 22;
        canvas->setCursor(MARGIN_LEFT, textY);
        canvas->printf("WiFi IP: %s", g_wifi_manager->getIPAddress().c_str());
        canvas->setCursor(MARGIN_LEFT + 1, textY);
        canvas->printf("WiFi IP: %s", g_wifi_manager->getIPAddress().c_str());
    }
    
    refresh();
}

void UIManager::displayProgress(int correct, int answered, int total) {
    if (!canvas) return;
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    int textX = MARGIN_LEFT;
    int textY = buttonY - 30;
    canvas->setCursor(textX, textY);
    canvas->printf("正确: %d / %d", correct, answered);
    canvas->setCursor(textX + 1, textY);
    canvas->printf("正确: %d / %d", correct, answered);
}

void UIManager::displayFileSelect() {
    if (!canvas) return;
    
    currentState = AppState::FILE_SELECT;
    drawBackground();
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    int textX = MARGIN_LEFT;
    int textY = MARGIN_TOP + 30;
    canvas->setCursor(textX, textY);
    canvas->print("选择题目文件");
    canvas->setCursor(textX + 1, textY);
    canvas->print("选择题目文件");
    
    canvas->setFont(&fonts::efontCN_16);
    textY = MARGIN_TOP + 80;
    canvas->setCursor(textX, textY);
    canvas->print("将questions.txt放入SD卡根目录");
    canvas->setCursor(textX + 1, textY);
    canvas->print("将questions.txt放入SD卡根目录");
    
    textY = MARGIN_TOP + 110;
    canvas->setCursor(textX, textY);
    canvas->print("或SPIFFS文件系统");
    canvas->setCursor(textX + 1, textY);
    canvas->print("或SPIFFS文件系统");
    
    textY = MARGIN_TOP + 160;
    canvas->setCursor(textX, textY);
    canvas->print("文件格式:");
    canvas->setCursor(textX + 1, textY);
    canvas->print("文件格式:");
    
    textY = MARGIN_TOP + 190;
    canvas->setCursor(textX, textY);
    canvas->print("Q:题目内容");
    canvas->setCursor(textX + 1, textY);
    canvas->print("Q:题目内容");
    
    textY = MARGIN_TOP + 220;
    canvas->setCursor(textX, textY);
    canvas->print("A.选项A");
    canvas->setCursor(textX + 1, textY);
    canvas->print("A.选项A");
    
    textY = MARGIN_TOP + 250;
    canvas->setCursor(textX, textY);
    canvas->print("B.选项B");
    canvas->setCursor(textX + 1, textY);
    canvas->print("B.选项B");
    
    textY = MARGIN_TOP + 280;
    canvas->setCursor(textX, textY);
    canvas->print("...");
    canvas->setCursor(textX + 1, textY);
    canvas->print("...");
    
    textY = MARGIN_TOP + 310;
    canvas->setCursor(textX, textY);
    canvas->print("ANSWER:B");
    canvas->setCursor(textX + 1, textY);
    canvas->print("ANSWER:B");
    
    int btnWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - 100;
    int btnHeight = 60;
    int btnY = PAPER_S3_HEIGHT - btnHeight - 50;
    
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, COLOR_GRAY);
    canvas->setFont(&fonts::efontCN_24);
    textX = MARGIN_LEFT + 50 + btnWidth/2 - 30;
    textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("返回");
    canvas->setCursor(textX + 1, textY);
    canvas->print("返回");
    
    refresh();
}

void UIManager::displayFavoriteList() {
    if (!canvas) return;
    
    currentState = AppState::FAVORITE_LIST;
    drawBackground();
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    canvas->setCursor(MARGIN_LEFT, MARGIN_TOP);
    canvas->printf("收藏夹 (%d)", g_questionManager.getFavoriteCount());
    canvas->setCursor(MARGIN_LEFT + 1, MARGIN_TOP);
    canvas->printf("收藏夹 (%d)", g_questionManager.getFavoriteCount());
    
    int favoriteCount = g_questionManager.getFavoriteCount();
    
    if (favoriteCount == 0) {
        canvas->setFont(&fonts::efontCN_24);
        canvas->setCursor(MARGIN_LEFT, MARGIN_TOP + 100);
        canvas->print("暂无收藏题目");
        canvas->setCursor(MARGIN_LEFT + 1, MARGIN_TOP + 100);
        canvas->print("暂无收藏题目");
        canvas->setCursor(MARGIN_LEFT, MARGIN_TOP + 140);
        canvas->print("在做题时点击☆收藏题目");
        canvas->setCursor(MARGIN_LEFT + 1, MARGIN_TOP + 140);
        canvas->print("在做题时点击☆收藏题目");
    } else {
        canvas->setFont(&fonts::efontCN_16);
        int itemY = MARGIN_TOP + 50;
        int itemHeight = 80;
        int maxDisplay = 8;
        
        for (int i = 0; i < favoriteCount && i < maxDisplay; i++) {
            int qIdx = g_questionManager.getFavoriteIndex(i);
            Question* q = g_questionManager.getQuestion(qIdx);
            if (q) {
                uint16_t borderColor = COLOR_GRAY;
                
                canvas->drawRoundRect(MARGIN_LEFT, itemY, 
                                      PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT, 
                                      itemHeight - 5, 8, borderColor);
                
                canvas->setTextColor(COLOR_BLACK);
                int textX = MARGIN_LEFT + 10;
                int textY = itemY + 8;
                canvas->setCursor(textX, textY);
                
                String preview = String(i + 1) + ". " + String(q->question);
                if (preview.length() > 25) {
                    preview = preview.substring(0, 25) + "...";
                }
                canvas->print(preview);
                canvas->setCursor(textX + 1, textY);
                canvas->print(preview);
                
                canvas->setFont(&fonts::efontCN_16);
                textY = itemY + 35;
                canvas->setCursor(textX, textY);
                canvas->setTextColor(COLOR_GRAY);
                canvas->printf("第%d题", qIdx + 1);
                canvas->setCursor(textX + 1, textY);
                canvas->printf("第%d题", qIdx + 1);
                if (q->answered) {
                    canvas->setCursor(MARGIN_LEFT + 80, itemY + 35);
                    canvas->setTextColor(q->userAnswer == q->correctIndex ? COLOR_CORRECT : COLOR_WRONG);
                    canvas->print(q->userAnswer == q->correctIndex ? "正确" : "错误");
                    canvas->setCursor(MARGIN_LEFT + 81, itemY + 35);
                    canvas->print(q->userAnswer == q->correctIndex ? "正确" : "错误");
                }
                canvas->setFont(&fonts::efontCN_16);
                
                itemY += itemHeight;
            }
        }
        
        if (favoriteCount > maxDisplay) {
            canvas->setTextColor(COLOR_GRAY);
            canvas->setCursor(MARGIN_LEFT, itemY + 10);
            canvas->printf("还有 %d 道题目...", favoriteCount - maxDisplay);
            canvas->setCursor(MARGIN_LEFT + 1, itemY + 10);
            canvas->printf("还有 %d 道题目...", favoriteCount - maxDisplay);
        }
    }
    
    int btnWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - 100;
    int btnHeight = 60;
    int btnY = PAPER_S3_HEIGHT - btnHeight - 30;
    
    canvas->drawRoundRect(MARGIN_LEFT + 50, btnY, btnWidth, btnHeight, 10, COLOR_GRAY);
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    int textX = MARGIN_LEFT + 50 + btnWidth/2 - 30;
    int textY = btnY + btnHeight/2 - 12;
    canvas->setCursor(textX, textY);
    canvas->print("返回");
    canvas->setCursor(textX + 1, textY);
    canvas->print("返回");
    
    refresh();
}

void UIManager::highlightOption(int optionIndex, bool isCorrect) {
    selectedOption = optionIndex;
}

void UIManager::clearSelection() {
    selectedOption = -1;
}

TouchArea UIManager::getTouchArea(int x, int y) {
    if (currentState == AppState::MAIN_MENU) {
        int btnWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - 100;
        int btnHeight = 45;
        int btnX = MARGIN_LEFT + 50;
        
        int btnY = MARGIN_TOP + 80;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::OPTION_A;
        }
        
        btnY += btnHeight + 10;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::FAVORITE_BUTTON;
        }
        
        btnY += btnHeight + 10;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::OPTION_B;
        }
        
        btnY += btnHeight + 10;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::OPTION_C;
        }
        
        btnY += btnHeight + 10;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::OPTION_D;
        }
        
        btnY += btnHeight + 10;
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::OPTION_E;
        }
        
        return TouchArea::NONE;
    }
    
    if (currentState == AppState::QUESTION_DISPLAY) {
        if (x >= favoriteButtonX && x <= favoriteButtonX + favoriteButtonSize &&
            y >= favoriteButtonY && y <= favoriteButtonY + favoriteButtonSize) {
            return TouchArea::FAVORITE_BUTTON;
        }
        
        for (int i = 0; i < MAX_OPTIONS; i++) {
            if (y >= optionY[i] && y <= optionY[i] + optionHeight) {
                return static_cast<TouchArea>(static_cast<int>(TouchArea::OPTION_A) + i);
            }
        }
        
        int btnWidth = (PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - BUTTON_MARGIN * 2) / 3;
        
        if (y >= buttonY && y <= buttonY + BUTTON_HEIGHT) {
            if (x >= MARGIN_LEFT && x <= MARGIN_LEFT + btnWidth) {
                return TouchArea::PREV_BUTTON;
            }
            if (x >= MARGIN_LEFT + btnWidth + BUTTON_MARGIN && 
                x <= MARGIN_LEFT + btnWidth * 2 + BUTTON_MARGIN) {
                return TouchArea::NEXT_BUTTON;
            }
            if (x >= MARGIN_LEFT + (btnWidth + BUTTON_MARGIN) * 2 && 
                x <= MARGIN_LEFT + (btnWidth + BUTTON_MARGIN) * 2 + btnWidth) {
                return TouchArea::MENU_BUTTON;
            }
        }
    }
    
    if (currentState == AppState::FAVORITE_LIST) {
        int btnWidth = PAPER_S3_WIDTH - MARGIN_LEFT - MARGIN_RIGHT - 100;
        int btnHeight = 60;
        int btnX = MARGIN_LEFT + 50;
        int btnY = PAPER_S3_HEIGHT - btnHeight - 30;
        
        if (x >= btnX && x <= btnX + btnWidth && y >= btnY && y <= btnY + btnHeight) {
            return TouchArea::MENU_BUTTON;
        }
        
        int favoriteCount = g_questionManager.getFavoriteCount();
        int itemY = MARGIN_TOP + 50;
        int itemHeight = 80;
        
        for (int i = 0; i < favoriteCount && i < 8; i++) {
            if (y >= itemY && y <= itemY + itemHeight - 5) {
                return TouchArea::FAVORITE_ITEM;
            }
            itemY += itemHeight;
        }
    }
    
    return TouchArea::NONE;
}

void UIManager::refresh() {
    if (canvas) {
        M5.Display.setEpdMode(epd_mode_t::epd_quality);
        canvas->pushSprite(0, 0);
    }
}

void UIManager::fastRefresh() {
    if (canvas) {
        M5.Display.setEpdMode(epd_mode_t::epd_fast);
        canvas->pushSprite(0, 0);
    }
}

void UIManager::displayLockScreen() {
    if (!canvas) return;
    
    currentState = AppState::LOCK_SCREEN;
    drawBackground();
    
    canvas->setFont(&fonts::efontCN_24);
    canvas->setTextColor(COLOR_BLACK);
    
    int centerX = PAPER_S3_WIDTH / 2;
    int centerY = PAPER_S3_HEIGHT / 2;
    
    canvas->setCursor(centerX - 60, centerY - 60);
    canvas->print("已锁屏");
    canvas->setCursor(centerX - 59, centerY - 60);
    canvas->print("已锁屏");
    
    canvas->setFont(&fonts::efontCN_16);
    canvas->setCursor(centerX - 80, centerY);
    canvas->print("双击屏幕解锁");
    canvas->setCursor(centerX - 79, centerY);
    canvas->print("双击屏幕解锁");
    
    int total = g_questionManager.getQuestionCount();
    int answered = g_questionManager.getAnsweredCount();
    int correct = g_questionManager.getCorrectCount();
    
    canvas->setCursor(centerX - 60, centerY + 50);
    canvas->printf("题目: %d | 完成: %d", total, answered);
    canvas->setCursor(centerX - 59, centerY + 50);
    canvas->printf("题目: %d | 完成: %d", total, answered);
    
    canvas->setCursor(centerX - 50, centerY + 80);
    canvas->printf("正确率: %.1f%%", g_questionManager.getAccuracy());
    canvas->setCursor(centerX - 49, centerY + 80);
    canvas->printf("正确率: %.1f%%", g_questionManager.getAccuracy());
    
    refresh();
}
