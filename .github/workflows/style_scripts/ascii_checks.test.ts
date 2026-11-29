import { test } from 'node:test';
import { deepStrictEqual, strictEqual } from 'node:assert';
import { codeAsciiIssues, typescriptAsciiIssues } from './ascii_checks.ts';

test('TypeScript source permits printable ASCII and LF but reports Unicode and controls', () => {
  const emoji = String.fromCodePoint(0x1F600);
  const content = `const face = "${emoji}";\n\tconst value = 1;\n`;
  const issues = typescriptAsciiIssues([{ path: 'script.ts', content }]);
  deepStrictEqual(issues.map(issue => [issue.rule, issue.line, issue.path]), [
    ['typescript-ascii', 1, 'script.ts'], ['typescript-ascii', 2, 'script.ts'],
  ]);
  strictEqual(issues[0]?.column, content.indexOf(emoji) + 1);
  strictEqual(issues[1]?.column, 1);
  deepStrictEqual(typescriptAsciiIssues([{ path: 'script.ts',
    content: 'const face = "\\uD83D\\uDE00";\n' }]), []);
});

test('selected code permits printable ASCII and LF but reports controls and Unicode', () => {
  const issues = codeAsciiIssues([{ path: 'tests/sample.feature', content: 'Given text\\n\n\tWhen input\r\n' }]);
  deepStrictEqual(issues.map(issue => [issue.rule, issue.line, issue.column]), [
    ['code-ascii', 2, 1], ['code-ascii', 2, 12],
  ]);
  deepStrictEqual(codeAsciiIssues([{ path: 'tests/sample.cpp',
    content: 'const char* text = "\\xE4\\xBD\\xA0";\n' }]), []);
  deepStrictEqual(codeAsciiIssues([{ path: 'tests/sample.feature',
    content: `Feature: ${String.fromCodePoint(0x4F60)}\n` }]).map(issue => issue.rule), ['code-ascii']);
});
