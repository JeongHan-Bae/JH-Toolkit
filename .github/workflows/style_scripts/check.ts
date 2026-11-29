import { resolve } from 'node:path';
import { codeAsciiIssues, typescriptAsciiIssues } from './ascii_checks.ts';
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
const codeFiles = sources.checkedCodeFiles();
report.issues.push(...codeAsciiIssues(codeFiles));
report.codeFilesChecked = codeFiles.length;
publishStyleReport(report, { title: 'Code Style Check',
  success: 'C++ closing comments, template parameters, and checked source characters follow the style rules.' });
