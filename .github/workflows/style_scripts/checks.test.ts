import { test } from 'node:test';
import { deepStrictEqual, strictEqual } from 'node:assert';
import { templateStyleIssues } from './checks.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

test('C++ syntax finds only class type template parameters', async () => {
  const source = [
    '// template<class CommentedOut> struct Ignored {};',
    'const char *text = "template<class InString>";',
    'class Ordinary {};',
    'template<class T, typename U, class... Rest, template<class> class Template>',
    'struct Example {};',
    'template<auto N, class Value = int> struct Another {};',
  ].join('\n');
  const syntax = await treeSitterCpp();
  const keywords = syntax.classTypeParameters(source);
  deepStrictEqual(keywords.map(item => [item.line, item.column]), [
    [4, 10], [4, 31], [4, 55], [4, 62], [6, 18],
  ]);
  for (const keyword of keywords) strictEqual(source.slice(keyword.startIndex, keyword.endIndex), 'class');
  const issues = templateStyleIssues({ cppFiles: () => [{ path: 'example.cpp', content: source }] }, syntax);
  strictEqual(issues.length, 5);
  strictEqual(issues[0]?.path, 'example.cpp');
});
