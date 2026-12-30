# TGS8100搭載においセンサユニット for M5Stack

フィガロ技研 TGS8100（採用モジュール：秋月電子 AE-TGS8100）を搭載した、M5Stack向けのVOC/においセンサーUnitです。

![製品写真](images/product_01.png)

---

## 概要

TGS8100はフィガロ技研製のMEMS半導体式ガスセンサーで、エタノール・タバコ臭・調理臭・アルコール・水素・一酸化炭素など、VOC（揮発性有機化合物）全般に反応します。本ユニットは秋月電子の完成モジュール「AE-TGS8100」を採用しており、ヒーター駆動用レギュレータ・MOSFET・負荷抵抗が基板に内蔵済みのため、外部ADCや外部LDOを追加することなくM5StackのGrove端子に直結して使用できます。

付属のサンプルコードを使用することで、

- ヒーターパルス駆動とセンサー抵抗（Rs）の読み取り
- 起動時ベースライン記録によるVOC濃度変化のモニタリング

をすぐに試すことができます。

---

## 特徴

- TGS8100（AE-TGS8100モジュール）搭載、MEMS半導体式でVOC全般を検知
- Grove接続・GPIO直結（PULSE出力＋OUTアナログ入力）、I2C ADCや外部LDOが不要
- 低消費電力（センサー単体15mW）
- M5Stack CoreS3で動作確認済み、サンプルコード同梱

---

## 必要なもの

- M5Stack CoreS3（本体）
- 本モジュール（TGS8100搭載においセンサユニット）

---

## 接続方法

M5Stack CoreS3のPort A（赤いGrove）に接続して使用します。

| AE-TGS8100ピン | 信号 | CoreS3ピン |
| --- | --- | --- |
| 1: VDD | 電源+ | Port A 5V |
| 2: GND | 電源− | Port A GND |
| 3: PULSE | パルス入力 | G2（デジタル出力、Grove黄） |
| 4: OUT | アナログ出力 | G1（アナログ入力、Grove白） |

CoreS3のPort B（G9=PULSE、G8=OUT）でも動作します。サンプルのピンを `port_b_pin2` / `port_b_pin1` に変えてください。

> [!IMPORTANT]
> **対応機種はCoreS3です。** 次の機種では、Grove直結では正しく測れません。
> - **Core2のPort A（G32/G33）**: 本体の基板上に、I2C用の外付けプルアップ抵抗（5.1kΩで3.3Vへ。M5Stack公式のCore2回路図V1.0の「EXT.I2C PULLUP」R59・R60）があります。そのためOUTが約2.75Vに固定され、Rsが実際より大幅に低く出ます。ESP32の内蔵プルアップを無効にしても変わらず、ソフトウェアでは解除できません。
> - **BasicのPort A（G21/G22）**: ADCに対応していないピンです。

> [!NOTE]
> Port AはM5Stackでは本来I2C用端子ですが、CoreS3ではGPIO直結用として使用できます。

### センサー抵抗（Rs）の計算式

```
Rs = (Vc − Vout) / Vout × R1   [kΩ]   （Vc = 3.0V, R1 = 10kΩ、いずれもモジュール内蔵定数）
```

```cpp
float voltage = analogReadMilliVolts(OUT_PIN) / 1000.0f;
float rs_kohm = (3.0f - voltage) / voltage * 10.0f;
```

---

### 使い始めの注意

初めて使うとき、または長く通電しなかった場合は、Rsが低い値（数kΩ）から始まり、数分〜20分かけてゆっくり上昇して安定します（秋月電子の資料より）。安定してから再起動すると、正しい基準値（R0）で測定できます。

---

## 想定用途

- 室内空気質モニター
- タバコ・調理臭検知
- 換気タイミング通知
- VOC濃度トレンドの可視化

---

## Examples

本リポジトリにはサンプルを用意しています。各サンプルはそれぞれ独立したPlatformIOプロジェクトです。

### BasicRead

ヒーターパルス駆動（周期1秒・duty比0.2%）とRs算出を行い、シリアル・画面に出力する最小構成のサンプル。

### AirQualityMonitor

起動後1分間の平均Rsをベースラインとして記録し、現在値とのRs比（%）をグラフ付きで画面表示するサンプル。

---

## 購入先

[スイッチサイエンス](https://www.switch-science.com/collections/all/cat:%E3%82%B9%E3%82%A4%E3%83%83%E3%83%81%E3%82%B5%E3%82%A4%E3%82%A8%E3%83%B3%E3%82%B9%E3%83%9E%E3%83%BC%E3%82%B1%E3%83%83%E3%83%88%E3%83%97%E3%83%AC%E3%82%A4%E3%82%B9%EF%BC%88%E5%A7%94%E8%A8%97%E5%95%86%E5%93%81%EF%BC%89_XMAKERS)

[BASE](https://xmakers.base.shop/items/153501457?utm_source=github&utm_medium=referral&utm_campaign=tgs8100&utm_content=readme)

---

## ライセンス

[MIT License](LICENSE)