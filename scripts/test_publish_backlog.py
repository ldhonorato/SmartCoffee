"""Testes do publicador com API em memória; não acessa GitHub."""
import contextlib
import copy
import importlib.util
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location('publisher', Path(__file__).with_name('publish-backlog.py'))
publisher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(publisher)


class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.collections = {'milestones': [], 'labels': [], 'issues': []}
        self.mutations = []

    def api(self, endpoint, method='GET', payload=None, paginated=False):
        suffix = endpoint.split('/')[3].split('?')[0]
        items = self.collections[suffix]
        if method == 'GET':
            return copy.deepcopy(items)
        self.mutations.append((endpoint, method, payload))
        if method == 'POST':
            result = dict(payload, number=len(items) + 1, state='open')
            items.append(result)
            return copy.deepcopy(result)
        if method == 'PATCH':
            number = int(endpoint.split('/')[-1])
            item = next(x for x in items if x['number'] == number)
            item.update(payload)
            return copy.deepcopy(item)
        raise AssertionError(method)

    def run_script(self, *args):
        with patch.object(sys, 'argv', ['publish-backlog.py', *args]), \
             patch.object(publisher.shutil, 'which', return_value='/mock/gh'), \
             patch.object(publisher, 'gh_api', side_effect=self.api), \
             contextlib.redirect_stdout(io.StringIO()):
            publisher.main()

    def test_preview_never_writes(self):
        self.run_script()
        self.assertEqual(self.mutations, [])

    def test_apply_reuses_and_preserves_student_edits(self):
        self.run_script('--apply')
        self.assertEqual(len(self.collections['milestones']), 9)
        self.assertEqual(len(self.collections['labels']), 10)
        self.assertEqual(len(self.collections['issues']), 35)
        for issue in self.collections['issues']:
            self.assertNotIn('assignees', issue)
            self.assertNotIn('publicação pendente', issue['body'])
        first = self.collections['issues'][0]
        first['body'] = first['body'].replace('- [ ]', '- [x]', 1) + '\nAnotação do aluno.'
        first['state'] = 'closed'
        previous = copy.deepcopy(self.collections)
        self.mutations.clear()
        self.run_script('--apply')
        self.assertEqual(self.collections, previous)
        self.assertEqual(self.mutations, [])

    def test_ambiguous_titles_abort_before_writes(self):
        title = json.loads(publisher.DATA.read_text())['issues'][0]['title']
        self.collections['issues'] = [dict(number=i, title=title, body='', state='open') for i in (1, 2)]
        with self.assertRaisesRegex(RuntimeError, 'Múltiplos equivalentes'):
            self.run_script('--apply')
        self.assertEqual(self.mutations, [])

    def test_partial_run_repairs_dependency_links(self):
        self.run_script('--apply')
        issue = self.collections['issues'][1]
        issue['body'] = issue['body'].replace('- #1 (F01)', '- F01 (publicação pendente)')
        self.mutations.clear()
        self.run_script('--apply')
        self.assertEqual(len(self.collections['issues']), 35)
        self.assertIn('- #1 (F01)', issue['body'])
        self.assertEqual([mutation[1] for mutation in self.mutations], ['PATCH'])


if __name__ == '__main__':
    unittest.main()
