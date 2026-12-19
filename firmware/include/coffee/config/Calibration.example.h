#pragma once
// MODELO. Copie para Calibration.h SOMENTE com valores aprovados nos relatórios
// #24 (proteções independentes), #25 (planta térmica) e #26 (vazão), citando o
// relatório e a revisão em docs/decisions.md. Cada grupo é habilitado
// separadamente; um grupo ausente mantém o bloqueio correspondente.
// Os números abaixo são marcadores inválidos de propósito (NaN) para impedir uso
// acidental: substitua todos antes de definir a macro *_APPROVED.

// #define COFFEE_LIMITS_APPROVED            // relatório: hardware/reports/...
#define COFFEE_LIMIT_MIN_TEMPERATURE_C (0.0f / 0.0f)
#define COFFEE_LIMIT_MAX_TEMPERATURE_C (0.0f / 0.0f)
#define COFFEE_LIMIT_MIN_VOLUME_ML (0.0f / 0.0f)
#define COFFEE_LIMIT_MAX_VOLUME_ML (0.0f / 0.0f)
#define COFFEE_LIMIT_MIN_FLOW_ML_S (0.0f / 0.0f)
#define COFFEE_LIMIT_MAX_FLOW_ML_S (0.0f / 0.0f)
#define COFFEE_LIMIT_MAX_WAIT_S (0.0f / 0.0f)
#define COFFEE_LIMIT_MAX_TOTAL_VOLUME_ML (0.0f / 0.0f)

// #define COFFEE_SAFETY_APPROVED            // abaixo do corte térmico independente
#define COFFEE_SAFETY_MAX_TEMPERATURE_C (0.0f / 0.0f)
#define COFFEE_SAFETY_MAX_SAMPLE_AGE_MS 0u

// #define COFFEE_THERMAL_APPROVED           // scripts/analyze-thermal.py
#define COFFEE_THERMAL_KP (0.0f / 0.0f)
#define COFFEE_THERMAL_KI (0.0f / 0.0f)
#define COFFEE_THERMAL_MAX_DUTY (0.0f / 0.0f)
#define COFFEE_BREW_MAX_HEATING_MS 0u
#define COFFEE_BREW_TEMPERATURE_TOLERANCE_C (0.0f / 0.0f)
// Falha se a resistência estiver ligada e a temperatura não subir (sensor fora
// da água, reservatório vazio). Recomendado sem sensor de nível.
// #define COFFEE_BREW_HEATING_RISE_WINDOW_MS 120000u
// #define COFFEE_BREW_MIN_HEATING_RISE_C 1.0f

// #define COFFEE_FLOW_SENSOR_APPROVED       // scripts/calibrate-flow.py
#define COFFEE_FLOW_SENSOR_PULSES_PER_ML (0.0f / 0.0f)
#define COFFEE_FLOW_SENSOR_MAX_PLAUSIBLE_ML_S (0.0f / 0.0f)

// #define COFFEE_FLOW_APPROVED
#define COFFEE_FLOW_AT_FULL_DUTY_ML_S (0.0f / 0.0f)
// Modelo linear vazão = intercepto + (cheio - intercepto)*duty (bomba sem sensor).
// #define COFFEE_FLOW_INTERCEPT_ML_S (0.0f / 0.0f)
#define COFFEE_FLOW_KP (0.0f / 0.0f)
#define COFFEE_FLOW_KI (0.0f / 0.0f)
#define COFFEE_FLOW_MIN_DUTY (0.0f / 0.0f)
#define COFFEE_FLOW_VOLUME_TOLERANCE_ML (0.0f / 0.0f)

// Protótipo SEM sensor de nível: desliga a verificação de falta de água no
// firmware. Só com corte térmico independente validado (#24). Registrar em D5.
// #define COFFEE_NO_WATER_SENSOR
