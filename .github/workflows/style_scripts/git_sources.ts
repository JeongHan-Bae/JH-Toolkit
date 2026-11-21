import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { extname, join, posix } from 'node:path';
import type { SourcePort } from './ports.ts';

const cppExtensions = new Set(['.h', '.hpp', '.hh', '.hxx', '.c', '.cc', '.cpp', '.cxx']);

export function gitSources(root: string): SourcePort {
  return {
    cppFiles() {
      const paths = execFileSync('git', ['ls-files', '-z'], { cwd: root })
        .toString('utf8').split('\0').filter(Boolean);
      return paths.filter(path => cppExtensions.has(extname(path)) ||
          (path.startsWith('include/jh/') && !posix.basename(path).includes('.')))
        .map(path => ({ path, content: readFileSync(join(root, path), 'utf8') }));
    },
  };
}
