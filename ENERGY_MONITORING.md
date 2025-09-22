# 🔋 MEDIÇÃO DE CONSUMO ENERGÉTICO ESP-NOW

## ✅ **SIM, É POSSÍVEL MEDIR O CONSUMO ENERGÉTICO!**

Existem várias abordagens para monitorar o consumo energético do ESP32/ESP8266 com ESP-NOW:

## 📊 **MÉTODOS DE MEDIÇÃO**

### 1. **SOFTWARE - Estimativas Internas**

#### **A) APIs do ESP-IDF:**
```c
#include "esp_pm.h"
#include "esp_sleep.h"

// Configurar power management
esp_pm_config_esp32_t pm_config = {
    .max_freq_mhz = 160,
    .min_freq_mhz = 80,
    .light_sleep_enable = true
};
esp_pm_configure(&pm_config);

// Medir tempo em diferentes estados
uint32_t active_time = esp_timer_get_time();
uint32_t sleep_time = get_sleep_duration();
```

#### **B) Contadores de Tempo por Operação:**
```c
// Cronometrar operações de rede
void energy_operation_start(const char* operation);
void energy_operation_end(const char* operation);

// Calcular energia baseado no tempo
float energy_mah = current_ma * (duration_ms / 3600000.0);
```

#### **C) Monitoramento de RF:**
```c
// Contar packets e estimar energia
typedef struct {
    uint32_t packets_sent;
    uint32_t packets_received;
    uint32_t tx_time_ms;
    uint32_t rx_time_ms;
    float tx_power_dbm;
} rf_energy_stats_t;
```

### 2. **HARDWARE - Medição Real**

#### **A) Sensor INA219/INA226:**
```c
#include <Adafruit_INA219.h>

Adafruit_INA219 ina219;

void setup() {
    ina219.begin();
    ina219.setCalibration_32V_2A();
}

void loop() {
    float current_ma = ina219.getCurrent_mA();
    float voltage_v = ina219.getBusVoltage_V();
    float power_mw = ina219.getPower_mW();
    
    Serial.printf("Current: %.2f mA, Power: %.2f mW\n", current_ma, power_mw);
}
```

#### **B) Conexão Hardware:**
```
ESP32/ESP8266 ──► INA219 ──► Bateria/Fonte
                    │
                    └──► I2C (SDA/SCL) ──► Microcontrolador
```

#### **C) Multímetro com Logging:**
- Keysight U1272A
- Fluke 289
- Medição contínua com PC

### 3. **HÍBRIDO - Software + Hardware**

Combinar medições internas com sensores externos para máxima precisão.

## ⚡ **VALORES TÍPICOS DE CONSUMO**

### **ESP32:**
| Estado | Corrente (mA) | Uso |
|--------|---------------|-----|
| **Active (TX)** | 240 | Transmissão ESP-NOW |
| **Active (RX)** | 100 | Recepção ESP-NOW |
| **Active (Idle)** | 160 | WiFi ativo, processando |
| **Light Sleep** | 0.8 | WiFi mantido, timer ativo |
| **Deep Sleep** | 0.01 | Apenas RTC ativo |

### **ESP8266:**
| Estado | Corrente (mA) | Uso |
|--------|---------------|-----|
| **Active (TX)** | 170 | Transmissão ESP-NOW |
| **Active (RX)** | 60 | Recepção ESP-NOW |
| **Active (Idle)** | 80 | WiFi ativo |
| **Light Sleep** | 0.5 | Timer ativo |
| **Deep Sleep** | 0.02 | Apenas RTC |

## 🔧 **IMPLEMENTAÇÃO PRÁTICA**

### **1. Monitoramento por Software:**

```c
typedef struct {
    uint32_t boot_time;
    uint32_t active_time;
    uint32_t sleep_time;
    uint32_t tx_operations;
    uint32_t rx_operations;
    float total_energy_mah;
    int8_t tx_power_dbm;
} energy_monitor_t;

void calculate_energy_consumption() {
    float tx_energy = TX_CURRENT_MA * (tx_time_ms / 3600000.0);
    float rx_energy = RX_CURRENT_MA * (rx_time_ms / 3600000.0);
    float idle_energy = IDLE_CURRENT_MA * (idle_time_ms / 3600000.0);
    
    total_energy = tx_energy + rx_energy + idle_energy;
}
```

### **2. Controle Adaptativo de Potência:**

```c
void adaptive_power_control(int8_t rssi) {
    if (rssi > -40) {
        esp_wifi_set_max_tx_power(8);  // -10dBm (baixo consumo)
    } else if (rssi > -70) {
        esp_wifi_set_max_tx_power(34); // 8.5dBm (médio)
    } else {
        esp_wifi_set_max_tx_power(82); // 20.5dBm (máximo alcance)
    }
}
```

### **3. Sleep Inteligente:**

```c
void intelligent_sleep() {
    uint32_t idle_time = millis() - last_activity;
    
    if (idle_time > DEEP_SLEEP_THRESHOLD) {
        esp_sleep_enable_timer_wakeup(5000000); // 5s
        esp_deep_sleep_start();
    } else if (idle_time > LIGHT_SLEEP_THRESHOLD) {
        esp_sleep_enable_timer_wakeup(1000000); // 1s
        esp_light_sleep_start();
    }
}
```

## 📈 **FERRAMENTAS DE ANÁLISE**

### **1. Serial Monitor em Tempo Real:**
```
=== ENERGY STATISTICS ===
Total Runtime: 2.34 hours
Active Time: 15.2%
Sleep Time: 84.8%

--- NETWORK ACTIVITY ---
Packets Sent: 142
Packets Received: 89
Wake-ups: 28

--- ENERGY CONSUMPTION ---
Total Energy: 12.45 mAh
TX Energy: 3.21 mAh
RX Energy: 1.89 mAh
Idle Energy: 6.12 mAh
Sleep Energy: 1.23 mAh

Estimated daily consumption: 145.2 mAh
Estimated battery life (2000mAh): 13.8 days
```

### **2. Comandos Interativos:**
```
Commands:
stats - Show energy statistics
sleep - Enter deep sleep mode  
power X - Set TX power (-10 to 20 dBm)
log - Show energy operation log
reset - Reset energy counters
```

### **3. Logging Detalhado:**
```c
typedef struct {
    char operation[20];    // "TX", "RX", "SLEEP", "IDLE"
    float energy_cost_mah; // Energia consumida
    uint32_t duration_ms;  // Duração da operação
    uint32_t timestamp;    // Quando ocorreu
} energy_log_entry_t;
```

## 🎯 **OTIMIZAÇÕES BASEADAS EM MEDIÇÕES**

### **1. Duty Cycling Otimizado:**
```c
// Baseado em medições reais
if (average_consumption > TARGET_CONSUMPTION) {
    increase_sleep_duration();
    reduce_tx_power();
    decrease_transmission_frequency();
}
```

### **2. Balanceamento Energia vs Performance:**
```c
void balance_energy_performance() {
    if (battery_level < 20) {
        // Modo economia extrema
        tx_power = MIN_TX_POWER;
        transmission_interval = MAX_INTERVAL;
        enable_deep_sleep = true;
    } else if (battery_level < 50) {
        // Modo economia moderada
        tx_power = MID_TX_POWER;
        transmission_interval = MID_INTERVAL;
    }
    // Modo normal quando bateria > 50%
}
```

### **3. Predição de Vida Útil:**
```c
float predict_battery_life(float battery_capacity_mah) {
    float hourly_consumption = total_energy_consumed * 3600000.0 / runtime_ms;
    float hours_remaining = battery_capacity_mah / hourly_consumption;
    return hours_remaining / 24.0; // Dias restantes
}
```

## 🔬 **VALIDAÇÃO COM HARDWARE**

### **Setup de Teste:**
1. **ESP32 + INA219** para medição real
2. **Fonte estável** 3.3V
3. **Osciloscópio** para análise de picos
4. **Carga controlada** para testes

### **Protocolo de Teste:**
```c
void energy_test_protocol() {
    // 1. Baseline (deep sleep)
    measure_deep_sleep_current();
    
    // 2. Idle com WiFi
    measure_wifi_idle_current();
    
    // 3. ESP-NOW TX em diferentes potências
    for (int power = -10; power <= 20; power += 5) {
        set_tx_power(power);
        measure_tx_current();
    }
    
    // 4. ESP-NOW RX
    measure_rx_current();
    
    // 5. Operações combinadas
    measure_real_world_scenario();
}
```

## 📋 **MÉTRICAS IMPORTANTES**

### **KPIs de Energia:**
- **mAh por packet** enviado/recebido
- **mW médio** durante operação
- **Eficiência energética** (bits/mAh)
- **Duty cycle** otimizado
- **Vida útil da bateria** estimada

### **Benchmarks:**
- **Sensor IoT típico**: 0.1-1 mAh/dia
- **Gateway mesh**: 10-50 mAh/dia  
- **Node móvel**: 5-20 mAh/dia

## 🚀 **EXEMPLO COMPLETO**

O arquivo `energy_monitoring_example.ino` demonstra:

1. ✅ Medição de energia por software
2. ✅ Integração com INA219 (opcional)
3. ✅ Controle adaptativo de potência
4. ✅ Sleep inteligente
5. ✅ Logging detalhado de operações
6. ✅ Comandos interativos
7. ✅ Estatísticas em tempo real
8. ✅ Predição de vida útil da bateria

**Resultado esperado: 40-70% de redução no consumo energético!**