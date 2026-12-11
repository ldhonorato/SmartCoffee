#!/usr/bin/env python3
"""Publica o backlog via gh; sem --apply apenas mostra o plano remoto."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'docs/backlog.json'
DEP_START = '<!-- coffeemaker:dependencies:start -->'
DEP_END = '<!-- coffeemaker:dependencies:end -->'


def normalized(value):
    return ' '.join(unicodedata.normalize('NFKD', value).encode('ascii', 'ignore').decode().lower().split())


def validate(data):
    keys = [item['key'] for item in data['issues']]
    assert len(keys) == len(set(keys)), 'Chaves duplicadas'
    assert len(data['milestones']) == len(set(data['milestones'])), 'Milestones duplicados'
    titles = [normalized(item['title']) for item in data['issues']]
    assert len(titles) == len(set(titles)), 'Títulos duplicados'
    by_key = {item['key']: item for item in data['issues']}
    visited = set()
    active = set()

    def visit(key):
        assert key not in active, f'Ciclo em {key}'
        if key in visited:
            return
        active.add(key)
        for dependency in by_key[key]['dependencies']:
            assert dependency in by_key, f'Dependência inexistente: {dependency}'
            visit(dependency)
        active.remove(key)
        visited.add(key)

    for item in data['issues']:
        assert item['milestone'] in data['milestones']
        assert all(label in data['labels'] for label in item['labels'])
        assert item['complexity'] in ('pequena', 'média', 'grande')
        for field in ('goal', 'requirements', 'subtasks', 'files', 'acceptance', 'test'):
            assert item[field], f'{item["key"]}: campo vazio {field}'
        visit(item['key'])


def dependencies(item, numbers):
    lines = [DEP_START]
    lines += [f'- #{numbers[key]} ({key})' if key in numbers else f'- {key} (publicação pendente)'
              for key in item['dependencies']]
    if not item['dependencies']:
        lines.append('Nenhuma.')
    return '\n'.join(lines + [DEP_END])


def body(item, numbers):
    return '\n'.join([
        f'<!-- coffeemaker:{item["key"]} -->',
        '## Contexto e objetivo', '', item['goal'], '',
        '## Requisitos relacionados', '', item['requirements'], '',
        '## Atividades', '', *['- [ ] ' + task for task in item['subtasks']], '',
        '## Módulos e arquivos', '', *['- `' + path + '`' for path in item['files']], '',
        '## Dependências', '', dependencies(item, numbers), '',
        '## Critérios de aceitação', '', item['acceptance'], '',
        '## Procedimento de teste', '', item['test'], '',
        '## Complexidade', '', item['complexity'], '',
        'Entrega pelos alunos, via PR com evidências de teste. Responsáveis serão definidos pelo professor/equipe.'
    ])


def gh_api(endpoint, method='GET', payload=None, paginated=False):
    args = ['gh', 'api', endpoint, '--method', method]
    if paginated:
        args += ['--paginate', '--slurp']
    if payload is not None:
        args += ['--input', '-']
    result = subprocess.run(args, input=json.dumps(payload, ensure_ascii=False) if payload is not None else None,
                            text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(result.stderr.strip())
    value = json.loads(result.stdout) if result.stdout.strip() else None
    return [item for page in value for item in page] if paginated else value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true', help='Criar itens ausentes no GitHub')
    parser.add_argument('--offline', action='store_true', help='Validar e listar backlog sem acessar GitHub')
    parser.add_argument('--repo', help='owner/repo; padrão vem do backlog')
    parser.add_argument('--map', type=Path, help='JSON opcional de equivalências: {"issues":{"F01":12},"milestones":{"Fundação e arquitetura":1}}')
    args = parser.parse_args()
    if args.apply and args.offline:
        parser.error('--apply e --offline são incompatíveis')
    data = json.loads(DATA.read_text())
    validate(data)
    if args.offline:
        print(f"Backlog válido: {len(data['milestones'])} milestones e {len(data['issues'])} issues; dependências sem ciclos.")
        for item in data['issues']:
            print(f"{item['key']}: {item['title']} | depende de {', '.join(item['dependencies']) or '—'}")
        return
    if not shutil.which('gh'):
        raise RuntimeError('GitHub CLI (gh) não encontrado. Instale-o e execute gh auth login. Use --offline para validar localmente.')
    repo = args.repo or data['repository']
    if not re.fullmatch(r'[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+', repo):
        raise RuntimeError('Repositório inválido: use owner/repo')
    base = 'repos/' + repo
    mapping = json.loads(args.map.read_text()) if args.map else {}
    milestones = gh_api(base + '/milestones?state=all&per_page=100', paginated=True)
    labels = gh_api(base + '/labels?per_page=100', paginated=True)
    issues = [x for x in gh_api(base + '/issues?state=all&per_page=100', paginated=True) if 'pull_request' not in x]
    print(f'Repositório: {repo}. Itens existentes (abertos e fechados):')
    for milestone in milestones:
        print(f"  Milestone {milestone['number']}: {milestone['title']} ({milestone['state']})")
    for issue in issues:
        print(f"  #{issue['number']}: {issue['title']} ({issue['state']})")

    def match(items, title, number=None, marker=None):
        candidates = [x for x in items if (x['number'] == number if number is not None else
                      normalized(x['title']) == normalized(title) or (marker and marker in (x.get('body') or '')))]
        if number is not None and not candidates:
            raise RuntimeError(f'Equivalência inexistente: {title} -> {number}')
        if len(candidates) > 1:
            raise RuntimeError(f'Múltiplos equivalentes para {title}; forneça --map')
        return candidates[0] if candidates else None

    # Resolver ambiguidades antes de qualquer escrita.
    existing_milestones = {name: match(milestones, name, mapping.get('milestones', {}).get(name)) for name in data['milestones']}
    existing_issues = {item['key']: match(issues, item['title'], mapping.get('issues', {}).get(item['key']),
                                        f'<!-- coffeemaker:{item["key"]} -->') for item in data['issues']}
    milestone_numbers = {}
    for name, existing in existing_milestones.items():
        print(('Reutilizar' if existing else 'Criar') + ' milestone: ' + name)
        if not existing and args.apply:
            existing = gh_api(base + '/milestones', 'POST', {'title': name})
        if existing:
            milestone_numbers[name] = existing['number']
    existing_labels = {normalized(label['name']): label['name'] for label in labels}
    label_names = {}
    for name, color in data['labels'].items():
        label_names[name] = existing_labels.get(normalized(name), name)
        if normalized(name) not in existing_labels:
            print('Criar label: ' + name)
            if args.apply:
                gh_api(base + '/labels', 'POST', {'name': name, 'color': color})
    numbers = {key: item['number'] for key, item in existing_issues.items() if item}
    for item in data['issues']:
        key = item['key']
        print(f"{'Reutilizar' if key in numbers else 'Criar'} {key}: {item['title']}")
        if key not in numbers and args.apply:
            created = gh_api(base + '/issues', 'POST', {
                'title': item['title'], 'body': body(item, numbers),
                'milestone': milestone_numbers[item['milestone']],
                'labels': [label_names[label] for label in item['labels']]
            })
            numbers[key] = created['number']
            existing_issues[key] = created
    if not args.apply:
        print('Prévia concluída sem alterações. Revise equivalências semânticas; use --map quando os títulos diferirem. Para publicar, repita com --apply.')
        return
    # Atualizar apenas a seção gerada de dependências; preservar texto e checklists dos alunos.
    for item in data['issues']:
        existing = existing_issues[item['key']]
        old_body = existing.get('body') or ''
        if f'<!-- coffeemaker:{item["key"]} -->' in old_body and DEP_START in old_body and DEP_END in old_body:
            new_body = re.sub(re.escape(DEP_START) + r'.*?' + re.escape(DEP_END),
                              lambda _: dependencies(item, numbers), old_body, flags=re.DOTALL)
            if old_body != new_body:
                gh_api(base + f'/issues/{existing["number"]}', 'PATCH', {'body': new_body})
        print(f"{item['key']}: https://github.com/{repo}/issues/{numbers[item['key']]}")
    print('Publicação concluída. Nenhum responsável atribuído; estado dos itens existentes preservado.')


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, AssertionError, ValueError, KeyError, OSError) as exc:
        print(f'Erro: {exc}', file=sys.stderr)
        sys.exit(1)
