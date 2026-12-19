# Publicar o backlog

Publicado em [ldhonorato/SmartCoffee](https://github.com/ldhonorato/SmartCoffee): **35 issues (#1–#35), 9 milestones e 10 labels de organização**. As tarefas incluem dependências, critérios de aceitação e procedimentos de teste; nenhum aluno foi atribuído. A publicação foi conferida pela API do GitHub. Consulte os links individuais no [backlog](backlog.md) e os [milestones](https://github.com/ldhonorato/SmartCoffee/milestones).

GitHub CLI instalado e autenticado nesta sessão. As instruções abaixo servem para outros ambientes e reexecuções. A proteção da branch principal continua como atividade da equipe; não foi modificada por esta publicação.

## Execução

Instalar GitHub CLI conforme o ambiente e autenticar em uma conta com permissão de escrita de issues/milestones no repositório. Na raiz:

```sh
gh auth login
python3 scripts/publish-backlog.py --offline
python3 scripts/publish-backlog.py
python3 scripts/publish-backlog.py --apply
```

A execução padrão é uma prévia que consulta todos os itens abertos/fechados, com paginação, e lista o que será criado/reutilizado. A publicação usa `gh api` com JSON pela entrada padrão. Não usa shell para interpolar títulos ou corpos. `--repo owner/repo` permite selecionar outro destino; o padrão é `ldhonorato/SmartCoffee`.

## Equivalências e reexecução

O script detecta títulos equivalentes por normalização de caixa, acentos e espaços, e reconhece issues publicadas por chave HTML estável. Não consegue decidir equivalência semântica entre títulos diferentes. Revise a lista da prévia e forneça um mapa explícito quando necessário:

```json
{
  "issues": { "F01": 12 },
  "milestones": { "Fundação e arquitetura": 1 }
}
```

```sh
python3 scripts/publish-backlog.py --map /tmp/equivalencias.json
python3 scripts/publish-backlog.py --map /tmp/equivalencias.json --apply
```

Números do exemplo são ilustrativos. Títulos ambíguos interrompem a operação antes das escritas. A consulta inclui fechados para evitar recriação de entregas concluídas. Labels existentes mantêm suas cores. Itens equivalentes existentes mantêm milestone, corpo, labels, responsáveis e estado; revise divergências manualmente. Apenas a seção marcada de dependências das issues geradas pelo script é atualizada, preservando checklists e edições dos alunos.

Após criação, o script substitui chaves de dependências por referências `#numero` e imprime links. Dependências são referências textuais; não são bloqueios automáticos de merge. Em caso de falha parcial, corrigir acesso/conexão e repetir: itens reconhecidos são reutilizados. Evitar executar duas publicações simultâneas.

O script não publica o código local. Para disponibilizá-lo aos alunos, revisar alterações e seguir o fluxo de PR em [CONTRIBUTING.md](../CONTRIBUTING.md).

## Fluxo de PR e proteção da branch principal (F02 / issue #2)

A proteção exige permissão de administrador e não pode ser aplicada por quem só tem acesso de escrita. O mantenedor executa:

```sh
sh scripts/configure-branch-protection.sh          # prévia e estado atual
sh scripts/configure-branch-protection.sh --apply  # aplica e imprime a verificação
```

Regras: PR obrigatório com 1 aprovação (aprovações antigas descartadas a cada novo push), check `scaffold` obrigatório e atualizado com a base, conversas resolvidas, sem force push e sem exclusão. Administradores não ficam bloqueados (`enforce_admins=false`) para permitir correções emergenciais registradas. Evidência para a issue: saída da verificação do script e um PR de documentação mostrando a CI executada e o merge bloqueado até a revisão.

Limitações a registrar na issue: repositórios privados em plano gratuito podem não oferecer proteção de branch (a API responde 403/404); nesse caso, combinar a regra no fluxo (CONTRIBUTING) e revisar no fechamento de cada PR. Acesso das equipes: colaboradores com papel **Write** (abrir branches/PRs) e mantenedor com **Admin**; definir os nomes na própria issue.
