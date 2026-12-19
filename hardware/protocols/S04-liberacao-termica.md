# S04 / issue #24 — Validação das proteções independentes e liberação térmica

**Pré-requisitos obrigatórios:** #7 (placa validada), #9 (hidráulica a frio sem vazamentos), #4 (matriz aprovada). Ensaio sob supervisão do responsável indicado pelo professor, com extintor apropriado, bancada não inflamável e EPI.

## Objetivo
Demonstrar que o corte térmico e as proteções elétricas desligam o aquecedor **sem depender do firmware**.

## Procedimento
1. Registrar componentes de proteção (modelo, temperatura nominal, corrente) e montagem (fotos).
2. Continuidade do terra das partes metálicas e isolamento rede/baixa tensão (instrumento adequado, por pessoa habilitada).
3. **Corte térmico:** com reservatório vazio ou volume mínimo definido, acionar o aquecedor por meio independente do firmware (ex.: saída forçada pelo estágio de teste), medir temperatura no corpo aquecido com termopar de referência e registrar a temperatura e o tempo de atuação. Repetir 3 vezes (se o dispositivo for de religamento).
4. **Falha de SSR em curto:** simular estágio permanentemente ligado e verificar atuação do corte.
5. **Fusível:** verificar dimensionamento por documentação (não provocar curto em rede elétrica).
6. Verificar que, após o corte, o religamento é manual e o firmware detecta sobretemperatura/sensor conforme esperado.

## Critério de liberação
Todas as atuações dentro dos limites do componente e abaixo da temperatura máxima dos materiais; nenhuma pendência crítica. Registro assinado pelo responsável de hardware e por revisor de outra equipe; anexar dados brutos.

Só após este registro: aprovar `COFFEE_SAFETY_MAX_TEMPERATURE_C` (abaixo da temperatura de corte) e iniciar #25.
