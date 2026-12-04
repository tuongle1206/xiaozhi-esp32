# bread-s3-rgb-battery

Board tùy chỉnh cho Xiaozhi AI: **ESP32-S3 N16R8 + INMP441 + MAX98357A + 7 LED WS2812B**, chạy pin Li-ion 1S.

## Sơ đồ chân

| Linh kiện | Chân linh kiện | ESP32-S3 |
|---|---|---|
| INMP441 | VDD / GND | 3V3 / GND |
| | WS / SCK / SD | GPIO4 / GPIO5 / GPIO6 |
| | L/R | GND |
| MAX98357A | VIN | **cực + pin** (không qua hạ áp) |
| | GND | GND |
| | DIN / BCLK / LRC | GPIO38 / GPIO40 / GPIO42 |
| | SD, GAIN | bỏ trống (9 dB) |
| WS2812B (7 bóng) | DIN bóng 1 | GPIO8, qua điện trở 330Ω |
| | VDD | cực + pin, qua MOSFET (xem dưới) |
| | GND | GND |
| Cắt nguồn LED | cực B của NPN | GPIO9, qua điện trở 4.7k |
| Đo pin | VBAT → 100k → **GPIO10** → 100k → GND | ADC1 kênh 9 |
| Nguồn | LDO 3.3V (ME6211 / RT9080 / HT7833) | chân **3V3** của board |
| Nút | BOOT có sẵn trên DevKit | GPIO0 |

### Mạch cắt nguồn LED

Cần 1 MOSFET **kênh P** loại logic (AO3401, SI2301...) và 1 transistor **NPN** (S8050, 2N3904, MMBT3904...).

| Từ | Đến |
|---|---|
| Cực + pin (sau công tắc) | S của MOSFET |
| D của MOSFET | VDD của dải LED |
| G của MOSFET | C của NPN; thêm 100k từ G lên S |
| E của NPN | GND |
| B của NPN | GPIO9 qua 4.7k; thêm 100k từ B xuống GND |

Tụ 100µF đặt giữa VDD và GND của dải, phía sau MOSFET. GPIO9 mức cao = LED có nguồn.
Không nối thẳng GPIO vào G của MOSFET: 3.3V không đủ để tắt hẳn khi pin 4.2V.
Không cắt đường GND của LED: dòng vẫn rò qua dây dữ liệu.

Không dùng GPIO35/36/37 (PSRAM octal của bản N16R8).

## Đèn

**Vòng tròn (bóng 1–5) – trạng thái AI**

| Trạng thái | Hiệu ứng |
|---|---|
| Khởi động / kết nối | điểm xanh dương chạy vòng |
| Cài WiFi | xanh dương nhấp nháy |
| Chờ | 1 bóng xanh dương rất mờ, tắt sau 30 giây |
| Đang nghe | sóng biển: xanh ngọc và xanh dương trôi quanh vòng, nói càng to càng sáng |
| Đang phát tiếng (nhạc, giọng AI) | nháy theo âm thanh: sáng theo trống, đổi màu theo âm trung |
| Đang nói nhưng loa im, hoặc đã tắt nháy theo nhạc | tím, nhịp thở |
| Kích hoạt | cam nhấp nháy |
| Cập nhật | điểm cam chạy vòng |
| Lỗi | đỏ nhấp nháy chậm |

**Đoạn nhỏ (bóng 6–7) – báo pin + điều khiển bằng giọng nói**

- Mặc định báo pin: 2 bóng xanh lá > 50%, 1 bóng vàng 20–50%, 1 bóng đỏ nhấp nháy < 20%.
- Đang phát tiếng: nháy theo âm cao; pin < 20% thì vẫn báo pin.
- Chờ quá 30 giây thì tắt; pin < 20% vẫn chớp đỏ mỗi 5 giây.
- Lệnh bật/tắt đèn chỉ có hiệu lực trong lần trò chuyện đó. Khi vào chế độ chờ và khi thức dậy, đèn về mặc định (báo pin).
- Công cụ MCP cho AI:
  - `self.light.set_color` – "bật đèn màu tím", "bật hết đèn màu trắng"
  - `self.light.set_effect` – "đèn cầu vồng", "đèn nhịp thở"
  - `self.light.turn_off` – "tắt đèn"
  - `self.light.show_battery` – "cho đèn báo pin lại"
  - `self.light.set_music_mode` – "tắt đèn nháy theo nhạc" (nhớ cả khi tắt máy)
  - `self.battery.get_level` – "pin còn bao nhiêu?"

Khi bật cả dải, vòng tròn làm đèn thay cho hiệu ứng nghe/nói.
Khi cả 7 bóng tắt, nguồn LED bị cắt. Cả dải được giới hạn khoảng 150 mA.

## Ngủ sâu (tiết kiệm pin)

- Chờ 10 phút (`DEEP_SLEEP_TIMEOUT_S` trong `config.h`) mà không trò chuyện, không phát tiếng thì máy ngủ sâu.
- Khi ngủ: tắt WiFi, mic, wake word; dải LED bị cắt nguồn. Gọi "Hi Lily" sẽ **không** đánh thức được.
- **Bấm BOOT** để đánh thức: máy khởi động lại, kết nối WiFi rồi về chế độ chờ (lần bấm này không vào chế độ cài WiFi).
- Lúc ngủ, dòng còn lại chủ yếu do LDO, đèn nguồn trên DevKit và MAX98357A (VIN nối thẳng pin).

## Biên dịch và nạp

Cần ESP-IDF v6.0.1 trở lên (khuyên dùng nhánh `release/v6.1`).

```bash
idf.py set-target esp32s3
idf.py menuconfig    # Xiaozhi Assistant -> Board Type -> Bread S3 RGB Battery
                     # Wake Word Implementation Type -> Wakenet model with AFE
                     # ESP Speech Recognition -> Load Multiple Wake Words -> Hi Lily
idf.py build
idf.py -p COMx flash monitor
```

Hoặc dùng script của dự án:

```bash
python scripts/build.py bread-s3-rgb-battery --language vi-VN --wake-word wn9_hilili_tts
```

Wake word: **"Hi Lily"**. Phải truyền `--wake-word` mỗi lần build; nếu bỏ qua, script
tự chọn "Hi ESP". Đặt trong `config.json` không có tác dụng vì tham số dòng lệnh ghi đè.

Ngắt pin (công tắc) khi cắm USB để nạp code.

## Server

Board trỏ tới server tự host `xiaozhi-esp32-server` qua `CONFIG_OTA_URL` trong `config.json`:

- OTA: `http://10.0.0.6:8003/xiaozhi/ota/`
- WebSocket (server trả về qua OTA): `ws://10.0.0.6:8100/xiaozhi/v1/`
