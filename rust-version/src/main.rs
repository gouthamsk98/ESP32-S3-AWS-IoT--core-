use std::thread;
use std::time::Duration;

use anyhow::Result;
use log::{info, warn, error};

use esp_idf_svc::eventloop::EspSystemEventLoop;
use esp_idf_svc::hal::gpio::PinDriver;
use esp_idf_svc::hal::peripherals::Peripherals;
use esp_idf_svc::mqtt::client::{EspMqttClient, MqttClientConfiguration, EventPayload};
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use esp_idf_svc::tls::X509;
use esp_idf_svc::wifi::{BlockingWifi, ClientConfiguration, Configuration, EspWifi};

const WIFI_SSID: &str = "ZTE_2.4G_ED6L92";
const WIFI_PASS: &str = "teRi9kkQ";
const AWS_ENDPOINT: &str = "a2luwggoioc93b-ats.iot.ap-south-1.amazonaws.com";
const CLIENT_ID: &str = "esp32s3-prototype";
const PUB_TOPIC: &str = "esp32/pub";
const SUB_TOPIC: &str = "esp32/sub";

const ROOT_CA: &str = concat!(include_str!("../../certs/AmazonRootCA1.pem"), "\0");
const DEVICE_CERT: &str = concat!(include_str!("../../certs/device-cert.pem"), "\0");
const PRIVATE_KEY: &str = concat!(include_str!("../../certs/private.pem.key"), "\0");

fn wifi_connect(
    wifi: &mut BlockingWifi<EspWifi<'static>>,
) -> Result<()> {
    wifi.set_configuration(&Configuration::Client(ClientConfiguration {
        ssid: WIFI_SSID.try_into().unwrap(),
        password: WIFI_PASS.try_into().unwrap(),
        ..Default::default()
    }))?;

    wifi.start()?;
    info!("Wi-Fi started, connecting to {}...", WIFI_SSID);

    wifi.connect()?;
    wifi.wait_netif_up()?;

    let ip_info = wifi.wifi().sta_netif().get_ip_info()?;
    info!("Connected! IP: {:?}", ip_info.ip);

    Ok(())
}

fn main() -> Result<()> {
    esp_idf_svc::sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();

    info!("ESP32-S3 AWS IoT Demo (Rust)");

    let peripherals = Peripherals::take()?;
    let sysloop = EspSystemEventLoop::take()?;
    let nvs = EspDefaultNvsPartition::take()?;

    // LED on GPIO2
    let mut led = PinDriver::output(peripherals.pins.gpio2)?;
    led.set_low()?;

    // Wi-Fi
    let mut wifi = BlockingWifi::wrap(
        EspWifi::new(peripherals.modem, sysloop.clone(), Some(nvs))?,
        sysloop,
    )?;
    wifi_connect(&mut wifi)?;

    // MQTT with TLS mutual auth
    let broker_url = format!("mqtts://{}:8883", AWS_ENDPOINT);

    let mqtt_config = MqttClientConfiguration {
        client_id: Some(CLIENT_ID),
        server_certificate: Some(X509::pem_until_nul(ROOT_CA.as_bytes())),
        client_certificate: Some(X509::pem_until_nul(DEVICE_CERT.as_bytes())),
        private_key: Some(X509::pem_until_nul(PRIVATE_KEY.as_bytes())),
        ..Default::default()
    };

    let mut client = EspMqttClient::new_cb(&broker_url, &mqtt_config, move |event| {
        match event.payload() {
            EventPayload::Connected(_) => {
                info!("Connected to AWS IoT Core");
            }
            EventPayload::Disconnected => {
                warn!("Disconnected from AWS IoT Core");
            }
            EventPayload::Received { topic, data, .. } => {
                let topic = topic.unwrap_or("unknown");
                let msg = std::str::from_utf8(data).unwrap_or("<binary>");
                info!("Received on {}: {}", topic, msg);
            }
            EventPayload::Error(e) => {
                error!("MQTT error: {}", e);
            }
            _ => {}
        }
    })?;

    // Wait for connection, then subscribe
    thread::sleep(Duration::from_secs(3));
    client.subscribe(SUB_TOPIC, esp_idf_svc::mqtt::client::QoS::AtLeastOnce)?;
    info!("Subscribed to {}", SUB_TOPIC);
    led.set_high()?;

    // Publish loop
    let mut msg_id: u32 = 0;
    loop {
        let payload = format!(
            r#"{{"device":"esp32s3","msg_id":{},"status":"online"}}"#,
            msg_id
        );

        match client.enqueue(
            PUB_TOPIC,
            esp_idf_svc::mqtt::client::QoS::AtLeastOnce,
            false,
            payload.as_bytes(),
        ) {
            Ok(_) => info!("Published to {}: {}", PUB_TOPIC, payload),
            Err(e) => {
                warn!("Publish failed: {}", e);
                led.set_low()?;
            }
        }

        msg_id += 1;
        thread::sleep(Duration::from_secs(5));
    }
}
