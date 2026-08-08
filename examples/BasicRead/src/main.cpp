#include <M5Unified.h>

// M5Stack Core2 Port Aに接続
// PULSE: ヒーター駆動パルス入力 -> G33
// OUT  : センサー出力(アナログ電圧) -> G32 (ADC1_CH4)
const int PULSE_PIN = 33;
const int OUT_PIN = 32;
const int WARMUP_CYCLES = 10; // R0計測前のウォームアップ回数(1回=約1秒)

float r0 = 0.0f; // クリーンエア基準のセンサ抵抗値

// ヒーターパルス駆動(周期1秒, duty比0.2%=2msでHigh)してRs[kΩ]を1回分測定する
float measureRs() {
  digitalWrite(PULSE_PIN, HIGH);
  delay(2);
  int raw = analogRead(OUT_PIN);
  digitalWrite(PULSE_PIN, LOW);

  float voltage = raw / 4095.0f * 3.3f;
  // Rs[kΩ] = (Vc - Vout) / Vout * RL (マニュアル記載: Vc=3.0V, RL=10kΩ)
  return (3.0f - voltage) / voltage * 10.0f;
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  pinMode(PULSE_PIN, OUTPUT);
  digitalWrite(PULSE_PIN, LOW);

  M5.Display.setTextSize(2);

  // ウォームアップ後、クリーンエア中のRsをR0として記録
  for (int i = 0; i < WARMUP_CYCLES; ++i) {
    r0 = measureRs();

    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(0, 0);
    M5.Display.println("TGS8100");
    M5.Display.println("Warming up...");
    M5.Display.printf("%d / %d\n", i + 1, WARMUP_CYCLES);
    M5.Display.printf("Rs: %.2fkOhm\n", r0);

    delay(998);
  }
}

void loop() {
  float rs = measureRs();
  float ratio = rs / r0;
  Serial.printf("Rs=%.2fkOhm R0=%.2fkOhm Rs/R0=%.2f\n", rs, r0, ratio);

  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setCursor(0, 0);
  M5.Display.println("TGS8100");
  M5.Display.printf("Rs   : %.2fkOhm\n", rs);
  M5.Display.printf("R0   : %.2fkOhm\n", r0);
  M5.Display.printf("Rs/R0: %.2f\n", ratio);

  delay(998);
}