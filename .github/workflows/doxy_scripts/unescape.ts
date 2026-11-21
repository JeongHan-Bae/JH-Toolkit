import { cpSync, readFileSync, writeFileSync, readdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { decodeEntity } from 'html-entities';

// Keep escaped angle brackets for C++ templates: Doxygen treats a decoded <I>
// as an italic HTML tag and can italicize the rest of the comment block.
export function decodeEntities(source: string): string {
  return source.replace(/(?<!\\)&(#(?:x[0-9a-fA-F]+|[0-9]+)|[a-zA-Z][a-zA-Z0-9]+);/g,
    entity => {
      const decoded = decodeEntity(entity, { level: 'html5' });
      return decoded === '<' || decoded === '>' ? entity : decoded;
    });
}

function decodeCodeBlocks(source: string): string {
  const block = /(^[ \t]*(?:\*|\/\/\/)[ \t]*[@\\]code(?:\{[^\r\n}]*\})?[ \t]*\r?\n)([\s\S]*?)(^[ \t]*(?:\*|\/\/\/)[ \t]*[@\\]endcode\b)/gm;
  return source.replace(block, (_match, start: string, body: string, end: string) =>
    start + body.replace(/(?<!\\)&(#(?:x[0-9a-fA-F]+|[0-9]+)|[a-zA-Z][a-zA-Z0-9]+);/g,
      entity => decodeEntity(entity, { level: 'html5' })) + end);
}

export function unescapeHeaders(root: string, buildRoot = join(root, '.doxy-build')): void {
  const stagedRoot = join(buildRoot, 'source');
  rmSync(stagedRoot, { recursive: true, force: true });
  const libraries = ['include', 'simple-cucumber/include', 'simple-cucumber/gherkin/include', 'tiny-test/include'];
  for (const library of libraries) cpSync(join(root, library), join(stagedRoot, library), { recursive: true });
  function walk(dir: string): void {
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      const path = join(dir, entry.name);
      if (entry.isDirectory()) walk(path);
      else if (entry.isFile() && (entry.name.endsWith('.h') || entry.name.endsWith('.hpp') || !entry.name.includes('.'))) {
        const source = readFileSync(path, 'utf8');
        const decoded = decodeCodeBlocks(decodeEntities(source));
        if (decoded !== source) writeFileSync(path, decoded);
      }
    }
  }
  for (const library of libraries) walk(join(stagedRoot, library));
}

if (process.argv[1]?.endsWith('/unescape.ts')) unescapeHeaders(process.cwd());
