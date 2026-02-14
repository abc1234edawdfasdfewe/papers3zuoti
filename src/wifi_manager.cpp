#include "wifi_manager.h"
#include "question_manager.h"
#include <Arduino.h>
#include <nvs_flash.h>

WiFiManager* g_wifi_manager = nullptr;

WiFiManager::WiFiManager() 
    : webServer(nullptr), running(false), uploadInProgress(false) {
    currentSSID = WIFI_SSID;
    currentPassword = WIFI_PASSWORD;
}

WiFiManager::~WiFiManager() {
    stop();
    if (webServer) {
        delete webServer;
        webServer = nullptr;
    }
}

bool WiFiManager::start() {
    if (running) {
        return true;
    }

    Serial.println("[WIFI] 正在启动WiFi热点...");
    Serial.printf("[WIFI] SSID: %s\n", currentSSID.c_str());
    Serial.printf("[WIFI] Password: %s\n", currentPassword.c_str());

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        ret = nvs_flash_init();
    }

    WiFi.mode(WIFI_OFF);
    delay(500);
    WiFi.mode(WIFI_AP);
    delay(500);

    IPAddress local_IP(192, 168, 4, 1);
    IPAddress gateway(192, 168, 4, 1);
    IPAddress subnet(255, 255, 255, 0);

    if (!WiFi.softAPConfig(local_IP, gateway, subnet)) {
        Serial.println("[WIFI] 警告: IP配置失败");
    }

    int retries = 3;
    bool success = false;
    for (int i = 0; i < retries; i++) {
        Serial.printf("[WIFI] 尝试启动热点 (第 %d 次)...\n", i + 1);
        if (WiFi.softAP(currentSSID.c_str(), currentPassword.c_str(), 1, 0, 4)) {
            success = true;
            break;
        }
        delay(1000);
        WiFi.mode(WIFI_OFF);
        delay(500);
        WiFi.mode(WIFI_AP);
        delay(500);
    }

    if (!success) {
        Serial.println("[WIFI] 错误: WiFi热点启动失败");
        return false;
    }

    delay(1000);
    Serial.printf("[WIFI] WiFi热点启动成功\n");
    Serial.printf("[WIFI] IP地址: %s\n", getIPAddress().c_str());

    if (!webServer) {
        webServer = new WebServer(80);
    }

    webServer->on("/", [this]() { handleRoot(); });
    webServer->on("/list", [this]() { handleFileList(); });
    webServer->on("/upload", HTTP_GET, [this]() { handleFileUpload(); });
    webServer->on("/upload", HTTP_POST, [this]() { handleFileUploadPost(); }, [this]() { uploadInProgress = true; });
    webServer->on("/delete", [this]() { handleFileDelete(); });
    webServer->on("/download", [this]() { handleFileDownload(); });
    webServer->on("/questions", HTTP_GET, [this]() { handleQuestionUpload(); });
    webServer->on("/questions", HTTP_POST, [this]() { handleQuestionUpload(); }, [this]() { uploadInProgress = true; });
    webServer->on("/csv", [this]() { handleCsvConvert(); });
    webServer->on("/favicon.ico", [this]() { webServer->send(204); });
    webServer->onNotFound([this]() { handleNotFound(); });

    webServer->begin();
    Serial.println("[WIFI] Web服务器启动成功");

    running = true;
    return true;
}

void WiFiManager::stop() {
    if (!running) return;

    Serial.println("[WIFI] 正在停止WiFi热点...");
    if (webServer) {
        webServer->stop();
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    running = false;
    Serial.println("[WIFI] WiFi热点已停止");
}

bool WiFiManager::isRunning() const {
    return running;
}

void WiFiManager::handleClient() {
    if (!webServer || !running) return;
    if (ESP.getFreeHeap() < 32768) return;
    if (isUploadInProgress()) return;
    yield();
    webServer->handleClient();
    yield();
}

const char* WiFiManager::getSSID() const {
    return currentSSID.c_str();
}

const char* WiFiManager::getPassword() const {
    return currentPassword.c_str();
}

String WiFiManager::getIPAddress() const {
    if (running) {
        return WiFi.softAPIP().toString();
    }
    return "0.0.0.0";
}

int WiFiManager::getConnectedClients() const {
    if (running) {
        return WiFi.softAPgetStationNum();
    }
    return 0;
}

bool WiFiManager::isUploadInProgress() const {
    return uploadInProgress;
}

String WiFiManager::formatFileSize(size_t bytes) {
    if (bytes < 1024) return String(bytes) + " B";
    if (bytes < 1024 * 1024) return String(bytes / 1024.0, 1) + " KB";
    return String(bytes / 1024.0 / 1024.0, 1) + " MB";
}

String WiFiManager::getContentType(String filename) {
    if (filename.endsWith(".html")) return "text/html";
    if (filename.endsWith(".css")) return "text/css";
    if (filename.endsWith(".js")) return "application/javascript";
    if (filename.endsWith(".json")) return "application/json";
    if (filename.endsWith(".txt")) return "text/plain";
    if (filename.endsWith(".csv")) return "text/csv";
    return "application/octet-stream";
}

void WiFiManager::handleRoot() {
    String html = generateWebPage();
    webServer->send(200, "text/html; charset=utf-8", html);
}

void WiFiManager::handleFileList() {
    webServer->sendHeader("Access-Control-Allow-Origin", "*");
    
    String json = "[";
    bool first = true;
    
    File root = SD.open("/");
    if (root && root.isDirectory()) {
        File file = root.openNextFile();
        while (file) {
            if (!file.isDirectory()) {
                String name = String(file.name());
                if (name.endsWith(".txt") || name.endsWith(".csv")) {
                    if (!first) json += ",";
                    json += "{\"name\":\"" + name + "\",";
                    json += "\"size\":" + String(file.size()) + ",";
                    json += "\"path\":\"/" + name + "\"}";
                    first = false;
                }
            }
            file = root.openNextFile();
        }
    }
    root.close();
    
    json += "]";
    webServer->send(200, "application/json", json);
}

void WiFiManager::handleFileUpload() {
    String html = generateUploadForm();
    webServer->send(200, "text/html; charset=utf-8", html);
}

void WiFiManager::handleFileUploadPost() {
    webServer->sendHeader("Access-Control-Allow-Origin", "*");
    
    HTTPUpload& upload = webServer->upload();
    
    if (upload.status == UPLOAD_FILE_START) {
        String filename = "/" + upload.filename;
        Serial.printf("[WIFI] 上传开始: %s\n", filename.c_str());
        if (SD.exists(filename.c_str())) {
            SD.remove(filename.c_str());
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        String filename = "/" + upload.filename;
        File file = SD.open(filename.c_str(), FILE_APPEND);
        if (file) {
            file.write(upload.buf, upload.currentSize);
            file.close();
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        String filename = "/" + upload.filename;
        Serial.printf("[WIFI] 上传完成: %s (%d bytes)\n", filename.c_str(), upload.totalSize);
        
        if (g_questionManager.loadFromSD(filename.c_str())) {
            webServer->send(200, "application/json", "{\"ok\":true,\"message\":\"文件上传成功并已加载\"}");
        } else {
            webServer->send(200, "application/json", "{\"ok\":true,\"message\":\"文件上传成功，但格式可能有误\"}");
        }
        uploadInProgress = false;
        return;
    }
    
    if (upload.status == UPLOAD_FILE_ABORTED) {
        Serial.println("[WIFI] 上传被中止");
        uploadInProgress = false;
        webServer->send(500, "application/json", "{\"ok\":false,\"message\":\"上传被中止\"}");
    }
}

void WiFiManager::handleFileDelete() {
    webServer->sendHeader("Access-Control-Allow-Origin", "*");
    
    String path = webServer->arg("path");
    if (path.isEmpty()) {
        webServer->send(400, "application/json", "{\"ok\":false,\"message\":\"缺少path参数\"}");
        return;
    }
    
    if (SD.remove(path.c_str())) {
        webServer->send(200, "application/json", "{\"ok\":true,\"message\":\"文件已删除\"}");
    } else {
        webServer->send(500, "application/json", "{\"ok\":false,\"message\":\"删除失败\"}");
    }
}

void WiFiManager::handleFileDownload() {
    String path = webServer->arg("path");
    if (path.isEmpty()) {
        webServer->send(400, "application/json", "{\"ok\":false,\"message\":\"缺少path参数\"}");
        return;
    }
    
    if (SD.exists(path.c_str())) {
        File file = SD.open(path.c_str(), "r");
        if (file) {
            String contentType = getContentType(path);
            webServer->streamFile(file, contentType);
            file.close();
            return;
        }
    }
    
    webServer->send(404, "application/json", "{\"ok\":false,\"message\":\"文件不存在\"}");
}

void WiFiManager::handleNotFound() {
    webServer->send(404, "text/plain", "Not Found");
}

void WiFiManager::handleQuestionUpload() {
    if (webServer->method() == HTTP_GET) {
        String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>";
        html += "<title>上传题目</title>";
        html += "<style>body{font-family:sans-serif;max-width:600px;margin:20px auto;padding:20px;}";
        html += "h1{color:#333;}.form-group{margin:15px 0;}";
        html += "textarea{width:100%;height:300px;font-family:monospace;}";
        html += "button{padding:10px 20px;background:#4CAF50;color:white;border:none;cursor:pointer;}";
        html += "</style></head><body>";
        html += "<h1>上传题目</h1>";
        html += "<form method='POST' action='/questions'>";
        html += "<div class='form-group'>";
        html += "<label>题目内容 (每题一行，格式: Q:题目|A.选项A|B.选项B|C.选项C|D.选项D|ANSWER:B)</label>";
        html += "<textarea name='questions' placeholder='Q:1+1=?|A.1|B.2|C.3|D.4|ANSWER:B'></textarea>";
        html += "</div>";
        html += "<button type='submit'>上传题目</button>";
        html += "</form></body></html>";
        webServer->send(200, "text/html; charset=utf-8", html);
    } else {
        String questions = webServer->arg("questions");
        if (questions.length() == 0) {
            webServer->send(400, "application/json", "{\"ok\":false,\"message\":\"没有题目内容\"}");
            return;
        }
        
        String content = "";
        int lineStart = 0;
        int lineEnd = questions.indexOf('\n');
        
        while (lineStart < questions.length()) {
            String line;
            if (lineEnd == -1) {
                line = questions.substring(lineStart);
                lineStart = questions.length();
            } else {
                line = questions.substring(lineStart, lineEnd);
                lineStart = lineEnd + 1;
                lineEnd = questions.indexOf('\n', lineStart);
            }
            line.trim();
            if (line.length() == 0) continue;
            
            content += "Q:" + line + "\n";
            content += "ANSWER:B\n\n";
        }
        
        File file = SD.open("/questions.txt", FILE_WRITE);
        if (file) {
            file.print(content);
            file.close();
            
            if (g_questionManager.loadFromSD("/questions.txt")) {
                webServer->send(200, "application/json", "{\"ok\":true,\"message\":\"题目上传成功\"}");
            } else {
                webServer->send(200, "application/json", "{\"ok\":true,\"message\":\"文件已保存，但格式可能有误\"}");
            }
        } else {
            webServer->send(500, "application/json", "{\"ok\":false,\"message\":\"无法保存文件\"}");
        }
        uploadInProgress = false;
    }
}

void WiFiManager::handleCsvConvert() {
    if (webServer->method() == HTTP_GET) {
        String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>";
        html += "<title>CSV转换</title>";
        html += "<style>body{font-family:sans-serif;max-width:600px;margin:20px auto;padding:20px;}";
        html += "h1{color:#333;}.form-group{margin:15px 0;}";
        html += "textarea{width:100%;height:200px;font-family:monospace;}";
        html += "button{padding:10px 20px;background:#2196F3;color:white;border:none;cursor:pointer;margin-right:10px;}";
        html += ".result{background:#f5f5f5;padding:15px;margin-top:15px;white-space:pre-wrap;}";
        html += "</style></head><body>";
        html += "<h1>CSV转换工具</h1>";
        html += "<div class='form-group'>";
        html += "<label>CSV格式 (每行: 题目,选项A,选项B,选项C,选项D,答案)</label>";
        html += "<textarea name='csv' id='csv' placeholder='1+1=?,1,2,3,4,B'></textarea>";
        html += "</div>";
        html += "<button onclick='convert()'>转换为题目格式</button>";
        html += "<button onclick='download()'>下载文件</button>";
        html += "<div class='result' id='result'></div>";
        html += "<script>";
        html += "function convert(){";
        html += "var csv=document.getElementById('csv').value;";
        html += "var lines=csv.split('\\n');";
        html += "var result='';";
        html += "for(var i=0;i<lines.length;i++){";
        html += "var parts=lines[i].split(',');";
        html += "if(parts.length>=6){";
        html += "result+='Q:'+parts[0]+'\\n';";
        html += "result+='A.'+parts[1]+'\\n';";
        html += "result+='B.'+parts[2]+'\\n';";
        html += "result+='C.'+parts[3]+'\\n';";
        html += "result+='D.'+parts[4]+'\\n';";
        html += "result+='ANSWER:'+parts[5]+'\\n\\n';";
        html += "}}";
        html += "document.getElementById('result').textContent=result;";
        html += "}";
        html += "function download(){";
        html += "var result=document.getElementById('result').textContent;";
        html += "var blob=new Blob([result],{type:'text/plain'});";
        html += "var a=document.createElement('a');";
        html += "a.href=URL.createObjectURL(blob);";
        html += "a.download='questions.txt';";
        html += "a.click();";
        html += "}";
        html += "</script></body></html>";
        webServer->send(200, "text/html; charset=utf-8", html);
    } else {
        String csv = webServer->arg("csv");
        String result = "";
        
        int lineStart = 0;
        int lineEnd = csv.indexOf('\n');
        
        while (lineStart < csv.length()) {
            String line;
            if (lineEnd == -1) {
                line = csv.substring(lineStart);
                lineStart = csv.length();
            } else {
                line = csv.substring(lineStart, lineEnd);
                lineStart = lineEnd + 1;
                lineEnd = csv.indexOf('\n', lineStart);
            }
            line.trim();
            if (line.length() == 0) continue;
            
            int comma1 = line.indexOf(',');
            int comma2 = line.indexOf(',', comma1 + 1);
            int comma3 = line.indexOf(',', comma2 + 1);
            int comma4 = line.indexOf(',', comma3 + 1);
            int comma5 = line.indexOf(',', comma4 + 1);
            
            if (comma1 > 0 && comma5 > 0) {
                String question = line.substring(0, comma1);
                String optA = line.substring(comma1 + 1, comma2);
                String optB = line.substring(comma2 + 1, comma3);
                String optC = line.substring(comma3 + 1, comma4);
                String optD = line.substring(comma4 + 1, comma5);
                String answer = line.substring(comma5 + 1);
                answer.trim();
                
                result += "Q:" + question + "\n";
                result += "A." + optA + "\n";
                result += "B." + optB + "\n";
                result += "C." + optC + "\n";
                result += "D." + optD + "\n";
                result += "ANSWER:" + answer + "\n\n";
            }
        }
        
        webServer->sendHeader("Access-Control-Allow-Origin", "*");
        webServer->send(200, "text/plain; charset=utf-8", result);
    }
}

String WiFiManager::generateWebPage() {
    String html = "<!DOCTYPE html><html lang='zh-CN'><head><meta charset='utf-8'>";
    html += "<title>PaperS3 选择题管理</title>";
    html += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
    html += "<style>";
    html += "*{box-sizing:border-box;margin:0;padding:0}";
    html += "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:#f5f5f5;min-height:100vh;color:#424242}";
    html += ".container{max-width:800px;margin:0 auto;padding:20px}";
    html += ".header{text-align:center;margin-bottom:30px}";
    html += ".header h1{color:#212121;font-size:2rem;margin-bottom:10px}";
    html += ".card{background:#fff;border:1px solid #e0e0e0;margin-bottom:20px;overflow:hidden}";
    html += ".card-header{background:#f5f5f5;padding:15px 20px;border-bottom:1px solid #e0e0e0;font-weight:500}";
    html += ".card-body{padding:20px}";
    html += ".btn{padding:10px 20px;border:1px solid #bdbdbd;background:#e0e0e0;color:#424242;cursor:pointer;text-decoration:none;display:inline-block;margin:5px}";
    html += ".btn-primary{background:#4CAF50;color:white;border-color:#4CAF50}";
    html += ".btn-danger{background:#f44336;color:white;border-color:#f44336}";
    html += ".upload-area{border:2px dashed #bdbdbd;padding:30px;text-align:center;background:#fafafa}";
    html += ".file-input{display:none}";
    html += ".file-list{border:1px solid #e0e0e0}";
    html += ".file-item{padding:12px 15px;border-bottom:1px solid #f0f0f0;display:flex;justify-content:space-between;align-items:center}";
    html += ".file-item:last-child{border-bottom:none}";
    html += ".file-name{font-weight:500}";
    html += ".file-size{color:#757575;font-size:0.85rem}";
    html += ".status{padding:10px;margin:10px 0;border-radius:4px}";
    html += ".status-success{background:#e8f5e9;color:#2e7d32}";
    html += ".status-error{background:#ffebee;color:#c62828}";
    html += "</style></head><body>";
    html += "<div class='container'>";
    html += "<div class='header'><h1>PaperS3 选择题管理</h1>";
    html += "<p>WiFi热点: " + String(WIFI_SSID) + " | IP: " + getIPAddress() + "</p></div>";
    
    html += "<div class='card'><div class='card-header'>上传题目文件</div><div class='card-body'>";
    html += "<div class='upload-area'>";
    html += "<form method='POST' action='/upload' enctype='multipart/form-data' id='uploadForm'>";
    html += "<input type='file' name='file' class='file-input' id='fileInput' accept='.txt,.csv'>";
    html += "<label for='fileInput' class='btn'>选择文件</label>";
    html += "<button type='submit' class='btn btn-primary'>上传</button>";
    html += "</form>";
    html += "<p style='margin-top:15px;color:#757575'>支持 .txt 和 .csv 格式</p>";
    html += "</div>";
    html += "<div id='uploadStatus'></div>";
    html += "</div></div>";
    
    html += "<div class='card'><div class='card-header'>快捷功能</div><div class='card-body'>";
    html += "<a href='/questions' class='btn btn-primary'>在线输入题目</a>";
    html += "<a href='/csv' class='btn btn-primary'>CSV转换工具</a>";
    html += "</div></div>";
    
    html += "<div class='card'><div class='card-header'>SD卡文件</div><div class='card-body'>";
    html += "<div class='file-list' id='fileList'>加载中...</div>";
    html += "</div></div>";
    
    html += "<div class='card'><div class='card-header'>当前状态</div><div class='card-body'>";
    html += "<p>题目数量: <strong id='questionCount'>" + String(g_questionManager.getQuestionCount()) + "</strong></p>";
    html += "<p>已答题数: <strong>" + String(g_questionManager.getAnsweredCount()) + "</strong></p>";
    html += "<p>正确率: <strong>" + String(g_questionManager.getAccuracy(), 1) + "%</strong></p>";
    html += "</div></div>";
    
    html += "</div>";
    html += "<script>";
    html += "document.getElementById('uploadForm').onsubmit=function(e){";
    html += "var file=document.getElementById('fileInput').files[0];";
    html += "if(!file){e.preventDefault();alert('请选择文件');return false;}";
    html += "document.getElementById('uploadStatus').innerHTML='<div class=\"status\">上传中...</div>';";
    html += "};";
    html += "fetch('/list').then(r=>r.json()).then(data=>{";
    html += "var html='';data.forEach(f=>{";
    html += "html+='<div class=\"file-item\">';";
    html += "html+='<div><span class=\"file-name\">'+f.name+'</span> <span class=\"file-size\">('+f.size+' bytes)</span></div>';";
    html += "html+='<div><a href=\"/download?path='+f.path+'\" class=\"btn\">下载</a>';";
    html += "html+='<button class=\"btn btn-danger\" onclick=\"del(\\''+f.path+'\\')\">删除</button></div>';";
    html += "html+='</div>';";
    html += "});document.getElementById('fileList').innerHTML=html||'暂无文件';});";
    html += "function del(p){if(confirm('确定删除?')){";
    html += "fetch('/delete?path='+p).then(r=>r.json()).then(d=>{";
    html += "if(d.ok)location.reload();else alert(d.message);});}}";
    html += "</script></body></html>";
    
    return html;
}

String WiFiManager::generateUploadForm() {
    return generateWebPage();
}

void wifi_manager_init() {
    if (!g_wifi_manager) {
        g_wifi_manager = new WiFiManager();
    }
}

void wifi_manager_cleanup() {
    if (g_wifi_manager) {
        delete g_wifi_manager;
        g_wifi_manager = nullptr;
    }
}
