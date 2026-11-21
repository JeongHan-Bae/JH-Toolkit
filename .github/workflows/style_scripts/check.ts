import { resolve } from 'node:path';
import { typescriptAsciiIssues } from './ascii_checks.ts';
import { styleReport } from './checks.ts';
import { gitSources } from './git_sources.ts';
import { preprocessor } from './preprocessor.ts';
import { publishStyleReport } from './style_output.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

const root = resolve(import.meta.dirname, '../../..');
const sources = gitSources(root);
const report = styleReport(sources, await treeSitterCpp(), preprocessor());
const tsFiles = sources.tsFiles();
report.issues.push(...typescriptAsciiIssues(tsFiles));
report.typescriptFilesChecked = tsFiles.length;
publishStyleReport(report, { title: 'Code Style Check',
  success: 'C++ closing comments, template parameters, and TypeScript source characters follow the style rules.' });
