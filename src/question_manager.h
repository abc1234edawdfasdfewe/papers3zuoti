#pragma once

#include <Arduino.h>
#include <vector>
#include "papers3.h"

struct QuestionOption {
    char text[MAX_OPTION_LENGTH];
    int index;
};

struct Question {
    char question[MAX_QUESTION_LENGTH];
    QuestionOption options[MAX_OPTIONS];
    int optionCount;
    int correctIndex;
    int userAnswer;
    bool answered;
    bool favorited;
};

class QuestionManager {
private:
    std::vector<Question> questions;
    std::vector<int> favoriteIndices;
    int currentIndex;
    int correctCount;
    int answeredCount;
    bool inFavoriteMode;
    int favoriteListIndex;
    
    bool parseContent(const String& content);

public:
    QuestionManager();
    ~QuestionManager();
    
    bool loadFromFile(const char* filepath);
    bool loadFromSD(const char* filepath);
    bool loadFromSPIFFS(const char* filepath);
    
    int getQuestionCount() const { return questions.size(); }
    int getCurrentIndex() const { return currentIndex; }
    int getCorrectCount() const { return correctCount; }
    int getAnsweredCount() const { return answeredCount; }
    int getFavoriteCount() const { return favoriteIndices.size(); }
    bool isInFavoriteMode() const { return inFavoriteMode; }
    
    Question* getCurrentQuestion();
    Question* getQuestion(int index);
    
    bool nextQuestion();
    bool prevQuestion();
    bool goToQuestion(int index);
    
    bool answerQuestion(int optionIndex);
    void resetProgress();
    
    float getProgressPercent() const;
    float getAccuracy() const;
    
    void toggleFavorite(int questionIndex);
    bool isFavorited(int questionIndex) const;
    void enterFavoriteMode();
    void exitFavoriteMode();
    bool nextFavorite();
    bool prevFavorite();
    int getFavoriteIndex(int listIndex) const;
};

extern QuestionManager g_questionManager;
