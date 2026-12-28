#include <M5Unified.h>

// M5Stack CoreS3 の Port A(赤いGrove)に接続する
// PULSE: ヒーター駆動パルス入力 -> port_a_pin2 (CoreS3: G2, Grove黄)
// OUT  : センサー出力(アナログ電圧) -> port_a_pin1 (CoreS3: G1, Grove白)
// ※ Core2 の Port A は本体側のプルアップでOUTが読めず、Basic の Port A はADC非対応のため、非対応
int PULSE_PIN = -1;
int OUT_PIN = -1;

const unsigned long SAMPLE_INTERVAL_MS = 1000;
// 基準値(Baseline)算出のための平均化時間。データシート上は絶対濃度較正は前提とせず、
// 起動直後の清浄空気に対するRs比で評価する使い方が示されているため、
// 起動後1〜5分の平均Rsを基準値として採用する（既定1分、用途に応じて調整可）
const unsigned long BASELINE_DURATION_MS = 1UL * 60UL * 1000UL;

float baseline = 0.0f; // 起動後平均から求めた基準Rs

// レイアウト定数（320x240, M5Stack Core2）
const int SCREEN_W = 320;
const int SCREEN_H = 240;
const int MARGIN_X = 12;

const int HERO_Y = 12;
const int STATUS_Y = 64;
const int DIVIDER1_Y = 86;
const int CHIP_Y = 94;
const int CHIP_H = 30;
const int CHIP_W = 142;
const int DIVIDER2_Y = 132;
const int CAPTION_Y = 138;

const int GRAPH_X = 36;
const int GRAPH_Y = 152;
const int GRAPH_W = SCREEN_W - GRAPH_X - 8;
const int GRAPH_H = 72;
const int GRAPH_MIN_PCT = 50;  // 縦軸下限(%)
const int GRAPH_MAX_PCT = 200; // 縦軸上限(%)
const int TIME_LABEL_Y = GRAPH_Y + GRAPH_H + 6;

int history[GRAPH_W];
int historyCount = 0;

M5Canvas canvas(&M5.Display);

// dataviz参考パレット(dark surface想定)由来の配色
uint16_t colorSurface;  // 画面背景
uint16_t colorCard;     // チップ/カードの背景
uint16_t colorPrimary;  // 主要テキスト
uint16_t colorSecondary; // 補助テキスト
uint16_t colorMuted;    // 軸・ラベル
uint16_t colorGrid;     // グリッド線
uint16_t colorBaseline; // 基準線(100%)
uint16_t colorLine;     // 系列本体(カテゴリカル: blue)
uint16_t colorFill;     // 系列の面塗り(lineを背景に薄く混色)
uint16_t colorGood;     // ステータス: 基準より清浄
uint16_t colorSerious;  // ステータス: 基準より汚染

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return canvas.color565(r, g, b); }

uint16_t blend(uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1, float t) {
  return rgb((uint8_t)(r0 + (r1 - r0) * t), (uint8_t)(g0 + (g1 - g0) * t), (uint8_t)(b0 + (b1 - b0) * t));
}

// ヒーターパルス駆動(周期1秒, duty比0.2%=2msでHigh)してRs[kΩ]を1回分測定する
float measureRs() {
  digitalWrite(PULSE_PIN, HIGH);
  delay(2);
  float voltage = analogReadMilliVolts(OUT_PIN) / 1000.0f; // チップ個体のADC校正値を使う
  digitalWrite(PULSE_PIN, LOW);

  // Rs[kΩ] = (Vc - Vout) / Vout * RL (マニュアル記載: Vc=3.0V, RL=10kΩ)
  return (3.0f - voltage) / voltage * 10.0f;
}

int pctToY(int pct) {
  pct = constrain(pct, GRAPH_MIN_PCT, GRAPH_MAX_PCT);
  float t = (float)(pct - GRAPH_MIN_PCT) / (float)(GRAPH_MAX_PCT - GRAPH_MIN_PCT);
  return GRAPH_Y + GRAPH_H - 1 - (int)(t * (GRAPH_H - 1));
}

void pushHistory(int pct) {
  if (historyCount < GRAPH_W) {
    history[historyCount++] = pct;
  } else {
    memmove(history, history + 1, sizeof(int) * (GRAPH_W - 1));
    history[GRAPH_W - 1] = pct;
  }
}

void drawHeader() {
  canvas.fillCircle(6, 10, 3, colorLine);
  canvas.setFont(&fonts::DejaVu9);
  canvas.setTextColor(colorMuted, colorSurface);
  canvas.setCursor(14, 3);
  canvas.print("TGS8100  /  AIR QUALITY INDEX");
}

// 上向き=基準より汚染(serious)、下向き=基準より清浄(good)を示すアイコン。色だけに依存しないようテキストを併記する
void drawStatus(int pct) {
  canvas.setFont(&fonts::DejaVu12);
  int cx = MARGIN_X + 5;
  int cy = STATUS_Y + 8;

  if (pct > 100) {
    canvas.fillTriangle(cx, cy - 6, cx - 6, cy + 6, cx + 6, cy + 6, colorSerious);
    canvas.setTextColor(colorSecondary, colorSurface);
    canvas.setCursor(MARGIN_X + 20, STATUS_Y - 1);
    canvas.printf("%d%% above baseline", pct - 100);
  } else if (pct < 100) {
    canvas.fillTriangle(cx, cy + 6, cx - 6, cy - 6, cx + 6, cy - 6, colorGood);
    canvas.setTextColor(colorSecondary, colorSurface);
    canvas.setCursor(MARGIN_X + 20, STATUS_Y - 1);
    canvas.printf("%d%% below baseline", 100 - pct);
  } else {
    canvas.fillRect(cx - 6, cy - 2, 12, 4, colorMuted);
    canvas.setTextColor(colorSecondary, colorSurface);
    canvas.setCursor(MARGIN_X + 20, STATUS_Y - 1);
    canvas.print("same as baseline");
  }
}

void drawChip(int x, const char* label, const char* value) {
  canvas.fillRoundRect(x, CHIP_Y, CHIP_W, CHIP_H, 6, colorCard);
  canvas.setFont(&fonts::DejaVu9);
  canvas.setTextColor(colorMuted, colorCard);
  canvas.setCursor(x + 8, CHIP_Y + 1);
  canvas.print(label);
  canvas.setFont(&fonts::DejaVu12);
  canvas.setTextColor(colorPrimary, colorCard);
  canvas.setCursor(x + 8, CHIP_Y + 11);
  canvas.print(value);
}

// 横軸=経過時間(1サンプル/秒, 左が過去・右が現在)、縦軸=基準比[%]の面グラフ
void drawGraph() {
  canvas.drawRoundRect(GRAPH_X - 2, GRAPH_Y - 2, GRAPH_W + 4, GRAPH_H + 4, 4, colorGrid);

  // 縦軸目盛(50/100/150/200%)。100%は基準線として強調
  const int ticks[] = {50, 100, 150, 200};
  canvas.setFont(&fonts::DejaVu9);
  for (int t : ticks) {
    int y = pctToY(t);
    canvas.setTextColor(colorMuted, colorSurface);
    canvas.setCursor(GRAPH_X - 30, y - 6);
    canvas.printf("%3d", t);

    if (t == 100) {
      for (int x = GRAPH_X; x < GRAPH_X + GRAPH_W; x += 6) {
        canvas.drawFastHLine(x, y, 3, colorBaseline);
      }
    } else {
      canvas.drawFastHLine(GRAPH_X, y, GRAPH_W, colorGrid);
    }
  }

  if (historyCount < 2) return;

  // 面塗り(系列色を背景に薄く混色)
  for (int i = 0; i < historyCount; ++i) {
    int y = pctToY(history[i]);
    canvas.drawFastVLine(GRAPH_X + i, y, GRAPH_Y + GRAPH_H - y, colorFill);
  }

  // 折れ線(2px太字・アンチエイリアス)
  for (int i = 1; i < historyCount; ++i) {
    int x0 = GRAPH_X + i - 1;
    int x1 = GRAPH_X + i;
    int y0 = pctToY(history[i - 1]);
    int y1 = pctToY(history[i]);
    canvas.drawWideLine(x0, y0, x1, y1, 2.0f, colorLine);
  }

  // 現在値マーカー
  int lastX = GRAPH_X + historyCount - 1;
  int lastY = pctToY(history[historyCount - 1]);
  canvas.fillCircle(lastX, lastY, 3, colorPrimary);
  canvas.drawCircle(lastX, lastY, 3, colorLine);

  // 横軸の時間レンジ表示
  int spanSec = historyCount;
  canvas.setTextColor(colorMuted, colorSurface);
  canvas.setCursor(GRAPH_X, TIME_LABEL_Y);
  canvas.printf("-%dm%02ds", spanSec / 60, spanSec % 60);
  canvas.setCursor(GRAPH_X + GRAPH_W - canvas.textWidth("now"), TIME_LABEL_Y);
  canvas.print("now");
}

void drawWarmupScreen(unsigned long elapsedSec, unsigned long totalSec, float rs) {
  canvas.fillSprite(colorSurface);
  drawHeader();

  canvas.setFont(&fonts::DejaVu18);
  canvas.setTextColor(colorPrimary, colorSurface);
  canvas.setCursor(MARGIN_X, 36);
  canvas.println("Calculating baseline");

  canvas.setFont(&fonts::DejaVu12);
  canvas.setTextColor(colorSecondary, colorSurface);
  canvas.setCursor(MARGIN_X, 66);
  canvas.printf("Rs: %.2f kOhm   (%lu / %lu sec)", rs, elapsedSec, totalSec);

  // 進捗バー
  const int barX = MARGIN_X, barY = 90, barW = SCREEN_W - MARGIN_X * 2, barH = 14;
  float progress = totalSec > 0 ? (float)elapsedSec / (float)totalSec : 0.0f;
  progress = constrain(progress, 0.0f, 1.0f);
  canvas.drawRoundRect(barX, barY, barW, barH, 7, colorGrid);
  canvas.fillRoundRect(barX + 2, barY + 2, (int)((barW - 4) * progress), barH - 4, 5, colorLine);

  canvas.pushSprite(0, 0);
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200; // Serial出力を有効化(既定は0で無効)
  M5.begin(cfg);

  PULSE_PIN = M5.getPin(m5::pin_name_t::port_a_pin2);
  OUT_PIN = M5.getPin(m5::pin_name_t::port_a_pin1);
  pinMode(PULSE_PIN, OUTPUT);
  digitalWrite(PULSE_PIN, LOW);

  colorSurface = rgb(0x1a, 0x1a, 0x19);
  colorCard = rgb(0x24, 0x24, 0x22);
  colorPrimary = rgb(0xff, 0xff, 0xff);
  colorSecondary = rgb(0xc3, 0xc2, 0xb7);
  colorMuted = rgb(0x89, 0x87, 0x81);
  colorGrid = rgb(0x2c, 0x2c, 0x2a);
  colorBaseline = rgb(0x38, 0x38, 0x35);
  colorLine = rgb(0x39, 0x87, 0xe5);
  colorFill = blend(0x1a, 0x1a, 0x19, 0x39, 0x87, 0xe5, 0.18f);
  colorGood = rgb(0x0c, 0xa3, 0x0c);
  colorSerious = rgb(0xec, 0x83, 0x5a);

  canvas.createSprite(SCREEN_W, SCREEN_H);

  // 起動後BASELINE_DURATION_MSの平均Rsを基準値(Baseline)として記録
  unsigned long startMs = millis();
  double sum = 0.0;
  unsigned long count = 0;

  while (millis() - startMs < BASELINE_DURATION_MS) {
    float rs = measureRs();
    sum += rs;
    ++count;

    unsigned long elapsedSec = (millis() - startMs) / 1000;
    unsigned long totalSec = BASELINE_DURATION_MS / 1000;
    drawWarmupScreen(elapsedSec, totalSec, rs);

    delay(SAMPLE_INTERVAL_MS - 2);
  }

  baseline = (float)(sum / (double)count);
}

void loop() {
  float rs = measureRs();
  float ratio = rs / baseline;
  int pct = (int)lroundf(ratio * 100.0f);

  Serial.printf("Rs=%.2fkOhm Baseline=%.2fkOhm AQI=%d%%\n", rs, baseline, pct);

  pushHistory(pct);

  canvas.fillSprite(colorSurface);
  drawHeader();

  canvas.setFont(&fonts::DejaVu40);
  canvas.setTextColor(colorPrimary, colorSurface);
  canvas.setCursor(MARGIN_X, HERO_Y);
  canvas.printf("%d%%", pct);

  drawStatus(pct);

  canvas.drawFastHLine(MARGIN_X, DIVIDER1_Y, SCREEN_W - MARGIN_X * 2, colorGrid);

  char baselineStr[16], currentStr[16];
  snprintf(baselineStr, sizeof(baselineStr), "%.1f kOhm", baseline);
  snprintf(currentStr, sizeof(currentStr), "%.1f kOhm", rs);
  drawChip(MARGIN_X, "BASELINE", baselineStr);
  drawChip(SCREEN_W - MARGIN_X - CHIP_W, "CURRENT", currentStr);

  canvas.drawFastHLine(MARGIN_X, DIVIDER2_Y, SCREEN_W - MARGIN_X * 2, colorGrid);
  canvas.setFont(&fonts::DejaVu9);
  canvas.setTextColor(colorMuted, colorSurface);
  canvas.setCursor(MARGIN_X, CAPTION_Y - 1);
  canvas.print("AIR QUALITY TREND (vs 100% baseline)");

  drawGraph();

  canvas.pushSprite(0, 0);

  delay(998);
}
