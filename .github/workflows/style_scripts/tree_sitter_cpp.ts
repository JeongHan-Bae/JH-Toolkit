import { Parser, Language } from 'web-tree-sitter';
import { getWasmPath } from 'tree-sitter-wasm';
import type { CppSyntaxPort, TypeParameterKeyword } from './ports.ts';

const typeParameterNodes = new Set([
  'type_parameter_declaration',
  'variadic_type_parameter_declaration',
  'optional_type_parameter_declaration',
]);

export async function treeSitterCpp(): Promise<CppSyntaxPort> {
  await Parser.init();
  const parser = new Parser();
  parser.setLanguage(await Language.load(getWasmPath('cpp')));
  return {
    classTypeParameters(source: string): TypeParameterKeyword[] {
      const tree = parser.parse(source);
      if (!tree) throw new Error('Could not parse C++ source');
      const positions: TypeParameterKeyword[] = [];
      const cursor = tree.walk();
      do {
        const node = cursor.currentNode;
        if (typeParameterNodes.has(node.type) && node.children[0]?.type === 'class') {
          const keyword = node.children[0];
          positions.push({
            line: keyword.startPosition.row + 1,
            column: keyword.startPosition.column + 1,
            startIndex: keyword.startIndex,
            endIndex: keyword.endIndex,
          });
        }
      } while (cursor.gotoFirstChild() || (function next(): boolean {
        while (!cursor.gotoNextSibling()) {
          if (!cursor.gotoParent()) return false;
        }
        return true;
      })());
      return positions;
    },
  };
}
