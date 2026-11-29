import type { ConditionalClosure, CppSyntaxPort, NamespaceClosure, PreprocessorPort, SourcePort } from './ports.ts';

export type StyleRule = 'template' | 'namespace' | 'anonymous' | 'conditional';

export interface StyleIssue {
  rule: StyleRule | 'typescript-ascii' | 'code-ascii';
  path: string;
  line: number;
  column: number;
  message: string;
}

export interface StyleReport {
  issues: StyleIssue[];
  namespacesChecked: number;
  conditionalsChecked: number;
  typescriptFilesChecked?: number;
  codeFilesChecked?: number;
}

function namesNamespace(comment: string | undefined, name: string): boolean {
  if (!comment) return false;
  if (!name) return /^anonymous namespace(?:\b|$)/.test(comment);
  const prefix = `namespace ${name}`;
  return comment.startsWith(prefix) && !/[\w:]/.test(comment[prefix.length] ?? '');
}

function namespaceCommentIssue(path: string, closing: NamespaceClosure,
                               rule: 'namespace' | 'anonymous'): StyleIssue | undefined {
  if (namesNamespace(closing.comment, closing.name)) return undefined;
  const required = closing.name ? `namespace ${closing.name}` : 'anonymous namespace';
  return { rule, path, line: closing.line, column: closing.column,
    message: `Close this namespace with a comment beginning "${required}".` };
}

function conditionalCommentIssue(path: string, closing: ConditionalClosure): StyleIssue | undefined {
  const required = closing.hasElse ? 'branches:' : 'guard:';
  const comment = closing.comment?.trim() ?? '';
  if (comment.startsWith(required) && comment.slice(required.length).trim()) return undefined;
  return { rule: 'conditional', path, line: closing.line, column: closing.column,
    message: `Close ${closing.opening} with "// ${required} <explanation>".` };
}

export function styleReport(sources: SourcePort, syntax: CppSyntaxPort | undefined,
                            directives: PreprocessorPort | undefined,
                            rules: readonly StyleRule[] = ['template', 'namespace', 'conditional']): StyleReport {
  const needsCpp = rules.includes('template') || rules.includes('namespace') || rules.includes('anonymous');
  if (needsCpp && !syntax) {
    throw new Error('C++ syntax adapter is required for template and namespace checks');
  }
  if (rules.includes('conditional') && !directives) {
    throw new Error('Preprocessor adapter is required for conditional checks');
  }
  const report: StyleReport = { issues: [], namespacesChecked: 0, conditionalsChecked: 0 };
  for (const { path, content } of sources.cppFiles()) {
    if (needsCpp) {
      const inspected = syntax!.inspect(content, {
        classTypeParameters: rules.includes('template'),
        namespaceClosures: rules.includes('namespace') || rules.includes('anonymous'),
      });
      if (rules.includes('template')) {
        for (const { line, column } of inspected.classTypeParameters) {
          report.issues.push({ rule: 'template', path, line, column,
            message: 'Use typename instead of class for a type template parameter.' });
        }
      }
      if (rules.includes('namespace') || rules.includes('anonymous')) {
        for (const closing of inspected.namespaceClosures) {
          if (!rules.includes('namespace') && closing.name) continue;
          report.namespacesChecked++;
          const issue = namespaceCommentIssue(path, closing,
            rules.includes('namespace') ? 'namespace' : 'anonymous');
          if (issue) report.issues.push(issue);
        }
      }
    }
    if (rules.includes('conditional')) {
      for (const closing of directives!.conditionals(content, path)) {
        report.conditionalsChecked++;
        const issue = conditionalCommentIssue(path, closing);
        if (issue) report.issues.push(issue);
      }
    }
  }
  return report;
}
