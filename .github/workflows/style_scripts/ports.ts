export interface SourceFile {
  path: string;
  content: string;
}

export interface SourcePort {
  cppFiles(): SourceFile[];
}

export interface TypeScriptSourcePort {
  tsFiles(): SourceFile[];
}

export interface CheckedCodeSourcePort {
  checkedCodeFiles(): SourceFile[];
}

export interface TypeParameterKeyword {
  line: number;
  column: number;
  startIndex: number;
  endIndex: number;
}

export interface ClosingSite {
  line: number;
  column: number;
  startIndex: number;
  endIndex: number;
  comment: string | undefined;
}

export interface NamespaceClosure extends ClosingSite {
  name: string;
}

export interface ConditionalClosure extends ClosingSite {
  opening: string;
  openingLine: number;
  openingColumn: number;
  elifBranches: { directive: string; line: number; column: number }[];
  hasElse: boolean;
  elseLine?: number;
  elseColumn?: number;
}

export interface CppSyntaxResult {
  classTypeParameters: TypeParameterKeyword[];
  namespaceClosures: NamespaceClosure[];
}

export interface CppSyntaxPort {
  inspect(source: string, include?: { classTypeParameters: boolean; namespaceClosures: boolean }): CppSyntaxResult;
}

export interface PreprocessorPort {
  conditionals(source: string, path?: string): ConditionalClosure[];
}
