# CoffeeMaker — base de trabalho dos alunos

**Estado atual: firmware funcional em simulação, sem validação em placa.** Implementados com testes de host: Wi-Fi com persistência NVS e reset físico (RF01), catálogo de receitas em LittleFS com editor web (RF02), máquina de estados de preparo com controle de temperatura/vazão (RF03), API e painel de monitoramento (RF04) e supervisor de falhas (RF05), além de simulador de planta. **O preparo permanece bloqueado por padrão:** pinos, limites, calibração e sintonia não foram aprovados (`configured=false`) e os atuadores reais exigem `COFFEE_ENABLE_ACTUATORS`. Seleção de componentes, esquema/PCB, montagem e ensaios físicos dependem da equipe (protocolos em `hardware/` e `mechanical/`). Não conectar atuadores energizáveis antes da liberação S04 (#24).

## Início rápido

```sh
python3 -m pip install platformio==6.2.0
# Node.js (versão LTS) é necessário para os testes da UI web.
sh scripts/test-host.sh
python3 scripts/test_analysis.py
python3 scripts/test_publish_backlog.py
python3 scripts/publish-backlog.py --offline
pio run -d firmware
pio run -d firmware -t buildfs
```

Para usar o equipamento sem hardware: `sh scripts/run-simulator.sh` compila o firmware para o computador com a planta simulada (tempo 10x) e serve a interface em `http://127.0.0.1:8080/` (token e redes de teste impressos no terminal; falhas via `/sim/fault?name=no_water|sensor|stuck_pump|clear`). Limites e sintonia do simulador são ilustrativos.

No VS Code, abrir `firmware/` como projeto PlatformIO. O alvo `esp32doit-devkit-v1` foi preservado; a placa definitiva e a pinagem ainda dependem da equipe. Os comandos acima não gravam o dispositivo. A primeira compilação pode baixar toolchains pela internet.

```text
├── docs/          requisitos, arquitetura, contratos, testes e backlog
├── hardware/      eletrônica, PCB e evidências a desenvolver
├── mechanical/    CAD, montagem e ensaios a desenvolver
├── firmware/
│   ├── platformio.ini
│   ├── include/coffee/{config,models,services,network,drivers,control,core,ui}/
│   ├── src/main.cpp
│   ├── data/      interface web local (HTML/CSS/JS)
│   └── test/      testes de host e simulador de planta (test/sim)
├── scripts/       testes, análise de ensaios, proteção de branch e backlog
└── .github/       CI e template de pull request
```

## Documentação e trabalho

- [Requisitos](docs/requirements.md), [arquitetura](docs/architecture.md), [interfaces](docs/interfaces.md) e [decisões](docs/decisions.md).
- [Matriz de aceitação](docs/acceptance-matrix.md), [integração](docs/integration.md) e [manual de operação](docs/operation-manual.md).
- [Hardware](hardware/README.md) e [mecânica](mechanical/README.md): interfaces, risco, checklists e protocolos de ensaio.
- [Plano de testes](docs/test-plan.md), [fluxo de contribuição](CONTRIBUTING.md) e [backlog/dependências](docs/backlog.md).
- [Publicação no GitHub](docs/github-setup.md) e [resultado da verificação](docs/verification.md).
- [Proposta original preservada](docs/proposal-original.md), incluindo diagramas e exemplo de receita.

O firmware usa laço cooperativo, injeção por construtor e módulos independentes (ver decisões D2–D4/D8). Não há tarefas FreeRTOS próprias. O template PlatformIO original foi preservado em `firmware/src/platformio-template.cpp.txt` e nos diretórios `platformio-template`.

## Decisões pendentes

Registradas com estado e responsável em [docs/decisions.md](docs/decisions.md): componentes e pinagem (D11, #3); limites, tolerâncias e sintonia (D12, #24–#26); validação em placa do servidor HTTP e do orçamento temporal (#33). A proteção da branch principal é aplicada pelo mantenedor com `scripts/configure-branch-protection.sh` (#2).

## Interface web local (RF01–RF04)

Copie `firmware/include/coffee/config/Secrets.example.h` para `Secrets.h` (já ignorado pelo Git) e configure `COFFEE_AP_PASSWORD` e um `COFFEE_WEB_TOKEN` aleatório exclusivo de pelo menos 32 caracteres. A interface acessível é servida pelo LittleFS em `http://192.168.4.1/` quando conectado ao AP; permite scan, seleção ou SSID manual, entrada de senha, progresso e mensagens de conexão; os assets também são recusados pela interface STA. Informe o token na página; ele permanece apenas em memória no navegador. Rotas de rede exigem Bearer, Host do AP e, no PUT, Origin same-origin; o uso de Bearer é a proposta pendente de ratificação em S03 (#23). O JSON de configuração é limitado a 256 bytes e processado pelo callback raw para não passar pelo log do parser genérico. O build está configurado para desativar logs do core (`CORE_DEBUG_LEVEL=0`). A configuração STA é gravada na NVS somente após a conexão ser estabelecida. A mesma página traz o editor de receitas (`recipes.js`) e o painel de preparo (`brew.js`). O servidor HTTP continua síncrono: a latência do loop com clientes lentos precisa ser medida em placa antes de usar junto ao controle de preparo.
