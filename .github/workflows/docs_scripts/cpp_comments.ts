import { Parser, Language } from 'web-tree-sitter';
import { getWasmPath } from 'tree-sitter-wasm';
import type { CommentPort } from './ports.ts';

export async function cppComments(): Promise<CommentPort> {
  await Parser.init();
  const parser = new Parser();
  parser.setLanguage(await Language.load(getWasmPath('cpp')));
  return {
    hasCopyright(source) {
      const tree = parser.parse(source);
      if (!tree) throw new Error('Could not parse C++ header');
      const first = tree.rootNode.namedChildren[0];
      return first?.type === 'comment' && first.text.startsWith('/**') &&
        first.text.includes('@copyright') && source.slice(0, first.startIndex).trim() === '';
    },
  };
}
