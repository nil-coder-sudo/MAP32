#include <Arduino_GFX_Library.h>
#include <SD.h>
#include <SPI.h>
#include <PNGdec.h>
#include <TinyGPSPlus.h>

// ==========================================
// 1. 顏色與預設定義
// ==========================================
#define BLACK     0x0000
#define WHITE     0xFFFF
#define RED       0xF800
#define GREEN     0x07E0
#define YELLOW    0xFFE0  
#define DARKGREY  0x7BEF  
#define CYAN      0x07FF 

const double DEFAULT_LAT = 25.0330;
const double DEFAULT_LON = 121.5654;

// 腳位配置 (你的成功測試參數)
#define SCK_PIN  18
#define MISO_PIN 19
#define MOSI_PIN 23
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4
#define SD_CS    13
#define BUTTON_PIN 0 

#define GPS_RX_PIN 21
#define GPS_TX_PIN 17
#define GPS_BAUD 38400

// ==========================================
// 2. 狀態與物件初始化
// ==========================================
enum DisplayState { STATE_MAP, STATE_MANAGER, STATE_VIEW, STATE_GPS_INFO, STATE_DELETE_CONFIRM };
DisplayState currentUI = STATE_MAP;

int currentZoom = 10;
int lastZoom = -1;
int currentTileX = -1, currentTileY = -1;
int mapCropX = 64, mapCropY = 48, dotScreenX = 64, dotScreenY = 80;

// 軌跡與管理變數
bool isRecording = false;
String currentTrackName = "";
unsigned long lastLogTime = 0;
String viewingTrackName = "";
int fileToDeleteIdx = -1;
int confirmOptionIdx = 0; // 0=Cancel, 1=Confirm
int selectedFileIdx = 0;
String fileList[12]; 
int trackCount = 0, totalMenuItems = 0;

// 去抖動與按鍵邏輯
unsigned long lastDebounceTime = 0, debounceDelay = 50; 
bool lastFlickerState = HIGH, btnStableState = HIGH;
unsigned long btnPressTime = 0, lastClickTime = 0, lastInfoUpdateTime = 0;
int clickCount = 0;
bool btnLastState = HIGH, longPressTriggered = false;

// 螢幕物件初始化 (帶偏移量 2, 1)
Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, SCK_PIN, MOSI_PIN, MISO_PIN);
Arduino_GFX *gfx = new Arduino_ST7735(bus, TFT_RST, 0, false, 128, 160, 2, 1, 2, 1);
PNG png;
File pngFile;
TinyGPSPlus gps;

// ==========================================
// 3. 檔案與繪圖基礎函數
// ==========================================
void *myOpen(const char *filename, int32_t *size) {
  pngFile = SD.open(filename, FILE_READ);
  if (pngFile) { *size = pngFile.size(); return (void *)&pngFile; }
  return NULL;
}
void myClose(void *handle) { if (pngFile) pngFile.close(); }
int32_t myRead(PNGFILE *handle, uint8_t *buffer, int32_t length) { return pngFile.read(buffer, length); }
int32_t mySeek(PNGFILE *handle, int32_t position) { return pngFile.seek(position); }

int pngDraw(PNGDRAW *pDraw) {
  uint16_t lineBuffer[256]; 
  png.getLineAsRGB565(pDraw, lineBuffer, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  if (pDraw->y >= mapCropY && pDraw->y < mapCropY + 160) {
    gfx->draw16bitRGBBitmap(0, pDraw->y - mapCropY, &lineBuffer[mapCropX], 128, 1);
  }
  return 1;
}

// ==========================================
// 4. UI 繪製與狀態頁面
// ==========================================
void updateFileList() {
  trackCount = 0;
  File root = SD.open("/tracks");
  if (!root) { SD.mkdir("/tracks"); root = SD.open("/tracks"); }
  while (trackCount < 8) { 
    File entry = root.openNextFile();
    if (!entry) break;
    fileList[trackCount++] = String(entry.name());
    entry.close();
  }
  root.close();
  fileList[trackCount] = "[ GPS INFO ]"; 
  fileList[trackCount + 1] = "<- EXIT (Back)";
  totalMenuItems = trackCount + 2;
}

void renderManager() {
  gfx->fillScreen(BLACK);
  gfx->setCursor(0, 5); gfx->setTextColor(YELLOW); gfx->println("  --- MENU ---");
  for (int i = 0; i < totalMenuItems; i++) {
    gfx->setTextColor(i == selectedFileIdx ? GREEN : (i >= trackCount ? CYAN : WHITE));
    gfx->printf("%s%s\n", (i == selectedFileIdx ? "> " : "  "), fileList[i].c_str());
  }
  gfx->setCursor(0, 140); gfx->setTextColor(DARKGREY); gfx->println("LP:Enter | DB:Del");
}

void renderDeleteConfirm() {
  gfx->fillScreen(BLACK);
  gfx->setCursor(0, 20); gfx->setTextColor(RED); gfx->println("  ! DELETE FILE ? !");
  gfx->setTextColor(WHITE); gfx->printf("\n  %s\n\n", fileList[fileToDeleteIdx].c_str());
  gfx->setTextColor(confirmOptionIdx == 0 ? GREEN : WHITE); gfx->println(confirmOptionIdx == 0 ? "  > [ CANCEL ]" : "    [ CANCEL ]");
  gfx->setTextColor(confirmOptionIdx == 1 ? RED : WHITE); gfx->println(confirmOptionIdx == 1 ? "\n  > [ CONFIRM ]" : "\n    [ CONFIRM ]");
  gfx->setCursor(0, 140); gfx->setTextColor(DARKGREY); gfx->println("SP:Switch | LP:OK");
}

void renderGPSInfo() {
  gfx->fillScreen(BLACK);
  gfx->setCursor(0, 5); gfx->setTextColor(YELLOW); gfx->println("  --- GPS INFO ---");
  gfx->setTextColor(gps.location.isValid() ? GREEN : RED);
  gfx->printf("\nStatus: %s", gps.location.isValid() ? "FIXED" : "SEARCHING");
  gfx->setTextColor(WHITE);
  gfx->printf("\nSats: %d  HDOP: %.1f", gps.satellites.value(), gps.hdop.hdop());
  gfx->setTextColor(CYAN);
  gfx->printf("\n\nLat: %.5f\nLon: %.5f", gps.location.lat(), gps.location.lng());
  gfx->setTextColor(WHITE);
  gfx->printf("\n\nAlt: %.1fm\nSpd: %.1fkm/h", gps.altitude.meters(), gps.speed.kmph());
  gfx->setCursor(8, 146); gfx->setTextColor(YELLOW); gfx->print("[DB-CLICK BACK]");
}

void renderMap(double lat, double lon, bool isFixed) {
  double lat_rad = lat * M_PI / 180.0;
  double n = pow(2.0, currentZoom);
  double ex_x = (lon + 180.0) / 360.0 * n, ex_y = (1.0 - log(tan(lat_rad) + (1.0 / cos(lat_rad))) / M_PI) / 2.0 * n;
  int tX = (int)ex_x, tY = (int)ex_y;
  int pX = (ex_x - tX) * 256, pY = (ex_y - tY) * 256;

  if (tX != currentTileX || tY != currentTileY || currentZoom != lastZoom) {
    mapCropX = constrain(pX - 64, 0, 128); mapCropY = constrain(pY - 80, 0, 96);
    dotScreenX = pX - mapCropX; dotScreenY = pY - mapCropY;
    char path[64]; sprintf(path, "/maps/raster_tiles/%d/%d/%d.png", currentZoom, tX, tY);
    if (png.open(path, myOpen, myClose, myRead, mySeek, pngDraw) == PNG_SUCCESS) {
      png.decode(NULL, 0); png.close();
      currentTileX = tX; currentTileY = tY; lastZoom = currentZoom;
    } else {
      gfx->fillScreen(BLACK); gfx->setCursor(10, 80); gfx->setTextColor(RED); gfx->printf("No Tile:\nZ%d", currentZoom);
      currentTileX = -1;
    }
  }
  if (currentUI == STATE_MAP) {
    gfx->fillCircle(dotScreenX, dotScreenY, 4, isFixed ? (isRecording ? RED : GREEN) : DARKGREY);
    gfx->drawCircle(dotScreenX, dotScreenY, 5, WHITE);
  }
  gfx->fillRect(0, 0, 128, 15, BLACK); gfx->setCursor(5, 3);
  gfx->setTextColor(currentUI == STATE_VIEW ? CYAN : (isRecording ? RED : GREEN));
  gfx->printf("Z%d %s", currentZoom, currentUI == STATE_VIEW ? "VIEW" : (isFixed ? "FIX" : "NO GPS"));
}

// ==========================================
// 🌟 5. 進階軌跡繪製引擎 (含斷點保護與防阻塞機制)
// ==========================================
void drawTrackOnMap(String filename) {
  File f = SD.open("/tracks/" + filename);
  if (!f) return;
  f.readStringUntil('\n'); // 略過 CSV 標題列
  
  int lastX = -1, lastY = -1;
  int yieldCounter = 0; // 防阻塞計數器

  while(f.available()) {
    String line = f.readStringUntil('\n'); 
    line.trim();
    if(line.length() == 0) continue;

    int c = line.indexOf(',');
    if (c > 0) {
      double la = line.substring(0, c).toDouble();
      double lo = line.substring(c+1).toDouble();
      
      // 計算該點在當前顯示圖磚中的像素座標
      double lat_rad = la * M_PI / 180.0;
      double n = pow(2.0, currentZoom);
      int px = ((lo + 180.0) / 360.0 * n - currentTileX) * 256 - mapCropX;
      int py = ((1.0 - log(tan(lat_rad) + (1.0 / cos(lat_rad))) / M_PI) / 2.0 * n - currentTileY) * 256 - mapCropY;
      
      // 判斷是否在當前螢幕可視範圍內 (128x160)
      if (px >= 0 && px < 128 && py >= 0 && py < 160) {
        if (lastX != -1 && lastY != -1) {
          // 若上一個點也在螢幕內，執行連線
          gfx->drawLine(lastX, lastY, px, py, CYAN);
          gfx->drawLine(lastX + 1, lastY, px + 1, py, CYAN); // 稍微加粗增加可視度
        } else {
          // 若這是剛進入螢幕的第一個點，先畫個點就好
          gfx->drawPixel(px, py, CYAN);
        }
        lastX = px; lastY = py;
      } else {
        // 🌟 斷點保護：點離開螢幕，清除上一點記錄，防止跨越全螢幕的錯誤連線
        lastX = -1; 
        lastY = -1; 
      }
    }

    // 🌟 多工讓權：每處理 10 個點就去清理一次 GPS 緩衝區並呼叫 yield()
    yieldCounter++;
    if (yieldCounter >= 10) {
      while (Serial2.available() > 0) {
        gps.encode(Serial2.read());
      }
      yield(); // 餵狗與讓權給系統背景作業
      yieldCounter = 0;
    }
  }
  f.close();
}

void startViewingTrack(String filename) {
  currentUI = STATE_VIEW; viewingTrackName = filename;
  double trackCenterLat = DEFAULT_LAT; 
  double trackCenterLon = DEFAULT_LON;
  File f = SD.open("/tracks/" + filename);
  if (f) {
    f.readStringUntil('\n');
    while(f.available()) {
      String line = f.readStringUntil('\n'); line.trim();
      int comma = line.indexOf(',');
      if (comma > 0) { trackCenterLat = line.substring(0, comma).toDouble(); trackCenterLon = line.substring(comma+1).toDouble(); }
    }
    f.close();
  }
  currentTileX = -1;
  renderMap(trackCenterLat, trackCenterLon, false); 
  drawTrackOnMap(filename); 
  gfx->fillRect(0, 140, 128, 20, BLACK);
  gfx->setTextColor(YELLOW); gfx->setCursor(8, 146); gfx->print("[DB-CLICK BACK]");
}

// ==========================================
// 6. Setup 初始化
// ==========================================
void setup() {
  Serial.begin(115200); Serial2.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  gfx->begin(); gfx->fillScreen(BLACK);
  if (!SD.begin(SD_CS, SPI, 4000000)) { gfx->println("SD ERR!"); while(1); }
  renderMap(DEFAULT_LAT, DEFAULT_LON, false);
}

// ==========================================
// 7. Loop 核心迴圈
// ==========================================
void loop() {
  while (Serial2.available() > 0) gps.encode(Serial2.read());
  
  if (isRecording && gps.location.isValid() && millis() - lastLogTime > 2000) {
    File f = SD.open(currentTrackName, FILE_APPEND);
    if (f) { f.printf("%.6f,%.6f\n", gps.location.lat(), gps.location.lng()); f.close(); lastLogTime = millis(); }
  }

  // --- 硬體按鍵去抖動 (Debounce) ---
  bool reading = digitalRead(BUTTON_PIN);
  if (reading != lastFlickerState) lastDebounceTime = millis();
  lastFlickerState = reading;
  if ((millis() - lastDebounceTime) > debounceDelay) btnStableState = reading;
  bool btnNow = btnStableState;

  // --- 實體按鈕複合偵測 ---
  if (btnLastState == HIGH && btnNow == LOW) { btnPressTime = millis(); longPressTriggered = false; }
  else if (btnLastState == LOW && btnNow == LOW) {
    if (!longPressTriggered && millis() - btnPressTime > 800) {
      longPressTriggered = true;
      if (currentUI == STATE_MAP) { currentUI = STATE_MANAGER; selectedFileIdx = 0; updateFileList(); renderManager(); }
      else if (currentUI == STATE_MANAGER) {
        if (selectedFileIdx == totalMenuItems - 1) { currentUI = STATE_MAP; currentTileX = -1; renderMap(DEFAULT_LAT, DEFAULT_LON, false); }
        else if (selectedFileIdx == totalMenuItems - 2) { currentUI = STATE_GPS_INFO; renderGPSInfo(); }
        else { startViewingTrack(fileList[selectedFileIdx]); }
      }
      else if (currentUI == STATE_DELETE_CONFIRM) {
        if (confirmOptionIdx == 1) SD.remove("/tracks/" + fileList[fileToDeleteIdx]);
        currentUI = STATE_MANAGER; updateFileList(); renderManager();
      }
    }
  }
  else if (btnLastState == LOW && btnNow == HIGH) { if (!longPressTriggered) { clickCount++; lastClickTime = millis(); } }
  btnLastState = btnNow;

  // --- 判定單擊或雙擊 ---
  if (clickCount > 0 && millis() - lastClickTime > 300) {
    if (clickCount == 1) {
      if (currentUI == STATE_MAP || currentUI == STATE_VIEW) { currentZoom++; if (currentZoom > 14) currentZoom = 9; currentTileX = -1; renderMap(DEFAULT_LAT, DEFAULT_LON, false); if (currentUI == STATE_VIEW) drawTrackOnMap(viewingTrackName); }
      else if (currentUI == STATE_MANAGER) { selectedFileIdx++; if (selectedFileIdx >= totalMenuItems) selectedFileIdx = 0; renderManager(); }
      else if (currentUI == STATE_DELETE_CONFIRM) { confirmOptionIdx = 1 - confirmOptionIdx; renderDeleteConfirm(); }
    } else if (clickCount >= 2) {
      if (currentUI == STATE_MAP) { isRecording = !isRecording; if (isRecording) { currentTrackName = "/tracks/TRK" + String(millis()) + ".csv"; File f = SD.open(currentTrackName, FILE_WRITE); f.println("lat,lon"); f.close(); } currentTileX = -1; renderMap(DEFAULT_LAT, DEFAULT_LON, false); }
      else if (currentUI == STATE_MANAGER && selectedFileIdx < trackCount) { currentUI = STATE_DELETE_CONFIRM; fileToDeleteIdx = selectedFileIdx; confirmOptionIdx = 0; renderDeleteConfirm(); }
      else if (currentUI == STATE_VIEW || currentUI == STATE_GPS_INFO) { currentUI = STATE_MAP; currentTileX = -1; renderMap(DEFAULT_LAT, DEFAULT_LON, false); }
    }
    clickCount = 0;
  }
  
  // --- 自動刷新畫面 ---
  if (currentUI == STATE_MAP && gps.location.isUpdated()) renderMap(gps.location.lat(), gps.location.lng(), gps.location.isValid());
  if (currentUI == STATE_GPS_INFO && millis() - lastInfoUpdateTime > 1000) { renderGPSInfo(); lastInfoUpdateTime = millis(); }
}