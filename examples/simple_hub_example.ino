/*
 * EXEMPLO SIMPLES: Hub Central com zh_network
 *
 * Este exemplo demonstra como criar um hub central que:
 * 1. Recebe dados de múltiplos nós sensores
 * 2. Exibe os dados no Serial Monitor
 * 3. Pode enviar comandos para nós específicos
 *
 * CONFIGURE COMO HUB: Descomente a linha abaixo
 * CONFIGURE COMO NÓ: Comente a linha abaixo
 */

#define IS_HUB_CENTRAL // Comente esta linha para nós sensores

#include "zh_network.h"
#include "WiFi.h"

// Configurações da rede
#define NETWORK_ID 0xFAFBFCFD
#define WIFI_CHANNEL 1

// MAC do hub central (substitua pelo MAC real do seu hub)
uint8_t HUB_MAC[6] = {0x24, 0x6F, 0x28, 0xAA, 0xBB, 0xCC}; // ALTERE ESTE MAC!

// Estrutura para dados dos sensores
typedef struct
{
    char node_id[10];
    float temperature;
    float humidity;
    int rssi;
    uint32_t uptime;
} node_data_t;

uint8_t my_mac[6];
unsigned long last_send = 0;

#ifdef IS_HUB_CENTRAL
// Estrutura para mapear a topologia da rede
typedef struct
{
    uint8_t node_mac[6];
    char node_id[10];
    uint8_t last_sender_mac[6]; // MAC do último nó que enviou dados deste nó
    int rssi;
    unsigned long last_seen;
    bool is_direct; // Se comunica diretamente com o hub
} network_node_t;

#define MAX_NODES 20
network_node_t network_topology[MAX_NODES];
int node_count = 0;
unsigned long last_topology_update = 0;
#endif

void setup()
{
    Serial.begin(115200);
    delay(1000);

    // Configurar WiFi
    WiFi.mode(WIFI_STA);
    WiFi.macAddress(my_mac);

#ifdef IS_HUB_CENTRAL
    Serial.println("\n=== HUB CENTRAL INICIANDO ===");
    Serial.printf("MAC do Hub: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);
    Serial.println("Configure este MAC nos nós sensores!");

    // Atualizar o MAC do hub com o MAC real
    memcpy(HUB_MAC, my_mac, 6);
#else
    Serial.println("\n=== NÓ SENSOR INICIANDO ===");
    Serial.printf("Meu MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);
    Serial.printf("Hub Central: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  HUB_MAC[0], HUB_MAC[1], HUB_MAC[2], HUB_MAC[3], HUB_MAC[4], HUB_MAC[5]);
#endif

    // Configurar zh_network
    zh_network_init_config_t config = ZH_NETWORK_INIT_CONFIG_DEFAULT();
    config.network_id = NETWORK_ID;
    config.wifi_channel = WIFI_CHANNEL;
    config.wifi_interface = WIFI_IF_STA;
    config.max_waiting_time = 3000; // 3 segundos timeout

    // Registrar event handler
    esp_event_handler_register(ZH_NETWORK, ESP_EVENT_ANY_ID, &network_event_handler, NULL);

    // Inicializar
    esp_err_t result = zh_network_init(&config);
    if (result == ESP_OK)
    {
        Serial.println("zh_network inicializado com sucesso!");
    }
    else
    {
        Serial.printf("ERRO ao inicializar zh_network: %d\n", result);
        Serial.println("Verifique as configurações e reinicie o dispositivo.");
    }

    pinMode(LED_BUILTIN, OUTPUT);
    Serial.println("Sistema pronto!\n");
}

void loop()
{
#ifdef IS_HUB_CENTRAL
    hub_main_loop();
#else
    node_main_loop();
#endif

    delay(100);
}

#ifdef IS_HUB_CENTRAL
// ============================================================================
// CÓDIGO DO HUB CENTRAL
// ============================================================================

void hub_main_loop()
{
    // Verificar comandos seriais
    if (Serial.available())
    {
        String command = Serial.readStringUntil('\n');
        command.trim();
        process_hub_command(command);
    }

    // Mostrar topologia automaticamente a cada 2 minutos
    if (millis() - last_topology_update > 120000)
    { // 2 minutos
        if (node_count > 0)
        {
            Serial.println("\n🔄 Atualização automática da topologia:");
            show_network_topology();
        }
        last_topology_update = millis();
    }
}

void process_hub_command(String cmd)
{
    Serial.printf("Comando recebido: '%s'\n", cmd.c_str());

    if (cmd == "help")
    {
        Serial.println("\n=== COMANDOS DISPONÍVEIS ===");
        Serial.println("help          - Mostra esta ajuda");
        Serial.println("status        - Status do hub");
        Serial.println("ping_all      - Ping todos os nós");
        Serial.println("led_on_all    - Liga LED de todos os nós");
        Serial.println("led_off_all   - Desliga LED de todos os nós");
        Serial.println("topology      - Mostra topologia da rede");
        Serial.println("nodes         - Lista todos os nós conhecidos");
        Serial.println("diagram       - Diagrama ASCII da rede");
        Serial.println("clear_topology - Limpa mapa da rede");
        Serial.println("=============================\n");
    }
    else if (cmd == "status")
    {
        Serial.println("\n=== STATUS DO HUB ===");
        Serial.printf("Uptime: %lu ms\n", millis());
        Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());
        Serial.printf("Network ID: 0x%08X\n", NETWORK_ID);
        Serial.printf("WiFi Channel: %d\n", WIFI_CHANNEL);
        Serial.println("===================\n");
    }
    else if (cmd == "ping_all")
    {
        Serial.println("Enviando ping para todos os nós...");
        send_broadcast_command("PING");
    }
    else if (cmd == "led_on_all")
    {
        Serial.println("Ligando LEDs de todos os nós...");
        send_broadcast_command("LED_ON");
    }
    else if (cmd == "led_off_all")
    {
        Serial.println("Desligando LEDs de todos os nós...");
        send_broadcast_command("LED_OFF");
    }
    else if (cmd == "topology")
    {
        show_network_topology();
    }
    else if (cmd == "nodes")
    {
        list_known_nodes();
    }
    else if (cmd == "diagram")
    {
        show_network_diagram();
    }
    else if (cmd == "clear_topology")
    {
        clear_network_topology();
        Serial.println("Topologia da rede limpa!");
    }
    else
    {
        Serial.printf("Comando desconhecido: '%s'\n", cmd.c_str());
        Serial.println("Digite 'help' para ver comandos disponíveis.");
    }
}

void send_broadcast_command(const char *command)
{
    node_data_t cmd_data;
    strncpy(cmd_data.node_id, command, sizeof(cmd_data.node_id));
    cmd_data.temperature = 0;
    cmd_data.humidity = 0;
    cmd_data.rssi = 0;
    cmd_data.uptime = millis();

    // Enviar como broadcast (NULL = todos os nós)
    esp_err_t result = zh_network_send(NULL, (uint8_t *)&cmd_data, sizeof(cmd_data));
    if (result != ESP_OK)
    {
        Serial.printf("Erro ao enviar comando: %d\n", result);
    }
}

void process_node_data(node_data_t *data, uint8_t *sender_mac)
{
    // Atualizar topologia da rede
    update_network_topology(data, sender_mac);

    // Verificar se é resposta a comando
    if (strncmp(data->node_id, "PONG", 4) == 0)
    {
        Serial.printf("PONG recebido de %02X:%02X:%02X:%02X:%02X:%02X (uptime: %u ms)\n",
                      sender_mac[0], sender_mac[1], sender_mac[2],
                      sender_mac[3], sender_mac[4], sender_mac[5],
                      data->uptime);
        return;
    }

    // Dados normais do sensor
    Serial.println("\n┌─── DADOS RECEBIDOS ────┐");
    Serial.printf("│ Nó: %-18s │\n", data->node_id);
    Serial.printf("│ MAC: %02X:%02X:%02X:%02X:%02X:%02X    │\n",
                  sender_mac[0], sender_mac[1], sender_mac[2],
                  sender_mac[3], sender_mac[4], sender_mac[5]);
    Serial.printf("│ Temp: %6.1f°C         │\n", data->temperature);
    Serial.printf("│ Umid: %6.1f%%          │\n", data->humidity);
    Serial.printf("│ RSSI: %6d dBm        │\n", data->rssi);
    Serial.printf("│ Uptime: %8u ms     │\n", data->uptime);

    // Detectar se veio via roteamento
    char expected_node_id[10];
    snprintf(expected_node_id, sizeof(expected_node_id), "NODE_%02X%02X", sender_mac[4], sender_mac[5]);

    if (strcmp(data->node_id, expected_node_id) != 0)
    {
        Serial.printf("│ 🔀 ROTEADO via mesh!   │\n");
        Serial.printf("│ Via: %02X:%02X:%02X:%02X:%02X:%02X │\n",
                      sender_mac[0], sender_mac[1], sender_mac[2],
                      sender_mac[3], sender_mac[4], sender_mac[5]);
    }
    else
    {
        Serial.printf("│ ➡️  Envio direto        │\n");
    }

    Serial.println("└────────────────────────┘\n");
}

void update_network_topology(node_data_t *data, uint8_t *sender_mac)
{
    // Procurar se o nó já existe na topologia
    int node_index = -1;
    for (int i = 0; i < node_count; i++)
    {
        // Comparar pelo node_id em vez do MAC do sender (para detectar roteamento)
        if (strcmp(network_topology[i].node_id, data->node_id) == 0)
        {
            node_index = i;
            break;
        }
    }

    // Se não existe, criar novo nó
    if (node_index == -1 && node_count < MAX_NODES)
    {
        node_index = node_count;
        node_count++;

        // Extrair MAC real do nó a partir do node_id
        if (strncmp(data->node_id, "NODE_", 5) == 0)
        {
            // Tentar extrair MAC dos últimos 4 caracteres do node_id
            sscanf(data->node_id + 5, "%02X%02X",
                   (unsigned int *)&network_topology[node_index].node_mac[4],
                   (unsigned int *)&network_topology[node_index].node_mac[5]);
            // Assumir que os primeiros 4 bytes são parecidos com o sender_mac (mesma rede)
            memcpy(network_topology[node_index].node_mac, sender_mac, 4);
        }
        else
        {
            // Se não conseguir extrair, usar o sender_mac
            memcpy(network_topology[node_index].node_mac, sender_mac, 6);
        }

        strncpy(network_topology[node_index].node_id, data->node_id, sizeof(network_topology[node_index].node_id));
    }

    if (node_index >= 0)
    {
        // Atualizar informações do nó
        memcpy(network_topology[node_index].last_sender_mac, sender_mac, 6);
        network_topology[node_index].rssi = data->rssi;
        network_topology[node_index].last_seen = millis();

        // Detectar se é comunicação direta (MAC do sender é igual ao MAC do nó)
        char expected_node_id[10];
        snprintf(expected_node_id, sizeof(expected_node_id), "NODE_%02X%02X", sender_mac[4], sender_mac[5]);
        network_topology[node_index].is_direct = (strcmp(data->node_id, expected_node_id) == 0);
    }
}

void show_network_topology()
{
    Serial.println("\n╔══════════════════════════════════════════════════════════════╗");
    Serial.println("║                    TOPOLOGIA DA REDE MESH                   ║");
    Serial.println("╠══════════════════════════════════════════════════════════════╣");

    if (node_count == 0)
    {
        Serial.println("║                     Nenhum nó detectado                     ║");
        Serial.println("╚══════════════════════════════════════════════════════════════╝\n");
        return;
    }

    // Mostrar hub central
    Serial.printf("║ 🏢 HUB CENTRAL: %02X:%02X:%02X:%02X:%02X:%02X                      ║\n",
                  my_mac[0], my_mac[1], my_mac[2], my_mac[3], my_mac[4], my_mac[5]);
    Serial.println("║                              │                               ║");

    // Separar nós diretos e roteados
    Serial.println("║ ┌─────────────── NÓS DIRETOS ────────────────┐              ║");
    bool has_direct = false;
    for (int i = 0; i < node_count; i++)
    {
        if (network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
        {
            has_direct = true;
            unsigned long time_ago = (millis() - network_topology[i].last_seen) / 1000;
            Serial.printf("║ │ ➡️  %-12s %02X:%02X:%02X:%02X:%02X:%02X %3ds ago │              ║\n",
                          network_topology[i].node_id,
                          network_topology[i].node_mac[0], network_topology[i].node_mac[1],
                          network_topology[i].node_mac[2], network_topology[i].node_mac[3],
                          network_topology[i].node_mac[4], network_topology[i].node_mac[5],
                          (int)time_ago);
        }
    }
    if (!has_direct)
    {
        Serial.println("║ │              Nenhum nó direto ativo                │              ║");
    }
    Serial.println("║ └─────────────────────────────────────────────┘              ║");

    Serial.println("║                                                              ║");
    Serial.println("║ ┌────────────── NÓS ROTEADOS ───────────────┐              ║");
    bool has_routed = false;
    for (int i = 0; i < node_count; i++)
    {
        if (!network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
        {
            has_routed = true;
            unsigned long time_ago = (millis() - network_topology[i].last_seen) / 1000;
            Serial.printf("║ │ 🔀 %-12s via %02X:%02X:%02X:%02X:%02X:%02X %3ds ago │              ║\n",
                          network_topology[i].node_id,
                          network_topology[i].last_sender_mac[0], network_topology[i].last_sender_mac[1],
                          network_topology[i].last_sender_mac[2], network_topology[i].last_sender_mac[3],
                          network_topology[i].last_sender_mac[4], network_topology[i].last_sender_mac[5],
                          (int)time_ago);
        }
    }
    if (!has_routed)
    {
        Serial.println("║ │             Nenhum nó roteado ativo               │              ║");
    }
    Serial.println("║ └─────────────────────────────────────────────┘              ║");

    // Estatísticas
    int active_nodes = 0;
    int direct_nodes = 0;
    int routed_nodes = 0;

    for (int i = 0; i < node_count; i++)
    {
        if (millis() - network_topology[i].last_seen < 60000)
        {
            active_nodes++;
            if (network_topology[i].is_direct)
            {
                direct_nodes++;
            }
            else
            {
                routed_nodes++;
            }
        }
    }

    Serial.println("║                                                              ║");
    Serial.printf("║ 📊 ESTATÍSTICAS: %2d nós ativos (%2d diretos + %2d roteados)  ║\n",
                  active_nodes, direct_nodes, routed_nodes);
    Serial.println("╚══════════════════════════════════════════════════════════════╝\n");
}

void list_known_nodes()
{
    Serial.println("\n╔════════════════════════════════════════════════════════════╗");
    Serial.println("║                    LISTA DE NÓS CONHECIDOS                ║");
    Serial.println("╠════════════════════════════════════════════════════════════╣");

    if (node_count == 0)
    {
        Serial.println("║                   Nenhum nó registrado                    ║");
        Serial.println("╚════════════════════════════════════════════════════════════╝\n");
        return;
    }

    Serial.println("║ ID           │ MAC Address       │ Status │ RSSI │ Último  ║");
    Serial.println("║──────────────┼───────────────────┼────────┼──────┼─────────║");

    for (int i = 0; i < node_count; i++)
    {
        unsigned long time_ago = (millis() - network_topology[i].last_seen) / 1000;
        bool is_active = time_ago < 60;

        Serial.printf("║ %-12s │ %02X:%02X:%02X:%02X:%02X:%02X │ %-6s │ %4d │ %4lus   ║\n",
                      network_topology[i].node_id,
                      network_topology[i].node_mac[0], network_topology[i].node_mac[1],
                      network_topology[i].node_mac[2], network_topology[i].node_mac[3],
                      network_topology[i].node_mac[4], network_topology[i].node_mac[5],
                      is_active ? (network_topology[i].is_direct ? "DIRETO" : "ROTEADO") : "OFFLINE",
                      network_topology[i].rssi,
                      time_ago);
    }

    Serial.println("╚════════════════════════════════════════════════════════════╝\n");
}

void clear_network_topology()
{
    node_count = 0;
    memset(network_topology, 0, sizeof(network_topology));
}

void show_network_diagram()
{
    Serial.println("\n╔══════════════════════════════════════════════════════════════╗");
    Serial.println("║                     DIAGRAMA DA REDE MESH                   ║");
    Serial.println("╚══════════════════════════════════════════════════════════════╝\n");

    if (node_count == 0)
    {
        Serial.println("                    Nenhum nó detectado\n");
        return;
    }

    // Hub central no centro
    Serial.println("                        ┌─────────────┐");
    Serial.println("                        │ HUB CENTRAL │");
    Serial.printf("                        │   %02X:%02X:%02X   │\n", my_mac[3], my_mac[4], my_mac[5]);
    Serial.println("                        └─────────────┘");

    // Contar nós ativos
    int active_direct = 0;
    int active_routed = 0;

    for (int i = 0; i < node_count; i++)
    {
        if (millis() - network_topology[i].last_seen < 60000)
        {
            if (network_topology[i].is_direct)
            {
                active_direct++;
            }
            else
            {
                active_routed++;
            }
        }
    }

    if (active_direct + active_routed == 0)
    {
        Serial.println("                              │");
        Serial.println("                        Nenhum nó ativo");
        Serial.println();
        return;
    }

    // Desenhar conexões diretas
    if (active_direct > 0)
    {
        Serial.println("                              │");
        Serial.print("           ");
        for (int i = 0; i < active_direct; i++)
        {
            Serial.print("┌──────────");
            if (i < active_direct - 1)
                Serial.print("┼");
        }
        Serial.println("┐");

        Serial.print("           ");
        for (int i = 0; i < active_direct; i++)
        {
            Serial.print("│          ");
        }
        Serial.println("│");

        // Mostrar nós diretos
        Serial.print("      ");
        int direct_count = 0;
        for (int i = 0; i < node_count && direct_count < active_direct; i++)
        {
            if (network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
            {
                Serial.printf("┌────────┐ ");
                direct_count++;
            }
        }
        Serial.println();

        Serial.print("      ");
        direct_count = 0;
        for (int i = 0; i < node_count && direct_count < active_direct; i++)
        {
            if (network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
            {
                Serial.printf("│%8s│ ", network_topology[i].node_id + 5); // Remove "NODE_"
                direct_count++;
            }
        }
        Serial.println();

        Serial.print("      ");
        direct_count = 0;
        for (int i = 0; i < node_count && direct_count < active_direct; i++)
        {
            if (network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
            {
                Serial.printf("│%02X:%02X:%02X│ ",
                              network_topology[i].node_mac[3],
                              network_topology[i].node_mac[4],
                              network_topology[i].node_mac[5]);
                direct_count++;
            }
        }
        Serial.println();

        Serial.print("      ");
        for (int i = 0; i < active_direct; i++)
        {
            Serial.print("└────────┘ ");
        }
        Serial.println();
    }

    // Desenhar nós roteados
    if (active_routed > 0)
    {
        Serial.println("\n📡 Nós conectados via mesh routing:");

        for (int i = 0; i < node_count; i++)
        {
            if (!network_topology[i].is_direct && (millis() - network_topology[i].last_seen < 60000))
            {
                // Procurar qual nó está fazendo o roteamento
                char relay_node[20] = "Desconhecido";
                for (int j = 0; j < node_count; j++)
                {
                    if (memcmp(network_topology[j].node_mac, network_topology[i].last_sender_mac, 6) == 0)
                    {
                        strncpy(relay_node, network_topology[j].node_id, sizeof(relay_node));
                        break;
                    }
                }

                Serial.printf("   %s ──🔀──▶ %s ──➡️──▶ HUB\n",
                              network_topology[i].node_id, relay_node);
            }
        }
    }

    // Estatísticas finais
    Serial.printf("\n📊 Total: %d nós diretos + %d nós roteados = %d nós ativos\n\n",
                  active_direct, active_routed, active_direct + active_routed);
}

#else
// ============================================================================
// CÓDIGO DO NÓ SENSOR
// ============================================================================

void node_main_loop()
{
    // Enviar dados a cada 10 segundos
    if (millis() - last_send > 10000)
    {
        send_sensor_data();
        last_send = millis();
    }
}

void send_sensor_data()
{
    node_data_t data;

    // Criar ID único do nó baseado no MAC
    snprintf(data.node_id, sizeof(data.node_id), "NODE_%02X%02X", my_mac[4], my_mac[5]);

    // Simular dados de sensores
    data.temperature = 20.0 + (random(0, 200) / 10.0); // 20.0 a 40.0°C
    data.humidity = 40.0 + (random(0, 400) / 10.0);    // 40.0 a 80.0%
    data.rssi = WiFi.RSSI();
    data.uptime = millis();

    // Enviar para o hub
    esp_err_t result = zh_network_send(HUB_MAC, (uint8_t *)&data, sizeof(data));

    if (result == ESP_OK)
    {
        Serial.printf("[%s] Enviado: T=%.1f°C, H=%.1f%%, RSSI=%ddBm\n",
                      data.node_id, data.temperature, data.humidity, data.rssi);

        // Piscar LED para indicar envio
        digitalWrite(LED_BUILTIN, HIGH);
        delay(100);
        digitalWrite(LED_BUILTIN, LOW);
    }
    else
    {
        Serial.printf("[%s] ERRO ao enviar dados: %d\n", data.node_id, result);
    }
}

void process_hub_command(node_data_t *cmd_data)
{
    const char *command = cmd_data->node_id;

    Serial.printf("Comando do hub: %s\n", command);

    if (strcmp(command, "PING") == 0)
    {
        // Responder com PONG
        node_data_t response;
        strncpy(response.node_id, "PONG", sizeof(response.node_id));
        response.temperature = 0;
        response.humidity = 0;
        response.rssi = WiFi.RSSI();
        response.uptime = millis();

        zh_network_send(HUB_MAC, (uint8_t *)&response, sizeof(response));
        Serial.println("PONG enviado!");
    }
    else if (strcmp(command, "LED_ON") == 0)
    {
        digitalWrite(LED_BUILTIN, HIGH);
        Serial.println("LED ligado!");
    }
    else if (strcmp(command, "LED_OFF") == 0)
    {
        digitalWrite(LED_BUILTIN, LOW);
        Serial.println("LED desligado!");
    }
    else
    {
        Serial.printf("Comando desconhecido: %s\n", command);
    }
}

#endif

// ============================================================================
// EVENT HANDLER (COMUM)
// ============================================================================

void network_event_handler(void *arg, esp_event_base_t event_base,
                           int32_t event_id, void *event_data)
{
    switch (event_id)
    {
    case ZH_NETWORK_ON_RECV_EVENT:
    {
        zh_network_event_on_recv_t *recv_data = (zh_network_event_on_recv_t *)event_data;

        if (recv_data->data_len == sizeof(node_data_t))
        {
            node_data_t *data = (node_data_t *)recv_data->data;

#ifdef IS_HUB_CENTRAL
            process_node_data(data, recv_data->mac_addr);
#else
            process_hub_command(data);
#endif
        }
        else
        {
            Serial.printf("Dados recebidos com tamanho incorreto: %d bytes\n", recv_data->data_len);
        }

        // CRÍTICO: Liberar memória!
        free(recv_data->data);
        break;
    }

    case ZH_NETWORK_ON_SEND_EVENT:
    {
        zh_network_event_on_send_t *send_data = (zh_network_event_on_send_t *)event_data;

        if (send_data->status == ZH_NETWORK_SEND_SUCCESS)
        {
#ifdef IS_HUB_CENTRAL
            if (memcmp(send_data->mac_addr, "\xFF\xFF\xFF\xFF\xFF\xFF", 6) == 0)
            {
                Serial.println("Comando broadcast enviado com sucesso");
            }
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