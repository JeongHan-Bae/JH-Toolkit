import { resolve } from 'node:path';
import { gitSources } from './git_sources.ts';
import { preprocessor } from './preprocessor.ts';

const root = resolve(import.meta.dirname, '../../..');
const syntax = preprocessor();
for (const { path, content } of gitSources(root).cppFiles()) {
  for (const closing of syntax.conditionals(content, path)) {
    console.log(JSON.stringify({
      path,
      opening: { directive: closing.opening, line: closing.openingLine,
        column: closing.openingColumn },
      elif: closing.elifBranches,
      else: closing.hasElse ? { line: closing.elseLine, column: closing.elseColumn } : null,
      closing: { line: closing.line, column: closing.column, comment: closing.comment ?? null },
      expectedCommentPrefix: closing.hasElse ? 'branches:' : 'guard:',
    }));
  }
}
