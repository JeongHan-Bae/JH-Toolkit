import test from 'node:test';
import assert from 'node:assert/strict';
import { createCMakeLexer } from './cmake_lexer.ts';
import { createCMakeParser } from './cmake_parser.ts';
import { analyzeAst, createMetadataAnalyzer } from './cmake_analyzer.ts';
import { supportedPlatformsFromWorkflow } from './metadata_sources.ts';
import { loadMetadataConfig } from './metadata_config.ts';
import { serializeReport } from './toml_serializer.ts';
import { parse } from 'smol-toml';
import { compactInstallPaths } from './install_paths.ts';
import { resolve } from 'node:path';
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
  const analyzer = createMetadataAnalyzer({ root, fetchExternal: false, scanCached: false,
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

test('CI runner versions map to lowercase operating system names', () => {
  const workflow = `jobs:
  linux-current:
    runs-on: ubuntu-latest
  linux-pinned:
    runs-on: ubuntu-24.04
  darwin:
    runs-on: macos-15
  windows:
    runs-on: windows-2022
`;
  assert.deepEqual(supportedPlatformsFromWorkflow(workflow), ['ubuntu', 'macos', 'windows']);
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
