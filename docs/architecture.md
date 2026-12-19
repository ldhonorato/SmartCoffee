# Arquitetura inicial

O README original descreve a arquitetura pretendida. Esta base implementa, com testes de host: Wi-Fi e persistência NVS (RF01), catálogo de receitas em LittleFS (RF02), máquina de estados de preparo com controle térmico/hidráulico e supervisor de falhas (RF03/RF05), API e painel de monitoramento (RF04), interface física e simulador de planta. `NotImplemented` nunca significa sucesso. **Nada foi validado em placa** e o preparo permanece bloqueado até a aprovação de pinos, limites, calibração e proteções independentes (ver [decisions.md](decisions.md), D5/D11/D12).

## Organização

- `firmware/include/coffee/config`: pinagem central, todos os pinos indefinidos.
- `models`: receitas, etapas, limites, amostras, falhas e estado.
- `services`: persistência NVS da rede e catálogo de receitas em LittleFS.
- `util`: JSON estrito, CRC-32 e `LoopMonitor`.
- `network`: Wi-Fi, API HTTP de rede e servidor LittleFS para a interface local.
- `drivers`: interfaces abstratas de sensores/atuadores e implementações simuladas.
- `control`: temperatura, vazão/volume e supervisor de segurança.
- `core`: máquina de estados de preparo.
- `ui`: comandos físicos e indicação local.
- `firmware/src/main.cpp`: ponto de composição; escolhe drivers reais apenas com pinos atribuídos (e `COFFEE_ENABLE_ACTUATORS` para saídas), senão usa implementações inertes.
- `firmware/test/sim`: simulador de planta, relógio manual e doubles de armazenamento (somente host).
- `firmware/data`: interface HTML/CSS/JS servida pelo LittleFS, com tela de token, status, scan e provisionamento STA.
- `hardware`, `mechanical`: especificações e futuros arquivos de projeto.

Os contratos estão em headers para facilitar a leitura inicial. Ao implementar, separar declarações em `.h` e definições em `.cpp` sob `firmware/src`, mantendo as responsabilidades. Só os drivers têm polimorfismo inicialmente; não introduzir camadas ou tarefas sem necessidade demonstrada.

```mermaid
flowchart TD
    Web[Web / interface local] --> Brew[Máquina de estados]
    Web --> Recipes[Receitas]
    Wifi[Wi-Fi] --> Config[Configurações NVS]
    Recipes --> Storage[Persistência de receitas]
    Brew --> Safety[Segurança]
    Brew --> Control[Controle térmico e hidráulico]
    Safety --> Sensors[Sensores]
    Control --> Sensors
    Control --> Actuators[Atuadores]
    Safety --> Actuators
```

Dependências injetadas por construtor no `main.cpp` (D4). A máquina recebe uma cópia validada da receita; a execução não consulta rede nem armazenamento a cada etapa. O supervisor avalia toda amostra antes das transições e desliga as saídas (`allOff`) independentemente dos controladores; a proteção final continua sendo o hardware independente (#4/#24).

## Estados previstos

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Active: iniciar receita válida
    state Active {
        [*] --> PreCheck
        PreCheck --> Heating: sensores e segurança aprovados
        Heating --> Dispensing: temperatura aceita
        Dispensing --> Waiting: volume atingido
        Waiting --> Heating: próxima etapa
    }
    Active --> Error: falha ou timeout
    Active --> Cancelled: cancelar
    Waiting --> Completed: última pausa concluída
    Completed --> Idle: reconhecer
    Cancelled --> Idle: reconhecer
    Error --> Idle: causa resolvida e reconhecer
```

`Idle`, `Completed`, `Cancelled` e `Error`: saídas desligadas e reafirmadas a cada ciclo. `PreCheck`: aguarda até `preCheckTimeoutMs` por amostra válida, água e limites aprovados, sem energizar; só então chama `arm()`. `Heating`: bomba desligada; PI térmico; a temperatura é aceita após `settleMs` dentro da tolerância; `maxHeatingMs` gera `Timeout`. `Dispensing`: PI térmico + controle de vazão até o volume da etapa (estagnação = `NoFlow`, prazo = `Timeout`). `Waiting`: bomba desligada; mantém a temperatura (`holdTemperatureWhileWaiting`, padrão verdadeiro); após a pausa segue para a próxima etapa (Dispensing se já estiver na temperatura, senão Heating) ou `Completed` após a última pausa. Falhas de amostra são retidas pelo supervisor durante Heating/Dispensing/Waiting e prevalecem sobre qualquer transição do mesmo ciclo. Cancelar desliga as saídas imediatamente. `Error → Idle` exige `acknowledge()` sem causa presente. Nada é retomado após reset. Progresso = volume dispensado / volume total.

## Execução e tempo

O laço é cooperativo (D8), `tick(uint32_t nowMs)` e durações por diferença de timestamps sem sinal, contemplando overflow. Não usar `delay()` nem loops de espera de Wi-Fi na lógica de preparo. O `LoopMonitor` mede o maior intervalo entre iterações; o procedimento e o critério para tarefas FreeRTOS estão em [integration.md](integration.md).

## Segurança da base

As implementações inertes não usam GPIO/PWM e recusam acionamento; `GpioActuators` só é composto com pinos revisados e `COFFEE_ENABLE_ACTUATORS`. Isso NÃO define os níveis elétricos de uma placa conectada: não carregar esta base em equipamento com atuadores energizáveis. A plataforma foi fixada em `espressif32@6.10.0`, versão disponível e compilada nesta preparação. A configuração `esp32doit-devkit-v1` foi preservada do projeto existente e não confirma o modelo final. Proteções e polaridades continuam pendentes.

### Acesso web e segredos (S03 / issue #23)

O provisionamento, as receitas e os comandos de preparo usam um único papel `operator`, autenticado por Bearer de dispositivo. A camada WebServer aplica a guarda a todas as rotas `/api/` antes do despacho: interface AP + Host IP literal do AP + Bearer válido; além disso, toda mutação exige `Origin` explícito same-origin. Os assets estáticos são públicos apenas na interface AP para permitir abrir a página de login. As rotas RF02–RF04 ficam sob `/api/v1/`, usam POST/PUT/DELETE explícitos e passam pela mesma guarda, além das validações da máquina de estados e do SafetyController. Comandos nunca são aceitos via GET.

O token (`COFFEE_WEB_TOKEN`) e senha WPA2 (`COFFEE_AP_PASSWORD`) vêm de `Secrets.h`, fora do Git, e são únicos por aparelho. O token só trafega no cabeçalho Authorization; a senha STA só no corpo JSON de provisionamento. Não colocar segredos em URL, resposta ou logs. O console serial é somente diagnóstico de bancada, sem provisionamento ou impressão de SSID/credenciais. HTTP não tem TLS nesta versão; um participante já conectado ao AP pode observar tráfego. A política detalhada, códigos HTTP e limitações estão em `docs/interfaces.md`.
