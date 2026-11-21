/** Interpret a parsed workflow job mapping without depending on YAML syntax. */
export function supportedPlatformsFromJobs(jobs: unknown): string[] {
  if (!jobs || typeof jobs !== 'object' || Array.isArray(jobs))
    throw new Error('CI workflow has no jobs mapping');
  const platforms: string[] = [];
  for (const [name, job] of Object.entries(jobs)) {
    const runner = (job as { 'runs-on'?: unknown })?.['runs-on'];
    if (typeof runner !== 'string') throw new Error(`CI job '${name}' has no literal runs-on runner`);
    const [platform, version] = runner.split('-');
    if (!version || !['ubuntu', 'macos', 'windows'].includes(platform))
      throw new Error(`Unsupported CI runner '${runner}' in .github/workflows/ci.yml`);
    if (!platforms.includes(platform)) platforms.push(platform);
  }
  if (platforms.length === 0) throw new Error('CI workflow has no supported runner jobs');
  return platforms;
}
