# Hardware

Guardar aqui esquemas, PCB, BOM, pinagem, procedimentos e relatórios. `firmware/include/coffee/config/BoardConfig.h` é a fonte central da pinagem (verificada em compilação).

| Documento | Issue | Estado |
|---|---|---|
| [interfaces.md](interfaces.md) — requisitos de componentes, regras de GPIO, tabelas de pinos/BOM/potência | #3 | a preencher pela equipe |
| [risk-analysis.md](risk-analysis.md) — matriz de risco e proteções independentes | #4 | proposta para revisão |
| [design-review-checklist.md](design-review-checklist.md) — revisão de esquema e PCB | #5, #6 | modelo |
| [protocols/H04-validacao-placa.md](protocols/H04-validacao-placa.md) | #7 | protocolo |
| [protocols/S04-liberacao-termica.md](protocols/S04-liberacao-termica.md) | #24 | protocolo |
| [protocols/C01-planta-termica.md](protocols/C01-planta-termica.md) + `scripts/analyze-thermal.py` | #25 | protocolo + análise |
| [protocols/C02-calibracao-vazao.md](protocols/C02-calibracao-vazao.md) + `scripts/calibrate-flow.py` | #26 | protocolo + análise |

Ainda dependem de trabalho físico da equipe: seleção de componentes, esquema/PCB nativos, montagem, ensaios e relatórios (`hardware/reports/`). Nenhuma liberação térmica está implícita nesta base.
