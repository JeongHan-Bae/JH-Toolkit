import { cpSync, existsSync, readFileSync, writeFileSync, readdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { decodeCodeBlocks as decodeCodeBlocksCore,
  decodeEntities as decodeEntitiesCore } from './entity_unescape_core.ts';
import { htmlEntityDecoder } from './html_entity_decoder.ts';

export function decodeEntities(source: string): string {
  return decodeEntitiesCore(source, htmlEntityDecoder);
}

export function unescapeHeaders(root: string, buildRoot = join(root, '.doxy-build')): void {
  const stagedRoot = join(buildRoot, 'source');
  const libraries = ['include', 'simple-cucumber/include', 'simple-cucumber/gherkin/include', 'tiny-test/include'];
  for (const library of libraries) {
    if (!existsSync(join(root, library))) throw new Error(`Missing Doxygen source directory: ${library}`);
  }
  rmSync(stagedRoot, { recursive: true, force: true });
  for (const library of libraries) cpSync(join(root, library), join(stagedRoot, library), { recursive: true });
  function walk(dir: string): void {
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      const path = join(dir, entry.name);
      if (entry.isDirectory()) walk(path);
      else if (entry.isFile() && (entry.name.endsWith('.h') || entry.name.endsWith('.hpp') || !entry.name.includes('.'))) {
        const source = readFileSync(path, 'utf8');
        const decoded = decodeCodeBlocksCore(decodeEntitiesCore(source, htmlEntityDecoder), htmlEntityDecoder);
        if (decoded !== source) writeFileSync(path, decoded);
      }
    }
  }
  for (const library of libraries) walk(join(stagedRoot, library));
}

if (process.argv[1]?.endsWith('/unescape.ts')) unescapeHeaders(process.cwd());
