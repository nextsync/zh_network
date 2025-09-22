/*
 * ESP-NOW Energy Monitoring Example
 * Demonstra como medir e otimizar consumo energético
 *
 * FEATURES:
 * 1. Medição de consumo por software (estimativas)
 * 2. Integração com sensor INA219 (medição real)
 * 3. Logs detalhados de energia por operação
 * 4. Modos de economia energética
 * 5. Estatísticas de consumo em tempo real
 */

#include "zh_network.h"
#include "WiFi.h"
#include "esp_wifi.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "driver/adc.h"

// Para medição hardware (opcional)
#ifdef USE_INA219
#include <Wire.h>
#include <Adafruit_INA219.h>
Adafruit_INA219 ina219;
#endif

// ============================================================================
// CONFIGURAÇÃO DE ENERGIA
// ============================================================================

// Configuração do dispositivo
#define DEVICE_TYPE_HUB 0
#define DEVICE_TYPE_NODE 1
#define DEVICE_TYPE DEVICE_TYPE_NODE

// Power Management
#define ENABLE_POWER_OPTIMIZATION true
#define ENABLE_DEEP_SLEEP true
#define SLEEP_DURATION_MS 5000
#define MEASUREMENT_INTERVAL_MS 1000

// ============================================================================
// ESTRUTURAS DE MONITORAMENTO
// ============================================================================

typedef struct
{
    // Timestamps para cálculo de tempo
    uint32_t boot_time;
    uint32_t active_time;
    uint32_t sleep_time;
    uint32_t tx_time;
    uint32_t rx_time;

    // Contadores de operações
    uint32_t packets_sent;
    uint32_t packets_received;
    uint32_t wake_up_count;

    // Estimativas de consumo (mAh)
    float total_energy_consumed;
    float tx_energy;
    float rx_energy;
    float idle_energy;
    float sleep_energy;

    // Medições hardware (se disponível)
    float current_ma;
    float voltage_v;
    float power_mw;

    // Configuração de potência
    int8_t tx_power_dbm;
    bool sleep_enabled;

} energy_monitor_t;

typedef struct
{
    char operation[20];
    float energy_cost_mah;
    uint32_t duration_ms;
    uint32_t timestamp;
} energy_log_entry_t;

// ============================================================================
// VARIÁVEIS GLOBAIS DE ENERGIA
// ============================================================================

energy_monitor_t energy_stats = {0};
energy_log_entry_t energy_log[100];
uint8_t energy_log_index = 0;

// Constantes de consumo típico ESP32 (mA)
const float CURRENT_ACTIVE = 160.0;    // Modo ativo com WiFi
const float CURRENT_TX = 240.0;        // Transmissão
const float CURRENT_RX = 100.0;        // Recepção
const float CURRENT_IDLE = 20.0;       // Idle com WiFi ativo
const float CURRENT_LIGHT_SLEEP = 0.8; // Light sleep
const float CURRENT_DEEP_SLEEP = 0.01; // Deep sleep

uint8_t my_mac[6];
uint32_t last_energy_update = 0;
uint32_t operation_start_time = 0;

// ============================================================================
// FUNÇÕES DE MONITORAMENTO DE ENERGIA
// ============================================================================

void energy_monitor_init()
{
    energy_stats.boot_time = millis();
    energy_stats.tx_power_dbm = 20; // Padrão
    energy_stats.sleep_enabled = ENABLE_DEEP_SLEEP;

    Serial.println("=== ENERGY MONITOR INITIALIZED ===");

#ifdef USE_INA219
    if (ina219.begin())
    {
        Serial.println("INA219 sensor found - Hardware monitoring enabled");
        ina219.setCalibration_32V_2A(); // Configurar para ESP32
    }
    else
    {
        Serial.println("INA219 not found - Using software estimation only");
    }
#else
    Serial.println("Using software energy estimation");
#endif

    // Configurar power management
    if (ENABLE_POWER_OPTIMIZATION)
    {
        configure_power_management();
    }

    print_energy_config();
}

void configure_power_management()
{
    // Configurar frequência dinâmica
    esp_pm_config_esp32_t pm_config = {
        .max_freq_mhz = 160,
        .min_freq_mhz = 80,
        .light_sleep_enable = true};

    esp_err_t ret = esp_pm_configure(&pm_config);
    if (ret == ESP_OK)
    {
        Serial.println("Power management configured");
    }

    // Configurar potência TX inicial (baixa para economia)
    esp_wifi_set_max_tx_power(34); // 8.5dBm
    energy_stats.tx_power_dbm = 8;

    Serial.printf("TX Power set to: %d dBm\n", energy_stats.tx_power_dbm);
}

void energy_operation_start(const char *operation)
{
    operation_start_time = millis();
    Serial.printf("[ENERGY] Operation started: %s\n", operation);
}

void energy_operation_end(const char *operation)
{
    uint32_t duration = millis() - operation_start_time;
    float energy_cost = calculate_operation_energy(operation, duration);

    log_energy_operation(operation, energy_cost, duration);
    energy_stats.total_energy_consumed += energy_cost;

    Serial.printf("[ENERGY] Operation ended: %s | Duration: %dms | Cost: %.3f mAh\n",
                  operation, duration, energy_cost);
}

float calculate_operation_energy(const char *operation, uint32_t duration_ms)
{
    float current_ma = CURRENT_ACTIVE;

    if (strcmp(operation, "TX") == 0)
    {
        current_ma = CURRENT_TX;
        energy_stats.tx_time += duration_ms;
        energy_stats.packets_sent++;
    }
    else if (strcmp(operation, "RX") == 0)
    {
        current_ma = CURRENT_RX;
        energy_stats.rx_time += duration_ms;
        energy_stats.packets_received++;
    }
    else if (strcmp(operation, "SLEEP") == 0)
    {
        current_ma = CURRENT_DEEP_SLEEP;
        energy_stats.sleep_time += duration_ms;
    }
    else if (strcmp(operation, "IDLE") == 0)
    {
        current_ma = CURRENT_IDLE;
    }

    // mAh = mA * hours
    return current_ma * (duration_ms / 3600000.0);
}

void log_energy_operation(const char *operation, float energy_cost, uint32_t duration)
{
    if (energy_log_index >= 100)
    {
        energy_log_index = 0; // Circular buffer
    }

    strncpy(energy_log[energy_log_index].operation, operation, 19);
    energy_log[energy_log_index].energy_cost_mah = energy_cost;
    energy_log[energy_log_index].duration_ms = duration;
    energy_log[energy_log_index].timestamp = millis();

    energy_log_index++;
}

void update_energy_statistics()
{
    uint32_t current_time = millis();

    if (current_time - last_energy_update < MEASUREMENT_INTERVAL_MS)
    {
        return;
    }

    // Atualizar tempo ativo
    energy_stats.active_time = current_time - energy_stats.boot_time - energy_stats.sleep_time;

    // Calcular energia idle
    uint32_t idle_time = energy_stats.active_time - energy_stats.tx_time - energy_stats.rx_time;
    energy_stats.idle_energy = CURRENT_IDLE * (idle_time / 3600000.0);

#ifdef USE_INA219
    // Medição hardware real
    energy_stats.current_ma = ina219.getCurrent_mA();
    energy_stats.voltage_v = ina219.getBusVoltage_V();
    energy_stats.power_mw = ina219.getPower_mW();

    Serial.printf("[HARDWARE] Current: %.2f mA | Voltage: %.2f V | Power: %.2f mW\n",
                  energy_stats.current_ma, energy_stats.voltage_v, energy_stats.power_mw);
#endif

    last_energy_update = current_time;
}

void print_energy_statistics()
{
    Serial.println("\n=== ENERGY STATISTICS ===");
    Serial.printf("Total Runtime: %.2f hours\n", (millis() - energy_stats.boot_time) / 3600000.0);
    Serial.printf("Active Time: %.2f%%\n", (energy_stats.active_time * 100.0) / (millis() - energy_stats.boot_time));
    Serial.printf("Sleep Time: %.2f%%\n", (energy_stats.sleep_time * 100.0) / (millis() - energy_stats.boot_time));

    Serial.println("\n--- NETWORK ACTIVITY ---");
    Serial.printf("Packets Sent: %d\n", energy_stats.packets_sent);
    Serial.printf("Packets Received: %d\n", energy_stats.packets_received);
    Serial.printf("Wake-ups: %d\n", energy_stats.wake_up_count);

    Serial.println("\n--- ENERGY CONSUMPTION ---");
    Serial.printf("Total Energy: %.3f mAh\n", energy_stats.total_energy_consumed);
    Serial.printf("TX Energy: %.3f mAh\n", energy_stats.tx_energy);
    Serial.printf("RX Energy: %.3f mAh\n", energy_stats.rx_energy);
    Serial.printf("Idle Energy: %.3f mAh\n", energy_stats.idle_energy);
    Serial.printf("Sleep Energy: %.3f mAh\n", energy_stats.sleep_energy);

    // Estimativa de vida útil da bateria
    float daily_consumption = energy_stats.total_energy_consumed * (24.0 * 3600000.0) / (millis() - energy_stats.boot_time);
    Serial.printf("Estimated daily consumption: %.2f mAh\n", daily_consumption);

    // Para bateria típica de 2000mAh
    float battery_life_days = 2000.0 / daily_consumption;
    Serial.printf("Estimated battery life (2000mAh): %.1f days\n", battery_life_days);

#ifdef USE_INA219
    Serial.println("\n--- HARDWARE MEASUREMENTS ---");
    Serial.printf("Current Current: %.2f mA\n", energy_stats.current_ma);
    Serial.printf("Voltage: %.2f V\n", energy_stats.voltage_v);
    Serial.printf("Power: %.2f mW\n", energy_stats.power_mw);
#endif

    Serial.println("========================\n");
}

void print_energy_config()
{
    Serial.println("\n=== ENERGY CONFIGURATION ===");
    Serial.printf("Power Optimization: %s\n", ENABLE_POWER_OPTIMIZATION ? "ENABLED" : "DISABLED");
    Serial.printf("Deep Sleep: %s\n", ENABLE_DEEP_SLEEP ? "ENABLED" : "DISABLED");
    Serial.printf("TX Power: %d dBm\n", energy_stats.tx_power_dbm);
    Serial.printf("Sleep Duration: %d ms\n", SLEEP_DURATION_MS);
    Serial.println("============================\n");
}

void adaptive_power_control(int8_t rssi)
{
    // Ajustar potência TX baseada no RSSI recebido
    int8_t new_power;

    if (rssi > -40)
    {
        new_power = 8; // -10dBm para sinal forte
    }
    else if (rssi > -70)
    {
        new_power = 34; // 8.5dBm para sinal médio
    }
    else
    {
        new_power = 82; // 20.5dBm para sinal fraco
    }

    if (new_power != energy_stats.tx_power_dbm * 4 + 2)
    { // Conversão aproximada
        esp_wifi_set_max_tx_power(new_power);
        energy_stats.tx_power_dbm = (new_power - 2) / 4;
        Serial.printf("[ADAPTIVE] TX Power adjusted to %d dBm (RSSI: %d)\n",
                      energy_stats.tx_power_dbm, rssi);
    }
}

void enter_energy_saving_mode()
{
    if (!ENABLE_DEEP_SLEEP)
        return;

    Serial.printf("[SLEEP] Entering deep sleep for %d ms\n", SLEEP_DURATION_MS);

    energy_operation_start("SLEEP");

    // Configurar wake-up timer
    esp_sleep_enable_timer_wakeup(SLEEP_DURATION_MS * 1000);

    energy_stats.wake_up_count++;

    // Entrar em deep sleep
    esp_deep_sleep_start();
}

// ============================================================================
// FUNÇÕES DE REDE COM MONITORAMENTO
// ============================================================================

void send_data_with_monitoring()
{
    energy_operation_start("TX");

    // Simular dados de sensor
    struct
    {
        char device_id[10];
        float temperature;
        float humidity;
        uint32_t timestamp;
        float battery_voltage;
        float energy_consumed;
    } sensor_data;

    sprintf(sensor_data.device_id, "NODE_%02X%02X", my_mac[4], my_mac[5]);
    sensor_data.temperature = 25.5 + (random(-50, 50) / 10.0);
    sensor_data.humidity = 60.0 + (random(-200, 200) / 10.0);
    sensor_data.timestamp = millis();
    sensor_data.battery_voltage = 3.7; // Simular
    sensor_data.energy_consumed = energy_stats.total_energy_consumed;

    // Enviar dados
    uint8_t hub_mac[6] = {0x58, 0xBF, 0x25, 0x18, 0xC8, 0x04};
    esp_err_t result = zh_network_send(hub_mac, (uint8_t *)&sensor_data, sizeof(sensor_data));

    energy_operation_end("TX");

    if (result == ESP_OK)
    {
        Serial.printf("[TX] Data sent successfully | Energy: %.3f mAh\n",
                      energy_stats.total_energy_consumed);
    }
    else
    {
        Serial.printf("[TX] Failed to send data: %d\n", result);
    }
}

// ============================================================================
// EVENT HANDLERS
// ============================================================================

void zh_network_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    switch (event_id)
    {
    case ZH_NETWORK_ON_RECV_EVENT:
    {
        energy_operation_start("RX");

        zh_network_event_on_recv_t *recv_data = (zh_network_event_on_recv_t *)event_data;

        Serial.printf("[RX] Data received from: %02X:%02X:%02X:%02X:%02X:%02X\n",
                      recv_data->mac_addr[0], recv_data->mac_addr[1], recv_data->mac_addr[2],
                      recv_data->mac_addr[3], recv_data->mac_addr[4], recv_data->mac_addr[5]);

        // Simular processamento dos dados
        delay(10);

        energy_operation_end("RX");

        // Controle adaptativo de potência (usar RSSI se disponível)
        // adaptive_power_control(rssi); // Implementar se RSSI estiver disponível

        break;
    }

    case ZH_NETWORK_ON_SEND_EVENT:
    {
        zh_network_event_on_send_t *send_data = (zh_network_event_on_send_t *)event_data;

        if (send_data->status == ZH_NETWORK_SEND_SUCCESS)
        {
            Serial.printf("[TX] Send success to: %02X:%02X:%02X:%02X:%02X:%02X\n",
                          send_data->mac_addr[0], send_data->mac_addr[1], send_data->mac_addr[2],
                          send_data->mac_addr[3], send_data->mac_addr[4], send_data->mac_addr[5]);
        }
        else
        {
            Serial.printf("[TX] Send failed to: %02X:%02X:%02X:%02X:%02X:%02X\n",
                          send_data->mac_addr[0], send_data->mac_addr[1], send_data->mac_addr[2],
                          send_data->mac_addr[3], send_data->mac_addr[4], send_data->mac_addr[5]);
        }
        break;
    }
    }
}

// ============================================================================
// SETUP E LOOP
// ============================================================================

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Serial.println("=== ESP-NOW ENERGY MONITORING DEMO ===");

    // Inicializar monitoramento de energia
    energy_monitor_init();

    // Configurar WiFi
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    WiFi.macAddress(my_mac);

    Serial.printf("MAC Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);

    // Configurar zh_network
    zh_network_init_config_t config = ZH_NETWORK_INIT_CONFIG_DEFAULT();
    config.network_id = 0xFAFBFCFD;
    config.wifi_channel = 1;
    config.wifi_interface = WIFI_IF_STA;

    // Registrar event handler
    esp_event_handler_register(ZH_NETWORK, ESP_EVENT_ANY_ID, &zh_network_event_handler, NULL);

    // Inicializar rede
    esp_err_t result = zh_network_init(&config);
    if (result == ESP_OK)
    {
        Serial.println("zh_network initialized successfully!");
    }
    else
    {
        Serial.printf("Failed to initialize zh_network: %d\n", result);
    }

    delay(2000);
}

void loop()
{
    static uint32_t last_send = 0;
    static uint32_t last_stats = 0;
    uint32_t current_time = millis();

    // Atualizar estatísticas de energia
    update_energy_statistics();

    // Enviar dados a cada 10 segundos
    if (current_time - last_send > 10000)
    {
        send_data_with_monitoring();
        last_send = current_time;
    }

    // Imprimir estatísticas a cada 30 segundos
    if (current_time - last_stats > 30000)
    {
        print_energy_statistics();
        last_stats = current_time;
    }

    // Verificar comandos seriais
    if (Serial.available())
    {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();

        if (cmd == "stats")
        {
            print_energy_statistics();
        }
        else if (cmd == "sleep")
        {
            enter_energy_saving_mode();
        }
        else if (cmd.startsWith("power"))
        {
            int power = cmd.substring(6).toInt();
            if (power >= -10 && power <= 20)
            {
                esp_wifi_set_max_tx_power((power + 10) * 4 + 2);
                energy_stats.tx_power_dbm = power;
                Serial.printf("TX Power set to: %d dBm\n", power);
            }
        }
        else if (cmd == "help")
        {
            Serial.println("\nCommands:");
            Serial.println("stats - Show energy statistics");
            Serial.println("sleep - Enter deep sleep");
            Serial.println("power X - Set TX power (-10 to 20 dBm)");
            Serial.println("help - Show this help\n");
        }
    }

    // Modo idle com economia de energia
    if (ENABLE_POWER_OPTIMIZATION)
    {
        delay(100); // Reduzir frequência do loop
    }
    else
    {
        delay(50);
    }
}