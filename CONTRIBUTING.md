# Contributing

Thanks for your interest. This is a reference implementation, so contributions should stay focused on the core use case: getting an ESP32-S3 talking to AWS IoT Core over mutual-TLS MQTT.

## Ground rules

- Keep changes small and self-contained. One PR = one concern.
- Test on real hardware before submitting. Simulator-only patches are fine for build fixes but not for connectivity changes.
- Don't commit certificates, keys, or credentials. Ever.
- Follow the existing code style — no reformatting PRs.

## Reporting issues

Open an issue with:

1. Which implementation (C or Rust)
2. ESP-IDF / toolchain version
3. Board revision if relevant
4. Serial monitor log output

## Pull requests

1. Fork and branch from `main`
2. Build and flash both implementations if your change touches shared infrastructure (certs, README, `.gitignore`)
3. Describe what you tested and on which hardware
4. Reference any related issue

## Code style

**C (ESP-IDF):** Follow Espressif conventions — `snake_case`, ESP-IDF logging macros, `ESP_ERROR_CHECK` for non-recoverable errors.

**Rust:** Standard `rustfmt` defaults. Keep dependencies minimal — `esp-idf-svc` already pulls in enough.
