# GUIA RÁPIDO: Hub Central com zh_network

## 🚀 Instalação Rápida (5 minutos)

### 1. Preparar Arduino IDE
```bash
# Instalar suporte ao ESP32
1. File → Preferences
2. Additional Board Manager URLs: 
   https://dl.espressif.com/dl/package_esp32_index.json
3. Tools → Board → Boards Manager → Buscar "ESP32" → Install
```

### 2. Instalar Bibliotecas
```bash
# Baixar e instalar:
1. zh_network.zip (pasta do projeto)
2. zh_vector: https://github.com/aZholtikov/zh_vector/archive/main.zip

# No Arduino IDE:
Sketch → Include Library → Add .ZIP Library → Selecionar cada arquivo
```

### 3. Configurar Hub Central
```cpp
// Use o arquivo: simple_hub_example.ino
// Deixe esta linha descomentada:
#define IS_HUB_CENTRAL

// Upload no ESP32 do hub
// Abra Serial Monitor (115200 baud)
// ANOTE O MAC ADDRESS mostrado!
```

### 4. Configurar Nós Sensores
```cpp
// Use o arquivo: simple_hub_example.ino
// COMENTE esta linha:
// #define IS_HUB_CENTRAL

// Linha 18 - substitua pelo MAC do hub:
uint8_t HUB_MAC[6] = {0x24, 0x6F, 0x28, 0xAA, 0xBB, 0xCC}; // ALTERE!

// Upload em cada ESP32 sensor
```

## 🎯 Teste Rápido

### No Hub Central:
```
# Serial Monitor mostrará:
=== HUB CENTRAL INICIANDO ===
MAC do Hub: 24:6F:28:AA:BB:CC
Configure este MAC nos nós sensores!

# Digite comandos:
help          # Lista comandos
ping_all      # Testa conexão com nós
led_on_all    # Liga LEDs dos nós
status        # Status do hub
```

### Nos Nós Sensores:
```
# Serial Monitor mostrará:
=== NÓ SENSOR INICIANDO ===
Meu MAC: 24:6F:28:DD:EE:FF
Hub Central: 24:6F:28:AA:BB:CC

# A cada 10 segundos:
[NODE_EEFF] Enviado: T=25.3°C, H=65.2%, RSSI=-45dBm
```

### No Hub (recebendo dados):
```
┌─── DADOS RECEBIDOS ────┐
│ Nó: NODE_EEFF          │
│ MAC: 24:6F:28:DD:EE:FF │
│ Temp:   25.3°C         │
│ Umid:   65.2%          │
│ RSSI:    -45 dBm       │
│ Uptime: 15423 ms       │
└────────────────────────┘
```

## 🔧 Personalização

### Adicionar Sensores Reais
```cpp
// No nó sensor, função send_sensor_data():
#include "DHT.h"
DHT dht(DHT_PIN, DHT22);

data.temperature = dht.readTemperature();
data.humidity = dht.readHumidity();
```

### Alterar Intervalo de Envio
```cpp
// Linha ~140 (nó sensor):
if (millis() - last_send > 5000) {  // 5 segundos em vez de 10
```

### Adicionar Novos Comandos
```cpp
// No hub, função process_hub_command():
else if (cmd == "reset_all") {
    send_broadcast_command("RESET");
}

// No nó, função process_hub_command():
else if (strcmp(command, "RESET") == 0) {
    ESP.restart();
}
```

## 📊 Arquitetura

```
         ┌─────────────────┐
         │   HUB CENTRAL   │ ← Serial Monitor
         │   (1x ESP32)    │   comandos/dados
         └─────────────────┘
                 │
     ┌───────────┼───────────┐
     │           │           │
┌─────────┐ ┌─────────┐ ┌─────────┐
│ SENSOR1 │ │ SENSOR2 │ │ SENSOR3 │
│(ESP32)  │ │(ESP32)  │ │(ESP32)  │
└─────────┘ └─────────┘ └─────────┘
```

### ✅ Vantagens desta Arquitetura:
- **Centralizada**: Todos os dados chegam ao hub
- **Escalável**: Adicione quantos sensores precisar
- **Bidirecional**: Hub pode enviar comandos
- **Tolerante a falhas**: ESP-NOW mesh permite roteamento
- **Baixo consumo**: Comunicação eficiente

### ⚠️ Limitações:
- **Single point of failure**: Se hub falha, perde controle central
- **Latência**: Comunicação passa sempre pelo hub
- **Throughput**: Limited pelo processamento do hub

## 🐛 Troubleshooting

### Nó não conecta ao hub:
1. Verificar MAC do hub está correto no código do nó
2. Verificar mesmo canal WiFi (WIFI_CHANNEL)
3. Verificar mesmo Network ID
4. Verificar distância física

### Hub não recebe dados:
1. Verificar Serial Monitor do nó para erros
2. Verificar `free(recv_data->data)` no event handler
3. Reiniciar ambos os dispositivos

### Performance ruim:
1. Reduzir intervalo de envio dos sensores
2. Verificar interferência WiFi no canal
3. Verificar memória disponível (`ESP.getFreeHeap()`)

## 📈 Próximos Passos

### Armazenamento:
- Salvar dados em SD Card ou SPIFFS
- Enviar dados para servidor web/MQTT

### Interface:
- Adicionar display OLED no hub
- Criar web interface para controle

### Sensores:
- Integrar sensores reais (DHT22, BMP280, etc.)
- Adicionar GPS para localização

### Comunicação:
- Adicionar WiFi/Ethernet no hub para internet
- Implementar bridge para outras redes