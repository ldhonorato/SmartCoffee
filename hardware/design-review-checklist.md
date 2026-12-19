# Checklists de revisão de esquema e PCB (H02/#5 e H03/#6)

**Estado: modelos de revisão.** O esquema e o layout precisam ser feitos na ferramenta escolhida pela equipe (ex.: KiCad), com arquivos nativos versionados em `hardware/` e exportações (PDF do esquema, Gerbers, furação, BOM, posição). Cada item abaixo é marcado por um revisor de **outra equipe**, com observações.

## Esquema elétrico (#5)

- [ ] Arquivo nativo editável e PDF exportado na mesma revisão.
- [ ] Todos os sinais da tabela de `interfaces.md` presentes com o GPIO aprovado.
- [ ] Entrada de rede com fusível, chave e aterramento das partes metálicas (R9, R10).
- [ ] Corte térmico independente em série com o aquecedor (R1, R6).
- [ ] Estágio do aquecedor: SSR/relé dimensionado (corrente, tensão, dissipação, dissipador).
- [ ] Estágio da bomba: transistor/driver com margem, diodo de roda livre, resistor de gate/base.
- [ ] Resistores de polarização mantendo saídas desligadas com GPIO flutuante (R5).
- [ ] Entradas 34–39 com pull externo; nível de água com circuito aberto = sem água.
- [ ] Proteção ESD/filtro em entradas que saem da placa (sensor, botão).
- [ ] Alimentação: regulador com margem de corrente (Wi-Fi tem picos), capacitores de desacoplamento próximos ao módulo, EN e IO0 conforme referência do fabricante.
- [ ] Conectores com polarização mecânica e rótulos; corrente nominal adequada.
- [ ] ERC da ferramenta sem erros não justificados (anexar relatório).
- [ ] BOM com fabricante/modelo e alternativa; correntes e isolamento revisados.

## PCB (#6)

- [ ] Netlist idêntica ao esquema revisado (sem alterações não refletidas).
- [ ] Separação física entre rede elétrica e baixa tensão; distâncias de escoamento/isolação conforme a tensão de trabalho e a norma de referência adotada pela equipe; fendas quando necessário.
- [ ] Largura de trilhas e cobre para a corrente do aquecedor (ou fiação externa ao SSR).
- [ ] Antena do módulo ESP32 fora de planos de cobre, conforme keep-out do fabricante.
- [ ] Planos de terra e retorno de corrente da bomba sem passar sob o módulo.
- [ ] Furação e conectores compatíveis com a mecânica (M01).
- [ ] DRC sem erros não justificados (anexar relatório).
- [ ] Gerbers, furação, BOM e posição gerados da mesma revisão e conferidos em visualizador.

Registro: revisor, data, revisão do arquivo, pendências críticas (deve ser zero para fabricar).
