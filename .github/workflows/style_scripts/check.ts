import { appendFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { templateStyleIssues } from './checks.ts';
import { gitSources } from './git_sources.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

const root = resolve(import.meta.dirname, '../../..');
const issues = templateStyleIssues(gitSources(root), await treeSitterCpp());
const lines = ['# C++ Template Parameter Style Check'];
if (issues.length) {
  lines.push(`## ${issues.length} use(s) of class where typename is required`, '',
    ...issues.map(issue => `- \`${issue.path}:${issue.line}:${issue.column}\`: ${issue.message}`));
} else {
  lines.push('## Passed', 'All type template parameters use typename.');
}
const summary = lines.join('\n') + '\n';
if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, summary);
else process.stdout.write(summary);
for (const issue of issues) {
  console.log(`::error file=${issue.path},line=${issue.line},col=${issue.column}::${issue.message}`);
}
if (issues.length) process.exitCode = 1;
