#pragma once

#include <M5Unified.h>
#include "question_manager.h"
#include "papers3.h"

enum class AppState {
    MAIN_MENU,
    QUESTION_DISPLAY,
    RESULT_DISPLAY,
    FILE_SELECT,
    FAVORITE_LIST,
    LOCK_SCREEN
};

enum class TouchArea {
    NONE,
    OPTION_A,
    OPTION_B,
    OPTION_C,
    OPTION_D,
    OPTION_E,
    PREV_BUTTON,
    NEXT_BUTTON,
    MENU_BUTTON,
    RESET_BUTTON,
    FAVORITE_BUTTON,
    FAVORITE_ITEM
};

class UIManager {
private:
    M5Canvas* canvas;
    AppState currentState;
    int selectedOption;
    bool showResult;
    
    int optionY[MAX_OPTIONS];
    int optionHeight;
    int buttonY;
    int favoriteButtonX;
    int favoriteButtonY;
    int favoriteButtonSize;
    
    void drawBackground();
    void drawQuestion(const Question* q, int questionNum, int totalQuestions, bool favorited = false);
    void drawOptions(const Question* q);
    void drawButtons();
    void drawFavoriteButton(bool favorited);
    void drawResult(const Question* q);
    void drawProgressBar(int current, int total);
    void drawMainMenu();
    void drawFileSelect();
    void drawFavoriteList();
    
    void wrapText(const char* text, int maxWidth, int textSize, int& lines);

public:
    UIManager();
    ~UIManager();
    
    void init();
    void displayQuestion(const Question* q, int questionNum, int totalQuestions, bool favorited = false);
    void displayResult(const Question* q);
    void displayMainMenu();
    void displayFileSelect();
    void displayFavoriteList();
    void displayProgress(int correct, int answered, int total);
    void displayLockScreen();
    
    void highlightOption(int optionIndex, bool isCorrect);
    void clearSelection();
    
    TouchArea getTouchArea(int x, int y);
    
    void refresh();
    void fastRefresh();
    
    AppState getCurrentState() const { return currentState; }
    void setState(AppState state) { currentState = state; }
    int getSelectedOption() const { return selectedOption; }
    void setSelectedOption(int opt) { selectedOption = opt; }
    bool isShowingResult() const { return showResult; }
    void setShowResult(bool show) { showResult = show; }
};

extern UIManager g_uiManager;
