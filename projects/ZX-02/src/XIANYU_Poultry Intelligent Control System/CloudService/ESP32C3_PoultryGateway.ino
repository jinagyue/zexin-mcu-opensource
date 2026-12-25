#include <WiFi.h>
#include <PubSubClient.h>

static const char *WIFI_SSID = "YOUR_WIFI_SSID";
static const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

static const char *MQTT_HOST = "broker.emqx.io";
static const uint16_t MQTT_PORT = 1883;
static const char *MQTT_CLIENT_ID = "poultry-gateway-001";
static const char *MQTT_USERNAME = "";
static const char *MQTT_PASSWORD = "";

static const char *TOPIC_TELEMETRY = "poultry/device001/telemetry";
static const char *TOPIC_COMMAND = "poultry/device001/command";
static const char *TOPIC_GATEWAY = "poultry/device001/gateway";

static const int STM32_UART_RX_PIN = 20;
static const int STM32_UART_TX_PIN = 21;
static const uint32_t STM32_UART_BAUD = 115200;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

String stm32Line;
bool wifiReported = false;
unsigned long lastGatewayPing = 0;

static void reportWifiState(bool connected)
{
  if (connected)
  {
    Serial1.println("WIFI=1");
  }
  else
  {
    Serial1.println("WIFI=0");
  }
}

static void ensureWiFi()
{
  if (WiFi.status() == WL_CONNECTED)
  {
    if (!wifiReported)
    {
      wifiReported = true;
      reportWifiState(true);
    }
    return;
  }

  wifiReported = false;
  reportWifiState(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while ((WiFi.status() != WL_CONNECTED) && (millis() - start < 15000UL))
  {
    delay(250);
  }
}

static void mqttCallback(char *topic, byte *payload, unsigned int length)
{
  (void)topic;

  if (length == 0U)
  {
    return;
  }

  for (unsigned int i = 0; i < length; ++i)
  {
    Serial1.write(payload[i]);
  }
  Serial1.write('\n');
}

static void ensureMqtt()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    return;
  }

  if (mqttClient.connected())
  {
    mqttClient.loop();
    return;
  }

  while (!mqttClient.connected() && (WiFi.status() == WL_CONNECTED))
  {
    bool ok;

    if ((MQTT_USERNAME[0] == '\0') && (MQTT_PASSWORD[0] == '\0'))
    {
      ok = mqttClient.connect(MQTT_CLIENT_ID);
    }
    else
    {
      ok = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD);
    }

    if (ok)
    {
      mqttClient.subscribe(TOPIC_COMMAND);
      mqttClient.publish(TOPIC_GATEWAY, "{\"gateway\":\"online\"}", true);
      break;
    }

    delay(2000);
  }
}

static void publishGatewayPing()
{
  if (!mqttClient.connected())
  {
    return;
  }

  if ((millis() - lastGatewayPing) < 30000UL)
  {
    return;
  }

  lastGatewayPing = millis();
  mqttClient.publish(TOPIC_GATEWAY, "{\"gateway\":\"alive\"}", false);
}

static void handleStm32Serial()
{
  while (Serial1.available() > 0)
  {
    char ch = (char)Serial1.read();

    if ((ch == '\r') || (ch == '\n'))
    {
      if (stm32Line.length() > 0)
      {
        Serial.println(stm32Line);

        if (mqttClient.connected())
        {
          mqttClient.publish(TOPIC_TELEMETRY, stm32Line.c_str());
        }

        stm32Line = "";
      }
    }
    else if (stm32Line.length() < 768U)
    {
      stm32Line += ch;
    }
  }
}

void setup()
{
  Serial.begin(115200);
  Serial1.begin(STM32_UART_BAUD, SERIAL_8N1, STM32_UART_RX_PIN, STM32_UART_TX_PIN);

  WiFi.mode(WIFI_STA);
  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(1024);
  mqttClient.setKeepAlive(30);
}

void loop()
{
  ensureWiFi();
  ensureMqtt();
  handleStm32Serial();
  publishGatewayPing();

  if (mqttClient.connected())
  {
    mqttClient.loop();
  }

  delay(10);
}
