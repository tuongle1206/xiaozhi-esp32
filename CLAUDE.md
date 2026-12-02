# Xiaozhi AI – board tùy chỉnh bread-s3-rgb-battery

Fork của https://github.com/78/xiaozhi-esp32 với một board riêng:
**ESP32-S3 N16R8 + INMP441 + MAX98357A + 2 LED RGB 4 chân, chạy pin Li-ion 1S.**

Trả lời người dùng bằng tiếng Việt.

## Code của board

Toàn bộ nằm trong `main/boards/bread-s3-rgb-battery/`:

- `config.h` – sơ đồ chân, kiểu LED (anode/cathode chung), ngưỡng pin
- `bread_s3_rgb_battery_board.cc` – class board (I2S simplex, nút BOOT, pin, LED)
- `rgb_led.h` – driver 1 LED RGB bằng LEDC (timer 2, 3 kênh/LED)
- `status_led.h` – LED1 hiển thị trạng thái AI (kênh LEDC 2–4)
- `aux_light.h` – LED2: báo pin + công cụ MCP `self.light.*`, `self.battery.get_level` (kênh LEDC 5–7)
- `README.md` – sơ đồ đấu dây

Board được đăng ký trong `main/Kconfig.projbuild` (`BOARD_TYPE_BREAD_S3_RGB_BATTERY`)
và `main/CMakeLists.txt`.

## Ràng buộc phần cứng

- Không dùng GPIO35/36/37 (PSRAM octal).
- Đang dùng: 0, 1 (ADC pin), 4, 5, 6 (mic), 8–13 (LED), 38, 40, 42 (loa).
- Không sửa các board có sẵn khác; chỉ sửa trong thư mục board này.

## Build

Wake word dùng "Hi Lily" (`wn9_hilili_tts`); luôn truyền `--wake-word`, nếu không script tự chọn "Hi ESP".

Cần ESP-IDF v6.0.1+ (khuyên `release/v6.1`).

```bash
python scripts/build.py bread-s3-rgb-battery --language vi-VN --wake-word wn9_hilili_tts
idf.py -p COMx flash monitor
```
