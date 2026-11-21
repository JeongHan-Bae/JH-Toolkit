import { test } from 'node:test';
import { strictEqual, throws } from 'node:assert';
import { chmodSync, mkdtempSync, mkdirSync, readFileSync, writeFileSync, rmSync } from 'node:fs';
import { execFileSync, spawnSync } from 'node:child_process';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { runInNewContext } from 'node:vm';
import { renderDoxyfile, renderPage, repositoryDescription, repositoryName } from './doxyfile.ts';
import { defaultDescription } from './doxyfile_core.ts';
import { decodeCodeBlocks } from './entity_unescape_core.ts';
import { htmlEntityDecoder } from './html_entity_decoder.ts';
import { decodeEntities, unescapeHeaders } from './unescape.ts';
import { libraryVersions } from './metadata_version.ts';
import { undocumentedTypesAndFunctions } from './documentation_check.ts';

test('Doxygen check includes types and functions, including member and friend functions', () => {
  const sourceRoot = '/tmp/check/source';
  const output = [
    '/tmp/check/source/include/jh/example.h:10: warning: Compound example is not documented.',
    '/tmp/check/source/include/jh/example.h:12: warning: Member try_lock() noexcept (function) of struct example is not documented.',
    '/tmp/check/source/include/jh/example.h:13: warning: Member operator==(const example &, const example &) (friend) of struct example is not documented.',
    '/tmp/check/source/include/jh/example.h:14: warning: Member free_function() (function) of namespace jh is not documented.',
    '/tmp/check/source/include/jh/example.h:15: warning: Member value (variable) of struct example is not documented.',
    '/tmp/check/source/include/jh/example.h:16: warning: Member alias (typedef) of struct example is not documented.',
    '/tmp/check/source/include/jh/example.h:17: warning: Member MACRO (macro definition) of file example.h is not documented.',
    '/tmp/check/source/include/jh/example.h:13: warning: Namespace example is not documented.',
    '/other/include/jh/example.h:14: warning: Member other() of struct example is not documented.',
  ].join('\n');
  const issues = undocumentedTypesAndFunctions(output, sourceRoot);
  strictEqual(issues.length, 4);
  strictEqual(issues[0]?.path, 'include/jh/example.h');
  strictEqual(issues[0]?.kind, 'type');
  strictEqual(issues[1]?.line, 12);
  strictEqual(issues[1]?.kind, 'function');
});

test('Doxyfile markers are substituted and required', () => {
  strictEqual(renderDoxyfile('PROJECT_NUMBER=__VERSION__\nPROJECT_BRIEF=__DESCRIPTION__\nGENERATE_HTML=__GENERATE_HTML__\nGENERATE_XML=__GENERATE_XML__\nINPUT=__SOURCE_ROOTS__\n', {
    version: 'v1.4.1', description: 'A | B', html: 'YES', xml: 'NO', sourceRoots: '.doxy-build/source/include/jh',
  }), 'PROJECT_NUMBER=v1.4.1\nPROJECT_BRIEF=A \\| B\nGENERATE_HTML=YES\nGENERATE_XML=NO\nINPUT=.doxy-build/source/include/jh\n');
  throws(() => renderDoxyfile('', { version: '', description: '', html: '', xml: '', sourceRoots: '' }));
  strictEqual(repositoryName('https://github.com/JeongHan-Bae/JH-Toolkit/'), 'JeongHan-Bae/JH-Toolkit');
  strictEqual(renderPage('__TOOLKIT_VERSION__ __CUCUMBER_VERSION__ __TINY_TEST_VERSION__', {
    'jh-toolkit': '1.4.1', 'jh-simple-cucumber': '0.1.0', 'jh-tiny-test': '0.1.0',
  }), 'v1.4.1 v0.1.0 v0.1.0');
});

test('repository description falls back when the API does not respond', async () => {
  const neverRespond: typeof fetch = (_input, init) => new Promise<Response>((_resolve, reject) => {
    init?.signal?.addEventListener('abort', () => reject(new Error('request aborted')), { once: true });
  });
  strictEqual(await repositoryDescription('owner/repo', undefined, neverRespond, 5), defaultDescription);
});

test('DOT wrapper limits only include graphs and invokes Graphviz once', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-dot-wrapper-'));
  try {
    const fakeDot = join(root, 'fake-dot');
    const calls = join(root, 'calls.txt');
    const wrapper = new URL('./dot-wrapper/dot', import.meta.url);
    writeFileSync(fakeDot, '#!/bin/sh\nprintf "called\\n" >> "$JH_DOT_COUNTER"\ncat "$1"\n');
    chmodSync(fakeDot, 0o755);
    const graph = 'digraph G {\n  Node1 [label="root"];\n  Node2 [label="child"];\n' +
      '  Node3 [label="grandchild"];\n  Node4 [label="too deep"];\n' +
      '  Node1 -> Node2 [color=black];\n  Node2 -> Node3;\n' +
      '  Node3 -> Node4 [color=black];\n}\n';
    const includeGraph = join(root, 'sample__incl.dot');
    writeFileSync(includeGraph, graph);
    const env = { ...process.env, JH_TOOLKIT_REAL_DOT: fakeDot, JH_DOT_COUNTER: calls };
    const filtered = execFileSync(wrapper.pathname, [includeGraph], { env, encoding: 'utf8' });
    strictEqual(filtered.includes('Node4'), false);
    strictEqual(filtered.includes('Node3'), true);
    strictEqual(filtered.includes('rankdir=TB'), true);
    const otherGraph = join(root, 'sample__inherit.dot');
    writeFileSync(otherGraph, graph);
    strictEqual(execFileSync(wrapper.pathname, [otherGraph], { env, encoding: 'utf8' }), graph);
    strictEqual(readFileSync(calls, 'utf8'), 'called\ncalled\n');
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('entity decoding preserves C++ angle brackets and escaped references', () => {
  strictEqual(decodeEntities('A &lt; B &#64; C \\&gt; D &unknown; <code>get&lt;I&gt;</code> &#x3C;T&#62;'),
    'A &lt; B @ C \\&gt; D &unknown; <code>get&lt;I&gt;</code> &#x3C;T&#62;');
  strictEqual(decodeEntities('jh/asynchronous/&#42;.h and &#42;/ and &#47;*'),
    'jh/asynchronous/&#42;.h and &#42;/ and &#47;*');
  strictEqual(decodeEntities('&#47;&#42; and &#42;&#47;'), '/&#42; and *&#47;');
});

test('Doxygen code commands decode only complete multiline code blocks', () => {
  const source = [
    '/**',
    ' * @code{.cpp}',
    ' * std::vector&lt;int&gt; first;',
    ' * @endcode',
    ' * <code>std::vector&lt;int&gt;</code>',
    ' * @code',
    ' * std::pair&lt;int, int&gt; second;',
    ' * @endcode',
    ' * @code',
    ' * unclosed &lt;int&gt;',
    ' */',
  ].join('\n');
  strictEqual(decodeCodeBlocks(source, htmlEntityDecoder), source
    .replace('std::vector&lt;int&gt; first;', 'std::vector<int> first;')
    .replace('std::pair&lt;int, int&gt; second;', 'std::pair<int, int> second;'));
  strictEqual(decodeCodeBlocks('/// @code\r\n/// std::vector&lt;int&gt; value;\r\n/// @endcode\r\n',
    htmlEntityDecoder), '/// @code\r\n/// std::vector<int> value;\r\n/// @endcode\r\n');
});

test('unescape writes only to the ignored Doxygen source copy', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-doxy-'));
  try {
    mkdirSync(join(root, 'include', 'jh'), { recursive: true });
    mkdirSync(join(root, 'simple-cucumber', 'include', 'jh', 'test', 'cucumber'), { recursive: true });
    mkdirSync(join(root, 'simple-cucumber', 'gherkin', 'include', 'jh', 'test', 'cucumber'), { recursive: true });
    mkdirSync(join(root, 'tiny-test', 'include', 'jh', 'test', 'tiny_test'), { recursive: true });
    const original = join(root, 'include', 'jh', 'sample.h');
    writeFileSync(original, '/**\n * <code>get&lt;I&gt;</code> &#64;brief\n * jh/asynchronous/&#42;.h\n * @code\n * template&lt;&gt; struct proxy&lt;T&amp;&gt; {};\n * @endcode\n */\n');
    const cucumber = join(root, 'simple-cucumber', 'include', 'jh', 'test', 'cucumber', 'sample.hpp');
    writeFileSync(cucumber, '/// &#64;brief\n');
    unescapeHeaders(root);
    strictEqual(readFileSync(original, 'utf8'), '/**\n * <code>get&lt;I&gt;</code> &#64;brief\n * jh/asynchronous/&#42;.h\n * @code\n * template&lt;&gt; struct proxy&lt;T&amp;&gt; {};\n * @endcode\n */\n');
    strictEqual(readFileSync(join(root, '.doxy-build/source', 'include', 'jh', 'sample.h'), 'utf8'),
      '/**\n * <code>get&lt;I&gt;</code> @brief\n * jh/asynchronous/&#42;.h\n * @code\n * template<> struct proxy<T&> {};\n * @endcode\n */\n');
    strictEqual(readFileSync(cucumber, 'utf8'), '/// &#64;brief\n');
    strictEqual(readFileSync(join(root, '.doxy-build/source', 'simple-cucumber', 'include', 'jh', 'test', 'cucumber', 'sample.hpp'), 'utf8'), '/// @brief\n');
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('Doxygen entrypoints reject an invalid root before removing staged files', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-invalid-doxy-root-'));
  try {
    const staged = join(root, '.doxy-build', 'source');
    mkdirSync(staged, { recursive: true });
    const sentinel = join(staged, 'sentinel.txt');
    writeFileSync(sentinel, 'keep me');
    throws(() => unescapeHeaders(root), /Missing Doxygen source directory/);
    const build = spawnSync(process.execPath, [new URL('./build.ts', import.meta.url).pathname],
      { cwd: root, encoding: 'utf8' });
    strictEqual(build.status, 1);
    strictEqual(readFileSync(sentinel, 'utf8'), 'keep me');
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('version comes from metadata_scripts', () => {
  const root = mkdtempSync(join(tmpdir(), 'jh-metadata-'));
  try {
    mkdirSync(join(root, '.github', 'workflows', 'metadata_scripts'), { recursive: true });
    writeFileSync(join(root, '.github', 'workflows', 'metadata_scripts', 'get_version.ts'), 'console.log(JSON.stringify({"jh-toolkit":"1.4.1","jh-simple-cucumber":"0.1.0","jh-tiny-test":"0.1.0"}));\n');
    const versions = libraryVersions(root);
    strictEqual(versions['jh-toolkit'], '1.4.1');
    strictEqual(versions['jh-simple-cucumber'], '0.1.0');
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('footer selects a skill icon only on the three library entry pages', () => {
  const footer = readFileSync(new URL('./settings/footer.html', import.meta.url), 'utf8');
  const versions = { 'jh-toolkit': '1.4.1', 'jh-simple-cucumber': '0.1.0', 'jh-tiny-test': '0.2.0' };
  const script = renderPage(footer, versions).match(/<script>([\s\S]*?)<\/script>/)?.[1]?.replaceAll('$relpath$', '');
  if (!script) throw new Error('Footer icon script is missing');
  for (const [page, expectedIcon, expectedText] of [
    ['toolkit_library.html', 'skill.svg', 'JH-Toolkit v1.4.1 \u00B7 Generated by Doxygen'],
    ['cucumber_library.html', 'simple-cucumber.skill.svg', 'JH-Simple-Cucumber v0.1.0 \u00B7 Generated by Doxygen'],
    ['tiny_test_library.html', 'tiny-test.skill.svg', 'JH-Tiny-Test v0.2.0 \u00B7 Generated by Doxygen'],
    ['index.html', 'Ojing.svg', 'JH-Toolkit v1.4.1 \u00B7 Generated by Doxygen'],
  ]) {
    const logo = { src: 'Ojing.svg', alt: 'Ojing' };
    const text = { textContent: 'JH-Toolkit v1.4.1 \u00B7 Generated by Doxygen' };
    runInNewContext(script, {
      window: { location: { pathname: `/${page}` } },
      document: { getElementById: (id: string) => id === 'library-footer-logo' ? logo : text },
    });
    strictEqual(logo.src, expectedIcon);
    strictEqual(text.textContent, expectedText);
  }
});
