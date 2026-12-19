# M01 / issue #8 — Envelope mecânico e circuito hidráulico

**Estado: requisitos e modelo de decisão.** Dimensões dependem dos componentes de #3; preencher e revisar com hardware.

## Circuito hidráulico de referência (a confirmar)

```mermaid
flowchart LR
    R[Reservatório\n+ sensor de nível] --> F[Sensor de vazão\n(lado frio)] --> P[Bomba] --> H[Aquecedor\n+ sensor de temperatura\n+ corte térmico] --> S[Saída/chuveiro\nsobre o filtro] --> C[Filtro + recipiente]
```

Justificativa proposta: sensor de vazão no lado frio (menor exigência térmica do sensor); sensor de nível no ponto mais baixo útil do reservatório; aquecedor de passagem ou caldeira pequena — escolha da equipe com base em #25. Se o aquecedor for de caldeira, o "Heating" aquece antes de despejar (já suportado pela máquina de estados).

## Requisitos
| Requisito | Critério |
|---|---|
| Separação água/eletrônica | eletrônica acima ou ao lado do circuito, com barreira e caminho de gotejamento que não passa pela placa (R8) |
| Drenagem | ponto baixo drenável; reservatório removível ou com acesso para limpeza |
| Partes quentes | aquecedor e tubos quentes inacessíveis ao toque, com isolamento térmico (R14) |
| Materiais | adequados a contato com alimentos e à temperatura máxima (≥ temperatura de corte) |
| Fixação | sensores fixos sem tensão nos fios; bomba com amortecimento de vibração |
| Estabilidade | base estável com reservatório cheio; filtro centralizado sob a saída |
| Manutenção | acesso à placa e ao corte térmico sem desmontar o circuito de água |

## Tabela de envelope (a preencher)
| Componente | Dimensões (mm) | Massa (g) | Fixação | Folga térmica | Observações |
|---|---|---|---|---|---|
| | | | | | |

Critério de aceite: desenho de interfaces aprovado por hardware; montagem e riscos térmicos previstos; mockup ou modelo revisado.
