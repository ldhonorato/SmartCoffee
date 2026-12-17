# CoffeeMaker — base de trabalho dos alunos

**Estado atual: estrutura didática em desenvolvimento.** O gerenciamento Wi-Fi RF01 (AP protegido, STA, scan assíncrono, timeout e reconexão) está implementado e possui testes de host com driver simulado; ainda falta validar em placa e integrar a persistência da issue #10. A interface web de rede (assets, scan, configuração e status) também está implementada, mas aguarda compilação/ensaio em placa. Persistência, receitas, controle e interface de preparo continuam pendentes. Stubs retornam `NotImplemented`; segurança recusa operação; simulações não acessam GPIO. Não conectar atuadores energizáveis a esta base.

## Início rápido

```sh
python3 -m pip install platformio==6.2.0
# Node.js (versão LTS) é necessário para os testes da UI web.
sh scripts/test-host.sh
python3 scripts/test_publish_backlog.py
python3 scripts/publish-backlog.py --offline
pio run -d firmware
pio run -d firmware -t buildfs
```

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
│   └── test/      testes de contratos, Wi-Fi e API HTTP
├── scripts/       testes locais e publicação do backlog com gh
└── .github/       CI e template de pull request
```

## Documentação e trabalho

- [Requisitos](docs/requirements.md), [arquitetura](docs/architecture.md) e [interfaces](docs/interfaces.md).
- [Plano de testes](docs/test-plan.md), [fluxo de contribuição](CONTRIBUTING.md) e [backlog/dependências](docs/backlog.md).
- [Publicação no GitHub](docs/github-setup.md) e [resultado da verificação](docs/verification.md).
- [Proposta original preservada](docs/proposal-original.md), incluindo diagramas e exemplo de receita.

O firmware começa com laço cooperativo, contratos C++ simples e módulos independentes. Os alunos devem implementar e integrar cada módulo em entregas revisáveis. Não há tarefas FreeRTOS criadas. O template PlatformIO original foi preservado em `firmware/src/platformio-template.cpp.txt` e nos diretórios `platformio-template`.

## Decisões pendentes

Modelo definitivo da ESP32; componentes e pinagem; polaridades e proteções independentes; limites de receitas; tolerâncias e calibração; estratégias de controle; formato/versionamento do armazenamento de receitas; orçamento temporal do laço; validação em placa do servidor HTTP e do mecanismo de autorização. A proteção da branch principal deve ser configurada pelo mantenedor conforme CONTRIBUTING.

## Interface web local (RF01)

Copie `firmware/include/coffee/config/Secrets.example.h` para `Secrets.h` (já ignorado pelo Git) e configure `COFFEE_AP_PASSWORD` e um `COFFEE_WEB_TOKEN` aleatório exclusivo de pelo menos 32 caracteres. A interface acessível é servida pelo LittleFS em `http://192.168.4.1/` quando conectado ao AP; permite scan, seleção ou SSID manual, entrada de senha, progresso e mensagens de conexão; os assets também são recusados pela interface STA. Informe o token na página; ele permanece apenas em memória no navegador. Rotas de rede exigem Bearer, Host do AP e, no PUT, Origin same-origin; o uso de Bearer é a proposta pendente de ratificação em S03 (#23). O JSON de configuração é limitado a 256 bytes e processado pelo callback raw para não passar pelo log do parser genérico. O build está configurado para desativar logs do core (`CORE_DEBUG_LEVEL=0`). A configuração STA é agendada em RAM; persistência depende da implementação NVS da issue #10. O servidor HTTP continua síncrono: a latência do loop com clientes lentos precisa ser medida em placa antes de usar junto ao controle de preparo.
