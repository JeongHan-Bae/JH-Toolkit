import { Parser, Language } from 'web-tree-sitter';
import { getWasmPath } from 'tree-sitter-wasm';
import type { CMakeLexerPort, CMakeSyntaxNode } from './cmake_ast.ts';

function adapt(node: import('web-tree-sitter').Node): CMakeSyntaxNode {
  return {
    kind: node.type,
    text: node.text,
    line: node.startPosition.row + 1,
    startIndex: node.startIndex,
    endIndex: node.endIndex,
    children: node.namedChildren.map(adapt),
  };
}

/** Initialize the npm WASM grammar and expose its syntax tree. */
export async function createCMakeLexer(): Promise<CMakeLexerPort> {
  await Parser.init();
  const parser = new Parser();
  parser.setLanguage(await Language.load(getWasmPath('cmake')));
  return {
    lex(source, filename) {
      const tree = parser.parse(source);
      if (!tree || tree.rootNode.hasError) throw new Error(`Invalid CMake syntax in ${filename}`);
      return adapt(tree.rootNode);
    },
  };
}
