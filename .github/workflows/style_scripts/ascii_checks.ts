import type { SourceFile } from './ports.ts';
import type { StyleIssue } from './checks.ts';

function asciiIssues(files: readonly SourceFile[], rule: 'typescript-ascii' | 'code-ascii'): StyleIssue[] {
  const issues: StyleIssue[] = [];
  for (const { path, content } of files) {
    let line = 1;
    let column = 1;
    for (const character of content) {
      const codePoint = character.codePointAt(0)!;
      if (codePoint === 10) {
        line++;
        column = 1;
        continue;
      }
      if (codePoint < 32 || codePoint > 126) {
        const code = codePoint.toString(16).toUpperCase().padStart(4, '0');
        issues.push({ rule, path, line, column,
          message: `Source contains U+${code}; use printable ASCII and LF, with escapes for non-ASCII data.` });
      }
      column += character.length;
    }
  }
  return issues;
}

/** Enforce printable ASCII and LF in TypeScript source files. */
export function typescriptAsciiIssues(files: readonly SourceFile[]): StyleIssue[] {
  return asciiIssues(files, 'typescript-ascii');
}

/** Enforce printable ASCII and LF in selected C++ and Gherkin source files. */
export function codeAsciiIssues(files: readonly SourceFile[]): StyleIssue[] {
  return asciiIssues(files, 'code-ascii');
}
