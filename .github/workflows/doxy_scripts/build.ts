import { appendFileSync, existsSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { resolve, join } from 'node:path';
import { generateDoxyfile } from './doxyfile.ts';
import { unescapeHeaders } from './unescape.ts';

const root = resolve(process.cwd());
const args = process.argv.slice(2);
if (!existsSync(join(root, 'CMakeLists.txt')) ||
    !existsSync(join(root, '.github/workflows/doxy_scripts/settings/Doxyfile'))) {
  throw new Error('Run the Doxygen build from the JH-Toolkit repository root');
}
rmSync(join(root, '.doxy-build'), { recursive: true, force: true });
unescapeHeaders(root);
const version = await generateDoxyfile(root, {
  html: !args.includes('--no-html'),
  xml: args.includes('--use-xml'),
  repository: process.env.GITHUB_REPOSITORY,
  token: process.env.GITHUB_TOKEN,
});
const dot = spawnSync('which', ['dot'], { cwd: root, encoding: 'utf8' });
if (dot.error) throw dot.error;
if (dot.status !== 0) throw new Error('Graphviz dot is required to build the documentation');
const compiler = spawnSync(process.env.CXX || 'c++', ['-std=c++20', '-x', 'c++', '-E', '-v', '-'], {
  cwd: root,
  input: '',
  encoding: 'utf8',
});
if (compiler.error) throw compiler.error;
if (compiler.status !== 0) throw new Error('Cannot discover C++ standard library include paths');
const searchPaths = compiler.stderr.split('#include <...> search starts here:')[1]
  ?.split('End of search list.')[0]
  ?.split('\n').map((path) => path.trim());
const standardIncludePath = searchPaths?.find((path) => existsSync(join(path, 'concepts')));
if (!standardIncludePath) throw new Error('Cannot find the C++ standard library concepts header');
const doxyfilePath = join(root, '.doxy-build', 'Doxyfile');
const doxyfile = readFileSync(doxyfilePath, 'utf8');
const includePathLine = /^INCLUDE_PATH\s*=\s*$/m;
if (!includePathLine.test(doxyfile)) throw new Error('Doxyfile INCLUDE_PATH must be empty before generation');
writeFileSync(doxyfilePath, doxyfile.replace(includePathLine, `INCLUDE_PATH = "${standardIncludePath}"`));
const result = spawnSync('doxygen', [doxyfilePath], {
  cwd: root,
  stdio: 'inherit',
  env: { ...process.env, JH_TOOLKIT_REAL_DOT: dot.stdout.trim() },
});
if (result.error) throw result.error;
if (result.status !== 0) process.exit(result.status ?? 1);
if (process.env.GITHUB_ENV) appendFileSync(process.env.GITHUB_ENV, `PROJECT_VERSION=${version}\n`);
