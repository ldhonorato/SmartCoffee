# Backlog preparado para GitHub

Status: 35 issues e 9 milestones publicados em [ldhonorato/SmartCoffee](https://github.com/ldhonorato/SmartCoffee/issues). Identificadores F01 etc. são chaves locais; os links abaixo apontam para as issues correspondentes. As dependências também estão referenciadas nas issues. Milestones agrupam entregas e não impõem ordem temporal: segurança começa junto ao hardware.

## Milestones

1. Fundação e arquitetura
2. Conectividade e configuração
3. Gerenciamento de receitas
4. Drivers e integração com hardware
5. Controle e caracterização experimental
6. Execução de receitas
7. Segurança
8. Integração
9. Testes e validação

## Entregas e dependências

| Chave | Entrega | Milestone | Depende de |
|---|---|---|---|
| [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) | [Revisar contratos e registrar decisões de arquitetura](#f01) | 1 | — |
| [F02 / #2](https://github.com/ldhonorato/SmartCoffee/issues/2) | [Configurar fluxo de PR e proteção da branch principal](#f02) | 1 | [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) |
| [H01 / #3](https://github.com/ldhonorato/SmartCoffee/issues/3) | [Selecionar componentes e revisar mapa de interfaces](#h01) | 4 | [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) |
| [S01 / #4](https://github.com/ldhonorato/SmartCoffee/issues/4) | [Definir análise de risco e proteções independentes](#s01) | 7 | [H01 / #3](https://github.com/ldhonorato/SmartCoffee/issues/3) |
| [H02 / #5](https://github.com/ldhonorato/SmartCoffee/issues/5) | [Projetar esquema elétrico e lista de materiais](#h02) | 4 | H01, S01 |
| [H03 / #6](https://github.com/ldhonorato/SmartCoffee/issues/6) | [Projetar e revisar PCB para fabricação](#h03) | 4 | [H02 / #5](https://github.com/ldhonorato/SmartCoffee/issues/5) |
| [H04 / #7](https://github.com/ldhonorato/SmartCoffee/issues/7) | [Montar placa e validar acionamento com cargas de teste](#h04) | 4 | H03, S01 |
| [M01 / #8](https://github.com/ldhonorato/SmartCoffee/issues/8) | [Definir envelope mecânico e circuito hidráulico](#m01) | 8 | H01, S01 |
| [M02 / #9](https://github.com/ldhonorato/SmartCoffee/issues/9) | [Construir estrutura e ensaiar hidráulica a frio](#m02) | 8 | [M01 / #8](https://github.com/ldhonorato/SmartCoffee/issues/8) |
| [N01 / #10](https://github.com/ldhonorato/SmartCoffee/issues/10) | [Implementar persistência de rede com Preferences](#n01) | 2 | [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) |
| [N02 / #11](https://github.com/ldhonorato/SmartCoffee/issues/11) | [Implementar AP protegido e conexão Wi-Fi não bloqueante](#n02) | 2 | [N01 / #10](https://github.com/ldhonorato/SmartCoffee/issues/10) |
| [N03 / #12](https://github.com/ldhonorato/SmartCoffee/issues/12) | [Implementar servidor LittleFS e API de configuração](#n03) | 2 | N02, S03 |
| [U01 / #13](https://github.com/ldhonorato/SmartCoffee/issues/13) | [Criar tela web de configuração Wi-Fi](#u01) | 2 | [N03 / #12](https://github.com/ldhonorato/SmartCoffee/issues/12) |
| [L01 / #14](https://github.com/ldhonorato/SmartCoffee/issues/14) | [Implementar reset físico de rede e interface local](#l01) | 2 | H01, N01 |
| [R01 / #15](https://github.com/ldhonorato/SmartCoffee/issues/15) | [Implementar validação de receitas e limites configuráveis](#r01) | 3 | [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) |
| [R02 / #16](https://github.com/ldhonorato/SmartCoffee/issues/16) | [Implementar catálogo persistente e seleção de receitas](#r02) | 3 | [R01 / #15](https://github.com/ldhonorato/SmartCoffee/issues/15) |
| [R03 / #17](https://github.com/ldhonorato/SmartCoffee/issues/17) | [Implementar API de receitas e seleção](#r03) | 3 | N03, R02 |
| [U02 / #18](https://github.com/ldhonorato/SmartCoffee/issues/18) | [Criar editor web de receitas em até cinco etapas](#u02) | 3 | [R03 / #17](https://github.com/ldhonorato/SmartCoffee/issues/17) |
| [D01 / #19](https://github.com/ldhonorato/SmartCoffee/issues/19) | [Implementar driver de temperatura e diagnóstico](#d01) | 4 | [H01 / #3](https://github.com/ldhonorato/SmartCoffee/issues/3) |
| [D02 / #20](https://github.com/ldhonorato/SmartCoffee/issues/20) | [Implementar leitura de vazão, volume e presença de água](#d02) | 4 | [H01 / #3](https://github.com/ldhonorato/SmartCoffee/issues/3) |
| [D03 / #21](https://github.com/ldhonorato/SmartCoffee/issues/21) | [Implementar drivers de bomba e aquecedor com desligamento seguro](#d03) | 4 | H04, S01 |
| [S02 / #22](https://github.com/ldhonorato/SmartCoffee/issues/22) | [Implementar supervisor de falhas e bloqueio de atuadores](#s02) | 7 | D01, D02, D03 |
| [S03 / #23](https://github.com/ldhonorato/SmartCoffee/issues/23) | [Definir e implementar autorização de comandos web](#s03) | 7 | [F01 / #1](https://github.com/ldhonorato/SmartCoffee/issues/1) |
| [S04 / #24](https://github.com/ldhonorato/SmartCoffee/issues/24) | [Validar proteções independentes e liberar ensaio térmico](#s04) | 7 | H04, M02, S01 |
| [C01 / #25](https://github.com/ldhonorato/SmartCoffee/issues/25) | [Caracterizar planta térmica e definir tolerâncias](#c01) | 5 | D01, D03, S02, S04 |
| [C02 / #26](https://github.com/ldhonorato/SmartCoffee/issues/26) | [Calibrar vazão e volume dispensado](#c02) | 5 | D02, D03, M02, S02 |
| [C03 / #27](https://github.com/ldhonorato/SmartCoffee/issues/27) | [Implementar controle de temperatura supervisionado](#c03) | 5 | [C01 / #25](https://github.com/ldhonorato/SmartCoffee/issues/25) |
| [C04 / #28](https://github.com/ldhonorato/SmartCoffee/issues/28) | [Implementar controle de vazão e término por volume](#c04) | 5 | [C02 / #26](https://github.com/ldhonorato/SmartCoffee/issues/26) |
| [B01 / #29](https://github.com/ldhonorato/SmartCoffee/issues/29) | [Construir simulador de planta e relógio para preparo](#b01) | 6 | F01, R01 |
| [B02 / #30](https://github.com/ldhonorato/SmartCoffee/issues/30) | [Implementar máquina de estados e sequenciamento de etapas](#b02) | 6 | B01, R02 |
| [B03 / #31](https://github.com/ldhonorato/SmartCoffee/issues/31) | [Integrar controles, cancelamento e falhas no preparo](#b03) | 6 | B02, C03, C04, S02 |
| [U03 / #32](https://github.com/ldhonorato/SmartCoffee/issues/32) | [Implementar API de preparo e painel de monitoramento](#u03) | 8 | B03, U02, N03 |
| [I01 / #33](https://github.com/ldhonorato/SmartCoffee/issues/33) | [Integrar protótipo e medir orçamento temporal do laço](#i01) | 8 | B03, U03, L01, M02, S04 |
| [T01 / #34](https://github.com/ldhonorato/SmartCoffee/issues/34) | [Executar matriz de aceitação e injeção de falhas](#t01) | 9 | [I01 / #33](https://github.com/ldhonorato/SmartCoffee/issues/33) |
| [T02 / #35](https://github.com/ldhonorato/SmartCoffee/issues/35) | [Documentar repetibilidade e entrega final do protótipo](#t02) | 9 | [T01 / #34](https://github.com/ldhonorato/SmartCoffee/issues/34) |

## F01

Issue: [#1](https://github.com/ldhonorato/SmartCoffee/issues/1)

**Revisar contratos e registrar decisões de arquitetura**

Contexto e objetivo: Revisar contratos com as equipes e definir limites de strings, relógio, eventos e injeção de dependências.

Requisitos: RF01–RF05. Complexidade: média.

Labels: documentação, firmware, prioridade:alta.

Arquivos: `docs/architecture.md`, `docs/interfaces.md`, `firmware/include/coffee`.

Dependências: nenhuma.

Atividades:

- [ ] Revisar contratos com as equipes e definir limites de strings, relógio, eventos e injeção de dependências.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Contratos revisados pelas equipes; decisões pendentes com responsável; nenhum pino inventado.

Procedimento de teste: Compilar consumidores de todos os headers e revisar exemplos JSON contra os tipos.

## F02

Issue: [#2](https://github.com/ldhonorato/SmartCoffee/issues/2)

**Configurar fluxo de PR e proteção da branch principal**

Contexto e objetivo: Confirmar branch principal, exigir PR, revisão e check scaffold; documentar acesso das equipes.

Requisitos: Transversal. Complexidade: pequena.

Labels: documentação, integração, testes, prioridade:normal.

Arquivos: `.github`, `CONTRIBUTING.md`.

Dependências: F01.

Atividades:

- [ ] Confirmar branch principal, exigir PR, revisão e check scaffold; documentar acesso das equipes.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: PR de exemplo executa checks; merge sem revisão bloqueado quando suportado; limitações de permissão/plano registradas.

Procedimento de teste: Abrir PR de documentação e anexar evidência das regras e execução da CI.

## H01

Issue: [#3](https://github.com/ldhonorato/SmartCoffee/issues/3)

**Selecionar componentes e revisar mapa de interfaces**

Contexto e objetivo: Selecionar sensores, bomba e aquecedor; documentar alimentação, interfaces, polaridades e GPIOs.

Requisitos: RF03,RF05. Complexidade: média.

Labels: hardware, firmware, segurança, prioridade:alta.

Arquivos: `hardware`, `firmware/include/coffee/config/BoardConfig.h`.

Dependências: F01.

Atividades:

- [ ] Selecionar sensores, bomba e aquecedor; documentar alimentação, interfaces, polaridades e GPIOs.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: BOM preliminar e mapa de pinos revisados; GPIOs compatíveis com boot e periféricos; estado desligado definido.

Procedimento de teste: Revisar datasheets e medir sinais de boot em bancada sem carga de potência.

## S01

Issue: [#4](https://github.com/ldhonorato/SmartCoffee/issues/4)

**Definir análise de risco e proteções independentes**

Contexto e objetivo: Analisar falhas de sensor, água, energia e atuadores; definir isolamento, fusíveis e corte térmico independente.

Requisitos: RF05. Complexidade: média.

Labels: segurança, hardware, prioridade:alta.

Arquivos: `hardware`, `docs/test-plan.md`.

Dependências: H01.

Atividades:

- [ ] Analisar falhas de sensor, água, energia e atuadores; definir isolamento, fusíveis e corte térmico independente.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Matriz risco/proteção aprovada; procedimento de liberação térmica e responsáveis documentados.

Procedimento de teste: Revisão técnica de cada falha e inspeção do esquema das proteções.

## H02

Issue: [#5](https://github.com/ldhonorato/SmartCoffee/issues/5)

**Projetar esquema elétrico e lista de materiais**

Contexto e objetivo: Produzir esquema editável, alimentação e estágios de acionamento com proteção.

Requisitos: RF05. Complexidade: média.

Labels: hardware, segurança, prioridade:normal.

Arquivos: `hardware`.

Dependências: H01, S01.

Atividades:

- [ ] Produzir esquema editável, alimentação e estágios de acionamento com proteção.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Esquema e BOM versionados; revisão de correntes, isolamento, conectores e polaridades sem pendências críticas.

Procedimento de teste: Executar verificações elétricas da ferramenta e checklist de revisão por outra equipe.

## H03

Issue: [#6](https://github.com/ldhonorato/SmartCoffee/issues/6)

**Projetar e revisar PCB para fabricação**

Contexto e objetivo: Criar layout, roteamento e exportações de fabricação a partir do esquema revisado.

Requisitos: RF05. Complexidade: média.

Labels: hardware, prioridade:normal.

Arquivos: `hardware`.

Dependências: H02.

Atividades:

- [ ] Criar layout, roteamento e exportações de fabricação a partir do esquema revisado.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: PCB editável, Gerbers e BOM coerentes; DRC sem erros não justificados; zonas de potência revisadas.

Procedimento de teste: Executar DRC e comparar nets/conectores com esquema, registrando revisão.

## H04

Issue: [#7](https://github.com/ldhonorato/SmartCoffee/issues/7)

**Montar placa e validar acionamento com cargas de teste**

Contexto e objetivo: Montar, inspecionar e medir alimentação/saídas usando cargas seguras.

Requisitos: RF05. Complexidade: média.

Labels: hardware, testes, segurança, prioridade:normal.

Arquivos: `hardware`, `docs/test-plan.md`.

Dependências: H03, S01.

Atividades:

- [ ] Montar, inspecionar e medir alimentação/saídas usando cargas seguras.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Relatório confirma saídas desligadas em boot/reset e sinais previstos; nenhuma liberação térmica implícita.

Procedimento de teste: Medir boot, reset, perda de alimentação e comandos em cargas de teste; anexar oscilogramas.

## M01

Issue: [#8](https://github.com/ldhonorato/SmartCoffee/issues/8)

**Definir envelope mecânico e circuito hidráulico**

Contexto e objetivo: Definir dimensões, reservatório, filtro, limpeza, materiais e separação água/eletrônica.

Requisitos: RF03,RF05. Complexidade: média.

Labels: mecânica, hardware, prioridade:normal.

Arquivos: `mechanical`.

Dependências: H01, S01.

Atividades:

- [ ] Definir dimensões, reservatório, filtro, limpeza, materiais e separação água/eletrônica.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Desenho de interfaces aprovado por hardware; montagem e riscos térmicos previstos.

Procedimento de teste: Revisar dimensões dos componentes e percurso de água com modelo ou mockup.

## M02

Issue: [#9](https://github.com/ldhonorato/SmartCoffee/issues/9)

**Construir estrutura e ensaiar hidráulica a frio**

Contexto e objetivo: Criar CAD editável, desenhos e BOM; montar protótipo e verificar fixação, limpeza e vazamentos.

Requisitos: RF03,RF05. Complexidade: média.

Labels: mecânica, testes, prioridade:normal.

Arquivos: `mechanical`.

Dependências: M01.

Atividades:

- [ ] Criar CAD editável, desenhos e BOM; montar protótipo e verificar fixação, limpeza e vazamentos.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Arquivos e montagem reproduzíveis; ensaio a frio sem vazamentos conforme protocolo acordado.

Procedimento de teste: Registrar duração, volumes, estabilidade e inspeção de vazamentos com fotos e medições.

## N01

Issue: [#10](https://github.com/ldhonorato/SmartCoffee/issues/10)

**Implementar persistência de rede com Preferences**

Contexto e objetivo: Implementar leitura, gravação e reset exclusivo de rede com tratamento de NVS ausente/corrompida.

Requisitos: RF01. Complexidade: média.

Labels: firmware, prioridade:normal.

Arquivos: `firmware/include/coffee/services/ConfigStore.h`, `firmware/src/services`.

Dependências: F01.

Atividades:

- [ ] Implementar leitura, gravação e reset exclusivo de rede com tratamento de NVS ausente/corrompida.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Credenciais persistem após reset; erro de leitura é explícito; reset preserva receitas; senhas não aparecem em logs.

Procedimento de teste: Testar boot limpo, save/load, reinicialização e reset com receita previamente armazenada.

## N02

Issue: [#11](https://github.com/ldhonorato/SmartCoffee/issues/11)

**Implementar AP protegido e conexão Wi-Fi não bloqueante**

Contexto e objetivo: Implementar AP/STA, scan assíncrono, reconexão e timeout; definir provisionamento de senha AP fora do Git.

Requisitos: RF01. Complexidade: média.

Labels: firmware, prioridade:normal.

Arquivos: `firmware/include/coffee/network/WifiManager.h`, `firmware/src/network`.

Dependências: N01.

Atividades:

- [ ] Implementar AP/STA, scan assíncrono, reconexão e timeout; definir provisionamento de senha AP fora do Git.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Scan e conexão acessíveis; AP exige senha; falhas não bloqueiam ticks; queda de rede tratada.

Procedimento de teste: Testar rede ausente, senha errada, timeout e reconexão medindo latência do laço.

## N03

Issue: [#12](https://github.com/ldhonorato/SmartCoffee/issues/12)

**Implementar servidor LittleFS e API de configuração**

Contexto e objetivo: Servir assets e rotas de scan/config/status com limites de entrada e autorização acordada.

Requisitos: RF01. Complexidade: média.

Labels: firmware, segurança, prioridade:normal.

Arquivos: `firmware/include/coffee/network/WebServer.h`, `firmware/src/network`, `firmware/data`.

Dependências: N02, S03.

Atividades:

- [ ] Servir assets e rotas de scan/config/status com limites de entrada e autorização acordada.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Rotas documentadas retornam códigos coerentes; JSON inválido rejeitado; respostas nunca contêm senha.

Procedimento de teste: Testar requisições válidas, JSON malformado, excesso de tamanho e tentativa sem autorização.

## U01

Issue: [#13](https://github.com/ldhonorato/SmartCoffee/issues/13)

**Criar tela web de configuração Wi-Fi**

Contexto e objetivo: Implementar formulário acessível para scan, seleção/manual, senha, progresso e erro de conexão.

Requisitos: RF01. Complexidade: média.

Labels: frontend, prioridade:normal.

Arquivos: `firmware/data`.

Dependências: N03.

Atividades:

- [ ] Implementar formulário acessível para scan, seleção/manual, senha, progresso e erro de conexão.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Fluxo completo utilizável em celular; erros visíveis; senha não persistida em localStorage nem logs.

Procedimento de teste: Executar fluxo com AP limpo, senha errada e conexão válida; verificar teclado e viewport móvel.

## L01

Issue: [#14](https://github.com/ldhonorato/SmartCoffee/issues/14)

**Implementar reset físico de rede e interface local**

Contexto e objetivo: Definir botões/indicação e implementar debounce, reset por pressão longa e indicação de estado.

Requisitos: RF01,RF04. Complexidade: média.

Labels: firmware, hardware, prioridade:normal.

Arquivos: `firmware/include/coffee/ui/LocalInterface.h`, `firmware/src/ui`.

Dependências: H01, N01.

Atividades:

- [ ] Definir botões/indicação e implementar debounce, reset por pressão longa e indicação de estado.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Tempo de pressão acordado; pressão curta não reseta; reset preserva receitas; nenhum delay de controle.

Procedimento de teste: Injetar bounce, pressão curta/longa e rollover do relógio; verificar indicação com hardware.

## R01

Issue: [#15](https://github.com/ldhonorato/SmartCoffee/issues/15)

**Implementar validação de receitas e limites configuráveis**

Contexto e objetivo: Validar estrutura, 1..5 etapas, valores finitos e limites configuráveis; retornar erro identificável por campo.

Requisitos: RF02. Complexidade: média.

Labels: firmware, testes, prioridade:normal.

Arquivos: `firmware/include/coffee/services/RecipeManager.h`, `firmware/include/coffee/models`, `firmware/test`.

Dependências: F01.

Atividades:

- [ ] Validar estrutura, 1..5 etapas, valores finitos e limites configuráveis; retornar erro identificável por campo.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Casos de fronteira cobertos; limites não configurados impedem aceite; quantidade consistente com array e JSON.

Procedimento de teste: Testar 0/1/5/6 etapas, limites, campos ausentes, NaN/infinito e strings excessivas.

## R02

Issue: [#16](https://github.com/ldhonorato/SmartCoffee/issues/16)

**Implementar catálogo persistente e seleção de receitas**

Contexto e objetivo: Implementar CRUD e seleção, definir schema e recuperação de gravação interrompida.

Requisitos: RF02. Complexidade: média.

Labels: firmware, prioridade:normal.

Arquivos: `firmware/include/coffee/services/RecipeManager.h`, `firmware/src/services`.

Dependências: R01.

Atividades:

- [ ] Implementar CRUD e seleção, definir schema e recuperação de gravação interrompida.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Catálogo persiste após reboot; ids únicos; erros de flash tratados; receita em uso protegida contra alteração.

Procedimento de teste: Criar/editar/excluir/selecionar, reiniciar e injetar corrupção/escrita interrompida.

## R03

Issue: [#17](https://github.com/ldhonorato/SmartCoffee/issues/17)

**Implementar API de receitas e seleção**

Contexto e objetivo: Expor catálogo, CRUD e seleção usando serviço validado e contrato JSON.

Requisitos: RF02. Complexidade: média.

Labels: firmware, prioridade:normal.

Arquivos: `firmware/src/network`, `docs/interfaces.md`.

Dependências: N03, R02.

Atividades:

- [ ] Expor catálogo, CRUD e seleção usando serviço validado e contrato JSON.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Todas as rotas propostas cobertas; erros de validação e conflito explícitos; nenhuma escrita contorna validação.

Procedimento de teste: Exercitar CRUD via HTTP incluindo id ausente, duplicidade e receita inválida.

## U02

Issue: [#18](https://github.com/ldhonorato/SmartCoffee/issues/18)

**Criar editor web de receitas em até cinco etapas**

Contexto e objetivo: Criar listagem, edição, exclusão e seleção com campos de unidades e mensagens de validação.

Requisitos: RF02. Complexidade: média.

Labels: frontend, prioridade:normal.

Arquivos: `firmware/data`.

Dependências: R03.

Atividades:

- [ ] Criar listagem, edição, exclusão e seleção com campos de unidades e mensagens de validação.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Editor suporta 1..5 etapas e seleção; erro do servidor não perde edição; exclusão exige intenção explícita.

Procedimento de teste: Executar CRUD em desktop/celular, cinco etapas e falhas HTTP; verificar acessibilidade dos campos.

## D01

Issue: [#19](https://github.com/ldhonorato/SmartCoffee/issues/19)

**Implementar driver de temperatura e diagnóstico**

Contexto e objetivo: Implementar sensor escolhido, timestamp e diagnóstico de desconexão/dado inválido.

Requisitos: RF04,RF05. Complexidade: média.

Labels: firmware, hardware, prioridade:normal.

Arquivos: `firmware/include/coffee/drivers/Sensors.h`, `firmware/src/drivers`.

Dependências: H01.

Atividades:

- [ ] Implementar sensor escolhido, timestamp e diagnóstico de desconexão/dado inválido.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Unidades °C; timestamp representa aquisição; falhas não viram leitura válida zero.

Procedimento de teste: Comparar com referência em pontos acordados; desconectar sensor e simular amostra obsoleta.

## D02

Issue: [#20](https://github.com/ldhonorato/SmartCoffee/issues/20)

**Implementar leitura de vazão, volume e presença de água**

Contexto e objetivo: Implementar sensores hidráulicos com unidade explícita, acumulação de volume e diagnóstico.

Requisitos: RF03,RF04,RF05. Complexidade: média.

Labels: firmware, hardware, prioridade:normal.

Arquivos: `firmware/include/coffee/drivers/Sensors.h`, `firmware/src/drivers`.

Dependências: H01.

Atividades:

- [ ] Implementar sensores hidráulicos com unidade explícita, acumulação de volume e diagnóstico.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Vazão/volume consistentes; água ausente identificada; contagem robusta às condições elétricas definidas.

Procedimento de teste: Injetar pulsos ou amostras conforme sensor escolhido, testar zero fluxo e reservatório vazio.

## D03

Issue: [#21](https://github.com/ldhonorato/SmartCoffee/issues/21)

**Implementar drivers de bomba e aquecedor com desligamento seguro**

Contexto e objetivo: Implementar saída normalizada, polaridades e allOff; limitar comandos e impedir habilitação prematura.

Requisitos: RF05. Complexidade: média.

Labels: firmware, hardware, segurança, prioridade:alta.

Arquivos: `firmware/include/coffee/drivers/Actuators.h`, `firmware/src/drivers`.

Dependências: H04, S01.

Atividades:

- [ ] Implementar saída normalizada, polaridades e allOff; limitar comandos e impedir habilitação prematura.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Boot/reset desligados; duty inválido recusado; allOff prevalece; teste só em cargas aprovadas.

Procedimento de teste: Medir 0%, limites e desligamento em cargas de teste; verificar falha/reset sem aquecimento real.

## S02

Issue: [#22](https://github.com/ldhonorato/SmartCoffee/issues/22)

**Implementar supervisor de falhas e bloqueio de atuadores**

Contexto e objetivo: Definir limites aprovados, freshness, deadlines e falhas retidas; desligar saídas e impedir reinício indevido.

Requisitos: RF05. Complexidade: média.

Labels: firmware, segurança, testes, prioridade:alta.

Arquivos: `firmware/include/coffee/control/SafetyController.h`, `firmware/src/control`.

Dependências: D01, D02, D03.

Atividades:

- [ ] Definir limites aprovados, freshness, deadlines e falhas retidas; desligar saídas e impedir reinício indevido.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Ausência de água, sensor, sobretemperatura e timeout desligam saídas dentro do limite acordado; falha exige reconhecimento seguro.

Procedimento de teste: Injetar cada falha e medir comando allOff; tentar start e acknowledge com causa ainda presente.

## S03

Issue: [#23](https://github.com/ldhonorato/SmartCoffee/issues/23)

**Definir e implementar autorização de comandos web**

Contexto e objetivo: Definir acesso ao provisionamento e comandos, proteção contra requisições indevidas e tratamento de segredos.

Requisitos: RF01,RF03,RF05. Complexidade: média.

Labels: segurança, firmware, prioridade:normal.

Arquivos: `docs/interfaces.md`, `firmware/src/network`.

Dependências: F01.

Atividades:

- [ ] Definir acesso ao provisionamento e comandos, proteção contra requisições indevidas e tratamento de segredos.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Modelo de acesso documentado; mutações não autorizadas recusadas; nenhum segredo em URL/resposta/log.

Procedimento de teste: Testar acesso autorizado e recusado, requisição de origem indevida e carga inválida.

## S04

Issue: [#24](https://github.com/ldhonorato/SmartCoffee/issues/24)

**Validar proteções independentes e liberar ensaio térmico**

Contexto e objetivo: Executar protocolo aprovado das proteções independentes e registrar liberação explícita para aquecimento.

Requisitos: RF05. Complexidade: média.

Labels: segurança, hardware, testes, prioridade:alta.

Arquivos: `hardware`, `docs/test-plan.md`.

Dependências: H04, M02, S01.

Atividades:

- [ ] Executar protocolo aprovado das proteções independentes e registrar liberação explícita para aquecimento.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Evidências revisadas demonstram corte independente do firmware; pendências críticas resolvidas antes do ensaio térmico.

Procedimento de teste: Executar ensaios previstos na análise de risco sob supervisão e registrar instrumentação/resultados.

## C01

Issue: [#25](https://github.com/ldhonorato/SmartCoffee/issues/25)

**Caracterizar planta térmica e definir tolerâncias**

Contexto e objetivo: Medir resposta térmica com protocolo seguro e estabelecer faixa operacional, limites e tolerâncias.

Requisitos: RF03,RF05. Complexidade: média.

Labels: hardware, firmware, testes, prioridade:normal.

Arquivos: `docs`, `hardware`.

Dependências: D01, D03, S02, S04.

Atividades:

- [ ] Medir resposta térmica com protocolo seguro e estabelecer faixa operacional, limites e tolerâncias.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Dados brutos, incerteza e modelo/decisão de controle documentados; limites aprovados.

Procedimento de teste: Repetir ensaios em condições especificadas e comparar curvas e dispersão.

## C02

Issue: [#26](https://github.com/ldhonorato/SmartCoffee/issues/26)

**Calibrar vazão e volume dispensado**

Contexto e objetivo: Caracterizar bomba/circuito a frio e calibrar volume/vazão com referência medida.

Requisitos: RF03,RF04. Complexidade: média.

Labels: hardware, firmware, testes, prioridade:normal.

Arquivos: `docs`, `hardware`.

Dependências: D02, D03, M02, S02.

Atividades:

- [ ] Caracterizar bomba/circuito a frio e calibrar volume/vazão com referência medida.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Curvas, constantes, incerteza e tolerâncias aprovadas e reproduzíveis.

Procedimento de teste: Medir volumes em diferentes comandos e repetir ensaios com níveis de reservatório definidos.

## C03

Issue: [#27](https://github.com/ldhonorato/SmartCoffee/issues/27)

**Implementar controle de temperatura supervisionado**

Contexto e objetivo: Implementar estratégia justificada pelos ensaios, reset e saturação respeitando segurança.

Requisitos: RF03,RF05. Complexidade: média.

Labels: firmware, testes, prioridade:normal.

Arquivos: `firmware/include/coffee/control/TemperatureController.h`, `firmware/src/control`.

Dependências: C01.

Atividades:

- [ ] Implementar estratégia justificada pelos ensaios, reset e saturação respeitando segurança.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Referência atendida nas tolerâncias aprovadas; falha gera saída zero; tempo de atualização limitado.

Procedimento de teste: Testar degrau, saturação e falha em simulação e protocolo térmico liberado.

## C04

Issue: [#28](https://github.com/ldhonorato/SmartCoffee/issues/28)

**Implementar controle de vazão e término por volume**

Contexto e objetivo: Controlar vazão e volume por etapa usando calibração, detectando falta de progresso.

Requisitos: RF03. Complexidade: média.

Labels: firmware, testes, prioridade:normal.

Arquivos: `firmware/include/coffee/control/FlowController.h`, `firmware/src/control`.

Dependências: C02.

Atividades:

- [ ] Controlar vazão e volume por etapa usando calibração, detectando falta de progresso.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Volume e vazão nas tolerâncias aprovadas; reset separa etapas; estagnação produz falha/timeout.

Procedimento de teste: Ensaiar alvos variados, zero fluxo e transição entre etapas com referência volumétrica.

## B01

Issue: [#29](https://github.com/ldhonorato/SmartCoffee/issues/29)

**Construir simulador de planta e relógio para preparo**

Contexto e objetivo: Criar doubles com registro de comandos e relógio controlável, sem GPIO; separar da simulação inerte inicial.

Requisitos: RF03,RF05. Complexidade: média.

Labels: firmware, testes, prioridade:normal.

Arquivos: `firmware/test`, `firmware/include/coffee/drivers`.

Dependências: F01, R01.

Atividades:

- [ ] Criar doubles com registro de comandos e relógio controlável, sem GPIO; separar da simulação inerte inicial.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Permite injetar leituras, tempo, falhas e observar saídas; execução determinística sem espera real.

Procedimento de teste: Repetir cenário com mesmo resultado e provar que nenhum driver real é vinculado ao teste.

## B02

Issue: [#30](https://github.com/ldhonorato/SmartCoffee/issues/30)

**Implementar máquina de estados e sequenciamento de etapas**

Contexto e objetivo: Implementar transições com controles simulados, snapshot da receita, pausas e progresso.

Requisitos: RF03. Complexidade: média.

Labels: firmware, testes, prioridade:normal.

Arquivos: `firmware/include/coffee/core/BrewController.h`, `firmware/src/core`.

Dependências: B01, R02.

Atividades:

- [ ] Implementar transições com controles simulados, snapshot da receita, pausas e progresso.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Uma e cinco etapas terminam; início duplicado recusado; última pausa respeitada; rede não é dependência.

Procedimento de teste: Avançar relógio manualmente, verificar todas as transições e testar overflow de millis.

## B03

Issue: [#31](https://github.com/ldhonorato/SmartCoffee/issues/31)

**Integrar controles, cancelamento e falhas no preparo**

Contexto e objetivo: Conectar supervisor, sensores e controles; implementar cancelamento, reconhecimento e precedência de falha.

Requisitos: RF03,RF05. Complexidade: média.

Labels: firmware, segurança, testes, prioridade:normal.

Arquivos: `firmware/src/core`, `firmware/src/main.cpp`.

Dependências: B02, C03, C04, S02.

Atividades:

- [ ] Conectar supervisor, sensores e controles; implementar cancelamento, reconhecimento e precedência de falha.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Cancelamento/falha desliga saídas em todos os estados ativos; reinício requer condições válidas; boot não retoma preparo.

Procedimento de teste: Injetar falhas/cancelamento por estado; testar reset, timeout e perda de Wi-Fi durante receita.

## U03

Issue: [#32](https://github.com/ldhonorato/SmartCoffee/issues/32)

**Implementar API de preparo e painel de monitoramento**

Contexto e objetivo: Expor início/cancelamento/reconhecimento/status e painel com todos os campos RF04.

Requisitos: RF03,RF04. Complexidade: média.

Labels: frontend, firmware, integração, prioridade:normal.

Arquivos: `firmware/src/network`, `firmware/data`.

Dependências: B03, U02, N03.

Atividades:

- [ ] Expor início/cancelamento/reconhecimento/status e painel com todos os campos RF04.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Estado e unidades coerentes; reconexão não reinicia preparo; falhas/leituras inválidas visíveis.

Procedimento de teste: Comparar painel com simulador, desconectar navegador/rede e testar cancelamento autorizado.

## I01

Issue: [#33](https://github.com/ldhonorato/SmartCoffee/issues/33)

**Integrar protótipo e medir orçamento temporal do laço**

Contexto e objetivo: Integrar conjunto revisado e medir impacto de rede, flash e UI no controle; justificar eventual concorrência.

Requisitos: RF01–RF05. Complexidade: média.

Labels: integração, firmware, hardware, mecânica, prioridade:normal.

Arquivos: `firmware/src/main.cpp`, `hardware`, `mechanical`, `docs`.

Dependências: B03, U03, L01, M02, S04.

Atividades:

- [ ] Integrar conjunto revisado e medir impacto de rede, flash e UI no controle; justificar eventual concorrência.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Montagem reproduzível; latência dentro do orçamento aprovado; preparo segue sem Wi-Fi; interfaces finais documentadas.

Procedimento de teste: Executar receita com tráfego web, persistência e desconexão; registrar tempos e montagem.

## T01

Issue: [#34](https://github.com/ldhonorato/SmartCoffee/issues/34)

**Executar matriz de aceitação e injeção de falhas**

Contexto e objetivo: Executar casos RF01–RF05 e regressões com rastreabilidade, separando simulação e bancada.

Requisitos: RF01–RF05. Complexidade: média.

Labels: testes, segurança, integração, prioridade:normal.

Arquivos: `docs/test-plan.md`, `firmware/test`, `docs`.

Dependências: I01.

Atividades:

- [ ] Executar casos RF01–RF05 e regressões com rastreabilidade, separando simulação e bancada.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Cada requisito tem evidência e resultado; nenhuma falha crítica aberta; limites/tolerâncias usados estão aprovados.

Procedimento de teste: Executar matriz completa, incluindo reboot, corrupção, cancelamentos, falhas e cinco etapas.

## T02

Issue: [#35](https://github.com/ldhonorato/SmartCoffee/issues/35)

**Documentar repetibilidade e entrega final do protótipo**

Contexto e objetivo: Repetir preparos conforme protocolo, consolidar desvios, manual de operação/montagem e limitações.

Requisitos: RF03,RF04,RF05. Complexidade: média.

Labels: testes, documentação, prioridade:normal.

Arquivos: `docs`, `README.md`, `hardware`, `mechanical`.

Dependências: T01.

Atividades:

- [ ] Repetir preparos conforme protocolo, consolidar desvios, manual de operação/montagem e limitações.
- [ ] Adicionar ou atualizar testes e evidências descritos abaixo.
- [ ] Revisar contratos/documentação e abrir PR referenciando esta issue.

Critérios de aceitação: Relatório apresenta dispersão e comparação com tolerâncias; manual permite reprodução; arquivos editáveis e evidências acessíveis.

Procedimento de teste: Equipe distinta reproduz ambiente e procedimento; revisar dados de repetição e itens pendentes.
