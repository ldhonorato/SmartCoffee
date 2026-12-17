# Arquitetura inicial

O README original descreve a arquitetura pretendida. Esta base contém contratos C++, gerenciamento de Wi-Fi (RF01), servidor HTTP/LittleFS para assets e rotas de rede, stubs explícitos e simulação inerte. `NotImplemented` nunca significa sucesso. Não há persistência NVS nem preparo operacional; API e Wi-Fi ainda exigem validação em placa.

## Organização

- `firmware/include/coffee/config`: pinagem central, todos os pinos indefinidos.
- `models`: receitas, etapas, limites, amostras, falhas e estado.
- `services`: persistência NVS e catálogo de receitas (implementações pendentes).
- `network`: Wi-Fi, API HTTP de rede e servidor LittleFS para a interface local.
- `drivers`: interfaces abstratas de sensores/atuadores e implementações simuladas.
- `control`: temperatura, vazão/volume e supervisor de segurança.
- `core`: máquina de estados de preparo.
- `ui`: comandos físicos e indicação local.
- `firmware/src/main.cpp`: ponto de composição, hoje somente inicializa a simulação e chama um tick inerte.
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

Setas representam dependências planejadas, ainda não conectadas. A máquina recebe uma cópia validada da receita; a execução não consulta rede nem armazenamento a cada etapa. Segurança deve poder desligar saídas independentemente dos controladores. Definir injeção desses módulos na atividade de integração da máquina de estados.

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

`Idle`, `Completed`, `Cancelled` e `Error`: saídas desligadas. `PreCheck`: validar receita, água e sensores, sem energizar. `Heating`: bomba desligada e aquecimento supervisionado. `Dispensing`: controle térmico e hidráulico supervisionado. `Waiting`: bomba desligada; política térmica deve ser definida e testada. Uma falha prevalece sobre qualquer comando. Não reiniciar automaticamente após reset/falha. No esqueleto, apenas `Idle` é observado, com falha `NotImplemented`.

## Execução e tempo

Começar com um laço cooperativo, `tick(uint32_t nowMs)` e durações por diferença de timestamps sem sinal, contemplando overflow. Não usar `delay()` nem loops de espera de Wi-Fi na lógica de preparo. Medir latência máxima antes de justificar tarefas FreeRTOS. Futuras operações de flash e rede precisam respeitar o orçamento temporal definido pela equipe.

## Segurança da base

A simulação não usa GPIO/PWM e recusa acionamento. Isso NÃO define os níveis elétricos de uma placa conectada: não carregar esta base em equipamento com atuadores energizáveis. A plataforma foi fixada em `espressif32@6.10.0`, versão disponível e compilada nesta preparação. A configuração `esp32doit-devkit-v1` foi preservada do projeto existente e não confirma o modelo final. Proteções e polaridades continuam pendentes.
