#pragma once
// Valores da BANCADA do protótipo (18/12/2026) — PRELIMINARES, para teste
// SUPERVISIONADO. Para usar: copie para Calibration.h (ignorado pelo Git).
// Sem sensor de nível e sem corte térmico independente.

// Receitas (vazão dentro do que a bomba consegue: 6,5–7,9 mL/s).
#define COFFEE_LIMITS_APPROVED
#define COFFEE_LIMIT_MIN_TEMPERATURE_C 40.0f
#define COFFEE_LIMIT_MAX_TEMPERATURE_C 94.0f   // ~97 °C já é fervura em SP
#define COFFEE_LIMIT_MIN_VOLUME_ML 10.0f
#define COFFEE_LIMIT_MAX_VOLUME_ML 300.0f
#define COFFEE_LIMIT_MIN_FLOW_ML_S 6.6f
#define COFFEE_LIMIT_MAX_FLOW_ML_S 7.9f
#define COFFEE_LIMIT_MAX_WAIT_S 120.0f
#define COFFEE_LIMIT_MAX_TOTAL_VOLUME_ML 600.0f

// Supervisor: corta tudo a 97 °C ou com leitura do DS18B20 parada por 3 s.
#define COFFEE_SAFETY_APPROVED
#define COFFEE_SAFETY_MAX_TEMPERATURE_C 97.0f
#define COFFEE_SAFETY_MAX_SAMPLE_AGE_MS 3000u
// Sem sensor de nível: falta de água NÃO é detectada diretamente.
#define COFFEE_NO_WATER_SENSOR
// Proteção substituta: com a resistência ligada, a temperatura tem de subir
// pelo menos 1 °C a cada 2 min (sensor fora da água / reservatório vazio => falha).
#define COFFEE_BREW_HEATING_RISE_WINDOW_MS 120000u
#define COFFEE_BREW_MIN_HEATING_RISE_C 1.0f

// Controle térmico PROVISÓRIO (reservatório aquecido), sem caracterização:
// potência total abaixo de ~10 °C do alvo, integral lenta. Ajustar com o ensaio C01.
#define COFFEE_THERMAL_APPROVED
#define COFFEE_THERMAL_KP 0.10f
#define COFFEE_THERMAL_KI 0.0005f
#define COFFEE_THERMAL_MAX_DUTY 1.0f
#define COFFEE_BREW_MAX_HEATING_MS 900000u      // 15 min por fase de aquecimento
#define COFFEE_BREW_TEMPERATURE_TOLERANCE_C 2.0f

// Bomba (MOSFET, PWM 1 kHz): 50 % -> 300 mL/44,47 s; 80 % -> 300 mL/40,295 s.
// vazão = 5,581 + 2,330*duty; mínimo 40 %. Volume ESTIMADO (sem sensor de vazão).
#define COFFEE_FLOW_APPROVED
#define COFFEE_FLOW_INTERCEPT_ML_S 5.581f
#define COFFEE_FLOW_AT_FULL_DUTY_ML_S 7.911f
#define COFFEE_FLOW_MIN_DUTY 0.40f
#define COFFEE_FLOW_KP 0.0f
#define COFFEE_FLOW_KI 0.0f
#define COFFEE_FLOW_VOLUME_TOLERANCE_ML 1.0f
