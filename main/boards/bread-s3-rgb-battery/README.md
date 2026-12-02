# bread-s3-rgb-battery

Board tùy chỉnh cho Xiaozhi AI: **ESP32-S3 N16R8 + INMP441 + MAX98357A + 2 LED RGB 4 chân**, chạy pin Li-ion 1S.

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
| LED1 – trạng thái | R / G / B | GPIO8 / GPIO9 / GPIO10 |
| LED2 – pin + giọng nói | R / G / B | GPIO11 / GPIO12 / GPIO13 |
| Đo pin | VBAT → 100k → **GPIO1** → 100k → GND | ADC1 kênh 0 |
| Nguồn | LDO 3.3V (ME6211 / RT9080 / HT7833) | chân **3V3** của board |
| Nút | BOOT có sẵn trên DevKit | GPIO0 |

Điện trở LED: đỏ 150Ω, xanh lá / xanh dương 68Ω.
Chân chung LED: nối **3V3** nếu anode chung, **GND** nếu cathode chung. Đổi
`RGB_LED_COMMON_ANODE` trong `config.h` cho khớp.

Không dùng GPIO35/36/37 (PSRAM octal của bản N16R8).

## Đèn

**LED1 – trạng thái AI**

| Trạng thái | Màu |
|---|---|
| Khởi động / cài WiFi / kết nối | xanh dương nhấp nháy |
| Chờ | xanh dương rất mờ |
| Đang nghe | xanh lá |
| Đang nói | tím |
| Cập nhật / kích hoạt | cam nhấp nháy |
| Lỗi | đỏ |

**LED2 – báo pin + điều khiển bằng giọng nói**

- Mặc định báo pin: xanh lá > 50%, vàng 20–50%, đỏ nhấp nháy < 20%.
- Công cụ MCP cho AI:
  - `self.light.set_color` – "bật đèn màu tím", "đèn xanh dương 30%"
  - `self.light.turn_off` – "tắt đèn"
  - `self.light.show_battery` – "cho đèn báo pin lại"
  - `self.battery.get_level` – "pin còn bao nhiêu?"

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
