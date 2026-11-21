import { resolve } from 'node:path';
import { styleReport, type StyleRule } from './checks.ts';
import { gitSources } from './git_sources.ts';
import { preprocessor } from './preprocessor.ts';
import { publishStyleReport } from './style_output.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

const selection = process.argv[2] ?? 'all';
if (!['all', 'namespace', 'anonymous', 'conditional'].includes(selection)) {
  throw new Error('Expected all, namespace, anonymous, or conditional');
}
const rules: StyleRule[] = selection === 'all' ? ['namespace', 'conditional'] : [selection as StyleRule];
const root = resolve(import.meta.dirname, '../../..');
const report = styleReport(gitSources(root),
  selection === 'conditional' ? undefined : await treeSitterCpp(),
  selection === 'conditional' || selection === 'all' ? preprocessor() : undefined, rules);
publishStyleReport(report, { title: 'C++ Closing Comment Style Check',
  anonymousOnly: selection === 'anonymous' });
