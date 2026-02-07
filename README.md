# ESP32-S3 AWS IoT Core — Dual Prototype

Two implementations of the same AWS IoT MQTT client for **ESP32-S3**, built in both **ESP-IDF (C)** and **Rust (esp-idf-svc)** for comparison.

## Project Structure

```
iot-esp/
├── certs/                      # AWS IoT certificates (gitignored)
│   ├── AmazonRootCA1.pem       # Amazon Root CA
│   ├── device-cert.pem         # Device certificate
│   └── private.pem.key         # Device private key
├── esp-idf-version/            # C/C++ implementation
│   ├── main/
│   │   ├── aws_iot_demo.c      # Entry point
│   │   ├── wifi.c / wifi.h     # Wi-Fi STA with retry logic
│   │   ├── mqtt.c / mqtt.h     # MQTT + TLS mutual auth
│   │   ├── Kconfig.projbuild   # Menuconfig options
│   │   └── CMakeLists.txt      # Component with embedded certs
│   ├── CMakeLists.txt
│   └── sdkconfig.defaults
├── rust-version/               # Rust implementation
│   ├── src/
│   │   └── main.rs             # Wi-Fi + MQTT + TLS (single file)
│   ├── .cargo/config.toml      # Xtensa target config
│   ├── Cargo.toml
│   ├── build.rs
│   └── sdkconfig.defaults
├── .gitignore
└── README.md
```

## Features (Both Implementations)

| Feature | Details |
|---------|---------|
| **Wi-Fi** | STA mode with auto-reconnect |
| **MQTT** | TLS mutual authentication (port 8883) |
| **Publish** | JSON to `esp32/pub` every 5 seconds |
| **Subscribe** | Listen on `esp32/sub`, log received messages |
| **LED** | GPIO 2 — ON when connected, OFF on disconnect |
| **Reconnect** | Automatic on Wi-Fi/MQTT disconnect |

## AWS IoT Core Setup

### Thing & Endpoint

| Resource | Value |
|----------|-------|
| Thing Name | `esp32s3-prototype` |
| Client ID | `esp32s3-prototype` |
| Policy | `esp32s3-policy` |
| Region | `ap-south-1` (Mumbai) |
| Endpoint | `a2luwggoioc93b-ats.iot.ap-south-1.amazonaws.com` |

### MQTT Topics

| Topic | Direction | Description |
|-------|-----------|-------------|
| `esp32/pub` | Device → Cloud | Device publishes status JSON every 5s |
| `esp32/sub` | Cloud → Device | Send commands to device |

### Payload Format

```json
{
  "device": "esp32s3",
  "msg_id": 0,
  "status": "online"
}
```

## Prerequisites

### Tooling

| Tool | Version | Install |
|------|---------|---------|
| ESP-IDF | v5.2+ | [docs.espressif.com](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/) |
| Rust + espup | Xtensa toolchain | `cargo install espup && espup install --targets esp32s3` |
| espflash | 4.x | `cargo install espflash` |
| AWS CLI | v2 | [aws.amazon.com/cli](https://aws.amazon.com/cli/) |

### Certificates

Place your AWS IoT certificates in the `certs/` directory:

```bash
certs/
├── AmazonRootCA1.pem       # https://www.amazontrust.com/repository/AmazonRootCA1.pem
├── device-cert.pem          # From AWS IoT Console → Create certificate
└── private.pem.key          # From AWS IoT Console → Create certificate
```

## Build & Flash

### ESP-IDF (C)

```bash
# Source ESP-IDF environment
source ~/esp/v5.2.3/esp-idf/export.sh

cd esp-idf-version

# Configure Wi-Fi credentials (interactive menu)
idf.py menuconfig
# → "AWS IoT Demo Configuration" → Set SSID & password

# Build
idf.py build

# Flash and monitor (replace PORT with your serial port)
idf.py -p /dev/ttyACM0 flash monitor
```

### Rust

```bash
# Source Rust ESP environment
source ~/export-esp.sh

cd rust-version

# Edit Wi-Fi credentials in src/main.rs:
#   const WIFI_SSID: &str = "your_ssid";
#   const WIFI_PASS: &str = "your_password";

# Build
cargo build

# Flash and monitor
espflash flash --monitor -p /dev/ttyACM0 target/xtensa-esp32s3-espidf/debug/rust-version
```

### Flash Troubleshooting

If the ESP32-S3 doesn't connect for flashing:
1. **Hold BOOT** button
2. **Press RESET** while holding BOOT
3. **Release BOOT**
4. Run the flash command
5. After flashing, press **RESET** to boot normally

## Verify on AWS IoT Console

1. Go to [AWS IoT MQTT Test Client](https://ap-south-1.console.aws.amazon.com/iot/home?region=ap-south-1#/test)
2. **Subscribe** to `esp32/pub` → see device messages arriving every 5s
3. **Publish** to `esp32/sub` with any JSON → see it logged on device serial monitor

## Comparison

| Aspect | ESP-IDF (C) | Rust (esp-idf-svc) |
|--------|-------------|---------------------|
| **Binary size** | ~900 KB | ~1.3 MB |
| **Partition usage** | 86% of 1MB | 31% of 4MB |
| **Build time (clean)** | ~2 min | ~6 min |
| **Build time (incremental)** | ~5 sec | ~5 sec |
| **Source files** | 6 files (modular) | 1 file (main.rs) |
| **Lines of code** | ~180 LOC | ~130 LOC |
| **Cert handling** | EMBED_TXTFILES (binary blob) | `include_str!` + null terminator |
| **Wi-Fi config** | Kconfig menuconfig | Hardcoded constants |
| **Error handling** | ESP_ERROR_CHECK macros | `?` operator + Result type |
| **Memory safety** | Manual (C) | Compiler enforced (Rust) |
| **Community/examples** | Extensive | Growing, fewer AWS IoT examples |
| **AWS SDK** | Official C SDK available | No official SDK, uses esp-idf-svc |
| **Debugging** | GDB + OpenOCD, mature | GDB + OpenOCD, less tooling |

## License

MIT
