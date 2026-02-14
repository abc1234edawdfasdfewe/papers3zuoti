# PaperS3 选择题练习系统

基于 M5Stack Paper S3 电子墨水屏设备的选择题练习应用。

## 功能特性

- 导入选择题文件（支持SD卡和SPIFFS）
- 每页显示一道题目
- 触摸点选选项
- 选择后显示正确答案
- 统计正确率和进度
- 支持上一题/下一题导航
- **收藏夹功能**：收藏重要题目，在收藏夹中查看和练习
### 1. WiFi管理功能
- 在主菜单添加了"开启WiFi/关闭WiFi"按钮
- 点击后设备会创建WiFi热点：
  - SSID: PaperS3-ZuoTi
  - 密码: papers3zuoti
  - IP地址: 192.168.4.1
- WiFi开启后，主菜单会显示当前IP地址
### 2. Web传题功能
连接WiFi后，在浏览器访问 http://192.168.4.1 可以：

- 上传题目文件 ：支持 .txt 和 .csv 格式
- 在线输入题目 ：直接在网页上输入题目内容
- 文件管理 ：查看、下载、删除SD卡上的文件
- 查看状态 ：显示当前题目数量、完成数和正确率
### 3. CSV转换功能
访问 http://192.168.4.1/csv 提供：

- CSV格式转换工具
- 支持格式： 题目,选项A,选项B,选项C,选项D,答案
- 可在线转换并下载为题目格式文件
## 文件变更
- 新增 wifi_manager.h - WiFi管理器头文件
- 新增 wifi_manager.cpp - WiFi管理器实现
- 修改 main.cpp - 集成WiFi功能
- 修改 ui_manager.cpp - 添加WiFi按钮UI
## 使用方法
1. 在主菜单点击"开启WiFi"
2. 用手机或电脑连接WiFi热点 PaperS3-ZuoTi
3. 浏览器访问 http://192.168.4.1
4. 上传题目文件或在线输入题目
5. 完成后点击"关闭WiFi"

## 硬件要求

- M5Stack Paper S3
- SD卡（可选，用于存储题目文件）

## 项目结构

```
papers3zuoti/
├── platformio.ini        # PlatformIO配置文件
├── include/
│   └── papers3.h         # 硬件参数定义
├── src/
│   ├── main.cpp          # 主程序入口
│   ├── question_manager.h/cpp  # 题目管理器
│   └── ui_manager.h/cpp   # UI显示管理
└── data/
    └── questions.txt     # 示例题目文件
```

## 题目文件格式

题目文件名为 `questions.txt`，格式如下：

```
Q:题目内容
A.选项A内容
B.选项B内容
C.选项C内容
D.选项D内容
ANSWER:B

Q:下一道题目
A.选项A
B.选项B
C.选项C
D.选项D
ANSWER:A
```

- 每道题以 `Q:` 开头
- 选项以 `A.` `B.` `C.` `D.` 开头
- 答案行以 `ANSWER:` 开头，后跟正确选项字母
- 题目之间用空行分隔

## 使用方法

1. 编译并上传固件到设备
2. 将题目文件放入SD卡根目录或SPIFFS
3. 设备启动后显示主菜单
4. 点击"开始练习"开始答题
5. 点击选项选择答案
6. 选择后显示正确答案
7. 使用底部按钮切换题目或返回菜单

### 收藏夹功能

- **收藏题目**：在做题界面点击右上角的☆按钮收藏当前题目（变为★表示已收藏）
- **查看收藏**：在主菜单点击"收藏夹"查看所有已收藏的题目
- **练习收藏**：在收藏夹列表中点击题目即可进入该题目进行练习
- **取消收藏**：再次点击★按钮取消收藏

## 编译说明

使用 PlatformIO 编译：

```bash
# 编译并上传固件
C:\Users\a1406\.platformio\penv\Scripts\platformio.exe run -t upload

# 上传SPIFFS文件系统（题目文件）
C:\Users\a1406\.platformio\penv\Scripts\platformio.exe run -t uploadfs
```

## 依赖库

- M5Unified@0.2.11
- M5GFX@0.2.17
