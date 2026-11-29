import { execFileSync } from 'node:child_process';
import { lstatSync, readFileSync } from 'node:fs';
import { extname, join, posix } from 'node:path';
import type { CheckedCodeSourcePort, SourcePort, TypeScriptSourcePort } from './ports.ts';

const cppExtensions = new Set(['.h', '.hpp', '.hh', '.hxx', '.c', '.cc', '.cpp', '.cxx']);
const checkedCodeExtensions = new Set(['.exports', '.h', '.hpp', '.cpp', '.feature']);
const checkedCodeRoots = ['include/', 'simple-cucumber/', 'tiny-test/', 'tests/'];

function isCheckedCodePath(path: string): boolean {
  if (!checkedCodeRoots.some(root => path.startsWith(root))) return false;
  const extension = extname(path);
  return !extension || checkedCodeExtensions.has(extension);
}

function isRegularFile(path: string): boolean {
  try { return lstatSync(path).isFile(); }
  catch (error) {
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return false;
    throw error;
  }
}

export function gitSources(root: string): SourcePort & TypeScriptSourcePort & CheckedCodeSourcePort {
  let paths: string[] | undefined;
  function sourcePaths(): string[] {
    return paths ??= [...new Set(execFileSync('git',
      ['ls-files', '--cached', '--others', '--exclude-standard', '-z'], { cwd: root })
      .toString('utf8').split('\0').filter(Boolean))];
  }
  return {
    cppFiles() {
      return sourcePaths().filter(path => cppExtensions.has(extname(path)) ||
          (path.startsWith('include/jh/') && !posix.basename(path).includes('.')))
        .filter(path => isRegularFile(join(root, path)))
        .map(path => ({ path, content: readFileSync(join(root, path), 'utf8') }));
    },
    tsFiles() {
      return sourcePaths().filter(path => path.endsWith('.ts') && isRegularFile(join(root, path)))
        .map(path => ({ path, content: readFileSync(join(root, path), 'utf8') }));
    },
    checkedCodeFiles() {
      return sourcePaths().filter(path => isCheckedCodePath(path) && isRegularFile(join(root, path)))
        .map(path => ({ path, content: readFileSync(join(root, path), 'utf8') }));
    },
  };
}
