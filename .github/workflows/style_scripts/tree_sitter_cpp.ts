import { Parser, Language } from 'web-tree-sitter';
import { getWasmPath } from 'tree-sitter-wasm';
import type { CppSyntaxPort, NamespaceClosure, TypeParameterKeyword } from './ports.ts';
import { trailingComment } from './trailing_comment.ts';

const typeParameterNodes = new Set([
  'type_parameter_declaration',
  'variadic_type_parameter_declaration',
  'optional_type_parameter_declaration',
]);

function recoverNamespaceClose(source: string, openingLine: number, openingColumn: number,
                               afterLine: number): { line: number; column: number; startIndex: number; endIndex: number } {
  const lines = source.split('\n');
  const indentation = lines[openingLine]?.slice(0, openingColumn) ?? '';
  let offset = 0;
  let found: { line: number; column: number; startIndex: number; endIndex: number } | undefined;
  for (let row = 0; row < lines.length; row++) {
    const line = lines[row]!;
    if (row > afterLine && line.startsWith(`${indentation}}`)) {
      const tail = line.slice(indentation.length + 1).trimStart();
      if (!tail || tail.startsWith('//') || tail.startsWith('/*')) {
        const startIndex = offset + indentation.length;
        if (found) throw new Error(`Ambiguous namespace closing braces after line ${afterLine + 1}`);
        found = { line: row + 1, column: indentation.length + 1,
          startIndex, endIndex: startIndex + 1 };
      }
    }
    offset += line.length + 1;
  }
  if (!found) throw new Error(`Could not recover namespace closing brace after line ${afterLine + 1}`);
  return found;
}

export async function treeSitterCpp(): Promise<CppSyntaxPort> {
  await Parser.init();
  const parser = new Parser();
  parser.setLanguage(await Language.load(getWasmPath('cpp')));
  return {
    inspect(source: string, include = { classTypeParameters: true, namespaceClosures: true }) {
      const tree = parser.parse(source);
      if (!tree) throw new Error('Could not parse C++ source');
      const positions: TypeParameterKeyword[] = [];
      const namespaceClosures: NamespaceClosure[] = [];
      const cursor = tree.walk();
      do {
        const node = cursor.currentNode;
        if (include.classTypeParameters && typeParameterNodes.has(node.type) && node.children[0]?.type === 'class') {
          const keyword = node.children[0];
          positions.push({
            line: keyword.startPosition.row + 1,
            column: keyword.startPosition.column + 1,
            startIndex: keyword.startIndex,
            endIndex: keyword.endIndex,
          });
        }
        if (include.namespaceClosures && node.type === 'namespace_definition') {
          const body = node.childForFieldName('body');
          const close = body?.children.at(-1);
          const lineEnd = close ? source.indexOf('\n', close.endIndex) : -1;
          const afterClose = close
            ? source.slice(close.endIndex, lineEnd < 0 ? source.length : lineEnd).trimStart() : '';
          if (close?.type === '}') {
            // Error recovery can mistake a class's "};" for a namespace boundary.
            const position = node.hasError && afterClose?.startsWith(';')
              ? recoverNamespaceClose(source, node.startPosition.row, node.startPosition.column,
                close.startPosition.row)
              : { line: close.startPosition.row + 1, column: close.startPosition.column + 1,
                startIndex: close.startIndex, endIndex: close.endIndex };
            namespaceClosures.push({
              ...position,
              comment: trailingComment(source, position.endIndex),
              name: node.childForFieldName('name')?.text ?? '',
            });
          }
        }
      } while (cursor.gotoFirstChild() || (function next(): boolean {
        while (!cursor.gotoNextSibling()) {
          if (!cursor.gotoParent()) return false;
        }
        return true;
      })());
      return { classTypeParameters: positions,
        namespaceClosures: namespaceClosures.sort((a, b) => a.startIndex - b.startIndex) };
    },
  };
}
