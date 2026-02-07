idf_component_register(
    SRCS "aws_iot_demo.c" "wifi.c" "mqtt.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES
        "${PROJECT_DIR}/../certs/AmazonRootCA1.pem"
        "${PROJECT_DIR}/../certs/device-cert.pem"
        "${PROJECT_DIR}/../certs/private.pem.key"
)
