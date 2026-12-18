# Como contribuir

1. Professor/equipe escolhe uma issue e registra responsáveis; esta base não atribui alunos.
2. Criar branch `feat/<numero>-descricao`, `fix/<numero>-descricao` ou `docs/<numero>-descricao` a partir da principal atualizada.
3. Implementar uma entrega pequena, com referência `#<numero>` nos commits e documentação dos contratos alterados.
4. Executar `sh scripts/test-host.sh`, `python3 scripts/test_analysis.py` e `pio run -d firmware`; adicionar testes comportamentais da funcionalidade. Para frontend, empacotar LittleFS e verificar interação/acessibilidade.
5. Abrir PR usando o template e `Closes #<numero>`, explicando comportamento e anexando evidências. Pedir revisão de outro integrante.
6. Integrar somente após revisão e checks; encerrar a issue quando critérios forem atendidos.

## Definição de pronto

Critérios de aceite atendidos; compilação e testes relevantes aprovados; tratamento de erros e segurança revisado; contratos/documentos atualizados; evidências reproduzíveis; nenhum segredo ou arquivo gerado; aprovação de revisor. Hardware e mecânica incluem arquivos editáveis, exportações e relatório de ensaio. Não marcar stubs como funcionalidades entregues.

## Proteção da branch principal

Exigir PR, uma aprovação e check `scaffold`; impedir force push/exclusão e resolver conversas antes do merge. O mantenedor aplica com `sh scripts/configure-branch-protection.sh --apply` (prévia sem `--apply`); detalhes e limitações de plano em [github-setup.md](docs/github-setup.md). Registrar a saída da verificação na issue #2.

## Ferramentas

Instalar Python e PlatformIO Core (`python3 -m pip install platformio==6.2.0`) ou usar a extensão PlatformIO do VS Code abrindo a pasta `firmware`. Ter compilador C++ disponível para testes de host. Não adicionar dependências sem justificar. O alvo de placa existente é provisório; confirmar hardware antes de qualquer upload.
