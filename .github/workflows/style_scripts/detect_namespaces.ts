import { resolve } from 'node:path';
import { gitSources } from './git_sources.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

const root = resolve(import.meta.dirname, '../../..');
const syntax = await treeSitterCpp();
for (const { path, content } of gitSources(root).cppFiles()) {
  for (const closing of syntax.inspect(content,
    { classTypeParameters: false, namespaceClosures: true }).namespaceClosures) {
    console.log(JSON.stringify({ path, ...closing,
      expectedComment: closing.name ? `namespace ${closing.name}` : 'anonymous namespace' }));
  }
}
