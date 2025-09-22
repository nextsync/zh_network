/*
 * Exemplo de uso da biblioteca zh_network no Arduino
 * Arquitetura: Hub Central + Nós
 *
 * INSTRUÇÕES:
 * 1. Instale a biblioteca zh_network.zip no Arduino IDE
 * 2. Configure o tipo de dispositivo alterando DEVICE_TYPE
 * 3. Configure o MAC do hub central em HUB_MAC_ADDRESS
 * 4. Upload o código em cada ESP32
 */

#include "zh_network.h"
#include "WiFi.h"

// ============================================================================
// CONFIGURAÇÃO DO DISPOSITIVO
// ============================================================================

// Defina o tipo de dispositivo
#define DEVICE_TYPE_HUB 0
#define DEVICE_TYPE_NODE 1

#define DEVICE_TYPE DEVICE_TYPE_NODE // Altere para DEVICE_TYPE_HUB no hub central

// MAC Address do Hub Central (substitua pelo MAC real do seu hub)
uint8_t HUB_MAC_ADDRESS[6] = {0x58, 0xBF, 0x25, 0x18, 0xC8, 0x04};

// ID único para a rede mesh (deve ser igual em todos os dispositivos)
#define NETWORK_ID 0xFAFBFCFD

// Canal WiFi (deve ser igual em todos os dispositivos)
#define WIFI_CHANNEL 1

// ============================================================================
// ESTRUTURAS DE DADOS
// ============================================================================

typedef struct
{
    char device_name[20];
    float temperature;
    float humidity;
    int battery_level;
    uint32_t timestamp;
} sensor_data_t;

typedef struct
{
    char command[20];
    uint8_t target_node[6];
    uint32_t value;
} hub_command_t;

// ============================================================================
// VARIÁVEIS GLOBAIS
// ============================================================================

unsigned long last_send_time = 0;
unsigned long send_interval = 5000; // Enviar dados a cada 5 segundos
uint8_t my_mac[6];

// ============================================================================
// CONFIGURAÇÃO INICIAL
// ============================================================================

void setup()
{
    Serial.begin(115200);

    // Inicializar WiFi
    WiFi.mode(WIFI_STA);
    WiFi.begin();

    // Obter MAC address
    WiFi.macAddress(my_mac);

    Serial.printf("Dispositivo inicializando...\n");
    Serial.printf("MAC Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);

#if DEVICE_TYPE == DEVICE_TYPE_HUB
    Serial.println("Modo: HUB CENTRAL");
#else
    Serial.println("Modo: NÓ SENSOR");
    Serial.printf("Hub Central: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  HUB_MAC_ADDRESS[0], HUB_MAC_ADDRESS[1], HUB_MAC_ADDRESS[2],
                  HUB_MAC_ADDRESS[3], HUB_MAC_ADDRESS[4], HUB_MAC_ADDRESS[5]);
#endif

    // Configurar zh_network
    zh_network_init_config_t config = ZH_NETWORK_INIT_CONFIG_DEFAULT();
    config.network_id = NETWORK_ID;
    config.wifi_channel = WIFI_CHANNEL;
    config.wifi_interface = WIFI_IF_STA;

    // Registrar event handler
    esp_event_handler_register(ZH_NETWORK, ESP_EVENT_ANY_ID, &zh_network_event_handler, NULL);

    // Inicializar rede
    esp_err_t result = zh_network_init(&config);
    if (result == ESP_OK)
    {
        Serial.println("zh_network inicializado com sucesso!");
    }
    else
    {
        Serial.printf("Erro ao inicializar zh_network: %d\n", result);
    }

    delay(1000);
}

// ============================================================================
// LOOP PRINCIPAL
// ============================================================================

void loop()
{
    unsigned long current_time = millis();

#if DEVICE_TYPE == DEVICE_TYPE_HUB
    // Código do Hub Central
    hub_loop();
#else
    // Código do Nó Sensor
    node_loop(current_time);
#endif

    delay(100);
}

// ============================================================================
// FUNÇÕES DO HUB CENTRAL
// ============================================================================

#if DEVICE_TYPE == DEVICE_TYPE_HUB
void hub_loop()
{
    // O hub apenas recebe e processa dados dos nós
    // Eventualmente pode enviar comandos para nós específicos

    // Verificar se há comandos seriais para enviar
    if (Serial.available())
    {
        String command = Serial.readStringUntil('\n');
        process_serial_command(command);
    }
}

void process_serial_command(String command)
{
    // Exemplo de comandos:
    // "led_on AA:BB:CC:DD:EE:FF" - Liga LED do nó especificado
    // "get_status AA:BB:CC:DD:EE:FF" - Solicita status do nó

    if (command.startsWith("led_on "))
    {
        String mac_str = command.substring(7);
        uint8_t target_mac[6];
        if (parse_mac_address(mac_str, target_mac))
        {
            send_command_to_node(target_mac, "LED_ON", 1);
        }
    }
    else if (command.startsWith("led_off "))
    {
        String mac_str = command.substring(8);
        uint8_t target_mac[6];
        if (parse_mac_address(mac_str, target_mac))
        {
            send_command_to_node(target_mac, "LED_OFF", 0);
        }
    }
    else if (command == "list_nodes")
    {
        Serial.println("Comando para listar nós não implementado ainda");
    }
}

bool parse_mac_address(String mac_str, uint8_t *mac)
{
    // Parse MAC address string "AA:BB:CC:DD:EE:FF" para array
    // Implementação simplificada
    return false; // TODO: implementar parsing real
}

void send_command_to_node(uint8_t *target_mac, const char *command, uint32_t value)
{
    hub_command_t cmd;
    strncpy(cmd.command, command, sizeof(cmd.command));
    memcpy(cmd.target_node, target_mac, 6);
    cmd.value = value;

    esp_err_t result = zh_network_send(target_mac, (uint8_t *)&cmd, sizeof(cmd));
    if (result == ESP_OK)
    {
        Serial.printf("Comando '%s' enviado para nó %02X:%02X:%02X:%02X:%02X:%02X\n",
                      command, target_mac[0], target_mac[1], target_mac[2],
                      target_mac[3], target_mac[4], target_mac[5]);
    }
    else
    {
        Serial.printf("Erro ao enviar comando: %d\n", result);
    }
}

void process_node_data(sensor_data_t *data, uint8_t *sender_mac)
{
    Serial.println("=== DADOS RECEBIDOS ===");
    Serial.printf("Dispositivo: %s\n", data->device_name);
    Serial.printf("MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  sender_mac[0], sender_mac[1], sender_mac[2],
                  sender_mac[3], sender_mac[4], sender_mac[5]);
    Serial.printf("Temperatura: %.2f°C\n", data->temperature);
    Serial.printf("Umidade: %.2f%%\n", data->humidity);
    Serial.printf("Bateria: %d%%\n", data->battery_level);
    Serial.printf("Timestamp: %u\n", data->timestamp);
    Serial.println("=====================");

    // Aqui você pode:
    // - Salvar dados no SPIFFS/SD
    // - Enviar para servidor web
    // - Processar alarmes
    // - Etc.
}
#endif

// ============================================================================
// FUNÇÕES DO NÓ SENSOR
// ============================================================================

#if DEVICE_TYPE == DEVICE_TYPE_NODE
void node_loop(unsigned long current_time)
{
    // Enviar dados para o hub periodicamente
    if (current_time - last_send_time >= send_interval)
    {
        send_sensor_data();
        last_send_time = current_time;
    }
}

void send_sensor_data()
{
    sensor_data_t data;

    // Configurar nome do dispositivo
    snprintf(data.device_name, sizeof(data.device_name), "Sensor_%02X%02X",
             my_mac[4], my_mac[5]);

    // Simular leitura de sensores
    data.temperature = 20.0 + (float)(random(100)) / 10.0; // 20.0 a 30.0°C
    data.humidity = 40.0 + (float)(random(400)) / 10.0;    // 40.0 a 80.0%
    data.battery_level = 70 + random(30);                  // 70 a 100%
    data.timestamp = millis();

    // Enviar para o hub central
    esp_err_t result = zh_network_send(HUB_MAC_ADDRESS, (uint8_t *)&data, sizeof(data));

    if (result == ESP_OK)
    {
        Serial.printf("Dados enviados: T=%.1f°C, H=%.1f%%, Bat=%d%%\n",
                      data.temperature, data.humidity, data.battery_level);
    }
    else
    {
        Serial.printf("Erro ao enviar dados: %d\n", result);
    }
}

void process_hub_command(hub_command_t *cmd)
{
    Serial.printf("Comando recebido do hub: %s, valor: %u\n", cmd->command, cmd->value);

    if (strcmp(cmd->command, "LED_ON") == 0)
    {
        digitalWrite(LED_BUILTIN, HIGH);
        Serial.println("LED ligado");
    }
    else if (strcmp(cmd->command, "LED_OFF") == 0)
    {
        digitalWrite(LED_BUILTIN, LOW);
        Serial.println("LED desligado");
    }
    else if (strcmp(cmd->command, "SET_INTERVAL") == 0)
    {
        send_interval = cmd->value * 1000; // valor em segundos
        Serial.printf("Intervalo de envio alterado para %u segundos\n", cmd->value);
    }
    else
    {
        Serial.printf("Comando desconhecido: %s\n", cmd->command);
    }
}
#endif

// ============================================================================
// EVENT HANDLER
// ============================================================================

void zh_network_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    switch (event_id)
    {
    case ZH_NETWORK_ON_RECV_EVENT:
    {
        zh_network_event_on_recv_t *recv_data = (zh_network_event_on_recv_t *)event_data;

#if DEVICE_TYPE == DEVICE_TYPE_HUB
        // Hub recebe dados dos sensores
        if (recv_data->data_len == sizeof(sensor_data_t))
        {
            sensor_data_t *sensor_data = (sensor_data_t *)recv_data->data;
            process_node_data(sensor_data, recv_data->mac_addr);
        }
#else
        // Nó recebe comandos do hub
        if (recv_data->data_len == sizeof(hub_command_t))
        {
            hub_command_t *cmd = (hub_command_t *)recv_data->data;
            process_hub_command(cmd);
        }
#endif

        // IMPORTANTE: Liberar memória para evitar vazamentos
        free(recv_data->data);
        break;
    }

    case ZH_NETWORK_ON_SEND_EVENT:
    {
        zh_network_event_on_send_t *send_data = (zh_network_event_on_send_t *)event_data;

        if (send_data->status == ZH_NETWORK_SEND_SUCCESS)
        {
#if DEVICE_TYPE == DEVICE_TYPE_HUB
            Serial.printf("Comando enviado com sucesso para %02X:%02X:%02X:%02X:%02X:%02X\n",
                          send_data->mac_addr[0], send_data->mac_addr[1], send_data->mac_addr[2],
                          send_data->mac_addr[3], send_data->mac_addr[4], send_data->mac_addr[5]);
#else
            Serial.println("Dados enviados com sucesso para o hub");
#endif
        }
        else
        {
            Serial.println("Falha ao enviar mensagem");
        }
        break;
    }
    }
}

// ============================================================================
// FUNÇÕES AUXILIARES
// ============================================================================

void print_mac_address(uint8_t *mac)
{
    Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}