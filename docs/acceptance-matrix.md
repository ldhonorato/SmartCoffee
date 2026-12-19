# Matriz de aceitação e injeção de falhas (T01 / issue #34)

Rastreabilidade requisito → caso → evidência. **Simulação** (host, `sh scripts/test-host.sh`) e **bancada** são colunas separadas: resultado de simulação nunca substitui ensaio físico. Estado da simulação em 18/12/2026: todos os casos automatizados listados passam. Bancada: nenhum caso executado.

| ID | Req. | Caso | Simulação (teste) | Bancada (protocolo) |
|---|---|---|---|---|
| A01 | RF01 | AP protegido, scan, senha errada, timeout, reconexão | `wifi_test` ✔ | test-plan.md §RF01 ☐ |
| A02 | RF01 | Persistência após reboot; corrupção/escrita interrompida; NVS indisponível | `domain_test::testConfigStore` ✔ | reboot real ☐ |
| A03 | RF01 | Só credenciais que conectaram são gravadas | `wifi_test` ✔ | ☐ |
| A04 | RF01 | Reset físico (pressão longa) apaga só a rede; curta não reseta; botão preso no boot | `domain_test::testLocalInterface`, `testConfigStore` ✔ | botão real + receitas preservadas ☐ |
| A05 | RF01 | API de rede: auth, origem, JSON, limites | `web_test` ✔ | ☐ |
| A06 | RF02 | Validação 0/1/5/6 etapas, limites, NaN/∞, strings, campos | `domain_test::testRecipeValidation` ✔ | — |
| A07 | RF02 | CRUD, ids únicos, seleção, persistência, receita em uso | `domain_test::testRecipeCatalog`, `api_test::testRecipeCrud` ✔ | reboot real ☐ |
| A08 | RF02 | Flash corrompida e gravação interrompida em cada ponto | `domain_test::testRecipeCatalog` ✔ | corte de energia durante gravação ☐ |
| A09 | RF02 | Editor web 1..5 etapas, erro por campo, exclusão explícita | `test-web-panel.mjs` ✔ | celular/leitor de tela ☐ |
| A10 | RF03 | Todas as transições; 1 e 5 etapas; última pausa | `brew_test::testCompletesOneAndFiveStages` ✔ | C01/C02 liberados ☐ |
| A11 | RF03 | Início duplicado recusado; snapshot da receita | `brew_test` ✔ | — |
| A12 | RF03 | Cancelamento em cada estado ativo desliga saídas | `brew_test::testCancelInEveryActiveState` ✔ | medir saídas ☐ |
| A13 | RF03 | Overflow de millis durante preparo | `brew_test::testClockOverflow` ✔ | — |
| A14 | RF03 | Preparo sem Wi-Fi / perda de rede | independência estrutural ✔; painel `test-web-panel.mjs` ✔ | integration.md ☐ |
| A15 | RF04 | Status com todos os campos; leitura inválida = null | `api_test::testBrewApi`, `test-web-panel.mjs` ✔ | comparar com instrumentos ☐ |
| A16 | RF05 | Sem água (pré-check, aquecimento, despejo, reservatório esvaziando) | `brew_test::testFaults` ✔ | ☐ |
| A17 | RF05 | Sensor desconectado, obsoleto, implausível | `brew_test`, `domain_test::testSensors` ✔ | desconectar sensor ☐ |
| A18 | RF05 | Sobretemperatura | `brew_test` ✔ | S04 ☐ |
| A19 | RF05 | Bomba travada (NoFlow), timeout de etapa e de aquecimento | `brew_test`, `domain_test::testFlowControl` ✔ | ☐ |
| A20 | RF05 | Falha de atuador; arm prematuro; duty inválido; allOff prevalece | `brew_test`, `domain_test::testActuators` ✔ | H04 ☐ |
| A21 | RF05 | Reconhecimento com causa presente recusado; reinício exige PreCheck | `brew_test`, `api_test` ✔ | ☐ |
| A22 | RF05 | Boot/reset não retoma preparo; saídas desligadas | `brew_test::testBootDoesNotResume` ✔ | oscilograma H04 ☐ |
| A23 | RF05 | Parâmetros não aprovados bloqueiam preparo | `brew_test::testRefusals`, `scaffold_test` ✔ | — |
| A24 | RF05 | Proteção independente do firmware | — | S04 ☐ (obrigatório antes de aquecimento) |
| A25 | — | Determinismo do simulador; nenhum driver real nos testes | `brew_test::testDeterminism`, `test-network-policy.sh` ✔ | — |
| A26 | — | Orçamento temporal do laço | — | integration.md ☐ |

Critério de fechamento de #34: todas as linhas com evidência nas duas colunas aplicáveis, nenhuma falha crítica aberta, e limites/tolerâncias usados aprovados (D5/D12).
