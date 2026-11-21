export type LibraryVersions = {
  'jh-toolkit': string;
  'jh-simple-cucumber': string;
  'jh-tiny-test': string;
};

export const defaultDescription = 'C++ Toolkit for software engineering';
const defaultRepository = 'JeongHan-Bae/JH-Toolkit';

export function repositoryName(value: string | undefined): string {
  if (!value) return defaultRepository;
  if (!value.startsWith('http')) return value;
  const url = new URL(value);
  if (url.hostname !== 'github.com') throw new Error('GITHUB_REPOSITORY must identify a GitHub repository');
  return url.pathname.replace(/^\/+|\/+$/g, '');
}

export function renderDoxyfile(template: string, settings: Record<string, string>): string {
  const replacements: Record<string, string> = {
    __VERSION__: settings.version,
    __DESCRIPTION__: settings.description,
    __GENERATE_HTML__: settings.html,
    __GENERATE_XML__: settings.xml,
    __SOURCE_ROOTS__: settings.sourceRoots,
  };
  for (const [marker, value] of Object.entries(replacements)) {
    if (!template.includes(marker)) throw new Error(`Doxyfile template is missing ${marker}`);
    template = template.replaceAll(marker, value.replaceAll('|', '\\|'));
  }
  return template;
}

export function renderPage(template: string, versions: LibraryVersions): string {
  return template
    .replaceAll('__TOOLKIT_VERSION__', `v${versions['jh-toolkit']}`)
    .replaceAll('__CUCUMBER_VERSION__', `v${versions['jh-simple-cucumber']}`)
    .replaceAll('__TINY_TEST_VERSION__', `v${versions['jh-tiny-test']}`);
}
