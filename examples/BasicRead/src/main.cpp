#include <M5Unified.h>

// M5Stack CoreS3 の Port A(赤いGrove)に接続する
// PULSE: ヒーター駆動パルス入力 -> port_a_pin2 (CoreS3: G2, Grove黄)
// OUT  : センサー出力(アナログ電圧) -> port_a_pin1 (CoreS3: G1, Grove白)
// ※ Core2 の Port A は本体側のプルアップでOUTが読めず、Basic の Port A はADC非対応のため、非対応
int PULSE_PIN = -1;
int OUT_PIN = -1;
const int WARMUP_CYCLES = 10; // R0計測前のウォームアップ回数(1回=約1秒)
const int R0_AVG_CYCLES = 5;  // ウォームアップ終盤のこの回数分のRsを平均してR0とする

float lastVoltage = NAN; // デバッグ用: 直近のOUT電圧[V]
float r0 = 0.0f; // クリーンエア基準のセンサ抵抗値

M5Canvas canvas(&M5.Display); // 全消去によるちらつきを避けるため、画面外で描いてから一括転送する

// ヒーターパルス駆動(周期1秒, duty比0.2%=2msでHigh)してRs[kΩ]を1回分測定する
// センサー未接続・断線などで電圧が範囲外のときは NAN を返す
float measureRs() {
  digitalWrite(PULSE_PIN, HIGH);
  delay(2);
  float voltage = analogReadMilliVolts(OUT_PIN) / 1000.0f; // チップ個体のADC校正値を使う
  digitalWrite(PULSE_PIN, LOW);

  lastVoltage = voltage;
  // 0V(Rs=無限大)や、Vc=3.0V以上(Rsが負になる)は異常値として扱う
  if (voltage <= 0.01f || voltage >= 3.0f) return NAN;
  // Rs[kΩ] = (Vc - Vout) / Vout * RL (マニュアル記載: Vc=3.0V, RL=10kΩ)
  return (3.0f - voltage) / voltage * 10.0f;
}

void printRs(const char* label, float v) {
  if (isnan(v)) {
    canvas.printf("%s---\n", label);
  } else {
    canvas.printf("%s%.2fkOhm\n", label, v);
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200; // Serial出力を有効化(既定は0で無効)
  M5.begin(cfg);

  PULSE_PIN = M5.getPin(m5::pin_name_t::port_a_pin2);
  OUT_PIN = M5.getPin(m5::pin_name_t::port_a_pin1);
  pinMode(PULSE_PIN, OUTPUT);
  digitalWrite(PULSE_PIN, LOW);

  canvas.setFont(&fonts::DejaVu18);
  canvas.createSprite(M5.Display.width(), M5.Display.height());

  // ウォームアップ後、終盤R0_AVG_CYCLES回の有効なRsの平均をクリーンエア基準R0として記録
  float sum = 0.0f;
  int count = 0;
  for (int i = 0; i < WARMUP_CYCLES; ++i) {
    float rs = measureRs();
    if (i >= WARMUP_CYCLES - R0_AVG_CYCLES && !isnan(rs)) {
      sum += rs;
      ++count;
    }

    canvas.fillSprite(TFT_BLACK);
    canvas.setCursor(0, 0);
    canvas.println("TGS8100");
    canvas.println("Warming up...");
    canvas.printf("%d / %d\n", i + 1, WARMUP_CYCLES);
    printRs("Rs: ", rs);
    canvas.pushSprite(0, 0);

    delay(998);
  }

  r0 = count > 0 ? sum / count : NAN;
}

void loop() {
  float rs = measureRs();
  float ratio = rs / r0; // どちらかがNANなら結果もNAN
  Serial.printf("Vout=%.3fV Rs=%.2fkOhm R0=%.2fkOhm Rs/R0=%.2f\n", lastVoltage, rs, r0, ratio);

  canvas.fillSprite(TFT_BLACK);
  canvas.setCursor(0, 0);
  canvas.println("TGS8100");
  printRs("Rs   : ", rs);
  printRs("R0   : ", r0);
  if (isnan(ratio)) {
    canvas.println("Rs/R0: ---");
  } else {
    canvas.printf("Rs/R0: %.2f\n", ratio);
  }
  canvas.pushSprite(0, 0);

  delay(998);
}
