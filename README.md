# T-Embed CC1101 Plus 멀티툴 펌웨어

LILYGO T-Embed CC1101 (Plus 포함)용 펌웨어입니다.
ESP32-S3, CC1101, ST7789, 엔코더, PN532, IR, WS2812를 사용합니다.

## 메뉴

| 메뉴 | 기능 |
| --- | --- |
| Sub-GHz → Spectrum | 중심 ±15 MHz를 45개 막대로 표시합니다. 피크 홀드 선이 함께 그려집니다. |
| Sub-GHz → Analyzer | 한 주파수의 RSSI를 2초간 그래프로 보여 줍니다. 50 kHz 단위로 맞춥니다. |
| Sub-GHz → Listen (raw) | 패킷 모드로 수신하고 RSSI/LQI와 HEX 데이터를 보여 줍니다. |
| Sub-GHz → Record / Replay | OOK 신호를 에지 시간으로 기록하고 같은 신호를 다시 송신합니다. |
| Sub-GHz → Band | 300-348 / 387-464 / 779-928 MHz 전환. 안테나 스위치도 함께 바뀝니다. |
| Sub-GHz → SD .sub files | SD 카드의 Flipper `.sub` 파일을 골라 송신합니다. Princeton, CAME, GateTX, Linear, RAW를 지원합니다. |
| Sub-GHz → Save record | 마지막으로 기록한 신호를 Flipper RAW `.sub` 파일로 저장합니다. SD에 `/ext`가 있으면 `/ext/subghz/rec_NNN.sub`에 씁니다. |
| 2.4 GHz → Scanner | 126개 채널(2400-2525 MHz)의 에너지를 막대로 보여 줍니다. RPD 비트를 8번 샘플링합니다. |
| 2.4 GHz → Sniffer | 한 채널에서 2 Mbps 패킷을 받아 HEX로 보여 줍니다. 주소 4종을 고를 수 있습니다. |
| 2.4 GHz → Send test | 채널에 32바이트 시험 패킷을 보내고 ACK 여부를 보여 줍니다. |
| 2.4 GHz → Info | nRF24 연결 방법을 보여 줍니다. |
| NFC → Read card | ISO14443A, ISO14443B, FeliCa 212/424, Jewel 카드의 UID, ATQA, SAK, 종류를 보여 줍니다. 0.7초마다 다시 읽습니다. |
| NFC → NTAG pages | NTAG/Ultralight 페이지 0-15를 읽어 HEX로 보여 줍니다. |
| NFC → Write NTAG text | NTAG/Ultralight 페이지 4부터 NDEF 텍스트를 씁니다. 문구 3개 중에 고릅니다. |
| NFC → Save .nfc | 마지막으로 읽은 카드를 Flipper NFC 버전 4 `.nfc` 파일로 저장합니다. NTAG/Ultralight는 전체 페이지 덤프를 저장합니다. `/ext/nfc/card_NNN.nfc`를 씁니다. |
| NFC → Flipper .nfc | SD의 `.nfc` 파일을 열어 UID, ATQA, SAK, 블록 0을 보여 줍니다. |
| NFC → Emulate UID | 마지막 UID로 ISO14443A 카드를 흉내 냅니다. 최대 30초, 버튼으로 중지합니다. |
| NFC → 125 kHz info | 125 kHz를 지원하지 않는 이유를 보여 줍니다. |
| IR → Send preset | NEC 코드 5개를 송신합니다. |
| IR → Send learned | 배운 코드를 다시 송신합니다. |
| IR → Learn | 리모컨 신호를 받아 NEC, NECext, Samsung32의 주소/명령을 해독합니다. |
| IR → Learn raw | 어떤 리모컨 신호든 펄스 시간을 그대로 배웁니다(raw). |
| IR → Save learned .ir | 배운 코드를 Flipper `.ir` 파일로 저장합니다. parsed와 raw를 모두 저장합니다. `/ext/infrared/learned_NNN.ir`를 씁니다. |
| IR → SD .ir files | SD 카드의 Flipper `.ir` 파일을 열고 신호를 골라 송신합니다. `/ext/infrared/assets`도 찾습니다. |
| WiFi | 주변 AP 목록입니다. 엔코더로 고르고 누르면 상세 화면(채널, 인증, MAC, 채널별 AP 수 그래프)을 보여 줍니다. 길게 누르면 다시 스캔합니다. |
| Pwnagotchi | WiFi 모니터 모드로 주변 AP를 수집하고 WPA/WPA2 4-way 핸드셰이크(EAPOL)를 잡아 SD 카드에 PCAP으로 저장합니다. 채널 호핑(1-13)과 디오프 공격을 켜고 끌 수 있습니다. |
| BLE | 3초간 BLE 기기를 찾아 이름, 주소, RSSI를 보여 줍니다. 누르면 다시 스캔합니다. |
| Files | SD 카드 파일 탐색기입니다. 폴더 이동과 파일 삭제가 됩니다. |
| LED | 8개 WS2812: 끔 / 배터리 표시 / 무지개 / 흰색 |
| Settings | 밝기, 대역, 메뉴 소리, 자동 꺼짐(안 함/30/60/120/300초), 스피커 시험, 마이크 레벨 |
| Info | 펌웨어, CC1101, PN532, 대역, 배터리, 힙/PSRAM, 충전 상태 |
| Power off | 전원 래치를 내려 기기를 끕니다. |

## 조작

- 엔코더 회전: 메뉴 이동, 주파수 조정 (스펙트럼 0.5 MHz, 분석기 50 kHz)
- 엔코더 버튼 짧게: 선택 / 실행
- 엔코더 버튼 길게: 메뉴로 나가기
- 유저 버튼(IO6): 메뉴로 나가기, Record 화면에서는 재생

## 빌드와 업로드

```bash
pio run                 # 빌드
pio run -t upload       # USB 업로드
pio device monitor      # 시리얼 로그 115200
```

결과물: `.pio/build/t-embed-cc1101-plus/firmware.bin`

## 핀

| 기능 | GPIO |
| --- | --- |
| 전원 래치(PWR_EN) | 15 (HIGH 유지) |
| 공용 SPI SCK / MOSI / MISO | 11 / 9 / 10 |
| LCD CS / DC / BL | 41 / 16 / 21 |
| CC1101 CS / GDO0 / GDO2 | 12 / 3 / 38 |
| CC1101 안테나 SW1 / SW0 | 47 / 48 (315: 1,0 / 434: 1,1 / 868·915: 0,1) |
| 엔코더 A / B / 버튼 | 4 / 5 / 0 |
| 유저 버튼 | 6 |
| IR TX / RX | 2 / 1 |
| WS2812 데이터 | 14 (8개) |
| I2C SDA / SCL | 8 / 18 (BQ27220 0x55, PN532 0x24) |
| SD CS | 13 (Flipper 파일 읽기) |
| nRF24 CS / CE | 44 / 43 (확장 모듈, 보드에 없음) |

## Flipper Zero 파일 호환

Flipper Zero의 SD 카드 폴더 구조를 그대로 씁니다.

```
/ext/subghz/*.sub
/ext/infrared/*.ir
/ext/nfc/*.nfc
```

- 예전 폴더(`/subghz`, `/ir`, `/nfc`)와 SD 루트도 함께 찾습니다.
- SD 카드에 `/ext` 폴더가 있으면 새 파일도 `/ext/subghz`, `/ext/infrared`, `/ext/nfc`에 저장합니다. `/ext`가 없으면 `/subghz`, `/ir`, `/nfc`를 만듭니다.
- `.sub` 파일: `Frequency`, `Preset`, `Custom_preset_data`, `Protocol`, `Bit`, `Key`, `TE`, `Guard_time`, `Repeat`, `RAW_Data` 항목을 읽습니다.
- RAW 파일은 `RAW_Data` 값을 에지 시간으로 바꿔 그대로 송신합니다. 양수는 반송파 켜짐, 음수는 꺼짐입니다. 최대 3000개 에지까지 사용합니다.
- Key 파일은 `Princeton`(PT2262), `CAME`, `GateTX`, `Linear`를 지원합니다. Princeton은 키 비트를 MSB부터 보내고, 정지 비트 1TE, 가드 타임 `Guard_time`×TE(기본 30)를 `Repeat`(기본 10)회 반복합니다.
- `Preset`이 `2FSK`이고 커스텀 프리셋 데이터가 없으면 송신하지 않고 "FSK preset unsupported"를 표시합니다. OOK로 보내면 의미가 없기 때문입니다.
- `Custom_preset_data`가 있으면 CC1101 레지스터와 PA 테이블을 그대로 적용합니다.
- OOK 송신 설정은 Flipper의 `Ook650Async` 프리셋과 같은 레지스터 값을 씁니다.
- `Save record`는 Flipper RAW 형식(`Filetype: Flipper SubGhz RAW File`, `RAW_Data` 한 줄에 512개 이하, 양수/음수 교대)으로 씁니다.
- `.ir` 파일: `parsed` 형식과 `raw` 형식(주파수와 `data` 값)을 송신합니다. `parsed` 프로토콜은 `NEC`, `NECext`, `NEC42`, `NEC42ext`, `Samsung32`, `RC5`, `RC6`, `SIRC`, `SIRC15`, `SIRC20`, `Kaseikyo`, `RCA`, `Pioneer`입니다. `Learn raw`와 `Save learned .ir`로 만든 `raw` 파일도 Flipper에서 열 수 있습니다.
- `.nfc` 파일: Flipper NFC 버전 4 파일을 읽습니다. 저장은 `ISO14443-3A`, `ISO14443-3B`, `Mifare Classic`, `NTAG/Ultralight` 형식을 씁니다. `Mifare Classic`은 블록 0만 일부를 알고 나머지를 `??`로 적습니다.
- NTAG/Ultralight는 `GET_VERSION`으로 종류(NTAG213/215/216 등)를 확인하고 전체 페이지를 읽어 Flipper `.nfc` 파일로 저장합니다. 서명/카운터/테어링 값은 0으로 적습니다. `GET_VERSION`을 지원하지 않는 오래된 Ultralight는 `ISO14443-3A`(UID, ATQA, SAK)로 저장합니다.
- ISO14443-4A 카드는 `ISO14443-3A`로 저장합니다. FeliCa와 Jewel은 덤프 데이터가 필요해서 `.nfc` 저장을 하지 않습니다.
- Flipper의 `.fap` 앱 파일은 이 기기에서 실행할 수 없습니다. Flipper는 ARM CPU를 쓰고 이 기기는 ESP32-S3를 씁니다. 파일과 폴더 구조만 맞춥니다.
- 목록은 폴더당 24개까지 보여 줍니다.

## 2.4 GHz (nRF24)

이 보드에는 nRF24 칩이 없습니다. GPIO43/44에 확장 모듈을 연결해야 합니다.

| nRF24 핀 | 보드 핀 |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SCK | 11 |
| MISO | 10 |
| MOSI | 9 |
| CSN | 44 |
| CE | 43 |
| IRQ | 연결하지 않음 (폴링 사용) |

- GPIO43/44는 UART0 TX/RX입니다. nRF24를 쓰면 UART 콘솔이 꺼집니다. USB 시리얼은 그대로 동작합니다.
- 모듈이 없으면 화면에 `nRF24 not found`가 나옵니다.
- Scanner는 RPD 비트만 씁니다. 그래서 신호 세기를 정확히 재지 못하고, -64 dBm보다 센 신호가 있는지만 봅니다.
- Sniffer는 주소 폭을 2바이트로 줄이고 CRC를 끕니다. 그래서 패킷 앞 2바이트가 고른 주소와 같을 때만 잡힙니다. 모든 패킷을 잡지는 못합니다.

## 125 kHz 지원

이 보드에는 PN532만 있습니다. PN532는 13.56 MHz 전용입니다. 그래서 125 kHz(EM4100, HID Prox)는 읽지 못합니다.
125 kHz가 필요하면 외부 리더 모듈을 따로 붙여야 합니다.

PN532는 ISO15693(NFC-V)도 리더 모드에서 지원하지 않습니다. ISO14443A/B, FeliCa, Jewel만 됩니다.

## 파서 시험

Flipper 파일 파서는 PC에서 시험할 수 있습니다. SD 카드나 기기가 필요 없습니다.

```bash
./tests/run_host_test.sh
```

`tests/samples/`의 `.sub`/`.ir`/`.nfc` 파일로 Princeton/CAME/GateTX/Linear 펄스열, Flipper RAW 저장/읽기, IR 프로토콜 타이밍 변환, NEC/NECext/Samsung32 해독, PN532 프레임, `.nfc` 읽기/쓰기, 잘림 처리를 검사합니다.

## 알아 둘 점

- 엔코더 버튼은 GPIO0(BOOT)입니다. 부팅할 때 이 버튼을 누르고 있으면 다운로드 모드로 들어갑니다.
- 엔코더 방향이 반대로 느껴지면 `include/board.h`의 `ENCODER_INVERT`를 1로 바꾸세요.
- 디스플레이와 CC1101은 HSPI 버스를 공유합니다. TFT_eSPI의 SPI 객체를 그대로 씁니다.
- CC1101 드라이버는 `src/cc1101.cpp`에 레지스터 단위로 구현했습니다. RSSI를 상태 레지스터에서 직접 읽으므로 스펙트럼 스캔이 됩니다.
- Record / Replay는 OOK 전용입니다. FSK 신호는 Spectrum과 Listen으로만 볼 수 있습니다.
- IR 송신은 NEC, NECext, Samsung32를 지원합니다. Nice FloR-S 등 다른 Sub-GHz 프로토콜은 Flipper와 같이 송신하지 못합니다(수신 전용).
- WiFi와 BLE는 스캔만 합니다. 연결, 공격 기능은 넣지 않았습니다.
- Files에서 파일 이름 변경은 넣지 않았습니다. 글자 입력 화면이 없기 때문입니다.
- 자동 꺼짐은 딥슬립을 씁니다. 깨우려면 엔코더 버튼을 누르세요.
- NTAG 쓰기는 페이지 4부터 NDEF 텍스트를 씁니다. 카드가 NDEF 형식이 아니거나 쓰기 금지면 실패합니다.
- 마이크(PDM)와 스피커(I2S)는 소리 크기/재생을 보정하지 않았습니다.
- 휴대폰에서 NDEF 텍스트를 읽으려면 카드에 NDEF TLV가 하나만 있어야 합니다. 기존 NDEF가 있으면 덮어씁니다.
- SD 카드는 Flipper 파일 읽기/저장, 파일 탐색기, Info 표시에 씁니다.
- NTAG/Ultralight `.nfc`에는 서명과 카운터/테어링 값이 0으로 들어갑니다. ISO14443-4A는 UID, ATQA, SAK만 들어가고 `ISO14443-3A`로 열립니다.
- `Learn raw`는 IR 수신 핀의 모든 에지(마크/스페이스)를 최대 512개까지 기록합니다. 리모컨을 한 번 누르고 250 ms 기다리면 학습이 끝납니다.
