import { test } from 'node:test';
import { deepStrictEqual } from 'node:assert';
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, rmSync, symlinkSync, unlinkSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { gitSources } from './git_sources.ts';

test('source adapter skips a tracked file deleted from the worktree', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-style-sources-'));
  try {
    execFileSync('git', ['init', '-q', root]);
    const file = join(root, 'sample.cpp');
    writeFileSync(file, 'namespace sample {}\n');
    execFileSync('git', ['-C', root, 'add', 'sample.cpp']);
    unlinkSync(file);
    const target = join(root, 'target.txt');
    writeFileSync(target, 'This file is not C++ source.\n');
    const linked = join(root, 'linked.h');
    symlinkSync(target, linked);
    execFileSync('git', ['-C', root, 'add', 'linked.h']);
    deepStrictEqual(gitSources(root).cppFiles(), []);
    writeFileSync(join(root, 'new_script.ts'), 'const value = 1;\n');
    deepStrictEqual(gitSources(root).tsFiles().map(item => item.path), ['new_script.ts']);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('character check selects requested code roots and file forms', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-style-code-'));
  try {
    execFileSync('git', ['init', '-q', root]);
    for (const directory of ['include/jh', 'simple-cucumber', 'tiny-test', 'tests']) {
      mkdirSync(join(root, directory), { recursive: true });
    }
    const selected = ['include/jh/aggregate', 'include/jh/value.h',
      'simple-cucumber/bridge.exports', 'tiny-test/helper.hpp',
      'tests/check.cpp', 'tests/behavior.feature'];
    for (const path of [...selected, 'tests/notes.md', 'tests/legacy.cc', 'root.cpp']) {
      writeFileSync(join(root, path), 'ASCII\n');
    }
    deepStrictEqual(gitSources(root).checkedCodeFiles().map(file => file.path).sort(), selected.sort());
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});
