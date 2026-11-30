/** Interpret a parsed workflow job mapping without depending on YAML syntax. */
export function supportedPlatformsFromJobs(jobs: unknown): string[] {
  if (!jobs || typeof jobs !== 'object' || Array.isArray(jobs))
    throw new Error('CI workflow has no jobs mapping');
  const runnerPlatforms: string[] = [];
  const crossPlatforms: string[] = [];
  for (const [name, job] of Object.entries(jobs)) {
    const typedJob = job as { 'runs-on'?: unknown; env?: { JH_METADATA_PLATFORM?: unknown } };
    const runner = typedJob?.['runs-on'];
    if (typeof runner !== 'string') throw new Error(`CI job '${name}' has no literal runs-on runner`);
    const [platform, version] = runner.split('-');
    if (!version || !['ubuntu', 'macos', 'windows'].includes(platform))
      throw new Error(`Unsupported CI runner '${runner}' in .github/workflows/ci.yml`);
    const target = typedJob.env?.JH_METADATA_PLATFORM;
    if (target === 'skip') continue;
    if (target !== undefined && target !== 'emscripten-wasm32')
      throw new Error(`Unsupported metadata platform '${String(target)}' in CI job '${name}'`);
    if (target === 'emscripten-wasm32') {
      if (!crossPlatforms.includes(target)) crossPlatforms.push(target);
    } else if (!runnerPlatforms.includes(platform)) {
      runnerPlatforms.push(platform);
    }
  }
  const platforms = [...runnerPlatforms, ...crossPlatforms];
  if (platforms.length === 0) throw new Error('CI workflow has no supported runner jobs');
  return platforms;
}
