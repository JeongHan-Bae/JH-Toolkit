import { test } from 'node:test';
import { deepStrictEqual, strictEqual, throws } from 'node:assert';
import { styleReport } from './checks.ts';
import { preprocessor } from './preprocessor.ts';
import { treeSitterCpp } from './tree_sitter_cpp.ts';

test('C++ syntax finds only class type template parameters', async () => {
  const source = [
    '// template<class CommentedOut> struct Ignored {};',
    'const char *text = "template<class InString>";',
    'class Ordinary {};',
    'template<class T, typename U, class... Rest, template<class> class Template>',
    'struct Example {};',
    'template<auto N, class Value = int> struct Another {};',
  ].join('\n');
  const syntax = await treeSitterCpp();
  const keywords = syntax.inspect(source).classTypeParameters;
  deepStrictEqual(keywords.map(item => [item.line, item.column]), [
    [4, 10], [4, 31], [4, 55], [4, 62], [6, 18],
  ]);
  for (const keyword of keywords) strictEqual(source.slice(keyword.startIndex, keyword.endIndex), 'class');
  const issues = styleReport({ cppFiles: () => [{ path: 'example.cpp', content: source }] },
    syntax, preprocessor()).issues;
  strictEqual(issues.length, 5);
  strictEqual(issues[0]?.path, 'example.cpp');
});

test('closing comments follow namespace depth and conditional branch shape', async () => {
  const source = [
    'namespace outer { namespace inner {} // namespace inner',
    '} // namespace outer',
    'namespace top::leaf {} // namespace top::leaf',
    'namespace {} // anonymous namespace',
    '#if FEATURE_A',
    '#elif FEATURE_B',
    '#endif // guard: optional feature support',
    '#ifdef PLATFORM_A',
    '#else',
    '#endif // branches: platform-specific implementations',
    '#ifndef HEADER_GUARD',
    '#endif // guard: header inclusion',
  ].join('\n');
  const syntax = await treeSitterCpp();
  deepStrictEqual(syntax.inspect(source).namespaceClosures.map(site => site.name),
    ['inner', 'outer', 'top::leaf', '']);
  deepStrictEqual(preprocessor().conditionals(source).map(site =>
    [site.opening, site.elifBranches.map(branch => branch.directive), site.hasElse]), [
    ['#if FEATURE_A', ['#elif FEATURE_B'], false],
    ['#ifdef PLATFORM_A', [], true], ['#ifndef HEADER_GUARD', [], false],
  ]);
  const report = styleReport({ cppFiles: () => [{ path: 'example.cpp', content: source }] },
    syntax, preprocessor());
  strictEqual(report.namespacesChecked, 4);
  strictEqual(report.conditionalsChecked, 3);
  deepStrictEqual(report.issues, []);
});

test('missing or mismatched closure comments are reported at the closing token', async () => {
  const source = [
    'namespace outer { namespace inner {} // namespace outer',
    '} // namespace outer',
    '#if OPTIONAL_FEATURE',
    '#endif // branches: wrong form',
    '#if PLATFORM_A',
    '#else',
    '#endif',
  ].join('\n');
  const syntax = await treeSitterCpp();
  const report = styleReport({ cppFiles: () => [{ path: 'example.cpp', content: source }] },
    syntax, preprocessor());
  deepStrictEqual(report.issues.map(issue => [issue.line, issue.column]), [[1, 36], [4, 1], [7, 1]]);
});

test('preprocessor detector covers nested directives and ignores directive text in literals', () => {
  const source = [
    '/*', '#if COMMENTED', '#endif', '*/',
    'const char *text = R"tag(', '#if IN_RAW_STRING', '#endif', ')tag";',
    '#if ENABLED',
    '#if INNER',
    '#endif // guard: inner feature',
    '#elif ALTERNATIVE',
    '#else',
    '#  endif // branches: enabled, alternative, and fallback paths',
    '#define TEXT \\',
    '#endif',
    '/* leading comment */ #if EXTRA',
    '# /* leading comment */ endif // guard: commented directive syntax',
    '/* multiline comment',
    '*/ #if AFTER_BLOCK',
    '#endif // guard: condition after block comment',
  ].join('\n');
  const sites = preprocessor().conditionals(source);
  deepStrictEqual([sites[1]?.openingLine, sites[1]?.openingColumn,
    sites[1]?.elifBranches[0]?.line, sites[1]?.elseLine, sites[1]?.line],
  [9, 1, 12, 13, 14]);
  deepStrictEqual(sites.map(site => [site.line, site.opening,
    site.elifBranches.map(branch => branch.directive),
    site.hasElse, site.comment]), [
    [11, '#if INNER', [], false, 'guard: inner feature'],
    [14, '#if ENABLED', ['#elif ALTERNATIVE'], true,
      'branches: enabled, alternative, and fallback paths'],
    [18, '#if EXTRA', [], false, 'guard: commented directive syntax'],
    [21, '#if AFTER_BLOCK', [], false, 'guard: condition after block comment'],
  ]);
});

test('preprocessor detector rejects malformed branches with their source location', () => {
  const syntax = preprocessor();
  throws(() => syntax.conditionals('#if X\n#else\n#else\n#endif', 'bad.h'),
    /Duplicate #else at bad\.h:3/);
  throws(() => syntax.conditionals('#if X\n#else\n#elif Y\n#endif', 'bad.h'),
    /#elif after #else at bad\.h:3/);
  throws(() => syntax.conditionals('#endif', 'bad.h'), /Unmatched #endif at bad\.h:1/);
  deepStrictEqual(syntax.conditionals('#if X\n#elifdef Y\n#elifndef Z\n#endif')[0]?.elifBranches
    .map(branch => branch.directive), ['#elifdef Y', '#elifndef Z']);
});

test('namespace and conditional checks can run independently', async () => {
  const source = 'namespace example {}\nnamespace {}\n#if FEATURE\n#endif\n';
  const sources = { cppFiles: () => [{ path: 'example.cpp', content: source }] };
  const syntax = await treeSitterCpp();
  const directives = preprocessor();
  deepStrictEqual(styleReport(sources, syntax, undefined, ['namespace']).issues.map(issue => issue.rule),
    ['namespace', 'namespace']);
  deepStrictEqual(styleReport(sources, syntax, undefined, ['anonymous']).issues.map(issue => issue.rule),
    ['anonymous']);
  deepStrictEqual(styleReport(sources, undefined, directives, ['conditional']).issues.map(issue => issue.rule),
    ['conditional']);
});

test('combined check invokes each source and syntax adapter once', () => {
  let sourceCalls = 0;
  let cppCalls = 0;
  let directiveCalls = 0;
  const report = styleReport({ cppFiles() {
    sourceCalls++;
    return [{ path: 'one.cpp', content: '' }];
  } }, { inspect() {
    cppCalls++;
    return { classTypeParameters: [], namespaceClosures: [] };
  } }, { conditionals() {
    directiveCalls++;
    return [];
  } });
  deepStrictEqual([sourceCalls, cppCalls, directiveCalls], [1, 1, 1]);
  deepStrictEqual(report.issues, []);
});
