import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import type { CMakeSourcePort } from '../source_port.ts';

export const nodeCMakeSource: CMakeSourcePort = {
  read: file => readFileSync(file, 'utf8'),
  exists: existsSync,
  cachedFetchSource: (name, root) =>
    process.env[`FETCHCONTENT_SOURCE_DIR_${name.toUpperCase()}`] ||
    join(root, 'build', '_deps', `${name.toLowerCase()}-src`),
  temporaryDirectory: () => mkdtempSync(join(tmpdir(), 'jh-cmake-')),
  clone: (repository, ref, destination) => {
    execFileSync('git', [
      '-c', 'protocol.file.allow=never', 'clone', '--quiet', '--depth', '1',
      '--branch', ref, '--', repository, destination,
    ], { stdio: 'pipe', timeout: 90000 });
  },
  removeDirectory: directory => rmSync(directory, { recursive: true, force: true }),
};
