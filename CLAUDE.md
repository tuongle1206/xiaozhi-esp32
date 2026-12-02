# Xiaozhi AI – board tùy chỉnh bread-s3-rgb-battery

Fork của https://github.com/78/xiaozhi-esp32 với một board riêng:
**ESP32-S3 N16R8 + INMP441 + MAX98357A + 7 LED WS2812B, chạy pin Li-ion 1S.**

Trả lời người dùng bằng tiếng Việt.

## Code của board

Toàn bộ nằm trong `main/boards/bread-s3-rgb-battery/`:

- `config.h` – sơ đồ chân, chân LED/cắt nguồn LED, giới hạn dòng, ngưỡng pin
- `bread_s3_rgb_battery_board.cc` – class board (I2S simplex, nút BOOT, pin, LED)
- `strip_light.h` – driver 7 WS2812B: bóng 1–5 trạng thái AI, bóng 6–7 pin + công cụ MCP `self.light.*`, `self.battery.get_level`; tự cắt nguồn khi tắt hết
- `README.md` – sơ đồ đấu dây

Board được đăng ký trong `main/Kconfig.projbuild` (`BOARD_TYPE_BREAD_S3_RGB_BATTERY`)
và `main/CMakeLists.txt`.

## Ràng buộc phần cứng

- Không dùng GPIO35/36/37 (PSRAM octal).
- Đang dùng: 0, 4, 5, 6 (mic), 8 (dữ liệu LED), 9 (cắt nguồn LED), 10 (ADC pin), 38, 40, 42 (loa).
- Không sửa các board có sẵn khác; chỉ sửa trong thư mục board này.

## Build

Wake word dùng "Hi Lily" (`wn9_hilili_tts`); luôn truyền `--wake-word`, nếu không script tự chọn "Hi ESP".

Cần ESP-IDF v6.0.1+ (khuyên `release/v6.1`).

```bash
python scripts/build.py bread-s3-rgb-battery --language vi-VN --wake-word wn9_hilili_tts
idf.py -p COMx flash monitor
```
