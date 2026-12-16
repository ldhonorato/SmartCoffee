# CoffeeMaker — base de trabalho dos alunos

**Estado atual: estrutura didática em desenvolvimento.** O gerenciamento Wi-Fi RF01 (AP protegido, STA, scan assíncrono, timeout e reconexão) está implementado e possui testes de host com driver simulado; ainda falta validar em placa e integrar a persistência da issue #10. Persistência, receitas, controle e interface continuam pendentes. Stubs retornam `NotImplemented`; segurança recusa operação; simulações não acessam GPIO. Não conectar atuadores energizáveis a esta base.

## Início rápido

```sh
python3 -m pip install platformio==6.2.0
sh scripts/test-host.sh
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
│   ├── data/      esqueleto HTML/CSS/JS
│   └── test/      teste da base inerte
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

Modelo definitivo da ESP32; componentes e pinagem; polaridades e proteções independentes; limites de receitas; tolerâncias e calibração; estratégias de controle; autorização da API e geração/entrega segura de senha AP individual por dispositivo; formato/versionamento do armazenamento de receitas; orçamento temporal do laço. A proteção da branch principal deve ser configurada pelo mantenedor conforme CONTRIBUTING.
