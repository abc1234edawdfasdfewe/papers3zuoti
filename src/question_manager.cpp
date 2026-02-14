#include "question_manager.h"
#include <SD.h>
#include <SPIFFS.h>

QuestionManager g_questionManager;

QuestionManager::QuestionManager() 
    : currentIndex(0), correctCount(0), answeredCount(0), 
      inFavoriteMode(false), favoriteListIndex(0) {
}

QuestionManager::~QuestionManager() {
    questions.clear();
}

bool QuestionManager::loadFromFile(const char* filepath) {
    if (strncmp(filepath, "/sd/", 4) == 0) {
        return loadFromSD(filepath + 3);
    } else if (strncmp(filepath, "/spiffs/", 8) == 0) {
        return loadFromSPIFFS(filepath + 7);
    }
    return false;
}

bool QuestionManager::loadFromSD(const char* filepath) {
    Serial.printf("[QM] 尝试从SD加载: %s\n", filepath);
    
    if (!SD.begin()) {
        Serial.println("[QM] SD卡未初始化，尝试重新初始化...");
    }
    
    File file = SD.open(filepath, FILE_READ);
    if (!file) {
        Serial.printf("[QM] 无法打开SD文件: %s\n", filepath);
        Serial.println("[QM] 检查SD卡根目录文件列表:");
        File root = SD.open("/");
        if (root) {
            File entry = root.openNextFile();
            while (entry) {
                Serial.printf("  - %s (%d bytes)\n", entry.name(), entry.size());
                entry = root.openNextFile();
            }
        }
        return false;
    }
    
    size_t fileSize = file.size();
    Serial.printf("[QM] 文件大小: %d bytes\n", fileSize);
    
    questions.clear();
    currentIndex = 0;
    correctCount = 0;
    answeredCount = 0;
    
    String content = file.readString();
    file.close();
    
    Serial.printf("[QM] 读取内容长度: %d\n", content.length());
    if (content.length() > 0) {
        Serial.printf("[QM] 内容预览: %.100s...\n", content.c_str());
    }
    
    return parseContent(content);
}

bool QuestionManager::loadFromSPIFFS(const char* filepath) {
    File file = SPIFFS.open(filepath, FILE_READ);
    if (!file) {
        Serial.printf("[QM] 无法打开SPIFFS文件: %s\n", filepath);
        return false;
    }
    
    questions.clear();
    currentIndex = 0;
    correctCount = 0;
    answeredCount = 0;
    
    String content = file.readString();
    file.close();
    
    return parseContent(content);
}

bool QuestionManager::parseContent(const String& content) {
    int pos = 0;
    int len = content.length();
    
    while (pos < len && questions.size() < MAX_QUESTIONS) {
        while (pos < len && (content[pos] == '\n' || content[pos] == '\r')) {
            pos++;
        }
        
        if (pos >= len) break;
        
        Question q;
        memset(&q, 0, sizeof(Question));
        q.optionCount = 0;
        q.correctIndex = -1;
        q.userAnswer = -1;
        q.answered = false;
        q.favorited = false;
        
        int qStart = pos;
        while (pos < len && content[pos] != '\n' && content[pos] != '\r') {
            pos++;
        }
        String questionLine = content.substring(qStart, pos);
        questionLine.trim();
        
        if (questionLine.startsWith("Q:") || questionLine.startsWith("Q：")) {
            int qLen = questionLine.length() - 2;
            if (qLen > 0) {
                int copyLen = (qLen < MAX_QUESTION_LENGTH - 1) ? qLen : (MAX_QUESTION_LENGTH - 1);
                strncpy(q.question, questionLine.c_str() + 2, copyLen);
            }
        } else {
            strncpy(q.question, questionLine.c_str(), MAX_QUESTION_LENGTH - 1);
        }
        
        while (pos < len && (content[pos] == '\n' || content[pos] == '\r')) {
            pos++;
        }
        
        while (pos < len && q.optionCount < MAX_OPTIONS) {
            int optStart = pos;
            while (pos < len && content[pos] != '\n' && content[pos] != '\r') {
                pos++;
            }
            String optionLine = content.substring(optStart, pos);
            optionLine.trim();
            
            if (optionLine.length() == 0) {
                while (pos < len && (content[pos] == '\n' || content[pos] == '\r')) {
                    pos++;
                }
                break;
            }
            
            if (optionLine.startsWith("A.") || optionLine.startsWith("A.") ||
                optionLine.startsWith("B.") || optionLine.startsWith("B.") ||
                optionLine.startsWith("C.") || optionLine.startsWith("C.") ||
                optionLine.startsWith("D.") || optionLine.startsWith("D.")) {
                
                char letter = optionLine.charAt(0);
                int idx = letter - 'A';
                int startIdx = 2;
                if (optionLine.length() > 1 && optionLine.charAt(1) != '.') {
                    startIdx = 1;
                }
                
                if (idx >= 0 && idx < MAX_OPTIONS) {
                    q.options[idx].index = idx;
                    String optText = optionLine.substring(startIdx);
                    optText.trim();
                    strncpy(q.options[idx].text, optText.c_str(), MAX_OPTION_LENGTH - 1);
                    
                    if (idx >= q.optionCount) {
                        q.optionCount = idx + 1;
                    }
                }
            } else if (optionLine.startsWith("ANSWER:") || optionLine.startsWith("答案:")) {
                int ansStart = optionLine.indexOf(':');
                if (ansStart >= 0) {
                    String ans = optionLine.substring(ansStart + 1);
                    ans.trim();
                    if (ans.length() > 0) {
                        char letter = ans.charAt(0);
                        if (letter >= 'A' && letter <= 'D') {
                            q.correctIndex = letter - 'A';
                        } else if (letter >= 'a' && letter <= 'd') {
                            q.correctIndex = letter - 'a';
                        }
                    }
                }
                while (pos < len && (content[pos] == '\n' || content[pos] == '\r')) {
                    pos++;
                }
                break;
            } else {
                break;
            }
            
            while (pos < len && (content[pos] == '\n' || content[pos] == '\r')) {
                pos++;
            }
        }
        
        if (q.optionCount > 0) {
            questions.push_back(q);
        }
    }
    
    Serial.printf("[QM] 加载了 %d 道题目\n", questions.size());
    return questions.size() > 0;
}

Question* QuestionManager::getCurrentQuestion() {
    if (currentIndex >= 0 && currentIndex < (int)questions.size()) {
        return &questions[currentIndex];
    }
    return nullptr;
}

Question* QuestionManager::getQuestion(int index) {
    if (index >= 0 && index < (int)questions.size()) {
        return &questions[index];
    }
    return nullptr;
}

bool QuestionManager::nextQuestion() {
    if (currentIndex < (int)questions.size() - 1) {
        currentIndex++;
        return true;
    }
    return false;
}

bool QuestionManager::prevQuestion() {
    if (currentIndex > 0) {
        currentIndex--;
        return true;
    }
    return false;
}

bool QuestionManager::goToQuestion(int index) {
    if (index >= 0 && index < (int)questions.size()) {
        currentIndex = index;
        return true;
    }
    return false;
}

bool QuestionManager::answerQuestion(int optionIndex) {
    Question* q = getCurrentQuestion();
    if (q == nullptr || q->answered) {
        return false;
    }
    
    if (optionIndex < 0 || optionIndex >= q->optionCount) {
        return false;
    }
    
    q->userAnswer = optionIndex;
    q->answered = true;
    answeredCount++;
    
    if (optionIndex == q->correctIndex) {
        correctCount++;
    }
    
    return true;
}

void QuestionManager::resetProgress() {
    for (auto& q : questions) {
        q.userAnswer = -1;
        q.answered = false;
    }
    currentIndex = 0;
    correctCount = 0;
    answeredCount = 0;
}

float QuestionManager::getProgressPercent() const {
    if (questions.empty()) return 0.0f;
    return (float)answeredCount / questions.size() * 100.0f;
}

float QuestionManager::getAccuracy() const {
    if (answeredCount == 0) return 0.0f;
    return (float)correctCount / answeredCount * 100.0f;
}

void QuestionManager::toggleFavorite(int questionIndex) {
    if (questionIndex < 0 || questionIndex >= (int)questions.size()) {
        return;
    }
    
    questions[questionIndex].favorited = !questions[questionIndex].favorited;
    
    if (questions[questionIndex].favorited) {
        bool alreadyExists = false;
        for (int idx : favoriteIndices) {
            if (idx == questionIndex) {
                alreadyExists = true;
                break;
            }
        }
        if (!alreadyExists) {
            favoriteIndices.push_back(questionIndex);
        }
    } else {
        for (auto it = favoriteIndices.begin(); it != favoriteIndices.end(); ++it) {
            if (*it == questionIndex) {
                favoriteIndices.erase(it);
                break;
            }
        }
    }
    
    Serial.printf("[QM] 题目 %d 收藏状态: %s, 收藏夹数量: %d\n", 
                  questionIndex, 
                  questions[questionIndex].favorited ? "已收藏" : "未收藏",
                  (int)favoriteIndices.size());
}

bool QuestionManager::isFavorited(int questionIndex) const {
    if (questionIndex < 0 || questionIndex >= (int)questions.size()) {
        return false;
    }
    return questions[questionIndex].favorited;
}

void QuestionManager::enterFavoriteMode() {
    inFavoriteMode = true;
    favoriteListIndex = 0;
    if (!favoriteIndices.empty()) {
        currentIndex = favoriteIndices[0];
    }
    Serial.printf("[QM] 进入收藏夹模式, 收藏数量: %d\n", (int)favoriteIndices.size());
}

void QuestionManager::exitFavoriteMode() {
    inFavoriteMode = false;
    Serial.println("[QM] 退出收藏夹模式");
}

bool QuestionManager::nextFavorite() {
    if (favoriteIndices.empty()) return false;
    if (favoriteListIndex < (int)favoriteIndices.size() - 1) {
        favoriteListIndex++;
        currentIndex = favoriteIndices[favoriteListIndex];
        return true;
    }
    return false;
}

bool QuestionManager::prevFavorite() {
    if (favoriteIndices.empty()) return false;
    if (favoriteListIndex > 0) {
        favoriteListIndex--;
        currentIndex = favoriteIndices[favoriteListIndex];
        return true;
    }
    return false;
}

int QuestionManager::getFavoriteIndex(int listIndex) const {
    if (listIndex >= 0 && listIndex < (int)favoriteIndices.size()) {
        return favoriteIndices[listIndex];
    }
    return -1;
}
