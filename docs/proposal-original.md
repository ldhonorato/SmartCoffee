# CoffeeMaker — Cafeteira automática

Projeto educacional da disciplina de Sistemas Embarcados. O objetivo é desenvolver um protótipo de cafeteira automática de café coado, integrando firmware, eletrônica, mecânica e interface web.

## 1. Arquitetura do firmware

Stack proposta: ESP32, PlatformIO, Arduino Framework, C++, NVS/Preferences, LittleFS e interface web em HTML, CSS e JavaScript. FreeRTOS poderá ser utilizado quando tecnicamente justificado.

```mermaid
flowchart TD
    U[Smartphone ou computador] <--> WEB
    subgraph ESP[ESP32 — Firmware]
        WIFI[WiFi Manager — AP e STA] <--> WEB[Servidor web e API REST]
        WIFI <--> CFG[Config Manager — NVS]
        WEB <--> REC[Recipe Manager]
        CFG <--> REC
        WEB <--> BREW[Brew Controller — Máquina de estados]
        REC --> BREW
        LOCAL[Interface local] <--> BREW
        BREW --> TEMP[Temperature Controller]
        BREW --> FLOW[Flow Controller]
        SAFE[Safety Controller] --> BREW
        SAFE --> TEMP
        SAFE --> FLOW
        TEMP <--> TS[Driver de temperatura]
        TEMP --> HD[Driver do aquecedor]
        FLOW <--> FS[Driver de vazão]
        FLOW --> PD[Driver da bomba]
        LS[Driver de nível de água] --> SAFE
        TS --> SAFE
        FS --> SAFE
    end
    TS <--> SENSOR[Sensor de temperatura]
    FS <--> METER[Sensor de vazão]
    LS <--> LEVEL[Sensor de nível]
    HD --> HEATER[Aquecedor]
    PD --> PUMP[Bomba]
```

## 2. Configuração da rede Wi-Fi

Em condições de fábrica, a ESP32 disponibiliza uma rede própria protegida por senha e uma página de configuração. As credenciais são persistidas após uma conexão bem-sucedida. Um botão físico permite restaurar as configurações de rede.

```mermaid
flowchart TD
    START([Inicialização]) --> CHECK{Credenciais salvas?}
    CHECK -->|Não| AP[Ativar Access Point protegido]
    CHECK -->|Sim| STA[Tentar conexão em modo STA]
    AP --> PORTAL[Disponibilizar portal de configuração]
    PORTAL --> INPUT[Selecionar rede e informar credenciais]
    INPUT --> TEST[Testar conexão Wi-Fi]
    TEST --> OK{Conexão bem-sucedida?}
    OK -->|Não| PORTAL
    OK -->|Sim| SAVE[Salvar credenciais na NVS]
    SAVE --> NORMAL[Operação normal em modo STA]
    STA --> CONNECTED{Conectou dentro do timeout?}
    CONNECTED -->|Sim| NORMAL
    CONNECTED -->|Não| AP
    NORMAL --> LOST{Conexão perdida?}
    LOST -->|Sim| STA
    LOST -->|Não| NORMAL
    NORMAL --> RESET[Solicitação de restauração física]
    PORTAL --> RESET
    RESET --> CLEAR[Apagar credenciais de rede]
    CLEAR --> AP
```

A restauração de rede não deve apagar receitas. O gerenciamento da conexão deve ser não bloqueante e independente do controle do preparo. O tempo de acionamento do botão de restauração (proposta: cinco segundos) deverá ser validado pela equipe.

## 3. Configuração das receitas

Cada receita possui nome, identificador, temperatura de referência e uma sequência de etapas. Cada etapa define volume, vazão e tempo de espera após o despejo.

```mermaid
flowchart TD
    A([Abrir interface de receitas]) --> B[Selecionar ou criar receita]
    B --> C[Configurar nome e temperatura]
    C --> D[Configurar volume, vazão e espera da etapa]
    D --> E{Adicionar outra etapa?}
    E -->|Sim| D
    E -->|Não| F[Validar receita no firmware]
    F --> G{Parâmetros válidos?}
    G -->|Não| H[Informar erros de validação]
    H --> C
    G -->|Sim| I[Armazenar receita]
    I --> J([Receita disponível para seleção])
```

Exemplo de representação JSON (valores ilustrativos):

```json
{
  "id": "v60-classico",
  "name": "V60 Clássico",
  "temperature_c": 93,
  "stages": [
    {"volume_ml": 50, "flow_ml_s": 5, "wait_s": 30},
    {"volume_ml": 100, "flow_ml_s": 7, "wait_s": 15},
    {"volume_ml": 150, "flow_ml_s": 6, "wait_s": 0}
  ]
}
```

O volume total do exemplo é 300 mL. Inicialmente, propõe-se até cinco etapas por receita. Os limites de temperatura, volume e vazão dependem da caracterização do hardware.

## 4. Máquina de estados do preparo

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> PRE_CHECK: Iniciar receita
    state "Preparo ativo" as ACTIVE {
        [*] --> PRE_CHECK
        PRE_CHECK --> HEATING: Verificações aprovadas
        HEATING --> DISPENSING: Temperatura adequada
        DISPENSING --> WAITING: Volume da etapa atingido
        WAITING --> HEATING: Próxima etapa requer aquecimento
        WAITING --> DISPENSING: Próxima etapa e temperatura adequada
    }
    ACTIVE --> ERROR: Falha ou timeout
    ACTIVE --> CANCELLED: Cancelamento
    WAITING --> COMPLETED: Última etapa concluída
    COMPLETED --> IDLE: Reconhecer conclusão
    CANCELLED --> IDLE: Reconhecer cancelamento
    ERROR --> IDLE: Falha resolvida e reconhecida
```

| Estado | Responsabilidade |
|---|---|
| IDLE | Aguardar comando de início com atuadores desativados. |
| PRE_CHECK | Validar receita, sensores, disponibilidade de água e condições de segurança. |
| HEATING | Atingir a temperatura de referência dentro dos limites definidos. |
| DISPENSING | Controlar vazão e volume da etapa atual, monitorando temperatura e segurança. |
| WAITING | Manter a bomba desligada durante a pausa programada. |
| COMPLETED | Finalizar o preparo e desativar atuadores. |
| CANCELLED | Interromper o preparo e desativar atuadores. |
| ERROR | Desativar atuadores e registrar a falha; impedir reinício enquanto persistir. |

A execução deve ser não bloqueante e não depender da conexão Wi-Fi após o início do preparo. A segurança deve ser monitorada continuamente. O firmware não substitui proteções elétricas e térmicas independentes.

## 5. Organização do repositório

```text
coffee-maker/
├── README.md
├── docs/
│   ├── requirements.md
│   ├── architecture.md
│   ├── interfaces.md
│   └── test-plan.md
├── hardware/
├── mechanical/
└── firmware/
    ├── platformio.ini
    ├── include/
    │   ├── BoardConfig.h
    │   └── SystemConfig.h
    ├── src/
    │   ├── main.cpp
    │   ├── core/
    │   ├── models/
    │   ├── services/
    │   ├── network/
    │   ├── drivers/
    │   ├── control/
    │   └── ui/
    ├── data/
    └── test/
```

## 6. Fluxo de desenvolvimento

```mermaid
flowchart LR
    A[Issue GitHub] --> B[Branch de funcionalidade]
    B --> C[Implementação e testes]
    C --> D[Pull request]
    D --> E{Revisão aprovada?}
    E -->|Não| C
    E -->|Sim| F[Integração na branch principal]
    F --> G[Encerrar issue]
```

Uma issue somente será concluída quando os critérios de aceitação forem atendidos, os testes e suas evidências forem registrados, a documentação estiver atualizada e o pull request for revisado.

## 7. Decisões pendentes

- Modelo exato da ESP32, pinagem e componentes de hardware.
- Limites operacionais e tolerâncias de temperatura, volume e vazão.
- Estratégia de controle térmico e de vazão.
- Autorização para configuração e acionamento pela interface web.
- Proteções elétricas e térmicas independentes e procedimentos de teste seguro.

Este documento representa uma arquitetura preliminar para orientar o desenvolvimento pelos estudantes, não uma implementação validada.
