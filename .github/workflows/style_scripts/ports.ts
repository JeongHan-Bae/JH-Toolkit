export interface SourceFile {
  path: string;
  content: string;
}

export interface SourcePort {
  cppFiles(): SourceFile[];
}

export interface TypeParameterKeyword {
  line: number;
  column: number;
  startIndex: number;
  endIndex: number;
}

export interface CppSyntaxPort {
  classTypeParameters(source: string): TypeParameterKeyword[];
}
