#pragma once
// Copie este arquivo para Secrets.h (ignorado pelo Git) e configure valores
// ÚNICOS por aparelho antes de gravar o firmware. Nunca reutilize os exemplos.
// Senha WPA2 do AP: 8 a 63 caracteres.
#define COFFEE_AP_PASSWORD ""
// Token Bearer da API: 32 a 128 caracteres imprimíveis, aleatórios e únicos.
// Gere fora do Git (ex.: gerador criptograficamente seguro) e não o compartilhe.
#define COFFEE_WEB_TOKEN ""
// Senha da gravação OTA pela rede (>= 8 caracteres). Vazia = OTA desativado.
#define COFFEE_OTA_PASSWORD ""
// Opcional (bancada): rede Wi-Fi inicial, usada só se nenhuma estiver salva.
// #define COFFEE_STA_SSID "minha-rede"
// #define COFFEE_STA_PASSWORD "senha-da-rede"
// Opcional (SOMENTE BANCADA): abrir a página também pelo IP da rede local.
// Sem TLS: qualquer um na rede pode observar o tráfego. Token continua exigido.
// #define COFFEE_WEB_ALLOW_STA
