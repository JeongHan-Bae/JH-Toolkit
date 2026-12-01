import test from 'node:test';
import assert from 'node:assert/strict';
import { createCMakeLexer } from './cmake_lexer.ts';
import { createCMakeParser } from './cmake_parser.ts';
import { analyzeAst, createMetadataAnalyzer } from './cmake_analyzer.ts';
import { supportedPlatformsFromWorkflow } from './metadata_sources.ts';
import { loadMetadataConfig } from './adapters/metadata_config_file.ts';
import { serializeReport } from './toml_serializer.ts';
import { parse, stringify } from 'smol-toml';
import { stringifyToml } from './toml_stringify.ts';
import { compactInstallPaths } from './install_paths.ts';
import { currentInstallFiles } from './adapters/install_file_walk.ts';
import { nodeCMakeSource } from './adapters/node_cmake_source.ts';
import { resolve, join } from 'node:path';
import { mkdtempSync, mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { safeFetchName } from './fetch_safety.ts';
import { rootArgument } from './cli_args.ts';
import { parseCpmGithubUri } from './cpm_uri.ts';
import { expandCMakeVariables, linkTargets } from './cmake_values.ts';

test('CMake AST retains branches and excludes uncalled definitions', async () => {
  const parser = createCMakeParser(await createCMakeLexer());
  const ast = parser.parse(`
if(ENABLED)
  add_library(active INTERFACE)
else()
  add_library(other INTERFACE)
endif()
function(hidden)
  add_library(unpublished INTERFACE)
endfunction()
`, 'fixture/CMakeLists.txt');
  assert.equal(ast[0].kind, 'if');
  assert.equal(ast[1].kind, 'definition');
  assert.deepEqual(analyzeAst(ast).map(({ command, condition }) => [command.args[0], command.line, condition]), [
    ['active', 3, '(ENABLED)'],
    ['other', 5, 'NOT (ENABLED)'],
  ]);
});

test('CMake argument escapes come from syntax nodes while bracket content stays literal', async () => {
  const parser = createCMakeParser(await createCMakeLexer());
  const ast = parser.parse('set(X "a\\;b" a\\ b [=[a\\;b]=] "${FOO}")\n', 'fixture/CMakeLists.txt');
  assert.equal(ast[0].kind, 'command');
  if (ast[0].kind === 'command') {
    assert.deepEqual(ast[0].command.args, ['X', 'a;b', 'a b', 'a\\;b', '${FOO}']);
  }
  const unicode = parser.parse('set(X "\uD83D\uDE00" "a\\;b")\n', 'fixture/CMakeLists.txt');
  if (unicode[0].kind === 'command') assert.deepEqual(unicode[0].command.args, ['X', '\uD83D\uDE00', 'a;b']);
});

test('CPM GitHub URI is parsed once into repository, name, and version', () => {
  assert.deepEqual(parseCpmGithubUri('gh:cucumber/messages@34.2.0#abc123'), {
    name: 'messages', version: '34.2.0', repository: 'https://github.com/cucumber/messages',
  });
  assert.equal(parseCpmGithubUri('gh:cucumber/messages'), undefined);
  assert.equal(parseCpmGithubUri('gh:cucumber/../messages@1.0'), undefined);
});

test('CMake variable and link fragments use bounded syntax parsing', () => {
  const vars = new Map([['B', 'X'], ['A_X', 'core'], ['WRAPPED', '${A_${B}}']]);
  assert.equal(expandCMakeVariables('${WRAPPED}', vars), 'core');
  assert.deepEqual(linkTargets('$<BUILD_INTERFACE:jh::core;NOTFOUND>'), ['jh::core']);
  assert.deepEqual(linkTargets('$<BUILD_INTERFACE:$<LINK_ONLY:jh::core>>'), []);
  assert.deepEqual(linkTargets('${UNKNOWN}'), []);
});

test('metadata analysis parses each shared CMake file once', async () => {
  const parser = createCMakeParser(await createCMakeLexer());
  const counts = new Map<string, number>();
  const root = resolve(import.meta.dirname, '../../..');
  const analyzer = createMetadataAnalyzer({ root, sourcePort: nodeCMakeSource, fetchExternal: false, scanCached: false,
    metadata: loadMetadataConfig(), astPort: { parse(source, filename) {
      counts.set(filename, (counts.get(filename) ?? 0) + 1);
      return parser.parse(source, filename);
    } } });
  analyzer.analyze();
  const shared = resolve(root, 'cmake/jh-toolkit-components.cmake');
  assert.equal(counts.get(shared), 1);
  assert.equal([...counts.values()].every(count => count === 1), true);
});

test('external dependency names cannot escape the temporary clone directory', () => {
  assert.equal(safeFetchName('cucumber_gherkin'), true);
  for (const name of ['../outside', '/tmp/outside', 'C:\\outside', '..', '.', '--upload-pack']) {
    assert.equal(safeFetchName(name), false);
  }
});

test('metadata CLIs require a value after --root', () => {
  assert.equal(rootArgument([], '/tmp/default'), '/tmp/default');
  assert.throws(() => rootArgument(['--root'], '/tmp/default'), /--root requires a path/);
  assert.throws(() => rootArgument(['--root', '--check'], '/tmp/default'), /--root requires a path/);
});

test('CI jobs record direct and cross-compiled test platforms, not compatibility or layout jobs', () => {
  const workflow = `jobs:
  support-window:
    runs-on: ubuntu-latest
    env:
      JH_METADATA_PLATFORM: skip
  linux-compatibility:
    runs-on: ubuntu-24.04
    env:
      JH_METADATA_PLATFORM: skip
  linux-layout:
    runs-on: ubuntu-26.04
    env:
      JH_METADATA_PLATFORM: skip
  wasm32:
    runs-on: ubuntu-latest
    env:
      JH_METADATA_PLATFORM: emscripten-wasm32
  linux-current:
    runs-on: ubuntu-latest
  darwin:
    runs-on: macos-15
  windows:
    runs-on: windows-2022
`;
  assert.deepEqual(supportedPlatformsFromWorkflow(workflow), ['ubuntu', 'macos', 'windows', 'emscripten-wasm32']);
  assert.throws(() => supportedPlatformsFromWorkflow(`jobs:\n  invalid:\n    runs-on: ubuntu-latest\n    env:\n      JH_METADATA_PLATFORM: unknown\n`), /Unsupported metadata platform/);
});

test('config supplies project prose and badge metadata without a version', () => {
  const config = loadMetadataConfig();
  assert.equal(config.components.length, 3);
  for (const component of config.components) {
    assert.equal(Object.hasOwn(component.badge, 'message'), false);
    assert.equal(typeof component.badge.label, 'string');
  }
  const custom = structuredClone(config);
  custom.project.description = 'Description from configuration';
  const report = serializeReport([{
    name: 'example', version: '1.2.3', major: 1, standard: '20', cmake: 'CMakeLists.txt',
    profiles: [], targets: [], dependencies: [], warnings: [],
  }], { repository: 'https://example.com/toolkit', download: 'git clone https://example.com/toolkit.git' }, ['ubuntu'], custom);
  assert.equal((parse(report).project as { description: string }).description, 'Description from configuration');
});

test('TOML formatting respects the full line width without changing strings or arrays', () => {
  const values = {
    description: 'An engineering-oriented C++20 toolkit with duck-typed concepts, header-only, RTTI-free, and concurrency-friendly.',
    files: [
      'include/jh/' + 'first/'.repeat(8),
      'include/jh/' + 'second/'.repeat(7),
      'include/jh/' + 'third/'.repeat(8),
      'include/jh/' + 'long/'.repeat(28),
      'a string with a comma, a quote " and a backslash \\',
    ],
  };
  const source = stringify(values);
  const formatted = stringifyToml(values);
  assert.deepEqual(parse(formatted), parse(source));
  assert.equal(formatted.split('\n').every(line => [...line].length <= 120), true);
  assert.match(formatted, /description = """/);
  assert.match(formatted, /concurrency-friendly\."""/);
  assert.match(formatted, /files = \[\n/);
  assert.match(formatted, /  """include\/jh\/long\//);
  assert.equal(stringifyToml(values), formatted);

  const nearLimit = stringify({ files: ['x'.repeat(108)] });
  assert.equal([...nearLimit.split('\n')[0]].length > 120, true);
  const wrapped = stringifyToml({ files: ['x'.repeat(108)] });
  assert.match(wrapped, /^files = \[\n  "x+",\n\]\n$/);
  assert.equal(wrapped.split('\n').every(line => [...line].length <= 120), true);
});

test('CMake-selected headers collapse only complete directories', () => {
  const all = [
    'include/jh/full/one.h', 'include/jh/full/two.h',
    'include/jh/partial/one.h', 'include/jh/partial/two.h',
  ];
  assert.deepEqual(compactInstallPaths(all, [all[0], all[1], all[2]], []), {
    files: ['include/jh/partial/one.h'],
    directories: ['include/jh/full/'],
  });
});

test('combined partial selections collapse against the current directory contents', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-install-paths-'));
  try {
    mkdirSync(join(root, 'include/jh/joined/nested'), { recursive: true });
    mkdirSync(join(root, 'include/jh/other'), { recursive: true });
    for (const path of ['joined/one.h', 'joined/two.h', 'joined/nested/three.h', 'other/keep.h'])
      writeFileSync(join(root, 'include/jh', path), '');
    const all = currentInstallFiles(root);
    const first = ['include/jh/joined/one.h'];
    const second = ['include/jh/joined/two.h', 'include/jh/joined/nested/three.h'];
    assert.deepEqual(compactInstallPaths(all, [...first, ...second], []), {
      files: [], directories: ['include/jh/joined/'],
    });
    assert.deepEqual(compactInstallPaths(all, first, ['include/jh/joined/nested/']), {
      files: ['include/jh/joined/one.h'], directories: ['include/jh/joined/nested/'],
    });
    assert.deepEqual(compactInstallPaths(all, [...first, 'include/jh/joined/two.h'], ['include/jh/joined/nested/']), {
      files: [], directories: ['include/jh/joined/'],
    });
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('install header walk applies root and nested gitignore rules', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-ignored-headers-'));
  try {
    mkdirSync(join(root, 'include/jh/nested'), { recursive: true });
    mkdirSync(join(root, 'include/jh/blocked'), { recursive: true });
    writeFileSync(join(root, '.gitignore'), '.gitignore\n.DS_Store\n*.tmp\n*.generated.h\ninclude/jh/blocked/\n');
    writeFileSync(join(root, 'include/.gitignore'), 'jh/include-only.h\n');
    writeFileSync(join(root, 'include/jh/.gitignore'), '!keep.generated.h\n!blocked/\n!blocked/**\n');
    writeFileSync(join(root, 'include/jh/nested/.gitignore'), '*.hidden.h\n');
    for (const file of [
      '.DS_Store', 'include-only.h', 'visible.h', 'discard.tmp', 'drop.generated.h',
      'keep.generated.h', 'nested/visible.h', 'nested/drop.hidden.h', 'blocked/keep.h',
    ]) writeFileSync(join(root, 'include/jh', file), '');
    assert.deepEqual(currentInstallFiles(root), [
      'include/jh/blocked/keep.h', 'include/jh/keep.generated.h',
      'include/jh/nested/visible.h', 'include/jh/visible.h',
    ]);
    writeFileSync(join(root, '.gitignore'), 'include/\n');
    assert.deepEqual(currentInstallFiles(root), []);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});
