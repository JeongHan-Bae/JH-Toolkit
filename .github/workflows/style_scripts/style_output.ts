import { appendFileSync } from 'node:fs';
import type { StyleReport } from './checks.ts';

export function publishStyleReport(report: StyleReport, options: {
  title: string;
  anonymousOnly?: boolean;
  success?: string;
}): void {
  const { issues, namespacesChecked, conditionalsChecked } = report;
  const count = options.anonymousOnly
    ? `Checked ${namespacesChecked} anonymous namespace closures.`
    : `Checked ${namespacesChecked} namespace closures and ${conditionalsChecked} conditional directives.` +
      (report.typescriptFilesChecked === undefined ? '' :
        ` Checked ${report.typescriptFilesChecked} TypeScript files.`) +
      (report.codeFilesChecked === undefined ? '' :
        ` Checked ${report.codeFilesChecked} C++ and Gherkin source files for printable ASCII and LF.`);
  const lines = [`# ${options.title}`, count,
    issues.length ? `## ${issues.length} style issue(s)` : '## Passed',
    ...(issues.length ? [''] : options.success ? [options.success] : []),
    ...issues.map(issue => `- \`${issue.path}:${issue.line}:${issue.column}\`: ${issue.message}`)];
  const summary = lines.join('\n') + '\n';
  if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, summary);
  else process.stdout.write(summary);
  for (const issue of issues) {
    console.log(`::error file=${issue.path},line=${issue.line},col=${issue.column}::${issue.message}`);
  }
  if (issues.length) process.exitCode = 1;
}
