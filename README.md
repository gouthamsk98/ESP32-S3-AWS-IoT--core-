# ESP32-S3 → AWS IoT Core (C & Rust)

Same hardware, same cloud endpoint, two languages. This repo contains a working MQTT client for the ESP32-S3 that authenticates to AWS IoT Core using mutual TLS (X.509 certificates). I built it twice — once in C with ESP-IDF, once in Rust with `esp-idf-svc` — mostly to see where the trade-offs actually land in practice rather than in blog posts.

Both versions do the same thing: connect to Wi-Fi, establish a TLS 1.2 session to AWS IoT, publish a heartbeat JSON every 5 seconds, and subscribe to a command topic. A status LED on GPIO 2 gives you visual feedback for connection state. Nothing fancy, but it covers the fundamentals you'd need for a real device.

> **Note:** This is prototype-grade code. There's no OTA, no provisioning flow, no shadow support. It's meant as a starting point and a side-by-side comparison, not a production template.

## What it does

- **Wi-Fi STA** with retry logic (10 attempts before restart)
- **MQTT over TLS 1.2** — mutual authentication on port 8883
- **Publishes** `{"device":"esp32s3","msg_id":N,"status":"online"}` to `esp32/pub` every 5 s
- **Subscribes** to `esp32/sub` and logs incoming messages over serial
- **LED indicator** on GPIO 2 — high when MQTT is up, low on disconnect
- **Auto-reconnect** on both Wi-Fi and MQTT drops

## Repository layout

```
├── certs/                       # Your AWS IoT certs go here (gitignored)
│   ├── AmazonRootCA1.pem
│   ├── device-cert.pem
│   └── private.pem.key
├── esp-idf-version/             # C implementation (ESP-IDF v5.2+)
│   ├── main/
│   │   ├── aws_iot_demo.c       # app_main entry point
│   │   ├── wifi.c / wifi.h      # STA init + event handler
│   │   ├── mqtt.c / mqtt.h      # Broker connection + pub/sub task
│   │   ├── Kconfig.projbuild    # Wi-Fi creds via menuconfig
│   │   └── CMakeLists.txt
│   ├── CMakeLists.txt
│   └── sdkconfig.defaults
├── rust-version/                # Rust implementation (esp-idf-svc)
│   ├── src/main.rs              # Everything in one file
│   ├── build.rs
│   ├── Cargo.toml
│   ├── rust-toolchain.toml
│   └── sdkconfig.defaults
├── CONTRIBUTING.md
├── LICENSE
└── README.md
```

## Hardware

Tested on a generic ESP32-S3-DevKitC-1 (N8R2). Any ESP32-S3 board with a USB-serial bridge should work — just check your serial port path. The only external connection is the onboard LED on GPIO 2; if your board maps it differently, update `LED_GPIO` / `gpio2` accordingly.

## Prerequisites

You'll need at least one of these toolchains depending on which version you want to build:

**For the C build:**

- [ESP-IDF v5.2+](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/) installed and sourced

**For the Rust build:**

- Xtensa Rust toolchain via [espup](https://github.com/esp-rs/espup): `cargo install espup && espup install --targets esp32s3`
- [espflash](https://github.com/esp-rs/espflash) for flashing: `cargo install espflash`

**AWS side:**

- An AWS IoT Thing registered in your account
- A certificate + private key attached to the Thing with a policy that allows `iot:Connect`, `iot:Publish`, and `iot:Subscribe` on the relevant topics
- Your account's ATS endpoint (find it under _Settings_ in the IoT console)

### Certificates

Download or copy your certs into `certs/` at the project root:

```
certs/AmazonRootCA1.pem       # https://www.amazontrust.com/repository/AmazonRootCA1.pem
certs/device-cert.pem          # From "Create certificate" in AWS IoT Console
certs/private.pem.key          # Downloaded at certificate creation time
```

These are gitignored. Don't commit them.

## Building and flashing

### C (ESP-IDF)

```bash
source ~/esp/v5.2.3/esp-idf/export.sh
cd esp-idf-version

# Set your Wi-Fi SSID and password
idf.py menuconfig
# Navigate to: "AWS IoT Demo Configuration"

idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

### Rust

```bash
source ~/export-esp.sh
cd rust-version

# Edit WIFI_SSID and WIFI_PASS in src/main.rs before building
cargo build
espflash flash --monitor -p /dev/ttyACM0 target/xtensa-esp32s3-espidf/debug/rust-version
```

### Flashing issues

If the port isn't detected or flashing hangs, put the board into download mode manually:

1. Hold **BOOT**
2. Tap **RESET** while still holding BOOT
3. Release **BOOT**
4. Run the flash command
5. Press **RESET** again after flashing to boot normally

This is standard for most ESP32-S3 boards without native USB-JTAG.

## AWS IoT configuration

For reference, here's the setup I used during development:

| Parameter  | Value                                             |
| ---------- | ------------------------------------------------- |
| Thing name | `esp32s3-prototype`                               |
| Client ID  | `esp32s3-prototype`                               |
| Policy     | `esp32s3-policy`                                  |
| Region     | `ap-south-1`                                      |
| Endpoint   | `a2luwggoioc93b-ats.iot.ap-south-1.amazonaws.com` |

Topics:

| Topic       | Direction                            |
| ----------- | ------------------------------------ |
| `esp32/pub` | Device → Cloud (heartbeat every 5 s) |
| `esp32/sub` | Cloud → Device (commands)            |

### Quick verification

Open the [MQTT test client](https://ap-south-1.console.aws.amazon.com/iot/home?region=ap-south-1#/test) in the AWS console. Subscribe to `esp32/pub` — you should see messages arriving within a few seconds of the device booting. Publish a JSON payload to `esp32/sub` and check the serial monitor for the received message.

## Observations and trade-offs

After building both, here's what I actually noticed (your mileage will vary with different IDF/toolchain versions):

|                    | ESP-IDF (C)                          | Rust (esp-idf-svc)                          |
| ------------------ | ------------------------------------ | ------------------------------------------- |
| Binary size        | ~900 KB                              | ~1.3 MB                                     |
| Partition usage    | 86% of 1 MB app partition            | 31% of 4 MB app partition                   |
| Clean build        | ~2 min                               | ~6 min                                      |
| Incremental build  | ~5 s                                 | ~5 s                                        |
| Source complexity  | 6 files, ~180 LOC total              | 1 file, ~130 LOC                            |
| Cert embedding     | `EMBED_TXTFILES` in CMake            | `include_str!()` with null terminator trick |
| Wi-Fi config       | Kconfig (menuconfig)                 | Hardcoded constants                         |
| Error handling     | `ESP_ERROR_CHECK` macros             | `Result<T>` + `?` operator                  |
| Memory safety      | You're on your own                   | Compiler-enforced                           |
| Ecosystem maturity | Extensive examples, official AWS SDK | Growing, fewer AWS-specific references      |
| Debug tooling      | GDB + OpenOCD, well-documented       | GDB + OpenOCD, works but less polished      |

The Rust binary is larger partly because `esp-idf-svc` pulls in more of the IDF than you might use, and the default partition table gives it a 4 MB app slot. The C version is tighter but you're managing memory manually and the modular file structure adds boilerplate. For a project this small, either works fine. For a larger codebase with multiple developers, Rust's type system starts paying for itself pretty quickly.

## Known limitations

- No OTA update support
- No AWS IoT Device Shadow integration
- No fleet provisioning — certs are baked in at build time
- Wi-Fi credentials are either in Kconfig (C) or hardcoded (Rust)
- No power management or deep sleep — the device stays awake and publishing

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for the full text.
