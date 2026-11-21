import type { CppSyntaxPort, SourcePort } from './ports.ts';

export interface TemplateStyleIssue {
  path: string;
  line: number;
  column: number;
  message: string;
}

export function templateStyleIssues(sources: SourcePort, syntax: CppSyntaxPort): TemplateStyleIssue[] {
  return sources.cppFiles().flatMap(({ path, content }) =>
    syntax.classTypeParameters(content).map(({ line, column }) => ({
      path,
      line,
      column,
      message: 'Use typename instead of class for a type template parameter.',
    })));
}
